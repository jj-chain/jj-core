// ---------------------------------------------------------------- the purchase of a name: how far it is, and what was cut off
// A name is bought in two steps with some blocks between them, and the wallet program keeps what was begun. The file it keeps holds the secret that opens the commitment, so nothing in it is
// read here: only whether it is there and when it was written last. What became of a purchase is said by `names-unfinished`, which asks for no password and changes nothing
struct YarimIsim {
  std::string ad, durum, neden; // state and why, in the words of the wallet program
  int hesap = 0;
  long long depozito = -1; // units; -1: the file holds none that can be
  int kalan = -1;          // blocks in which it can still be finished; -1: not known, or its commitment is in none
  bool geri = false, baskasi = false; // the deposit can be brought back · the name belongs to somebody else
  bool operator==(const YarimIsim& y) const { return ad == y.ad && durum == y.durum && neden == y.neden && hesap == y.hesap && depozito == y.depozito && kalan == y.kalan && geri == y.geri && baskasi == y.baskasi; }
};
static std::mutex yarimKilit; // of what stands below, up to yarimBizim
static std::vector<YarimIsim> yarimlar;
static KasaYeri yarimYer;      // they were read there
static FILETIME yarimYazildi{}; // when the file was written that they were read from
static int yarimOkunan = 0;     // what yarimIstek was then
static std::vector<std::pair<std::string, KasaYeri>> yarimBizim; // what this run of the program has bought or tried to: that has its own result
struct YarimYanik {
  std::string ad;
  KasaYeri yer;
  long long depozito; // units; -1: it did not say how much
};
static std::vector<YarimYanik> yarimYeni; // the wallet program said of these that the first deposit may be burned
static std::atomic<int> yarimIstek{0};      // how many purchases have ended: more than when the list was read, and it is old
static std::atomic<bool> yarimGoster{false}; // read, and not shown yet
static long long isimBedeli(size_t harf) { // of the length alone: a node is never asked about a name that is only typed, that would give it away before it is paid for
  static const long long BEDEL[5] = {500, 100, 20, 5, 1};
  return BEDEL[std::clamp<size_t>(harf, 1, 5) - 1] * 100000000;
}
static bool ayniKasa(KasaYeri a, const KasaYeri& b) { // the same wallet at the same node, whichever account is chosen
  a.hesap = b.hesap;
  return a == b;
}
enum { YI_YOK, YI_SURER, YI_ALINIR, YI_YENI, YI_BEKLER, YI_ALIYOR, YI_BASKASI }; // nothing to do · goes on without a new deposit · is bought with the usual check · the first deposit may be burned · its registration is sent · another run of this wallet is at it, in whatever step · its registration is sent, and the name is somebody else's
static int yarimNe(const YarimIsim& y) {
  const std::string& d = y.durum;
  const bool yeter = y.depozito >= isimBedeli(y.ad.size()); // a smaller deposit leaves something to pay, and that is agreed to in the usual check
  if (d == "taken") return y.geri ? YI_SURER : YI_YOK;
  if (d == "busy") return YI_ALIYOR;
  if (d == "sent") return y.baskasi ? YI_BASKASI : YI_BEKLER;
  if (d == "ready" || d == "waiting" || (d == "unknown" && (y.neden == "blocks" || y.neden == "behind" || y.neden == "queue"))) return yeter ? YI_SURER : YI_ALINIR;
  if (y.baskasi) return YI_YOK;
  if (d == "burned" || d == "past" || (d == "unknown" && y.neden == "old")) return YI_YENI;
  return d == "unknown" && y.neden == "nowhere" ? YI_ALINIR : YI_YOK; // refused, unsent: no deposit is locked, so nothing was cut off
}
static bool yarimOku(const std::string& c, const KasaYeri& yer, std::vector<YarimIsim>& l) { // the one line of JSON; false: it is none
  for (size_t a = 0; a < c.size();) {
    const size_t j = std::min(c.find('\n', a), c.size());
    std::string s = c.substr(a, j - a);
    a = j + 1;
    while (!s.empty() && s.back() == '\r') s.pop_back();
    if (s.empty() || s[0] != '{' || !jsonDogru(s) || jsonCoz(jsonAlan(s, 0, "type")) != "names-unfinished") continue;
    if (jsonCoz(jsonAlan(s, 0, "network")) != yer.ag) return false;
    for (const std::string& x : jsonDizi(jsonAlan(s, 0, "names"))) {
      if (x.empty() || x[0] != '{') continue;
      std::map<std::string, std::string> d = jsonAlanlar(x);
      YarimIsim y;
      y.ad = jsonCoz(d["name"]);
      y.durum = jsonCoz(d["state"]);
      y.neden = jsonCoz(d["why"]);
      y.hesap = (int)std::clamp(jsonTam(d["account"]), 0ll, 1000000ll);
      if (!d["deposit"].empty() && d["deposit"][0] == '{') y.depozito = jsonTam(jsonAlan(d["deposit"], 0, "units"));
      if (tamMi(d["left"])) y.kalan = (int)std::clamp(jsonTam(d["left"]), 0ll, 10000000ll);
      y.geri = d["depositBack"] == "true";
      y.baskasi = !d["owner"].empty() && d["owner"][0] == '"';
      if (isimMi(y.ad)) l.push_back(y);
    }
    return true;
  }
  return false;
}
static std::vector<YarimIsim> yarimListe(const KasaYeri& yer) { // those that are of any use to the user
  std::vector<YarimIsim> l;
  std::lock_guard<std::mutex> k(yarimKilit);
  if (ayniKasa(yarimYer, yer))
    for (const YarimIsim& y : yarimlar)
      if (yarimNe(y) != YI_YOK) l.push_back(y);
  return l;
}
static bool yarimKesik(const YarimIsim& y) { return yarimNe(y) == YI_SURER || yarimNe(y) == YI_ALINIR; } // it was cut off and something can still be saved. Of one that is burned nothing can: the list and the question say it, no notice does
static bool yarimKesikYok(const KasaYeri& yer) { // the list of this wallet was read, and nothing in it was cut off
  if (!yer.belli) return false;
  std::lock_guard<std::mutex> k(yarimKilit);
  return !ayniKasa(yarimYer, yer) ? !yarimYer.yol.empty() : std::none_of(yarimlar.begin(), yarimlar.end(), yarimKesik); // of another wallet: what was said is not about this one
}
static bool yarimYanik(const std::string& ad, const KasaYeri& yer, long long* depozito = nullptr) { // the wallet program has said so
  std::lock_guard<std::mutex> k(yarimKilit);
  for (const YarimYanik& y : yarimYeni)
    if (y.ad == ad && y.yer == yer) {
      if (depozito) *depozito = y.depozito;
      return true;
    }
  return false;
}
static int yarimHal(const std::string& ad, const KasaYeri& yer, bool* geri) { // of a name that is typed, for the account that would buy it. Of two purchases the wallet program takes the one that can go on
  int ne = YI_YOK;
  for (const YarimIsim& y : yarimListe(yer))
    if (y.ad == ad && y.hesap == yer.hesap && ne != YI_SURER) {
      ne = yarimNe(y);
      if (geri) *geri = y.geri;
    }
  return yarimYanik(ad, yer) ? YI_YENI : ne;
}
static long long yarimDepozito(const std::string& ad, const KasaYeri& yer) { // the first deposit of this account for the name, which may be burned; -1: not known
  long long d = -1;
  if (yarimYanik(ad, yer, &d) && d >= 0) return d;
  for (const YarimIsim& y : yarimListe(yer))
    if (y.ad == ad && y.hesap == yer.hesap && yarimNe(y) == YI_YENI) d = std::max(d, y.depozito);
  return d;
}
// Another account of this wallet has begun to buy the name, and can go on, is at it or waits for the network. The wallet program looks at one account only, and would lock a second deposit without a word
static int yarimBaska(const std::string& ad, const KasaYeri& yer, int& hesap) {
  int ne = YI_YOK;
  for (const YarimIsim& y : yarimListe(yer)) {
    const int bu = yarimNe(y);
    if (y.ad != ad || y.hesap == yer.hesap || y.geri || y.baskasi || bu == YI_YENI || ne == YI_SURER) continue;
    ne = bu;
    hesap = y.hesap;
  }
  return ne;
}
static std::wstring yarimDosyasi(const KasaYeri& yer) { return yer.yol.substr(0, yer.yol.find_last_of(L"\\/") + 1) + L"name-commits.json"; }
static bool yarimSor(const KasaYeri& yer, std::vector<YarimIsim>& l) {
  DWORD kod = 0;
  std::string g = cuzdanGirdi({"names-unfinished"}, "", ",\"as\":\"json\"", yer);
  Silen gSil(g);
  const std::string c = cuzdanYap(g, kod);
  if (!kod && yarimOku(c, yer, l)) return true;
  gunluk("yarim isimler okunamadi, kod %lu", kod);
  return false;
}
static bool yarimZaman(const KasaYeri& yer, bool& var, FILETIME& t) { // whether the file is there, and when it was written; false: it cannot be said
  WIN32_FILE_ATTRIBUTE_DATA d{};
  var = GetFileAttributesExW(yarimDosyasi(yer).c_str(), GetFileExInfoStandard, &d) != 0;
  t = d.ftLastWriteTime;
  if (var) return true;
  const DWORD h = GetLastError();
  return h == ERROR_FILE_NOT_FOUND || h == ERROR_PATH_NOT_FOUND;
}
// Before a question: the list of this wallet, as new as it can be. false: it is not known what was begun, and that is not the same as nothing
static bool yarimYetis(const KasaYeri& yer) {
  bool var = false;
  FILETIME t{};
  if (!yarimZaman(yer, var, t)) return false;
  {
    std::lock_guard<std::mutex> k(yarimKilit);
    if (ayniKasa(yarimYer, yer) && yarimOkunan == yarimIstek && !CompareFileTime(&t, &yarimYazildi)) return true;
  }
  const int istek = yarimIstek;
  std::vector<YarimIsim> l;
  if (var && !yarimSor(yer, l)) return false;
  std::lock_guard<std::mutex> k(yarimKilit);
  yarimlar = l;
  yarimYer = yer;
  yarimYazildi = t;
  yarimOkunan = istek;
  return true;
}
static void yarimUnut(const std::string& ad, const KasaYeri& yer) {
  std::lock_guard<std::mutex> k(yarimKilit);
  yarimYeni.erase(std::remove_if(yarimYeni.begin(), yarimYeni.end(), [&](const YarimYanik& y) { return y.ad == ad && y.yer == yer; }), yarimYeni.end());
}
static long long cuzdanMiktari(const std::string& s) { // "1.000,50", as the wallet program writes it in every language; -1: it is none
  std::string t;
  for (char h : s)
    if (h != '.') t += h;
  const size_t v = t.find(',');
  if (v == std::string::npos || !v || v > 9 || t.size() - v - 1 > 8 || t.size() == v + 1) return -1;
  t.erase(v, 1);
  t.append(8 - (t.size() - v), '0');
  return t.find_first_not_of("0123456789") == std::string::npos ? atoll(t.c_str()) : -1;
}
static void yarimSonuc(const std::string& c, DWORD kod, const std::string& ad, const KasaYeri& yer) { // the purchase has ended
  yarimUnut(ad, yer);
  if (kod) {
    const std::string h = hataSatiri(c);
    std::vector<std::string> y;
    const struct {
      const char* k;
      size_t miktar;
    } T[] = {{"the deposit of * JJ of *. No new deposit was locked. *", 0}, {"the second step of *, its deposit of * JJ *. No new deposit was locked. *", 1}, {"the chain has no commitment for *, its deposit of * JJ *. No new deposit was locked. *", 1}};
    for (const auto& t : T) {
      y.clear();
      if (kalipTut(h.c_str(), t.k, y)) {
        std::lock_guard<std::mutex> kl(yarimKilit);
        yarimYeni.push_back({ad, yer, t.miktar < y.size() ? cuzdanMiktari(y[t.miktar]) : -1});
        break;
      }
    }
  }
  yarimIstek++;
}
// The steps, as the wallet program says them. 1: the commitment is sent, or found again · 2: it is in a block and waits for the ones after it · 3: deep enough, the name is told to the network · 4: the network has it
struct IsimYol {
  int adim = 0, blok = 0, blokEn = 0; // blok of blokEn have passed; blokEn 0: it was not said how many there are
  int kalan = 0;                      // so many are still to come
  bool kilitli = false;               // a commitment of this purchase is out, and its deposit is locked with it. Not while the chain is only asked about an earlier one
  int bekler = 0;                     // the wallet program waits for the node: 1 it does not answer · 2 it is opening. Until its next line, or for as long as it asks again (isimBekleBak): it does not say that the node is back
  ULONGLONG beklerAn = 0;             // since when
  bool devam = false;                 // its last step was a commitment that is taken up again. Is that one deep enough, the registration goes out next, and not another word is said before it
  bool uzar = false, tek = false;     // our own name gets another year · bought without a commitment: there is only the last step
};
static IsimYol isimYol; // isimKilit
static void isimYolBasla(bool uzar) {
  std::lock_guard<std::mutex> k(isimKilit);
  isimYol = {};
  isimYol.uzar = isimYol.tek = uzar;
}
static void isimBekleBak(IsimYol& y, ULONGLONG simdi) {
  if (y.bekler && simdi - y.beklerAn >= (y.bekler == 1 ? 30000u : 300000u)) y.bekler = 0;
}
static IsimYol isimYolu() {
  std::lock_guard<std::mutex> k(isimKilit);
  isimBekleBak(isimYol, GetTickCount64());
  return isimYol;
}
static int isimSirasi(const IsimYol& y) { return y.tek ? 0 : y.adim < 2 ? y.adim : y.adim - 1; } // which of the lines that are drawn is at work: the second one from the commitment until it is deep enough
static float isimOrani(const IsimYol& y) { // how much of the way is behind it, for the line below its row
  return y.tek ? 0.5f : y.adim == 2 ? 0.2f + 0.5f * y.blok / std::max(1, y.blokEn) : y.adim < 2 ? 0.04f + 0.1f * y.adim : y.adim == 3 ? 0.75f : 0.88f;
}
static bool eskiAlim(const std::string& l, std::vector<std::string>& y) { // said on the way to a new deposit: what became of the first one
  for (const char* k : {"the deposit of * JJ of the earlier purchase of *", "the second step of the earlier purchase of *", "the chain has no commitment for *"})
    if (y.clear(), kalipTut(l.c_str(), k, y)) return true;
  return false;
}
static void isimSatirGeldi(const std::string& l) { // one line of a purchase that is still at work (calistirIs). Nothing of it is kept but the numbers
  std::vector<std::string> y;
  auto sayi = [&](size_t i) { return i < y.size() && y[i].size() < 7 ? atoi(y[i].c_str()) : 0; };
  auto tut = [&](const char* k) {
    y.clear();
    return kalipTut(l.c_str(), k, y);
  };
  std::lock_guard<std::mutex> k(isimKilit);
  if (const int b = tut("the node does not answer; it is asked again for * seconds") ? 1 : tut("the node is opening; it is asked again for * minutes") ? 2 : 0) {
    isimYol.bekler = b;
    isimYol.beklerAn = GetTickCount64();
    if (ana) PostMessageW(ana, WM_APP + 19, 0, 0);
    return;
  }
  IsimYol n = isimYol;
  bool kilitli = true, devam = false;
  if (tut("step 1/2: *; the name stays hidden until it is * blocks deep")) n.adim = 1, n.blokEn = sayi(1);
  else if (tut("step 1/2: *")) n.adim = 1;
  else if (tut("resuming the earlier commitment *")) n.adim = std::max(n.adim, 1), devam = true;
  else if (tut("asking the chain for the earlier commitment for *")) n.adim = 3, kilitli = false; // with its second step: if the chain knows the commitment, it takes that
  else if (eskiAlim(l, y)) n.adim = n.blok = n.blokEn = n.kalan = 0, kilitli = false; // the asking is over: that one is gone, and a new commitment comes next
  else if (tut("waiting for the commitment to be mined *")) n.adim = 1, n.blok = 0; // also again, if its block is no longer in the chain
  else if (tut("commitment mined in block *; waiting for * more block(s)*")) {
    n.adim = 2;
    n.kalan = sayi(1);
    if (n.blokEn) n.blokEn = std::max(n.blokEn, n.kalan); // one that goes on does not say how many there are in all
    n.blok = std::max(0, n.blokEn - n.kalan);
  } else if (tut("commitment is * blocks deep *")) {
    n.adim = 3;
    n.blokEn = std::max(n.blokEn, sayi(0));
    n.blok = n.blokEn;
  } else if (tut("step 2/2: *") || tut("the second step of your purchase of * is sent*")) n.adim = 4, kilitli = n.kilitli;
  else {
    if (l.empty() || !isimYol.bekler) return;
    isimYol.bekler = 0; // it goes on, whatever it says
    if (ana) PostMessageW(ana, WM_APP + 19, 0, 0);
    return;
  }
  n.bekler = 0;
  n.kilitli = kilitli;
  n.devam = devam;
  n.tek = n.uzar = false; // a renewal has none of these lines, whatever the list said
  isimYol = n;
  gunluk("isim adimi: %d, blok %d / %d", n.adim, n.blok, n.blokEn);
  if (ana) PostMessageW(ana, WM_APP + 19, 0, 0);
}
static std::atomic<bool> isimBakar{false}; // the wallet program is done with it, and the node is asked whose name it is: nothing is lost if the picture closes now
static std::string isimAra;                // what the wallet program said, for that time (isimKilit)
struct IsimKayit { // what the node has of a name
  bool cevap = false, bos = true;
  std::string sahip; // full address
  long long bitis = -1;
};
static IsimKayit isimSor(int kapi, const std::string& ad) { // not through `resolve`: that takes everything that begins with jj1 for an address
  IsimKayit k;
  const std::string c = kapiIstek(kapi, L"GET", L"/name/" + yolu(ham(ad)), "");
  if (c.empty() || c[0] != '{' || jsonCoz(jsonAlan(c, 0, "isim")) != ad) return k;
  k.bos = jsonAlan(c, 0, "bos") == "true";
  k.sahip = k.bos ? "" : kucukYaz(jsonCoz(jsonAlan(c, 0, "adres")));
  if (const std::string b = jsonAlan(c, 0, "bitis"); tamMi(b)) k.bitis = jsonTam(b);
  k.cevap = k.bos || jj1Dogru(k.sahip);
  return k;
}
static std::string isimBen(const KasaYeri& yer) { // the full address that buys
  DWORD kod = 0;
  const std::string a = kucukYaz(cuzdanHam({"address", std::to_string(yer.hesap)}, "", kod, yer));
  return !kod && jj1Dogru(a) ? a : "";
}
struct IsimOnce {
  std::string ben;
  IsimKayit kayit;
  bool bizim() const { return kayit.cevap && !kayit.bos && !ben.empty() && kayit.sahip == ben; }
};
static IsimOnce isimOnceBak(const std::string& ad, const KasaYeri& yer) { // whose it is before the wallet program starts. The list in the room can be old, or was never read
  IsimOnce o;
  o.ben = isimBen(yer);
  for (int k = 0; k < 3 && calisiyor && !(o.kayit = isimSor(yer.kapi, ad)).cevap; k++) Sleep(300);
  if (!o.kayit.cevap || o.ben.empty()) return o;
  {
    std::lock_guard<std::mutex> kl(isimKilit);
    isimYol.uzar = isimYol.tek = o.bizim();
  }
  if (ana) PostMessageW(ana, WM_APP + 19, 0, 0);
  return o;
}
// How a purchase ends, once the wallet program is done. The page is measured with the same sentences (self_test.h)
static std::string isimSure() { return D(" Bunun için belli sayıda blok var; geçerse depozito yanar."); }
enum { IS_SENIN, IS_UZADI, IS_BASKASI, IS_YOK, IS_UZAMADI, IS_BILINMIYOR, IS_GITTI };
static std::string isimSonSozu(int ne, const std::string& ad, bool kilitli = false) { // kilitli: a deposit is locked, and can still be saved
  const std::string s = dar(yerKoy(ne == IS_SENIN     ? D(L"{1}.jj artık senin. Bir yıl boyunca cüzdanının, mesajının, mailinin ve sayfanın adresi bu. Birkaç blok sonra kesinleşir.")
                                   : ne == IS_UZADI   ? D(L"{1}.jj bir yıl uzadı. Birkaç blok sonra kesinleşir.")
                                   : ne == IS_BASKASI ? D(L"HATA: {1}.jj alınamadı: sen beklerken başkası aldı. Birkaç blok sonra kesinleşir. Depoziton geri geldiyse bakiyende görünür.")
                                   : ne == IS_YOK     ? D(L"{1}.jj için kayıt gönderildi, ama ağ bunu daha göstermedi. İsim soldaki listede görününce senindir.")
                                   : ne == IS_GITTI   ? D(L"HATA: {1}.jj için ikinci adım gönderildi, ama ismin şimdi kimde olduğu bilinmiyor: ağ bunu daha göstermedi. Biraz sonra soldaki listeye yeniden bak.")
                                   : ne == IS_UZAMADI ? D(L"{1}.jj için uzatma gönderildi, ama ağ bunu daha göstermedi. Süre uzayınca soldaki listede görünür.")
                                                      : D(L"HATA: {1}.jj için kayıt verilirken cevap gelmedi. Gidip gitmediği bilinmiyor; ağ da bunu daha göstermedi. Önce soldaki listeye bak: isim oradaysa senindir."),
                                   genis(ad)));
  if (kilitli && ne == IS_BASKASI) return s + D(" İkinci adımının gidip gitmediği bilinmiyor. İsim soldaki listede hâlâ duruyorsa ona tıkla: depozito geri alınır.") + isimSure();
  return kilitli && (ne == IS_YOK || ne == IS_BILINMIYOR || ne == IS_GITTI) ? s + D(" Orada görünmezse aynı ismi yeniden al: ikinci bir depozito olmadan biter. Bunun için belli sayıda blok var; geçerse depozito yanar.") : s;
}
// It ended with an error on the way. c: that error in our words. Whether a deposit is locked is known from the steps and not from the wording: the wallet program can lose its node, be stopped or
// break down at any of them. Not where the error itself says what becomes of the deposit
static std::string isimKesikSozu(std::string c, const std::string& ham, const IsimYol& y) {
  const std::string h = hataSatiri(ham);
  while (!c.empty() && (c.back() == '\n' || c.back() == '\r')) c.pop_back();
  if (!y.kilitli && h.rfind("NOT KNOWN: ", 0) == 0 && h.find(" (the commitment is kept in ") != std::string::npos) return c + isimSure(); // the commitment itself: if it went, its deposit is locked
  if (!y.kilitli) return y.adim == 3 && (h.rfind("cannot reach ", 0) == 0 || h.rfind("the node is still opening: ", 0) == 0) ? c + D(" Yeni depozito kilitlenmedi. Ağ dönünce aynı ismi yeniden dene.") : c;
  if (y.adim > 3) return c;
  for (const char* x : {".jj was registered first by ", ".jj belongs to "})
    if (h.find(x) != std::string::npos) return c;
  for (const char* x : {"node rejected ", "the commitment is neither pending nor "}) // these say how it goes on, but not that the time for it is limited
    if (h.find(x) != std::string::npos) return c + isimSure();
  if (h.empty()) c = D("HATA: Cüzdan programı iş bitmeden kapandı."); // the sentence for that sends the user to the transactions, and nothing of this stands there
  return c + D(" İsim için ayırdığın depozito kilitli duruyor. Aynı ismi yeniden al: ikinci bir depozito olmadan biter. Bunun için belli sayıda blok var; geçerse depozito yanar.");
}
static std::string isimEskisi(const std::string& ham) { // what the wallet program said on the way about the deposit of an earlier purchase
  std::string s, o;
  std::vector<std::string> y;
  for (size_t a = 0; a < ham.size();) {
    const size_t j = std::min(ham.find('\n', a), ham.size());
    std::string l = ham.substr(a, j - a);
    a = j + 1;
    while (!l.empty() && l.back() == '\r') l.pop_back();
    if (eskiAlim(l, y) && cevir(l, SONUC_CUMLE, o) && !o.empty()) s += "\n" + o;
  }
  return s;
}
// The registration is sent. That the name is ours is said when the node names our full address as its owner, and not before; that it is a year longer, when its end has moved on.
// It gives back whether that was seen. uzar: the wallet program has renewed it. belirsiz: it was handed over, and no answer came. gitti: it was taken, and the node did not say who has the name since then. c, k: what the wallet program said; what is said about it in the end
static bool isimBekle(const std::string& ad, IsimOnce once, bool uzar, bool belirsiz, bool gitti, const KasaYeri& yer, std::string& c, DWORD& k) {
  const bool kilitli = isimYolu().kilitli;
  if (belirsiz) c = isimSonSozu(gitti ? IS_GITTI : IS_BILINMIYOR, ad, kilitli);
  {
    std::lock_guard<std::mutex> kl(isimKilit);
    isimAra = c;
    if (!isimYol.adim) isimYol.tek = true;
    else isimYol.adim = std::max(isimYol.adim, 3); // one that was taken up again
    isimYol.uzar = uzar;
    isimYol.bekler = 0;
    if (!belirsiz) isimYol.adim = 4; // the line of the last step says that it was sent
    isimYol.blok = isimYol.blokEn;
  }
  isimBakar = true;
  struct Bit {
    ~Bit() {
      std::lock_guard<std::mutex> kl(isimKilit);
      isimAra.clear();
      isimBakar = false;
    }
  } bit;
  if (ana) PostMessageW(ana, WM_APP + 19, 0, 0);
  int bakilan = -1, kac = 0; // the looks are counted and not the blocks: many blocks can come at once, from a node that was ahead of ours, and the registration cannot be in one of those
  for (const ULONGLONG son = GetTickCount64() + 1200000; calisiyor && GetTickCount64() < son; Sleep(300)) {
    if (!agVar || agBoy == bakilan) continue;
    bakilan = agBoy;
    if (once.ben.empty()) once.ben = isimBen(yer);
    const IsimKayit simdi = once.ben.empty() ? IsimKayit{} : isimSor(yer.kapi, ad);
    if (simdi.cevap && !simdi.bos) {
      if (simdi.sahip != once.ben) {
        gunluk("isim: sahibi baskasi");
        c = isimSonSozu(IS_BASKASI, ad, belirsiz && !gitti && kilitli); // only our own second step brings the deposit back
        k = 1;
        return true;
      }
      if (!uzar || (once.bizim() && simdi.bitis > once.kayit.bitis)) {
        gunluk("isim: sahibi biziz");
        c = isimSonSozu(uzar ? IS_UZADI : IS_SENIN, ad);
        k = 0;
        return true;
      }
    }
    if (++kac == 6) break; // the first look and five more, each at another height
  }
  if (calisiyor && !belirsiz) c = isimSonSozu(uzar ? IS_UZAMADI : IS_YOK, ad, kilitli); // blocks have passed: what the wallet program said about the next one is over
  return false;
}
static bool isimBelirsiz = false; // it did not work, and nobody knows whether something went to the node (isimKilit)
static bool isimGitti(const std::string& ham) { // the node took the second step, and did not say after that who has the name
  std::vector<std::string> y;
  return kalipTut(hataSatiri(ham).c_str(), "the second step of your purchase of *.jj is sent, and it is not known who has the name now*", y);
}
static bool belirsizMi(const std::string& ham, DWORD k) { // the wallet program says so, was stopped, or ended without a word. 999: it never started
  const std::string h = hataSatiri(ham);
  return k && (k == 998 || h.rfind("NOT KNOWN: ", 0) == 0 || isimGitti(ham) || (h.empty() && k != 999));
}
// The wallet program has handed the registration over, or perhaps: from there on the node knows whose the name is. Without an answer to the commitment itself nothing is locked yet (kilitli)
static bool kayitVerildi(const std::string& ham, DWORD k, const IsimYol& y) {
  if (!k || isimGitti(ham)) return true;
  if (!belirsizMi(ham, k)) return false;
  return y.adim >= 3 || (y.kilitli && (y.devam || hataSatiri(ham).rfind("NOT KNOWN: ", 0) == 0));
}
struct IsimSonu { // the thread that buys ends: whatever ended it, a result is there, or the steps would stand in the room for ever
  bool verildi = false;
  void ver(const std::string& c, DWORD k, bool belirsiz) {
    std::lock_guard<std::mutex> kl(isimKilit);
    isimSonuc = c.empty() ? "\n" : c; // it has ended, with a sentence that this program does not know (odaSozu)
    isimKod = k;
    isimBelirsiz = belirsiz;
    verildi = true;
  }
  ~IsimSonu() {
    if (!verildi) korumali("isim sonu", [&] { ver(D("HATA: İsim alma beklenmedik biçimde kesildi. Gidip gitmediği bilinmiyor. Aynı ismi yeniden al: kilitli bir depozito varsa iş kaldığı yerden sürer."), 1, true); });
    yarimIstek++;
    isimSuruyor = false;
    if (ana) PostMessageW(ana, WM_APP + 13, 0, 0); // whichever room is open by now, or none (isimBitti)
  }
};
static void isimAlVe(const std::string& girdi, const std::string& ad, const KasaYeri& yer, const OdaYine& biten) { // in its own thread
  IsimSonu son;
  {
    std::lock_guard<std::mutex> kl(yarimKilit);
    yarimBizim.push_back({ad, yer});
  }
#ifdef JJ_DENETIM
  if (ad == "patlar") throw std::runtime_error("test: on purpose");
#endif
  const IsimOnce once = isimOnceBak(ad, yer);
  DWORD k;
  const std::string ham = cuzdanUcretli(girdi, k, 0, [](const std::wstring&) { return false; });
  std::string c = turkceCikti("name-register", ham, k);
  const std::string elde = eldeSozu(ham); // of earlier payments. It stands last, behind the sentence about the name
  if (!elde.empty() && c.size() >= elde.size() && !c.compare(c.size() - elde.size(), std::string::npos, elde)) c.resize(c.size() - elde.size());
  yarimSonuc(ham, k, ad, yer);
  const bool belirsiz = belirsizMi(ham, k), gitti = k && isimGitti(ham);
  const IsimYol yol = isimYolu();
  const bool verildi = kayitVerildi(ham, k, yol);
  const bool uzar = ham.find(".jj extended by one year ") != std::string::npos;
  IsimAcik acik;
  if (!verildi) c = isimKesikSozu(c, ham, yol);
  else if (!isimBekle(ad, once, uzar, k != 0, gitti, yer, c, k)) acik = {c, isimSonSozu(uzar ? IS_UZADI : IS_SENIN, ad), biten, yer};
  if (verildi) c += isimEskisi(ham); // isimBekle has put its own sentence in the place of all others
  if (!elde.empty()) c += (c.empty() || c.back() == '\n' ? "" : "\n") + elde;
  {
    std::lock_guard<std::mutex> kl(isimKilit);
    isimBiten = biten;
    isimAcik = acik;
  }
  son.ver(c, k, belirsiz);
  kayit("isim alma bitti, kod %lu", k);
}
// Reads the list: for a wallet that is seen for the first time, when the wallet program has written its file, when a purchase has ended, and with a new block while one of them can still change
static void yarimDongu() {
  KasaYeri son;
  bool okundu = false, kasasiz = false;
  std::vector<KasaYeri> soylenen; // the wallets of which it was said: once for each start of the program. Another network with a node of its own starts it anew
  std::vector<YarimIsim> verilen; // what the room was given last. Not yarimlar: a question reads them too (yarimYetis)
  FILETIME yazildi{};
  int boy = -1, istek = 0;
  ULONGLONG bekle = 0;
  for (; calisiyor; Sleep(1000)) {
    if (yarimGoster) PostMessageW(ana, WM_APP + 18, 0, 0); // the room was busy
    if (demo || !agVar || isimSuruyor || GetTickCount64() < bekle) continue;
    const KasaYeri yer = simdikiKasa();
    if (!yer.belli || yer.yol.empty()) continue;
    if (kasasiYok(yer)) { // nothing is read here, but what was said about the wallet before this one goes
      if (okundu && !std::exchange(kasasiz, true)) {
        gunluk("yarim isimler: burada cuzdan yok");
        PostMessageW(ana, WM_APP + 18, 0, 0);
      }
      continue;
    }
    kasasiz = false;
    const bool ilk = !okundu || !ayniKasa(son, yer);
    bool var = false, canli = false;
    FILETIME t{};
    if (!yarimZaman(yer, var, t)) continue;
    for (const YarimIsim& y : yarimListe(yer)) canli |= yarimNe(y) != YI_YENI;
    const int simdi = agBoy, bu = yarimIstek;
    if (!ilk && bu == istek && !CompareFileTime(&t, &yazildi) && !(canli && simdi != boy)) continue;
    std::vector<YarimIsim> l;
    if (var && !yarimSor(yer, l)) { // what was known stays
      bekle = GetTickCount64() + 30000;
      continue;
    }
    const bool ayni = !ilk && verilen == l;
    son = yer, okundu = true, yazildi = t, boy = simdi, istek = bu, verilen = l;
    bool kesik = false; // a purchase of this run has its own result
    {
      std::lock_guard<std::mutex> k(yarimKilit);
      yarimlar = l;
      yarimYer = yer;
      yarimYazildi = t;
      yarimOkunan = bu;
      for (const YarimIsim& y : l) {
        KasaYeri onun = yer;
        onun.hesap = y.hesap;
        kesik |= yarimKesik(y) && std::none_of(yarimBizim.begin(), yarimBizim.end(), [&](const std::pair<std::string, KasaYeri>& b) { return b.first == y.ad && b.second == onun; });
      }
    }
    if (!var && ilk) {
      PostMessageW(ana, WM_APP + 18, 0, 0); // a notice about the wallet before this one goes
      continue;
    }
    gunluk("yarim isimler: %d", (int)yarimListe(yer).size());
    if (ayni) continue; // the room shows it already, and would read its own list again
    yarimGoster = true;
    // not bound to the first reading: a purchase of an earlier run can still be on its way then, and be cut off later
    const bool soyle = kesik && std::none_of(soylenen.begin(), soylenen.end(), [&](const KasaYeri& y) { return y.yol == yer.yol && y.ag == yer.ag; });
    if (soyle) soylenen.push_back(yer);
    PostMessageW(ana, WM_APP + 18, soyle, 0);
  }
}
