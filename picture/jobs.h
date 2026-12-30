// ---------------------------------------------------------------- colour windows: each colour has a feature
// Amber wallet and mining · turquoise messages · green mail · violet sites and names. A click on the colour opens its window.
// The work is done by the wallet program (jjnet.exe next to this one); the password and what was typed go to it through a pipe as a single record (never on a command line).
struct Ozellik {
  const wchar_t* baslik;
  const wchar_t* aciklama;
  const wchar_t* liste;
  const wchar_t* alan[3];
  int dosyaAlani, cokSatir;
  const wchar_t* sekme[5];
  const wchar_t* dugme[5];
  const char* komut[5];
  const char* alanlar[5];
  bool parola[5];
  const wchar_t* notlar[5];
  const char* acilis;
};
static const Ozellik OZELLIK_TR[4] = {
    {L"Kehribar · cüzdan ve kazma",
     L"JJ'lerin burada durur; kazılan her blokta payın bu cüzdana yazılır.",
     L"Hesapların",
     {L"Kime (isim ya da jj1 adres)", L"Miktar (JJ)", nullptr},
     -1,
     -1,
     {L"Gönder", L"Bakiye", L"Hareketler", L"Kazma", L"Takas"},
     {L"JJ gönder", L"Bakiyeyi yenile", L"Listeyi yenile", L"Kazmaya başla", L"Takas masası"},
     {"send", "balance", "history", "#kazma", "#takas"},
     {"01", "", "", "", ""},
     {true, false, false, false, false},
     {L"Bir sonraki blokta işlenir; küçük bir ağ ücreti ödenir.", L"Bir hesaba tıklarsan adresi kopyalanır.",
      L"Son 3000 blokta gelen, giden ve kazanılan JJ. Bir satıra tıklarsan karşı tarafın adresi kopyalanır.", L"", L""},
     "balance"},
    {L"Turkuaz · mesaj",
     L"Şifreli kısa mesaj. Yalnız sen ve alıcı açabilir; mesajlar bir hafta saklanır.",
     L"Mesajlar   \u00B7   son 7 gün",
     {L"Kime (isim ya da jj1 adres)", L"Mesaj", nullptr},
     -1,
     1,
     {L"Mesaj yaz", L"Konuşmalar", nullptr},
     {L"Mesajı gönder", L"Mesajları oku", nullptr},
     {"msg-send", "msg-read", nullptr},
     {"01", "", ""},
     {true, true, false},
     {L"Düğümler içeriği ve göndereni göremez; alıcının kutusunu görür.", L"Gelenler de gönderdiklerin de açılır.", nullptr},
     nullptr},
    {L"Yeşil · mail",
     L"Şifreli mail: konulu, uzun, otuz gün saklanır. Yalnız JJ ağı içinde gider.",
     L"Mailler",
     {L"Kime (isim ya da jj1 adres)", L"Konu", L"Metin"},
     -1,
     2,
     {L"Mail yaz", L"Gelen kutusu", nullptr},
     {L"Maili gönder", L"Kutuyu oku", nullptr},
     {"mail-send", "mail-read", nullptr},
     {"012", "", ""},
     {true, true, false},
     {L"Mail adresin JJ ismin ya da adresindir.", L"Kutun parolanla açılır.", nullptr},
     nullptr},
    {L"Menekşe · site ve isim",
     L"İsmin; cüzdanının, sayfanın, mailinin ve mesajının adresi olur.",
     L"İsimlerin",
     {L"İsim (küçük harf, rakam, tire)", L"Sayfa başlığı", L"Sayfa yazısı (her satır bir paragraf)"},
     -1,
     2,
     {L"İsim al", L"Sayfa yaz", L"Klasörden site", L"Sitemi aç", L"Devret"},
     {L"İsmi al", L"Sayfayı yayınla", L"Klasör seç ve yayınla", L"Sitemi aç", L"İsmi devret"},
     {"name-register", "#sayfa", "#klasor", "#ac", "name-transfer"},
     {"0", "12", "", "", "01"},
     {true, true, true, false, true},
     {L"İsim bir yıl senin olur; ücreti yakılır.", L"Sayfan ağdaki düğümlerde durur.",
      L"İçinde index.html olan klasör; resim, stil ve kod birlikte gider.", L"İsim boşsa cüzdan adresinle açılır.",
      L"Site, mail ve mesaj adresi yeni sahibine geçer."},
     "names"},
};
static Ozellik OZELLIK[4];
static void dilKur() { // after a change of language: the texts of the colour windows again
  ingilizce = dilAyari == 2 || (dilAyari != 1 && PRIMARYLANGID(GetUserDefaultUILanguage()) != LANG_TURKISH);
  for (int i = 0; i < 4; i++) {
    Ozellik o = OZELLIK_TR[i];
    auto c = [](const wchar_t*& y) {
      if (y) y = D(y);
    };
    c(o.baslik);
    c(o.aciklama);
    c(o.liste);
    for (auto& y : o.alan) c(y);
    for (auto& y : o.sekme) c(y);
    for (auto& y : o.dugme) c(y);
    for (auto& y : o.notlar) c(y);
    OZELLIK[i] = o;
  }
}
static HWND ozPencere = nullptr, ozCikti = nullptr, ozAlan[3] = {nullptr, nullptr, nullptr}, ozParola = nullptr, ozHesap = nullptr, ozSerit = nullptr;
static int ozRenk = 0;
static std::atomic<int> seciliHesap{0};
static int odaNo = 0; // counts the rooms that were opened and left: whoever has waited for the wallet writes into the room only if it is still the same (while it waits, messages go on)
static HBRUSH ozFirca = nullptr;
enum {
  O_ALAN = 201,
  O_PAROLA = 210,
  O_HESAP = 211,
  O_DUGME = 220,
  O_SEC = 230,
  O_AYAR = 240,
  O_YINE = 250
}; // O_AYAR + 0 one thread less, + 1 one more, + 2 only while idle
static HFONT yaziTipi() {
  if (!kYazi) {
    NONCLIENTMETRICSW nm{};
    nm.cbSize = sizeof nm;
    SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, sizeof nm, &nm, 0);
    kYazi = CreateFontIndirectW(&nm.lfMessageFont);
  }
  return kYazi;
}
static std::string jsonMetin(const std::string& k) {
  std::string o;
  o.reserve(k.size() * 6 + 2); // it can be a password: growing would leave copies behind
  o = '"';
  char t[8];
  for (unsigned char c : k) {
    if (c == '"' || c == '\\') {
      o += '\\';
      o += (char)c;
    } else if (c == '\n') o += "\\n";
    else if (c == '\r') o += "\\r";
    else if (c == '\t') o += "\\t";
    else if (c < 0x20) {
      sprintf(t, "\\u%04x", c);
      o += t;
    } else o += (char)c;
  }
  return o + "\"";
}
// the single record that goes to the wallet program through the pipe (password inside; the command line stays empty)
static std::string cuzdanGirdi(const std::vector<std::string>& kalan, const std::string& parola, const std::string& ek, const KasaYeri& y) {
  std::string p = jsonMetin(parola), g;
  Silen pSil(p);
  size_t boy = p.size() + ek.size() + y.yol.size() * 8 + 1000;
  for (const std::string& k : kalan) boy += k.size() * 6 + 3;
  g.reserve(boy);
  g += "{\"parola\":";
  g += p;
  g += ",\"kalan\":[";
  for (size_t i = 0; i < kalan.size(); i++) g += (i ? "," : "") + jsonMetin(kalan[i]);
  g += "],\"sec\":{\"port\":\"" + std::to_string(y.kapi ? y.kapi : 7801) + "\"";
  g += ",\"keystore\":" + jsonMetin(y.yol.empty() ? std::string("?") : dar(y.yol)); // there can be no file named "?": without knowing the network no wallet is opened
  if (y.belli) g += ",\"expect-network\":" + jsonMetin(y.ag.empty() ? std::string("UNNAMED") : y.ag);
  if (y.hesap > 0) g += ",\"account\":\"" + std::to_string(y.hesap) + "\"";
  g += ek;
  g += "}}";
  return g;
}
// runs the program; its raw (English) output without the lines that ask for the password
static std::string cuzdanYap(std::string& g, DWORD& kod) {
  std::string c = calistir(jjnetKomutu(), g, kod);
  {
    bool gizli = false;
    for (const char* ad : {"parola", "words"}) {
      std::string y = jsonAlan(g, 0, ad), x = jsonCoz(y);
      Silen xSil(x), ySil(y);
      if (x.size() >= 4 && c.find(x) != std::string::npos) gizli = true;
    }
    ciktiGizli = gizli;
  }
  SecureZeroMemory(&g[0], g.size());
  std::string s;
  size_t i = 0; // lines that ask for the password are taken out of the output
  while (i < c.size()) {
    size_t j = c.find('\n', i);
    if (j == std::string::npos) j = c.size();
    std::string l = c.substr(i, j - i);
    if (!l.empty() && l.back() == '\r') l.pop_back();
    i = j + 1;
    if (l.rfind("Keystore password", 0) == 0) continue;
    s += l + "\r\n";
  }
  return s;
}
static std::string cuzdanHam(const std::vector<std::string>& kalan, const std::string& parola, DWORD& kod, const KasaYeri& y) {
  std::string g = cuzdanGirdi(kalan, parola, "", y);
  Silen gSil(g);
  return cuzdanYap(g, kod);
}
// ---- unread messages and mail: no password needed. The public key of the mailbox stands at the node (/mailbox-of); envelopes for it are found by the tags derived from that key and are only COUNTED,
// not opened. Everything is asked of the node on this computer. Marks of what was read (digest of the envelope's one-time key) are kept in jj-okunan-*.txt next to the settings; no message content is there.
static std::mutex kutuKilit;
static std::map<uint64_t, long long> kutuVar[2], kutuOkunan[2], kutuAnlik[2];
static std::wstring kutuDosya;
static std::string kutuEskiler; // mark -> day
static uint64_t kutuIz(const std::string& s) {
  uint64_t h = 1469598103934665603ull;
  for (unsigned char c : s) h = (h ^ c) * 1099511628211ull;
  return h;
}
static std::string kutuOzet(const std::string& s) {
  BYTE o[32];
  char t[25];
  if (BCryptHash(BCRYPT_SHA256_ALG_HANDLE, nullptr, 0, (PUCHAR)s.data(), (ULONG)s.size(), o, 32)) return "";
  for (int i = 0; i < 12; i++) sprintf(t + i * 2, "%02x", o[i]);
  return t;
}
static void kutuYaz() { // with the lock held
  if (kutuDosya.empty()) return;
  if (FILE* f = _wfopen(kutuDosya.c_str(), L"wb")) {
    fprintf(f, "kutu %s\n", kutuEskiler.c_str());
    for (int n = 0; n < 2; n++)
      for (const auto& o : kutuOkunan[n]) fprintf(f, "%d %016llx %lld\n", n, (unsigned long long)o.first, o.second);
    fclose(f);
  }
}
static void kutuSay() {
  for (int n = 0; n < 2; n++) {
    int y = 0;
    for (const auto& v : kutuVar[n])
      if (!kutuOkunan[n].count(v.first)) y++;
    yeniKutu[n] = y;
  }
}
static std::set<uint64_t> kutuBilinen[2]; // counted since the start, for this wallet: none of these is news again, whatever the node or the date of the computer does
static bool kutuSus[2] = {false, false};  // the box has just been read: what came while it was read stands in the room already and is no news (with the lock held)
static void kutuBasla(int n) {
  std::lock_guard<std::mutex> k(kutuKilit);
  kutuAnlik[n] = kutuVar[n];
} // reading starts: what has arrived up to now will count as read
static void kutuOkundu(int n) {
  std::lock_guard<std::mutex> k(kutuKilit);
  for (const auto& v : kutuAnlik[n]) kutuOkunan[n].insert(v);
  kutuSus[n] = true;
  kutuYaz();
  kutuSay();
  if (ana) PostMessageW(ana, WM_APP + 12, 0, n + 1); // its notice goes
}
static bool kutuOkunduMu(const std::string& zarf) {
  std::lock_guard<std::mutex> k(kutuKilit);
  return kutuOkunan[0].count(kutuIz(zarf)) != 0;
}
static std::set<uint64_t> kutuOdada; // those that stand in the room by now (with the lock held)
static void kutuZarf(const std::vector<std::pair<std::string, long long>>& l, bool okundu) { // messages one by one: they stand in the room and are no news any more; okundu: they were read, too. Beside each the time it was signed with
  const long long gun = _time64(nullptr) / 86400;
  std::lock_guard<std::mutex> k(kutuKilit);
  for (const auto& z : l) {
    if (z.first.empty()) continue;
    const uint64_t iz = kutuIz(z.first);
    kutuBilinen[0].insert(iz);
    kutuOdada.insert(iz);
    if (okundu) kutuOkunan[0][iz] = z.second > 0 ? std::min(z.second / 86400000, gun) : gun;
  }
  if (okundu && !l.empty()) kutuYaz();
  kutuSay();
  bool hepsi = !l.empty(); // its notice goes, unless it was given for one that does not stand here
  for (const auto& v : kutuVar[0]) hepsi &= kutuOkunan[0].count(v.first) || kutuOdada.count(v.first);
  if (ana && hepsi) PostMessageW(ana, WM_APP + 12, 0, 1);
}
static bool kutuGetir(const char* yol, const std::string& etiket, long long gun, std::map<uint64_t, long long>& out) {
  const std::string c = agIstek(L"GET", yolu(ham(yol + etiket)), "");
  if (c.empty() || c[0] != '[') return false;
  for (const std::string& z : jsonDizi(c)) // an envelope, or a record with the envelope in "zarf"
    if (z[0] == '{') {
      const std::string ic = jsonAlan(z, 0, "zarf"), g = jsonCoz(jsonAlan(!ic.empty() && ic[0] == '{' ? ic : z, 0, "gecici"));
      if (!g.empty()) out[kutuIz(g)] = gun;
    }
  return true;
}
// 1 a message, 2 a mail has come. With the lock held, after a count. The first count after a start, or for another wallet, is no news; nor is the one after a box was read
static int kutuArtan(bool ilk, long long enEski = 0) { // enEski: what is older than this day is no news
  int ne = 0;
  for (int n = 0; n < 2; n++) {
    for (const auto& v : kutuVar[n])
      if (kutuBilinen[n].insert(v.first).second && !ilk && v.second >= enEski && !kutuSus[n] && !kutuOkunan[n].count(v.first)) ne |= 1 << n;
    kutuSus[n] = false;
  }
  return ne;
}
static bool tarihAtladi(long long gun, ULONGLONG ms) { return std::abs(gun - (long long)(ms / 86400000)) > 1; } // more days than have gone by (sleep counts as time): the date of the computer was put right
static bool kutuSuskun() {
  std::lock_guard<std::mutex> k(kutuKilit);
  return kutuSus[0] || kutuSus[1];
}
static std::atomic<int> denemeGun{0}; // check build: the date of the computer is this many days off
static void kutuDongu() {
  std::string onceki;
  std::wstring oncekiKasa;
  long long enEski = 0;
  bool ilk = true;
  int zarf = -1, mail = -1;
  long long sonGun = 0;
  ULONGLONG gunAn = 0;
  bool tekrar = false;
  ULONGLONG hepsi = 0, son = 0;
  for (; calisiyor; Sleep(1000)) {
    std::string ad, adres;
    bool isaret;
    if (demo || !agVar || !agAdiBu(ad, isaret)) continue;
    const std::wstring kasa = cuzdanKasasi();
    if (kasa.empty()) continue;
    const bool okundu = kutuSuskun(); // count at once: the shorter the time, the less passes for read
    if (GetTickCount64() - son < 8000 && son && !okundu) continue;
    {
      std::string k = jsonDosya(kasa);
      const std::vector<std::string> l = k.empty() || k[0] != '{' ? std::vector<std::string>() : jsonDizi(jsonAlan(k, 0, "adresler"));
      if (!l.empty()) adres = jsonCoz(l[0]);
      sil(k);
    } // only an address that is plainly written there is read
    son = GetTickCount64();
    const long long gun = _time64(nullptr) / 86400 + denemeGun;
    const std::string bu = ad + "|" + adres;
    if (adres.size() != 88 && kasa == oncekiKasa && !onceki.compare(0, ad.size() + 1, ad + "|") && GetFileAttributesW(kasa.c_str()) != INVALID_FILE_ATTRIBUTES) {
      gunluk("kutu: cuzdan okunamadi");
      continue;
    } // it could not be read just now: it is still the same wallet
    if (bu != onceki) {
      onceki = bu;
      oncekiKasa = kasa;
      enEski = gun - 1; // on a computer that never saw this box, what the node still gets from the days before is no news
      ilk = true;
      zarf = mail = -1;
      hepsi = 0;
      std::lock_guard<std::mutex> k(kutuKilit);
      for (int n = 0; n < 2; n++) {
        kutuVar[n].clear();
        kutuOkunan[n].clear();
        kutuAnlik[n].clear();
        kutuBilinen[n].clear();
        kutuSus[n] = false;
      }
      PostMessageW(ana, WM_APP + 12, 0, 3); // what was said was about the other wallet
      kutuEskiler.clear();
      kutuDosya.clear();
      kutuSay();
      const std::wstring ay = ayarYolu();
      if (adres.size() == 88 && !ay.empty()) {
        kutuDosya = ay.substr(0, ay.find_last_of(L'\\')) + L"\\jj-okunan-" + genis(kutuOzet(bu).substr(0, 8)) + L".txt";
        if (FILE* f = _wfopen(kutuDosya.c_str(), L"rb")) {
          enEski = 0;
          char t[600];
          while (fgets(t, sizeof t, f)) {
            int n;
            unsigned long long iz;
            long long g;
            if (!strncmp(t, "kutu ", 5)) {
              kutuEskiler = t + 5;
              while (!kutuEskiler.empty() && kutuEskiler.back() < ' ') kutuEskiler.pop_back();
            } else if (sscanf(t, "%d %llx %lld", &n, &iz, &g) == 3 && (n == 0 || n == 1)) kutuOkunan[n][iz] = g;
          }
          fclose(f);
        }
      }
    }
    if (adres.size() != 88) continue;
    if (sonGun && tarihAtladi(gun - sonGun, GetTickCount64() - gunAn)) { // other days are looked at now, and what is there is not new
      ilk = true;
      gunluk("kutu: tarih atladi");
    }
    enEski = std::min(enEski, gun - 1); // the day of the first look may lie ahead, and the date be put right before the first count has ended
    const bool tam = !hepsi || gun != sonGun || GetTickCount64() - hepsi > 600000;
    if (!tam && !tekrar && !okundu && zarf == agZarf && mail == agMail) continue;
    const int z = agZarf, m = agMail;
    const std::string b = agIstek(L"GET", L"/mailbox-of/" + yolu(ham(adres)), "");
    const size_t kok = b.find('{');
    if (kok == std::string::npos) {
      tekrar = true;
      continue;
    }
    const std::string g = jsonCoz(jsonAlan(b, kok, "govde")), kutu = !jsonDogru(g) ? "" : jsonCoz(jsonAlan(g, 0, "kutu"));
    if (kutu.size() != 88) { // no mailbox yet, or this node does not have it yet: the first count of envelopes is still to come. Looked at again soon, so that what comes after it is news
      tekrar = true;
      std::lock_guard<std::mutex> k(kutuKilit);
      kutuSus[0] = kutuSus[1] = false;
      continue;
    }
    std::string eskiler;
    {
      std::lock_guard<std::mutex> k(kutuKilit);
      eskiler = kutuEskiler;
      if (eskiler.compare(0, 88, kutu)) {
        eskiler = kutu + (eskiler.empty() ? "" : " " + eskiler.substr(0, 88));
        kutuEskiler = eskiler;
        kutuYaz();
      }
    } // the present mailbox and the one before (the key changes every 30 days)
    std::map<uint64_t, long long> yz, ym;
    bool oldu = true;
    for (size_t i = 0; i + 88 <= eskiler.size() && oldu; i += 89) {
      const std::string a = eskiler.substr(i, 88);
      for (long long d = gun; oldu && d >= gun - (tam ? 7 : 1); d--)
        oldu = kutuGetir("/envelope/", kutuOzet("jj-mesaj|" + a + "|" + std::to_string(d)), d, yz);
      for (long long d = gun; oldu && d >= gun - (tam ? 30 : 1); d--)
        oldu = kutuGetir("/mail/", kutuOzet("jj-mail-day|" + a + "|" + std::to_string(d)), d, ym);
      if (oldu) oldu = kutuGetir("/mail/", kutuOzet("jj-mail|" + a), gun, ym);
    }
    tekrar = !oldu;
    if (!oldu) continue;
    zarf = z;
    mail = m;
    sonGun = gun;
    gunAn = GetTickCount64();
    if (tam) hepsi = GetTickCount64();
    std::lock_guard<std::mutex> k(kutuKilit);
    std::map<uint64_t, long long>* yeni[2] = {&yz, &ym};
    for (int n = 0; n < 2; n++) {
      if (tam) kutuVar[n].swap(*yeni[n]);
      else kutuVar[n].insert(yeni[n]->begin(), yeni[n]->end());
      if (tam)
        for (auto it = kutuOkunan[n].begin(); it != kutuOkunan[n].end();) {
          if (!kutuVar[n].count(it->first) && it->second < gun - 40) it = kutuOkunan[n].erase(it);
          else ++it;
        }
    }
    const int e0 = yeniKutu[0], e1 = yeniKutu[1];
    kutuSay();
    if (const int ne = kutuArtan(ilk, enEski)) {
      gunluk("kutu: artti %d", ne);
      PostMessageW(ana, WM_APP + 12, ne, 0);
    }
    ilk = false;
    if (e0 != yeniKutu[0] || e1 != yeniKutu[1]) kayit(D("kutu: okunmamis %d mesaj, %d mail"), yeniKutu[0].load(), yeniKutu[1].load());
  }
}
// ---- high network fee: if the node wants more than 0.01 JJ the wallet does not do the work and says the fee. The user is asked (ucretSor; the answer is no unless they say yes);
// after a yes the same work is asked for again with that fee (sec.fee). If the fee rises again meanwhile, they are asked again.
static bool ucretSor(HWND sahip, int renk, const std::wstring& ucret, const std::wstring& ne);
static bool ucretIstegi(const std::string& c, std::string& sec) { // sec: the fee as the wallet takes it (0.05). The same digits are shown and accepted: there is no second reading
  std::vector<std::string> y;
  if (!kalipTut(hataSatiri(c).c_str(), "the node asks for a network fee of * JJ, *add --fee *", y)) return false;
  sec.clear();
  int nokta = 0;
  for (char h : y[2]) {
    if (h == '.' && !sec.empty() && !nokta) nokta = 1;
    else if (!isdigit((unsigned char)h)) break;
    sec += h;
  }
  return !sec.empty() && sec.size() <= 20 && sec.back() != '.' && sec == y[0];
}
// Money that is on its way, counted: payments [1] and names that are handed over [2]. The purchase of a name has isimSuruyor, and [3] from the yes until that. No money, but it can be cut off too: a message, a mail or a page [4]
static std::atomic<int> paraYolda[5]{};
static std::atomic<bool> isimSuruyor{false};
static std::mutex isimKilit;
static std::string isimAdi; // the name that is being bought
struct ParaYolda {
  const int ne;
  explicit ParaYolda(int n) : ne(n) {
    if (ne) paraYolda[ne]++;
  }
  ~ParaYolda() {
    if (ne) paraYolda[ne]--;
  }
  ParaYolda(const ParaYolda&) = delete;
};
static bool isimVar();
static bool isimDolu() { return isimSuruyor || isimVar(); } // no second purchase: one runs, or how it ended was not taken yet, and there is room for one result only. In this order: the result is there before the mark goes
static bool paraGidiyor() { return paraYolda[1] || paraYolda[2]; }
// g: the record of cuzdanGirdi. para: what counts as money on its way while the wallet program works, and not while the user is asked about the fee: then nothing has gone out
static std::string cuzdanUcretli(std::string g, DWORD& kod, int para, const std::function<bool(const std::wstring&)>& sor) {
  std::string taban = g.substr(0, g.size() - 2), c, sec; // without the "}}" at the end: the fee is added at the end of the object "sec"
  Silen tSil(taban), gSil(g);
  for (int k = 0;; k++) {
    {
      const ParaYolda yolda(para);
      c = cuzdanYap(g, kod);
    }
    if (!kod || k == 4 || !ucretIstegi(c, sec)) break;
    const bool evet = sor(genis(sec));
    gunluk("cuzdan: dugum %s JJ ag ucreti istiyor, kullanici %s", sec.c_str(), evet ? "kabul etti" : "kabul etmedi");
    if (!evet) break;
    g.reserve(taban.size() + 100);
    g = taban;
    g += ",\"fee\":" + jsonMetin(sec) + "}}";
  }
  return c;
}
static std::wstring adresKisa(const std::string& a) {
  std::wstring w = genis(a);
  if (w.size() == 62 && w.rfind(L"jj1", 0) == 0) return w.substr(0, 12) + L"\u2026" + w.substr(56);
  return w;
}
static std::wstring isimYaz(std::string a) {
  if (a.size() > 3 && a.compare(a.size() - 3, 3, ".jj") == 0) a.resize(a.size() - 3);
  return genis(a) + L".jj";
}
static std::wstring ucretIsi(const std::vector<std::string>& k) { // what the fee is for
  if (k[0] == "send" && k.size() > 2) return genis(k[2]) + D(L" JJ gönderilecek\nAlıcı: ") + adresKisa(k[1]);
  if (k[0] == "name-register" && k.size() > 1) return isimYaz(k[1]) + D(L" ismi alınacak");
  if (k[0] == "name-transfer" && k.size() > 2) return isimYaz(k[1]) + D(L" devredilecek\nYeni sahibi: ") + adresKisa(k[2]);
  return D(L"Cüzdan işlemi");
}
// what goes to the screen: known lines in Turkish, unknown ones only to the log
static bool paraIsi(const char* k);
static bool odaDuruyor(int no, HWND p) { return no == odaNo && p == ozPencere && (!p || (IsWindow(p) && IsWindowEnabled(p))); } // is the room in which the work began still there
struct OdaYeri {
  int no;
  HWND p;
};
static OdaYeri odaYeri() { return {odaNo, ozPencere}; }
// A chain without a name has none that the wallet program could compare (--expect-network): right before a password goes out its node is asked whether it is still the real chain
static bool zincirAyni(const KasaYeri& yer) {
  if (!yer.belli || !yer.ag.empty()) return true;
  int asil = -1;
  arkada([&] { asil = asilZincirMi(yer.kapi); });
  return asil == 1;
}
static const char* ZINCIR_BASKA() { return D("HATA: Düğüm cevap vermiyor ya da başka bir zincirde. Hiçbir şey gönderilmedi.\r\n"); }
static std::string kasaAdresi(const KasaYeri& yer) { // the own address, if it is plainly written in the wallet file; empty: not known
  std::string k = yer.yol.empty() ? std::string() : jsonDosya(yer.yol), a;
  const std::vector<std::string> l = k.empty() || k[0] != '{' ? std::vector<std::string>() : jsonDizi(jsonAlan(k, 0, "adresler"));
  if (yer.hesap >= 0 && yer.hesap < (int)l.size()) a = jsonCoz(l[yer.hesap]);
  sil(k);
  return tamAdres(a) ? a : "";
}
static std::string oturumIsi(const std::vector<std::string>& kalan, DWORD& kod, const KasaYeri& yer);
static bool oturumVar(const KasaYeri& yer);
static int oturumSira = 0; // goes up when the user leaves the computer, and with each reading that a session will follow
static int oturumOnce(bool okuma);
static std::atomic<bool> okumaBirakildi{false}; // the reading with the password that a button waits for: the user has left the room or the computer. There is one at a time
struct OkumaVazgec { // as long as it runs it can be ended, and its password goes with it. Never a sending: that runs to its end
  const bool var;
  explicit OkumaVazgec(bool v) : var(v) {
    if (!var) return;
    okumaBirakildi = false;
    isVazgec = &okumaBirakildi;
  }
  ~OkumaVazgec() {
    if (var) isVazgec = nullptr;
  }
  OkumaVazgec(const OkumaVazgec&) = delete;
};
static bool oturumArdindan(bool okuma, int sira, const std::string& c, DWORD kod, const std::string& parola, const KasaYeri& yer);
// oda: the room of the press, taken before anything was waited for; a question about the fee is for that one only
static std::string
cuzdanKomutu(const std::vector<std::string>& kalan, const std::string& parola, DWORD& kod,
             const std::string& ek, const KasaYeri& yer, const OdaYeri oda = odaYeri(), bool* belirsiz = nullptr) { // ek: the approved fee; for approved work the fee is not asked again, and if it has risen the work stops
  if (paraIsi(kalan[0].c_str()) && ek.empty()) {
    kod = 1;
    return D("HATA: Bu iş onaysız yapılamaz. Hiçbir şey gönderilmedi.");
  }
  const int para = kalan[0] == "send" ? 1 : kalan[0] == "name-transfer" ? 2 : 0, gonderi = kalan[0] == "msg-send" || kalan[0] == "mail-send" || kalan[0] == "site-publish" ? 4 : 0;
  const ParaYolda yolda(para); // from here on closing asks
  const int simdi = odaNo;     // not oda.no: the question about a payment stays when its room is left, and its yes counts
  const bool okuma = kalan[0] == "msg-read", mesaj = okuma || kalan[0] == "msg-send", oturum = mesaj && parola.empty(); // oturum: through the process that stays open (talk.h)
  const int gelis = oturumSira; // before anything is waited for
  const bool ayni = (parola.empty() && !oturum) || zincirAyni(yer);
  if (mesaj && !oturum && gelis != oturumSira) { // the user has left the computer while that was asked
    kod = 1;
    if (okuma) return "{\"hata\":\"bitti\"}";
    std::string y;
    mesajSonucu("{\"tamam\":false,\"hata\":\"bitti\"}\n", kod, y, belirsiz);
    return y;
  }
  if (!ayni) {
    kod = 1;
    return ZINCIR_BASKA();
  }
  if ((!parola.empty() || oturum) && simdi != odaNo) { // left while that was asked
    kod = 1;
    return D("HATA: Odadan çıktın. Hiçbir şey gönderilmedi.\r\n");
  }
  const char* bicim = okuma ? ",\"as\":\"lines\"" : kalan[0] == "mail-read" || mesaj ? ",\"as\":\"json\"" : ""; // asked for as data: a text of somebody else can then not look like another message
  const int kutu = yer.hesap ? -1 : kalan[0] == "mail-read" ? 1 : -1; // messages count one by one (kutuZarf)
  if (kutu >= 0) kutuBasla(kutu);
  struct Son {
    int k;
    DWORD& kod;
    ~Son() {
      if (k >= 0 && !kod) kutuOkundu(k);
    }
  } son{kutu, kod};
  const int sira = mesaj && !oturum ? oturumOnce(okuma) : 0;
  std::string c;
  if (oturum) c = oturumIsi(kalan, kod, yer);
  else {
    const OkumaVazgec vazgec(okuma);
    c = cuzdanUcretli(cuzdanGirdi(kalan, parola, ek + bicim, yer), kod, para ? para : gonderi,
                      [&](const std::wstring& u) { return ek.empty() && odaDuruyor(oda.no, oda.p) && ucretSor(ozPencere, ozRenk, u, ucretIsi(kalan)); });
  }
  if (mesaj && !oturum && simdi == odaNo && !oturumArdindan(okuma, sira, c, kod, parola, yer)) { // the room was left meanwhile: nothing stays open, and nothing is read behind it
    sil(c);
    kod = 1;
    return "{\"hata\":\"bitti\"}"; // the user has left the computer meanwhile
  }
  if (okuma && !oturum && okumaBirakildi) {
    sil(c);
    kod = 1;
    return "{\"hata\":\"bitti\"}"; // or the room
  }
  if (std::string y; kalan[0] == "msg-send" && mesajSonucu(c, kod, y, belirsiz, kasaAdresi(yer))) return y;
  if (kalan[0] == "msg-read") {
    size_t i = 0;
    const std::string s = mesajSatiri(c, i);
    if (kod && jsonDogru(s) && !jsonAlan(s, 0, "hata").empty()) return s; // refused with a word: the room says it (mesajListeKur)
    if (!kod) return s.empty() ? dar(L"HATA: " + std::wstring(D(L"Mesajların tamamı okunamadı; yeniden dene."))) : c; // it ended well: only its lines are an answer, and nothing else that it wrote is shown
  }
  std::string y = turkceCikti(kalan[0], c, kod, belirsiz);
  if (!kod && kalan[0] == "msg-send") { // it ended well and did not say what became of the message
    kod = 1;
    if (belirsiz) *belirsiz = true;
    y = D("HATA: Cüzdan programı sonucu söylemedi.");
  } else if (kod && kod != 999 && kalan[0] == "msg-send" && belirsiz) *belirsiz = true; // it ran and gave no answer of its own: whatever else it says, that is not known (999: it was never started)
  return y;
}
// makes a wallet from a file with the 24 words; if kasa is not empty, there instead of the usual place
static std::string kasaGeriYukle(const std::wstring& dosya, const std::string& parola, const KasaYeri& yer, DWORD& kod) {
  std::string g = cuzdanGirdi({"restore"}, parola, ",\"file\":" + jsonMetin(dar(dosya)) + (yer.ag.empty() ? "" : ",\"network\":" + jsonMetin(yer.ag)), yer);
  Silen gSil(g);
  const std::string c = cuzdanYap(g, kod);
  return turkceCikti("restore", c, kod);
}
// new wallet: the wallet program makes the 24 words (they come through a pipe and are written to no log or file); the wallet is made only after some of the words were asked back
static std::string yeniKelimeler(const KasaYeri& yer) {
  DWORD kod = 0;
  std::string g = cuzdanGirdi({"words"}, "", "", yer);
  Silen gSil(g);
  std::string c = calistir(jjnetKomutu(), g, kod);
  while (!c.empty() && isspace((unsigned char)c.back())) c.pop_back();
  int n = 1;
  for (char x : c) {
    if (x == ' ') n++;
    else if (x < 'a' || x > 'z') n = 100;
  }
  if (kod || n != 24) {
    sil(c);
    return "";
  }
  return c;
}
static std::string kasaYeni(const std::string& kelimeler, const std::string& parola, const KasaYeri& yer, DWORD& kod) {
  std::string g = cuzdanGirdi({"create"}, parola, yer.ag.empty() ? "" : ",\"network\":" + jsonMetin(yer.ag), yer), s = jsonMetin(kelimeler);
  Silen gSil(g), sSil(s);
  g.pop_back();
  std::string t;
  Silen tSil(t);
  t.reserve(g.size() + s.size() + 20);
  t = g;
  t += ",\"words\":";
  t += s;
  t += "}";
  const std::string c = cuzdanYap(t, kod);
  return turkceCikti("create", c, kod);
}
static void alanGenis(HWND h, std::wstring& w) { // the letters of a field, with no copy left behind
  const int n = GetWindowTextLengthW(h);
  w.assign((size_t)n + 1, 0);
  GetWindowTextW(h, &w[0], n + 1);
  w.resize(n);
}
static Silinen<std::string> alanOku(HWND h) {
  std::wstring w;
  Silen wSil(w);
  alanGenis(h, w);
  std::string d = dar(w);
  Silen dSil(d);
  return Silinen<std::string>(d.c_str(), d.size());
}
// which account: the number in the box while the window is open (0 = first account); after that the last one chosen
static int hesapNo() { // asked by every thread; the box answers only to its own. For another thread the question would wait for this one, which may be waiting for that thread
  if (ozHesap && GetCurrentThreadId() == anaIs) {
    int n = atoi(alanOku(ozHesap).c_str());
    seciliHesap = std::clamp(n, 0, 99);
  }
  return seciliHesap;
}
static std::wstring hesapAdi(int n) { return n ? D(L"Hesap ") + std::to_wstring(n) : std::wstring(D(L"Ana hesap")); } // the first account has no number for its user
static std::wstring hesapSoz(int n) { return n ? hesapAdi(n) : std::wstring(D(L"ana hesap")); } // the same inside a sentence
static std::wstring saatDakika(long long ms);
static std::string agIstek(const wchar_t* yontem, const std::wstring& yol, const std::string& govde);
static std::string kapiAnahtari(int kapi);
static const wchar_t* odaAlanEtiketi(int i);
static void odaDurum(const std::wstring& y);
static void odaSonucYaz(const std::wstring& y);
static void odaKalanVer(int renk, const std::wstring& y);
static void odaSonuc(const std::string& komut, const std::string& c, DWORD kod, const KasaYeri& yer, bool arkadan = false, bool dendi = false);
static void gidenBitti(int renk, const std::string& komut); // edges.h
static void odaBitti(int no, const std::string& komut, const std::string& c, DWORD kod, const KasaYeri& yer, bool belirsiz = false);
// Work that sends out JJ or a name (send, buy a name, hand over a name): the full terms are shown and the amount (for a name, the name) is typed again (onayAl). If the jjnet next to us does not know "resolve" and "fee-exact"
// (onayHazirla looks) none of it is done: only with them is it certain that the address and fee shown are the ones signed.
static bool paraIsi(const char* k) { return k && (!strcmp(k, "send") || !strcmp(k, "name-register") || !strcmp(k, "name-transfer")); }
struct Onay {
  std::wstring ust, baslik, etiket, buyuk, isim, adres, ucret, ag, uyari, sor;
  std::string komut, beklenen, kural;
  KasaYeri yer; // the confirmed work is done there and nowhere else
  long long birim = 0, ucretBirim = 0;
  bool kilit = false;   // a new deposit can be locked: the wallet program is told how much, the same that is shown
  std::wstring ozel;    // a warning of this one work, beside the one about a high fee too
  bool yeniden = false; // an earlier deposit for this name may be burned, and the question says so: only then may a new one be locked
};
static long long isimBedeli(size_t harf);
static int yarimHal(const std::string& ad, const KasaYeri& yer, bool* geri = nullptr);
static void yarimUnut(const std::string& ad, const KasaYeri& yer);
static void yarimSonuc(const std::string& c, DWORD kod, const std::string& ad, const KasaYeri& yer);
static void isimYolBasla(bool uzar);
static bool yarimSurer(const std::string& ad, const KasaYeri& yer);
static long long miktarOku(const std::string& y);
static std::string miktarYaz(long long b, char ayrac);
static bool onayHazirla(std::vector<std::string>& kalan, Onay& o, std::wstring& hata);
static bool onayGecerli(const Onay& o);
static bool onaySor(HWND sahip, int renk, const Onay& o, std::optional<ParaYolda>* yolda = nullptr); // yolda: set with the yes itself, however long it takes until this returns
static bool onayMesgul();
static int onaySira = 0; // counts the questions: one that returns after a later one was asked says nothing about what was sent
static void onayVerildi(std::optional<ParaYolda>& yolda, const Onay& o) { // with the yes itself: another window can still wait inside, and closing asks from now on all the same
  yolda.emplace(o.komut == "send" ? 1 : o.komut == "name-transfer" ? 2 : 3);
  if (o.komut != "name-register" || isimSuruyor) return;
  std::lock_guard<std::mutex> kl(isimKilit);
  isimAdi = o.beklenen;
}
// reads the terms from the node, asks, and after a yes looks whether they have changed. The recipient in kalan becomes the full address, the amount an exact number: what is signed is what was shown.
// site: its name if a site asks for the payment (shown in the confirm window); sahip: the window locked while the confirm window is open
// yer: read by the caller when the work began; it does the work there after the yes, and reads nothing anew
// yolda: from the yes on closing asks, until the caller lets go of it; vazgecti: the user said no to the question, so he knows that nothing was sent
static bool onayAl(std::vector<std::string>& kalan, std::string& ek, std::wstring& hata, HWND sahip, int renk, const KasaYeri& yer, std::optional<ParaYolda>& yolda, const std::wstring& site = L"", bool* vazgecti = nullptr) {
  Onay o;
  o.yer = yer;
  bool oldu = false;
  arkada([&] { oldu = onayHazirla(kalan, o, hata); });
  if (!oldu) return false;
  if (sahip && (!IsWindow(sahip) || !IsWindowEnabled(sahip))) { // its window was left while the terms were read: nobody is there to be asked
    hata = D(L"Vazgeçildi. Hiçbir şey gönderilmedi.");
    return false;
  }
  if (o.ucretBirim > 1000000) // above 0.01 JJ, ten times the usual one: said on its own, in place of the general warning
    o.uyari = D(L"DİKKAT: ağ ücreti alışılandan çok yüksek. Olağan ücret 0,001 JJ; düğüm ") + genis(miktarYaz(o.ucretBirim, ondalik())) +
              D(L" JJ istiyor. Bu ücret de geri gelmez.") + (o.ozel.empty() ? L"" : L" " + o.ozel);
  if (!site.empty()) {
    o.baslik = D(L"Bir siteye ödüyorsun");
    o.uyari = (o.ucretBirim > 1000000 ? o.uyari + L" " : L"") + D(L"Bu ödemeyi ") + site + D(L" sitesi istiyor. Gönderilen JJ geri alınamaz; miktara ve adrese iyi bak.");
  }
  if (onayMesgul()) {
    if (vazgecti) *vazgecti = true;
    hata = D(L"Bir ödeme ya da isim işi daha onay bekliyor ya da yeni onaylandı. Önce açık pencereleri bitir. Bu istek gönderilmedi.");
    return false;
  }
  const int sira = ++onaySira;
  if (!onaySor(sahip, renk, o, &yolda)) {
    yolda.reset();
    if (vazgecti) *vazgecti = true;
    hata = sira == onaySira ? D(L"Vazgeçildi. Hiçbir şey gönderilmedi.") : L"";
    return false;
  }
  arkada([&] { oldu = onayGecerli(o); });
  if (!oldu) {
    yolda.reset();
    hata = D(L"HATA: Sen onaylarken ağın kuralı, ücreti ya da seçili hesap değişti. Hiçbir şey gönderilmedi; yeniden dene.");
    return false;
  }
  ek = ",\"fee-exact\":\"" + miktarYaz(o.ucretBirim, '.') + "\"";
  if (o.kilit) ek += ",\"deposit\":\"" + miktarYaz(o.birim, '.') + "\"";
  if (o.yeniden) { // for this one run
    ek += ",\"new-deposit\":true";
    yarimUnut(o.beklenen, yer);
  }
  return true;
}
// ---- mining tab: switches the mining of the node on this computer on and off (POST /mine of the node). Starting takes two steps: first what will happen is said, then a clear yes.
static std::wstring baskaKazan();
static bool kazmaEvet = false;
static std::string kazmaAdres;
static KasaYeri kazmaYer; // whose address that is, and the node that will mine
static bool kazmaBak();
static void odaYerlesim();
static void odaYenile();
static const wchar_t* anaDugmeYazisi();
static bool kazmaSekmesi(const char* k) { return k && !strcmp(k, "#kazma"); }
static void takasAc();
static bool takasDurdurur(const AgSecenek* ag = nullptr);
static void takasKapat();
static bool isDurdurur(const AgSecenek* ag);
static const wchar_t* kapanmaz();
static std::wstring takasNotu();
static bool takasSekmesi(const char* k) { return k && !strcmp(k, "#takas"); }
static const wchar_t* kazmaDugme() { return agMaden == 1 ? D(L"Kazmayı durdur") : kazmaEvet ? D(L"Evet, başla") : D(L"Kazmaya başla"); }
static const wchar_t* kaziyorNotu() {
  static std::wstring y;
  const int hz = agHiz;
  y = agKazmaBekler ? D(L"Kazma açık, ağı bekliyor: düğüm en yeni bloğa yetişince kazar.") // no other reason counts before this one is over
      : agBekler ? D(L"Kazma açık, şu an bekliyor: fare ve klavye bir dakika durunca kazar.")
      : hz > 0 ? D(L"Bu bilgisayar şu an kazıyor: saniyede ") + std::to_wstring(hz) + D(L" deneme.")
               : D(L"Bu bilgisayar şu an kazıyor.");
  return y.c_str();
}
static const wchar_t* kazmaNotu() {
  return !agVar         ? D(L"Düğüm cevap vermiyor.")
         : agMaden < 0  ? D(L"Bu düğümün sürümü kazmayı buradan açıp kapatamıyor; yenisi gerekiyor.")
         : agMaden == 1 ? kaziyorNotu()
         : kazmaEvet    ? D(L"Vazgeçmek için başka bir sekmeye geç.")
                        : D(L"Bu bilgisayar şu an kazmıyor.");
}
// what is said yes to: the account whose address it is, and the network
static std::wstring kazmaSarti() {
  return D(L"Bulunan her bloğun JJ'si ") + hesapSoz(kazmaYer.hesap) + D(L" cüzdanına yazılır (") + genis(kazmaAdres.substr(0, 9)) + D(L"…") +
         genis(kazmaAdres.substr(kazmaAdres.size() - 6)) + D(L").\n") + agYazi(kazmaYer) +
         D(L"\nİşlemci çalışır: bilgisayar ısınır, daha çok elektrik harcar. Diğer işlerine öncelik verilir.\nSen durdurana kadar sürer; düğüm yeniden açılınca da devam eder.");
}
static bool dugmeDurdurur(); // room.h
static void kazmaBas() {
  if (!agVar || agMaden < 0) {
    odaDurum(kazmaNotu());
    return;
  }
  const bool ac = !dugmeDurdurur();
  if (ac && agMaden == 1) { // it was switched on somewhere else meanwhile
    kazmaEvet = false;
    odaYerlesim();
    odaDurum(kazmaNotu());
    return;
  }
  DWORD kod = 0;
  if (ac && !kazmaEvet) {
    kazmaYer = simdikiKasa();
    if (kasasiYok(kazmaYer)) { // first a wallet is made for the reward to go to, whoever mines
      kasaPenceresiAc();
      return;
    }
  }
  if (ac)
    if (const std::wstring o = baskaKazan(); !o.empty()) {
      odaDurum(D(L"HATA: Bu bilgisayar şu an ") + o + D(L" ağında kazıyor. Aynı anda iki ağda kazılmaz; önce orayı durdur."));
      return;
    }
  if (ac && !kazmaEvet) {
    const int no = odaNo;
    std::string adres = cuzdanKomutu({"address", std::to_string(kazmaYer.hesap)}, "", kod, "", kazmaYer);
    if (no != odaNo) return;
    while (!adres.empty() && isspace((unsigned char)adres.back())) adres.pop_back();
    kazmaAdres = adres;
    if (kod || !jj1Dogru(kazmaAdres)) {
      odaDurum(D(L"HATA: cüzdan adresi okunamadı. Bu bilgisayarda bir cüzdan olmalı."));
      return;
    }
    kazmaEvet = true;
    odaYerlesim();
    odaDurum(kazmaSarti());
    return;
  }
  kazmaEvet = false;
  if (ac && !(simdikiKasa() == kazmaYer)) {
    odaYerlesim();
    odaDurum(D(L"HATA: Bu sırada ağ ya da hesap değişti. Kazma başlamadı; yeniden dene."));
    return;
  }
  const int kapi = ac ? kazmaYer.kapi : agKapi, no = odaNo;
  std::string a = kapiAnahtari(kapi);
  if (no != odaNo) return; // the key file took its time and the room was left: nothing is switched for it
  if (a.empty()) {
    odaYerlesim();
    odaDurum(D(L"HATA: düğümün anahtar dosyası bulunamadı. Düğüm bu bilgisayarda çalışıyor olmalı."));
    return;
  }
  std::string c =
      kapiIstek(kapi, L"POST", L"/mine",
              "{\"anahtar\":" + jsonMetin(a) + ",\"on\":" + (ac ? "true,\"reward\":" + jsonMetin(kazmaAdres) : std::string("false")) + "}");
  const bool oldu = !c.empty() && c[0] == '{' && jsonAlan(c, 0, "mining") == (ac ? "true" : "false");
  if (oldu) madenKoy(ac);
  kayit("kazma: %s, %s", ac ? D("baslat") : D("durdur"), oldu ? D("oldu") : D("olmadi"));
  if (no != odaNo) return;
  kazmaBak();
  odaYerlesim();
  odaDurum(oldu        ? (ac ? D(L"Kazma başladı. Bulduğun bloklar solda görünür.") : D(L"Kazma durdu."))
           : c.empty() ? D(L"HATA: düğüm cevap vermedi, bir şey değişmedi.")
                       : D(L"HATA: düğüm bunu kabul etmedi, bir şey değişmedi."));
}
// how many threads mine, and only while the computer is idle or not: can be changed while mining is on or off and holds at once; it neither starts nor stops mining ("on" is not sent)
static void minerSor() {
  const std::string a = kapiAnahtari(agKapi);
  if (a.empty()) {
    agCekirdekVar = 0;
    return;
  }
  const std::string c = agIstek(L"POST", L"/miner", "{\"anahtar\":" + jsonMetin(a) + "}");
  minerOku(c, !c.empty() && c[0] == '{' ? 0 : std::string::npos);
}
static void kazmaAyar(int cekirdek, int bosta) {
  if (!agVar || agCekirdekVar <= 0) return;
  cekirdek = std::clamp(cekirdek, 1, agCekirdekVar.load());
  if (cekirdek == agCekirdek && bosta == agBosta) return;
  const int no = odaNo;
  const std::string a = kapiAnahtari(agKapi);
  if (no != odaNo) return;
  if (a.empty()) {
    odaDurum(D(L"HATA: düğümün anahtar dosyası bulunamadı. Düğüm bu bilgisayarda çalışıyor olmalı."));
    return;
  }
  const std::string c =
      agIstek(L"POST", L"/mine",
              "{\"anahtar\":" + jsonMetin(a) + (cekirdek != agCekirdek ? ",\"threads\":" + std::to_string(cekirdek) : std::string()) +
                  (bosta != agBosta ? std::string(",\"onlyIdle\":") + (bosta ? "true" : "false") : std::string()) + "}");
  const bool oldu = !c.empty() && c[0] == '{' && !jsonAlan(c, 0, "miner").empty();
  if (oldu) minerOku(c, 0);
  kayit("kazma ayari: %d cekirdek, bosta %d, %s", cekirdek, bosta, oldu ? D("oldu") : D("olmadi"));
  if (no != odaNo) return;
  odaDurum(oldu                                          ? L""
           : c.empty()                                   ? D(L"HATA: düğüm cevap vermedi, bir şey değişmedi.")
           : c.find("idle-unknown") != std::string::npos ? D(L"HATA: bu bilgisayar ne zaman boşta olduğunu söylemiyor, bir şey değişmedi.")
                                                         : D(L"HATA: düğüm bunu kabul etmedi, bir şey değişmedi."));
}
// "Sayfa yaz": makes the page here from title and text (Turkish footer, lang="tr") and publishes it from a temporary file with site-publish. The wallet program's own page-write makes an English page.
static std::string htmlKac(const std::string& m) {
  std::string o;
  for (char c : m) {
    if (c == '&') o += "&amp;";
    else if (c == '<') o += "&lt;";
    else if (c == '>') o += "&gt;";
    else if (c == '"') o += "&quot;";
    else o += c;
  }
  return o;
}
static std::string sayfaYayinla(const std::string& baslik, const std::string& yazi, const std::string& parola, DWORD& kod, const KasaYeri& yer, const OdaYeri oda = odaYeri()) {
  std::string ad, hesap = "(account " + std::to_string(yer.hesap) + ")";
  DWORD k2;
  {
    std::string l = cuzdanHam({"names"}, "", k2, yer);
    size_t i = 0;
    while (!k2 && ad.empty() && i < l.size()) {
      size_t j = l.find('\n', i);
      if (j == std::string::npos) j = l.size();
      std::string s = l.substr(i, j - i);
      i = j + 1;
      size_t b = s.find("  ");
      if (b != std::string::npos && s.compare(b + 2, hesap.size(), hesap) == 0) ad = s.substr(0, b);
    }
  }
  if (ad.empty()) {
    ad = cuzdanHam({"address", std::to_string(yer.hesap)}, "", k2, yer);
    while (!ad.empty() && isspace((unsigned char)ad.back())) ad.pop_back();
    ad = !k2 && ad.size() > 20 ? ad.substr(0, 10) + "…" + ad.substr(ad.size() - 6) : "";
  }
  std::string p;
  {
    size_t i = 0;
    while (i < yazi.size()) {
      size_t j = yazi.find('\n', i);
      if (j == std::string::npos) j = yazi.size();
      size_t a = i, b = j;
      i = j + 1;
      while (a < b && isspace((unsigned char)yazi[a])) a++;
      while (b > a && isspace((unsigned char)yazi[b - 1])) b--;
      if (b > a) p += "  <p>" + htmlKac(yazi.substr(a, b - a)) + "</p>\n";
    }
  }
  const std::string b = htmlKac(baslik);
  std::string h =
      std::string("<!doctype html>\n<html lang=\"") + (ingilizce ? "en" : "tr") +
      "\">\n<meta charset=\"utf-8\">\n<meta name=\"viewport\" content=\"width=device-width,initial-scale=1\">\n<title>" + b +
      "</title>\n<style>\n"
      "  html, body { margin: 0; min-height: 100%; background: #1A0D2E; color: #e9e4f5; font: 18px/1.7 system-ui, \"Segoe UI\", sans-serif; }\n  main { max-width: 44rem; margin: 0 auto; padding: 14vh 1.5rem 4rem; }\n"
      "  h1 { font-weight: 300; font-size: clamp(2rem, 5vw, 3.2rem); line-height: 1.15; margin: 0 0 1.4rem; }\n  p { margin: 0 0 1.1rem; color: #d7d0e6; }\n  .cizgi { display: grid; grid-template-columns: repeat(4, 1fr); margin: 0 0 2.2rem; }\n  .cizgi i { height: 2px; }\n"
      "  footer { margin-top: 3rem; color: #8d86a0; font-size: .85rem; }\n</style>\n<main>\n  <div class=\"cizgi\"><i style=\"background:#D97706\"></i><i style=\"background:#0D9488\"></i><i style=\"background:#16A34A\"></i><i style=\"background:#7C3AED\"></i></div>\n"
      "  <h1>" +
      b + "</h1>\n" + p + "  <footer>" + (ad.empty() ? "" : htmlKac(ad) + " · ") + D("Bu sayfa bir sunucuda değil, JJ ağındaki düğümlerde duruyor") +
      "</footer>\n</main>\n</html>\n";
  wchar_t kl[MAX_PATH] = L"", yol[MAX_PATH] = L"";
  kod = 999;
  GetTempPathW(MAX_PATH, kl);
  if (!GetTempFileNameW(kl, L"jjs", 0, yol)) return D("HATA: Geçici dosya açılamadı.");
  FILE* f = _wfopen(yol, L"wb");
  bool yazildi = f && fwrite(h.data(), 1, h.size(), f) == h.size();
  if (f) fclose(f);
  std::string c = yazildi ? cuzdanKomutu({"site-publish", dar(yol)}, parola, kod, "", yer, oda) : D("HATA: Geçici dosya yazılamadı.");
  DeleteFileW(yol);
  return c;
}
static std::string isimSonuc;
// A name that was bought or handed over is in the list of names only after the next block, or the one after it: until then the list is read again with every new block, five times at most.
// This belongs to the name and not to a window: whoever leaves the room and comes back still sees it come. Only the thread of the windows touches it
struct OdaYine {
  std::string ad, eski; // its line in the list before, if there was one: a name that is bought again gets a longer time
  bool gider;           // it was handed over: its line goes
  int kac;              // how often the list may still be read for it
};
static std::vector<OdaYine> odaYine;
static std::string isimSade(const std::string& t);
static OdaYine isimBiten; // the name whose purchase has ended (isimKilit)
static std::string odaIsimListe; // the names as the wallet said them last
static std::string isimSatiri(const std::string& liste, const std::string& ad) {
  for (size_t a = 0; a < liste.size();) {
    size_t j = liste.find('\n', a);
    if (j == std::string::npos) j = liste.size();
    if (!liste.compare(a, ad.size() + 4, ad + ".jj ")) return liste.substr(a, j - a);
    a = j + 1;
  }
  return "";
}
static int isimGunu(const std::string& satir) { // how many days the name has left; -1: the line does not say it
  const size_t j = satir.find(" days left");
  if (j == std::string::npos) return -1;
  size_t i = j;
  while (i && isdigit((unsigned char)satir[i - 1])) i--;
  return j - i > 0 && j - i < 7 ? atoi(satir.c_str() + i) : -1;
}
static bool isimGeldi(const std::string& liste, const OdaYine& y) { // its line is there: a line without its days, or with one less, is the old one
  const std::string s = isimSatiri(liste, y.ad);
  return !s.empty() && (y.eski.empty() || isimGunu(s) > isimGunu(y.eski));
}
struct IsimAcik { // a purchase ended, and the node had not shown it by then: what is said about it, and what is said as soon as the list has the name
  std::string soz, yeni;
  OdaYine ad;
  KasaYeri yer;
};
static IsimAcik isimAcik; // of the purchase that has ended (isimKilit)
static void odaYineEkle(const OdaYine& y) {
  odaYine.erase(std::remove_if(odaYine.begin(), odaYine.end(), [&](const OdaYine& o) { return o.ad == y.ad; }), odaYine.end());
  odaYine.push_back(y);
}
static void odaYineBak(const std::string& liste) { // the list was read: what came or went is not waited for any more
  odaIsimListe = liste;
  odaYine.erase(std::remove_if(odaYine.begin(), odaYine.end(),
                               [&](const OdaYine& o) { return o.gider ? isimSatiri(liste, o.ad).empty() : isimGeldi(liste, o); }),
                odaYine.end());
}
static DWORD isimKod = 0;
static std::wstring baskaKazan();
// Whose name it is, the node says. So a message or mail to a name goes in two steps: the full address is shown and the password asked for only then; what goes out goes to the address shown.
// true: kime is that address (or was one from the start). Counts as long as the sentence stands on the screen, for this name and this place
static std::wstring yerKoy(std::wstring s, const std::wstring& v);
static std::wstring yerKoy(const std::wstring& s, const std::wstring& v, const std::wstring& v2);
static void isimAlVe(const std::string& girdi, const std::string& ad, const KasaYeri& yer, const OdaYine& biten);
static bool aliciBul(const std::string& kime, const KasaYeri& yer, std::string& adres, std::string& neden);
struct KimeBag {
  std::string yazilan, adres;
  KasaYeri yer;
  std::wstring soz;
};
static KimeBag kimeBag;
static const std::wstring& odaDurumBu();
static void mesajEkle(const std::string& jj, const std::string& metin, const KasaYeri& yer);
static void odaIsSozuAlta(int sekme);
static bool kimeBagTutar(const std::string& yazilan, const KasaYeri& yer) { // the address of this name stands on the screen, for this place
  return !kimeBag.soz.empty() && kimeBag.yazilan == yazilan && kimeBag.yer == yer && odaDurumBu().compare(0, kimeBag.soz.size(), kimeBag.soz) == 0 &&
         (odaDurumBu().size() == kimeBag.soz.size() || odaDurumBu()[kimeBag.soz.size()] == L'\n'); // news from another room may stand below it
}
static bool oturumVar(const KasaYeri& yer);
static std::wstring kimeSoz(const std::string& yazilan, const std::string& adres, const KasaYeri& yer, bool acik = false) { // acik: no password is needed
  return yerKoy(D(L"{1} şu adres:\n"), genis(yazilan)) + genis(adres) + L"\n" + agYazi(yer) + (acik ? D(L"\nAlıcının sana verdiği adresle karşılaştır. Aynıysa düğmeye bir daha bas.") : D(L"\nAlıcının sana verdiği adresle karşılaştır. Aynıysa kasa parolanı yaz ve düğmeye bir daha bas."));
}
static bool kimeBagla(std::string& kime, const KasaYeri& yer) {
  const std::string yazilan = kucukYaz(kime);
  const bool acik = ozRenk == 1 && oturumVar(yer); // no password is asked for
  if (yazilan.rfind("jj1", 0) == 0) { // the user typed the address itself, perhaps in capitals
    kime = yazilan;
    return true;
  }
  if (kimeBagTutar(yazilan, yer)) {
    if (!GetWindowTextLengthW(ozParola) && !acik) {
      SetFocus(ozParola);
      return false;
    }
    kime = kimeBag.adres;
    kimeBag = KimeBag{};
    return true;
  }
  SetWindowTextW(ozParola, L"");
  odaDurum(D(L"Alıcının adresi soruluyor…"));
  KimeBag b;
  b.yazilan = yazilan;
  b.yer = yer;
  std::string neden;
  bool oldu = false;
  const int no = odaNo;
  arkada([&] { oldu = aliciBul(yazilan, yer, b.adres, neden); });
  if (no != odaNo) return false; // the room was left: nothing was shown, so nothing is agreed to
  if (!oldu) {
    kimeBag = KimeBag{};
    odaDurum(L"HATA: " + genis(neden));
    return false;
  }
  b.soz = kimeSoz(yazilan, b.adres, yer, acik);
  kimeBag = b;
  odaDurum(b.soz);
  if (ozParola && !acik) SetFocus(ozParola);
  return false;
}
// Where the password that is typed in this window goes: the place stands below the field. While the field is empty it follows the picture's choice; from the first letter on
// it stays, and a press does the work there or, if another place is chosen by now, does nothing and asks for the password again
static KasaYeri parolaYer;
static bool parolaDolu = false, odaSustu = false; // odaSustu: the sentence that the node does not answer stands there
static std::wstring odaSusSon; // as it was written there
static const wchar_t* odaSusYazi() {
  return agAciliyor    ? D(L"HATA: Düğüm açılıyor, zincir okunuyor. Hiçbir şey yapılmadı; birkaç dakika sonra yeniden dene.")
         : agAcilamadi ? D(L"HATA: Düğüm açılamadı. Hiçbir şey yapılmadı; ne yapacağın “Ağın durumu” penceresinde yazıyor.")
                       : D(L"HATA: JJ düğümün şu an cevap vermiyor. Hiçbir şey yapılmadı; birazdan yeniden dene.");
}
static std::wstring parolaYeriYazi() { // the sentence below the field
  if (!parolaDolu && !yerSusuyor(parolaYer)) parolaYer = simdikiKasa(); // a node that is silent for a while does not make a known place unknown
  return agYazi(parolaYer);
}
static void parolaYazildi() { // the field has changed
  const bool dolu = ozParola && GetWindowTextLengthW(ozParola);
  if (dolu && !parolaDolu && baskaYer(parolaYer)) {
    parolaYer = simdikiKasa();
    odaYenile();
  }
  parolaDolu = dolu;
}
static const wchar_t* isimSurerYazi() { return D(L"İsim alınıyor. Ağın kuralına göre birkaç saniye ya da birkaç dakika sürer; pencereyi kapatsan da iş arkada tamamlanır."); }
static bool parolaYerDegisti() {
  if (agSessiz()) { // the password stays: the place is the same as soon as the node answers
    odaSusSon = odaSusYazi();
    odaDurum(odaSusSon);
    odaSustu = true;
    return true;
  }
  if (simdikiKasa() == parolaYer) return false;
  const bool bilinmez = !parolaYer.belli;
  parolaYer = simdikiKasa();
  const bool yeniBelli = bilinmez && parolaYer.belli; // else it is another network or, if it is not known as before, another account
  if (!parolaDolu) { // nothing was agreed to yet: the sentence is brought up to date, and the press asks for the password as always
    odaYenile();
    return false;
  }
  if (yeniBelli) { // typed while the network was not known: nothing has changed, it is only seen now
    odaDurum(D(L"Ağ şimdi belli oldu. Hiçbir şey yapılmadı. Parolanın altındaki satıra bak, sonra düğmeye bir daha bas."));
    return true;
  }
  SetWindowTextW(ozParola, L"");
  odaDurum(D(L"HATA: Bu sırada ağ ya da hesap değişti. Hiçbir şey yapılmadı. Parolanın altındaki yeni haline bak, sonra yeniden dene."));
  return true;
}
// What a job was given from the fields of a room (its colour): a record for each job, for the purchase of a name goes on while a page is published. It goes when one of these fields is changed.
// As long as the job runs, and when it is done, the text does not wait. When it was not done, or nobody knows, the text waits, and the sentence that says so stays bound to it
using FormAd = std::pair<int, std::wstring>; // a form of the room of messages: its account, and the full address of the person; empty: that of the list
struct OdaIs {
  std::string komut;
  int sekme;
  std::array<std::wstring, 3> alan; // empty: not one of its fields
  bool surer = true;
  std::wstring soz; // it was not done, or that is not known
  std::wstring belki; // the last sentence that said it is not known: it stays true for this text, also when the next attempt is refused
  std::array<bool, 3> baska{}; // done, and this field was used for another tab since then: that says nothing about the other fields
  FormAd form;                  // the room of messages: whose form it was given from
};
static std::vector<OdaIs> odaIsler[4];
// The room of messages has a form for each person and one of its own, beside the list, and all of that once for each account. One of them stands in the fields; what is written in the others waits here,
// each with what its last press was answered with. A text goes out only from the account it was written with.
// The recipient of a person's form is that person's address and nothing else, so no text can come to stand under another recipient
struct FormYazi {
  std::wstring kime, metin, ad, soz; // kime: only of the list's own form
  KimeBag bag;                       // the question about the address belongs to that one
};
static std::map<FormAd, FormYazi> formlar;
static int formHesap = 0;               // the one that stands in the fields: its account,
static std::wstring odaForm, odaFormAd; // the address, and the name of that person
static bool formKuruluyor = false;      // the program changes the fields, and not the user
static const wchar_t FORM_YOK[] = L"?"; // of those whose signature does not hold: nobody can be written to
static FormAd isForm(int renk) { return renk == 1 ? FormAd{formHesap, odaForm} : FormAd{}; }
static void isVer(int renk, const char* komut, int sekme, const std::array<std::wstring, 3>& alan) { // a job starts: what was said about these fields before is over, except that nobody knows of the same text whether it went
  std::vector<OdaIs>& l = odaIsler[renk];
  const FormAd form = isForm(renk);
  std::wstring belki;
  auto ayni = [&](const OdaIs& s) { return s.komut == komut && s.alan == alan && s.form.first == form.first; }; // from another account it is another message
  for (const OdaIs& s : l)
    if (ayni(s)) belki = s.belki;
  for (OdaIs& s : l)
    for (int i = 0; i < 3; i++) s.baska[i] |= s.komut != komut && !s.surer && s.soz.empty() && !s.alan[i].empty() && !alan[i].empty();
  l.erase(std::remove_if(l.begin(), l.end(), [&](const OdaIs& s) {
            if (s.form != form && !ayni(s)) return false;
            bool ortak = s.komut == komut;
            for (int i = 0; i < 3; i++) ortak |= !s.surer && s.soz.empty() && !s.baska[i] && !s.alan[i].empty() && !alan[i].empty();
            return ortak;
          }), l.end());
  l.emplace_back(); // made in its place: one that is moved there leaves a short text behind
  l.back().komut = komut;
  l.back().sekme = sekme;
  l.back().alan = alan;
  l.back().belki = belki;
  l.back().form = form;
}
static std::wstring isBit(int renk, const std::string& komut, DWORD kod, const std::wstring& soz, bool belirsiz = false) { // gives back what is said about it
  std::wstring y = soz;
  for (OdaIs& s : odaIsler[renk])
    if (s.komut == komut && s.surer) {
      s.surer = false;
      if (!kod) s.belki.clear();
      else if (belirsiz) s.belki = soz;
      else if (!s.belki.empty()) y += L"\n" + s.belki;
      if (kod) s.soz = y;
    }
  return y;
}
static void isAlan(int renk, int i, const std::wstring& yazi, int sekme) { // this field was changed in this tab, or (-1) a new one stands there with this text
  std::vector<OdaIs>& l = odaIsler[renk];
  const FormAd form = isForm(renk);
  for (OdaIs& s : l)
    if (sekme >= 0 && sekme != s.sekme && !s.surer && s.soz.empty() && !s.alan[i].empty() && s.alan[i] != yazi) s.baska[i] = true;
  l.erase(std::remove_if(l.begin(), l.end(), [&](const OdaIs& s) { return s.form == form && !s.alan[i].empty() && (s.baska[i] ? s.sekme == sekme : s.alan[i] != yazi); }), l.end());
}
enum { IS_BITTI, IS_SURER, IS_YENI };
// Of each field: empty or done with, given to a job that still runs, or not sent. A job has its fields as long as all of its tab stand there as it was given them: if one is another one it is a new
// text, and the others belong to it. The tabs of the room of the names share their fields: what the open tab (sekme) needs for a text that was not sent stays too
// hesap: the account of the form in the room of messages; -1: of the one in the fields
static std::array<int, 3> isAlanlari(int renk, const std::array<std::wstring, 3>& alan, int sekme, int hesap = -1) {
  std::array<int, 3> y;
  for (int i = 0; i < 3; i++) y[i] = alan[i].empty() ? IS_BITTI : IS_YENI;
  for (const OdaIs& s : odaIsler[renk]) {
    if (renk == 1 && s.form.first != (hesap < 0 ? formHesap : hesap)) continue;
    bool ayni = s.soz.empty();
    for (const char* a = OZELLIK[renk].alanlar[s.sekme]; *a; a++) ayni &= s.baska[*a - '0'] || alan[*a - '0'] == s.alan[*a - '0'];
    if (!ayni) continue;
    for (int i = 0; i < 3; i++)
      if (!s.alan[i].empty() && !s.baska[i]) y[i] = s.surer || y[i] == IS_SURER ? IS_SURER : IS_BITTI;
  }
  const char* const bu = OZELLIK[renk].alanlar[sekme];
  bool yeni = false;
  for (const char* a = bu; *a; a++) yeni |= y[*a - '0'] == IS_YENI;
  for (const char* a = bu; yeni && *a; a++)
    if (!alan[*a - '0'].empty()) y[*a - '0'] = IS_YENI;
  return y;
}
static bool isBekler(int renk, const std::array<std::wstring, 3>& alan, int sekme) { // something there was not sent
  const std::array<int, 3> y = isAlanlari(renk, alan, sekme);
  return std::count(y.begin(), y.end(), (int)IS_YENI) > 0;
}
static std::optional<OdaIs> isBirak(int renk, const std::string& komut) { // the same as was done is to be done once more: while that is asked about, its text is one that was not sent
  std::vector<OdaIs>& l = odaIsler[renk];
  const auto s = std::find_if(l.begin(), l.end(), [&](const OdaIs& k) { return k.komut == komut && k.form == isForm(renk) && !k.surer && k.soz.empty(); });
  if (s == l.end()) return std::nullopt;
  std::optional<OdaIs> y = *s;
  l.erase(s);
  return y;
}
static void isGeriKoy(int renk, const std::optional<OdaIs>& eski, int no); // edges.h
// What the violet room shows in place of the form, from the moment the wallet program has the purchase. Only the thread of the windows touches it. The sentence about the end is the one that
// every way of hearing of it uses (isimSonucAl); the page only keeps it until the user has pressed "Tamam", also when the room is left or another network is chosen
struct IsimSayfa {
  int hal = 0; // 1: it goes on · 2: it has ended
  std::string ad;
  std::wstring yer, soz; // the network and the account it is for
  bool alindi = false;
  IsimAcik acik; // its sentence says that the network has not shown the name yet (isimListede)
};
static IsimSayfa isimSayfa;
static bool isimSekmesi(int renk, int sekme) {
  const char* k = OZELLIK[renk].komut[sekme];
  return k && !strcmp(k, "name-register");
}
static std::wstring isSozu(int renk, int sekme) { // what became of the text that stands in this tab
  if (isimSayfa.hal == 2 && isimSekmesi(renk, sekme)) return isimSayfa.soz;
  for (const OdaIs& s : odaIsler[renk])
    if (s.sekme == sekme && s.form == isForm(renk) && !s.soz.empty()) return s.soz;
  return L"";
}
static Silinen<std::wstring> alanHam(HWND a) { // the text of a field as it stands there
  Silinen<std::wstring> s((size_t)(a ? GetWindowTextLengthW(a) : 0) + 1, 0);
  s.resize(a ? (size_t)GetWindowTextW(a, &s[0], (int)s.size()) : 0);
  return s;
}
// A message or mail has gone: its text leaves the fields, the recipient stays. Only what was sent goes. Keys are dropped while the wallet works (beklerkenCiz), so nothing
// is typed meanwhile; the comparison is a guard for a text that has come into the field in another way
static void gidenSil(const std::vector<std::string>& giden) { // command, recipient, the fields after it
  for (size_t k = 1; k + 1 < giden.size() && k < 3; k++)
    if (ozAlan[k] && alanOku(ozAlan[k]) == giden[k + 1]) {
      for (OdaIs& s : odaIsler[ozRenk])
        if (s.komut == giden[0] && s.form == isForm(ozRenk)) sil(s.alan[k]); // the same text, written once more, is a new one
      alanIzsiz(ozAlan[k]);
    }
}
static int odaIste = 0, odaIsteNo = 0; // a job has the password it needs, and in which room (odaNo) it began: the field there is empty because of that, and nothing is asked for
static int isteBasla() { // gives back what isteBitti puts there again
  odaIste++;
  return std::exchange(odaIsteNo, odaNo);
}
static void isteBitti(int once) {
  odaIste--;
  odaIsteNo = once;
  if (ozPencere) PostMessageW(ozPencere, WM_COMMAND, MAKEWPARAM(O_ALAN, EN_CHANGE), 0); // the room looks again at what is missing
}
struct Iste {
  const int once = isteBasla();
  Iste() = default;
  ~Iste() { isteBitti(once); }
  Iste(const Iste&) = delete;
};
static bool odaIste_() { return odaIste && odaIsteNo == odaNo; } // the room that is open works
static const wchar_t* cevapYokSozu() { return D(L"Bu mesajlara cevap yazılamaz: kimin yazdığı bilinmiyor."); }
static const wchar_t* isimSuruyorSozu() { return D(L"Bir isim zaten alınıyor; bitince burada yazar."); }
#ifdef JJ_DENETIM
static std::function<std::wstring()> denemeKlasor; // check build: in place of the dialog in which a folder is chosen
#endif
// It is not known whether a message or a mail has gone: the list of what was paid ("Hareketler") would not show it
static std::string gonderiSozu(const std::string& c, bool belirsiz) {
  return belirsiz ? D("HATA: Gidip gitmediği bilinmiyor. Yeniden gönderirsen karşı tarafa iki kez ulaşabilir.") : c;
}
static void ozCalistir(int i) {
  if (kazmaSekmesi(OZELLIK[ozRenk].komut[i])) {
    kazmaBas();
    return;
  }
  const Ozellik& o = OZELLIK[ozRenk];
  if (o.parola[i] && parolaYerDegisti()) {
    if (!odaSustu) odaIsSozuAlta(i); // else it comes back when the node answers (odaSaat)
    return;
  }
  const KasaYeri yer = o.parola[i] ? parolaYer : simdikiKasa(); // a folder to choose, terms to confirm: whatever comes in between, the work is done there
  if (strcmp(o.komut[i], "#ac") && kasasiYok(yer)) {
    kasaPenceresiAc();
    return;
  }
  if (takasSekmesi(OZELLIK[ozRenk].komut[i])) {
    takasAc();
    return;
  }
  std::string komut = o.komut[i];
  DWORD kod = 0;
  const OdaYeri oda = odaYeri(); // before anything is waited for
  const int no = oda.no, renk = ozRenk;
  if (komut == "#ac") { // open the site in the browser: every site has its own address (by name if one was typed, otherwise by the wallet's address)
    std::string ad = alanOku(ozAlan[0]);
    if (ad.empty()) {
      ad = cuzdanKomutu({"address", std::to_string(yer.hesap)}, "", kod, "", yer);
      if (no != odaNo) return;
      while (!ad.empty() && (ad.back() == '\n' || ad.back() == '\r' || ad.back() == ' ')) ad.pop_back();
      if (kod || !jj1Dogru(ad)) {
        odaDurum(kod ? genis(ad) : std::wstring(D(L"HATA: cüzdan adresi okunamadı. Bu bilgisayarda bir cüzdan olmalı.")));
        return;
      }
    } else {
      ad = isimSade(ad);
      if (!isimMi(ad)) {
        odaDurum(D(L"HATA: İsimde yalnız küçük harf, rakam ve tire olur; en çok 32 karakter."));
        return;
      }
      ad += ".jj";
    }
    std::wstring url = L"http://" + genis(ad) + L".localhost:" + std::to_wstring((agKapi ? agKapi : 7801) + 10) + L"/";
    ShellExecuteW(nullptr, L"open", url.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
    odaDurum(D(L"Tarayıcıda açılıyor: ") + url);
    return;
  }
  if (komut == "#klasor") { // publishes a folder with a finished site (index.html + images, styles, code)
    std::string parola = alanOku(ozParola);
    Silen parolaSil(parola);
    if (parola.empty()) {
      odaDurum(D(L"Önce kasa parolanı yaz, sonra klasörü seç."));
      SetFocus(ozParola);
      return;
    }
    const Iste iste; // before the dialog: a password that is in use is not emptied with the sentence that it has to be typed again (watch.h)
    BROWSEINFOW bi{};
    bi.hwndOwner = ozPencere;
    bi.lpszTitle = D(L"Site klasörünü seç (içinde index.html olmalı)");
    bi.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE;
    wchar_t yol[MAX_PATH] = L"";
#ifdef JJ_DENETIM
    if (denemeKlasor) wcscpy_s(yol, denemeKlasor().c_str());
    else
#endif
    {
      PIDLIST_ABSOLUTE secilen = SHBrowseForFolderW(&bi);
      if (!secilen) return;
      SHGetPathFromIDListW(secilen, yol);
      CoTaskMemFree(secilen);
    }
    if (!yol[0] || no != odaNo) return; // left meanwhile: nothing goes out
    odaDurum(D(L"Site yayınlanıyor…"));
    HCURSOR imlec = SetCursor(LoadCursorW(nullptr, IDC_WAIT));
    std::string c = cuzdanKomutu({"site-publish", dar(yol)}, parola, kod, "", yer, oda);
    SetCursor(imlec);
    if (no == odaNo) SetWindowTextW(ozParola, L"");
    odaBitti(no, "site-publish", c, kod, yer);
    return;
  }
  if (komut == "name-register" && isimDolu()) { // before anything is typed for it
    odaDurum(isimSuruyorSozu());
    odaIsSozuAlta(i);
    return;
  }
  if (renk == 1 && !i && odaForm == FORM_YOK) return odaDurum(cevapYokSozu());
  std::vector<std::string> kalan{komut};
  std::array<std::wstring, 3> verilen;
  const SilenHepsi verilenSil(verilen);
  for (const char* a = o.alanlar[i]; *a; a++) {
    verilen[*a - '0'] = alanHam(ozAlan[*a - '0']);
    std::string v = alanOku(ozAlan[*a - '0']);
    const Silen vSil(v);
    if (*a == '0' && !isForm(renk).second.empty()) { // beside a conversation: to that person, whatever stands in the field
      verilen[0] = odaForm == FORM_YOK ? L"" : odaForm;
      v = dar(verilen[0]);
    }
    if (v.empty()) {
      odaDurum(std::wstring(odaAlanEtiketi(*a - '0')) + D(L": boş bırakılamaz."));
      SetFocus(ozAlan[*a - '0']);
      return;
    }
    kalan.push_back(v);
  }
  if ((komut == "msg-send" || komut == "mail-send") && !kimeBagla(kalan[1], yer)) {
    if (no == odaNo) odaIsSozuAlta(i);
    return;
  }
  const bool acik = renk == 1 && oturumVar(yer); // whatever stands in the field that is not shown
  std::string parola = o.parola[i] && !acik ? alanOku(ozParola) : "";
  Silen parolaSil(parola);
  if (o.parola[i] && parola.empty() && !acik) {
    odaDurum(D(L"Önce kasa parolanı yaz."));
    odaIsSozuAlta(i);
    SetFocus(ozParola);
    return;
  }
  const Iste iste;
  const std::optional<OdaIs> eski = isBirak(renk, komut); // what is said about one that was not done stays until the next one starts
  std::string ek;
  std::optional<ParaYolda> yolda;
  auto olmadi = [&](const std::string& c) { // it was refused before the wallet got it
    if (std::none_of(odaIsler[renk].begin(), odaIsler[renk].end(), [&](const OdaIs& s) { return s.komut == komut && !s.soz.empty() && s.alan != verilen; })) // else another one was begun meanwhile, and has ended
      isVer(renk, komut.c_str(), i, verilen);
    odaBitti(no, komut, c, 1, yer);
    if (no == odaNo) odaIsSozuAlta(i);
  };
  if (komut == "name-register" && yarimSurer(kalan[1], yer)) { // goes on with what was paid for before: --finish locks no deposit and pays no fee, so there is nothing to agree to
    SetWindowTextW(ozParola, L"");
    kalan[1] = isimSade(kalan[1]);
    ek = ",\"finish\":true";
    onaySira++; // a question that is refused before, and heard of later, says nothing about this one
    if (!zincirAyni(yer)) return olmadi(ZINCIR_BASKA());
    if (no != odaNo) return olmadi(D("HATA: Odadan çıktın. Hiçbir şey gönderilmedi.\r\n"));
  } else if (paraIsi(komut.c_str())) {
    SetWindowTextW(ozParola, L"");
    std::wstring hata;
    const std::wstring okunuyor = D(L"Şartlar düğümden okunuyor…");
    odaDurum(okunuyor);
    bool vazgecti = false;
    if (!onayAl(kalan, ek, hata, ozPencere, ozRenk, yer, yolda, L"", &vazgecti)) {
      if (!vazgecti) return olmadi(dar(hata)); // refused after the yes: said like any other result, wherever the user is by now
      isGeriKoy(renk, eski, no);
      if (no == odaNo) {
        if (!hata.empty()) odaSonucYaz(hata); // a name whose purchase ended meanwhile is said above it, and does not take its place
        else if (odaDurumBu() == okunuyor) odaDurum(D(L"Vazgeçildi.")); // another question was answered meanwhile, and what it did is said elsewhere
        odaIsSozuAlta(i); // the no was for this one: whether the one before it went is as unknown as it was
        odaYenile();
      }
      return;
    }
  }
  if (komut ==
      "name-register") { // with the two-step rule for names it waits a few blocks: the work goes on in the background and the window does not freeze (WM_APP + 5 brings the result)
    const bool surer = isimSuruyor.exchange(true);
    if (surer || isimVar()) {
      if (!surer) isimSuruyor = false;
      isGeriKoy(renk, eski, no); // nothing was given to the wallet
      if (no == odaNo) {
        odaDurum(isimSuruyorSozu());
        odaIsSozuAlta(i);
      } else odaKalanVer(renk, D(L"HATA: Bir isim zaten alınıyor. Bu istek gönderilmedi.")); // not odaBitti: the record of a purchase is that of the one that runs
      return;
    }
    {
      std::lock_guard<std::mutex> kl(isimKilit);
      isimAdi = kalan[1];
    }
    isimYolBasla(!isimSatiri(odaIsimListe, isimSade(kalan[1])).empty());
    yolda.reset(); // isimSuruyor says it from here on
    isVer(renk, "name-register", i, verilen);
    const auto g = std::make_shared<std::string>(cuzdanGirdi(kalan, parola, ek, yer)); // one copy, whoever holds the work
    if (no == odaNo) SetWindowTextW(ozParola, L"");
    const std::string ad = isimSade(kalan[1]);
    isimSayfa = {1, ad, agYazi(yer), L""};
    if (no == odaNo && ozPencere) PostMessageW(ozPencere, WM_APP + 20, 0, 0); // isimSayfaAc
    isci("isim", [g, yer, ad, biten = OdaYine{ad, isimSatiri(odaIsimListe, ad), false, 6}] /* the first time at once, then with five blocks */ {
      Silen gSil(*g);
      isimAlVe(*g, ad, yer, biten);
    });
    return;
  }
  if (*o.alanlar[i]) isVer(renk, komut.c_str(), i, verilen);
  if (no == odaNo) odaDurum(D(L"Çalışıyor, birkaç saniye sürer…"));
  HCURSOR imlec = SetCursor(LoadCursorW(nullptr, IDC_WAIT));
  bool belirsiz = false;
  std::string c = komut == "#sayfa" ? sayfaYayinla(kalan[1], kalan[2], parola, kod, yer, oda) : cuzdanKomutu(kalan, parola, kod, ek, yer, oda, &belirsiz);
  yolda.reset(); // it has ended: what follows only shows it
  SetCursor(imlec);
  if (!parola.empty() && no == odaNo) SetWindowTextW(ozParola, L""); // after every piece of work the password is asked again
  if (!kod && (komut == "msg-send" || komut == "mail-send")) {
    c = dar(saatDakika(_time64(nullptr) * 1000)) + "   \u00B7   " + c;
    if (no == odaNo) {
      gidenSil(kalan);
      if (komut == "msg-send") mesajEkle(kalan[1], kalan[2], yer);
    }
  }
  if (kod && (komut == "msg-send" || komut == "mail-send")) c = gonderiSozu(c, belirsiz);
  if (!kod && komut == "name-transfer") odaYineEkle({isimSade(kalan[1]), "", true, 5});
  odaBitti(no, komut, c, kod, yer, belirsiz);
  if (!kod && (komut == "msg-send" || komut == "mail-send")) gidenBitti(renk, komut);
  if (kod && no == odaNo) odaIsSozuAlta(i); // of the attempt before this one
}
