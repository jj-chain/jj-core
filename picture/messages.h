// ---------------------------------------------------------------- messages as the wallet program gives them (PROTOCOL.md, "Messages for a program"): one JSON object per line, whatever a text contains
// A reading is whole or it is none: without its last line a wallet that was stopped half way would look like a short list. People are told apart by their full address alone, never by a name.
struct Mesaj {
  std::string id, zarf, kisi, jj; // zarf: the one-time key of its envelope, the mark of what was read · kisi: the other side, 88 letters · jj: the same as it is written
  std::wstring ad, metin;
  long long zaman = 0;            // as it was signed
  bool giden = false, imza = true, kopyasiz = false;
};
struct MesajOkuma {
  std::vector<Mesaj> l;
  std::vector<std::string> atlanan; // envelopes that are no message to show
  bool gidenEksik = false, dahaVar = false;
  std::string kutu, adres;          // adres: our own, of the account that was read
  int enCok = 0;
};
static std::wstring yerKoy(std::wstring s, const std::wstring& v);
struct MesajKisi {
  std::string kisi, jj;    // empty: the row of those whose signature does not hold
  std::wstring ad;
  std::vector<size_t> l;   // into the reading, the oldest first
  long long son = 0;
};
static bool tamAdres(const std::string& a) { return a.size() == 88 && a.find_first_not_of("0123456789abcdef") == std::string::npos; }
static bool mesajKelime(const std::string& k) { // a word of the program: only what looks like one goes to the log
  return !k.empty() && k.size() <= 20 && k.find_first_not_of("abcdefghijklmnopqrstuvwxyz-") == std::string::npos;
}
static bool mesajGitmedi(const std::string& k) { // a message was refused with this word: nothing has gone out, for certain. Any other word, also one that we do not know: it may have gone out
  for (const char* x : {"parola", "saat", "uzun", "eski-cuzdan", "kutu-yok", "bitti", "dugum", "kasa", "ag", "ret", "adres", "kayit"})
    if (k == x) return true;
  return false;
}
static std::wstring mesajUzun(long long var, int enCok) {
  return yerKoy(D(L"Mesaj çok uzun: {1} bayt."), std::to_wstring(var)) + (enCok > 0 ? L" " + yerKoy(D(L"En çok {1}."), std::to_wstring(enCok)) : L"");
}
static std::wstring mesajNeden(const std::string& k, int enCok = 0) { // the reason, without what became of the message
  if (k == "parola") return D(L"Kasa parolası yanlış.");
  if (k == "kasa") return D(L"Kasa dosyası okunamadı.");
  if (k == "saat") return D(L"Bilgisayarın saati yanlış görünüyor.");
  if (k == "uzun") return enCok > 0 ? yerKoy(D(L"Mesaj çok uzun; en çok {1} bayt olabilir."), std::to_wstring(enCok)) : std::wstring(D(L"Mesaj çok uzun."));
  if (k == "eski-cuzdan") return D(L"Alıcının cüzdan programı eski.");
  if (k == "kutu-yok") return D(L"Alıcının henüz posta kutusu yok.");
  if (k == "dugum") return D(L"JJ düğümü cevap vermedi.");
  if (k == "ag") return D(L"Düğüm başka bir JJ ağında.");
  if (k == "ret") return D(L"Düğüm mesajı kabul etmedi.");
  if (k == "adres") return D(L"Alıcının adresi geçersiz.");
  return D(L"Cüzdan programı işi yapamadı.");
}
static std::string mesajSatiri(const std::string& c, size_t& i) { // the next line that is an object
  while (i < c.size()) {
    const size_t j = std::min(c.find('\n', i), c.size());
    std::string l = c.substr(i, j - i);
    i = j + 1;
    while (!l.empty() && (l.back() == '\r' || l.back() == ' ')) l.pop_back();
    if (!l.empty() && l[0] == '{') return l;
  }
  return "";
}
static bool mesajKaydi(const std::string& s, Mesaj& m) {
  std::map<std::string, std::string> d = jsonAlanlar(s);
  const std::string yon = jsonCoz(d["yon"]);
  m.id = jsonCoz(d["id"]);
  m.zarf = jsonCoz(d["gecici"]);
  m.kisi = jsonCoz(d["kisi"]);
  m.jj = jsonCoz(d["kisiJj"]);
  m.zaman = jsonTam(d["zaman"]);
  m.giden = yon == "giden";
  m.imza = d["imzaTamam"] == "true";
  if (m.id.empty() || (yon != "gelen" && yon != "giden") || (d["imzaTamam"] != "true" && d["imzaTamam"] != "false")) return false;
  if (m.imza && (!tamAdres(m.kisi) || !jj1Dogru(m.jj))) return false;
  m.ad = genis(jsonCoz(d["kisiAd"]), 40);
  m.metin = genisMetin(jsonCoz(d["metin"]), 200000);
  while (!m.metin.empty() && (m.metin.back() == L'\n' || m.metin.back() == L'\r' || m.metin.back() == L' ')) m.metin.pop_back();
  return true;
}
static bool mesajOku(const std::string& c, MesajOkuma& o, std::string& kod) { // false: there is no whole reading in it; kod: the program's own word for it
  std::set<std::string> var;
  bool son = false;
  for (size_t i = 0; i < c.size();) {
    const std::string s = mesajSatiri(c, i);
    if (s.empty()) break;
    if (son || !jsonDogru(s)) return false;
    std::map<std::string, std::string> d = jsonAlanlar(s);
    if (d.count("hata")) {
      kod = jsonCoz(d["hata"]);
      return false;
    }
    if (d["mesajlar"].empty() || d["mesajlar"][0] != '[') return false;
    for (const std::string& x : jsonDizi(d["mesajlar"])) {
      Mesaj m;
      if (x[0] != '{' || !mesajKaydi(x, m)) return false;
      if (var.insert(m.id).second) o.l.push_back(std::move(m));
    }
    if (d.count("gosterilmeyen"))
      for (const std::string& x : jsonDizi(d["gosterilmeyen"])) o.atlanan.push_back(jsonCoz(x));
    o.gidenEksik |= d["gidenEksik"] == "true";
    o.dahaVar |= d["dahaVar"] == "true";
    if (d.count("adres")) o.adres = jsonCoz(d["adres"]);
    if (d.count("kutu")) o.kutu = jsonCoz(d["kutu"]);
    if (d.count("enCok")) o.enCok = jsonAdet(d["enCok"]);
    son = d["son"] == "true";
  }
  return son;
}
static std::vector<MesajKisi> mesajKisileri(const std::vector<Mesaj>& l, long long simdi) { // the newest first. A signature that does not hold only claims who wrote it: all of those stand in one row at the end and move nobody
  std::vector<size_t> s(l.size());
  for (size_t i = 0; i < s.size(); i++) s[i] = i;
  auto an = [&](size_t i) { return std::min(l[i].zaman, simdi); }; // a time that is still to come counts as now
  std::sort(s.begin(), s.end(), [&](size_t a, size_t b) { return an(a) != an(b) ? an(a) < an(b) : l[a].id < l[b].id; });
  std::vector<MesajKisi> k;
  for (size_t i : s) {
    const std::string kim = l[i].imza ? l[i].kisi : std::string();
    auto y = std::find_if(k.begin(), k.end(), [&](const MesajKisi& x) { return x.kisi == kim; });
    if (y == k.end()) y = k.insert(k.end(), {kim, kim.empty() ? "" : l[i].jj, L"", {}, 0});
    if (!kim.empty() && !l[i].ad.empty()) y->ad = l[i].ad;
    y->l.push_back(i);
    y->son = an(i);
  }
  std::stable_sort(k.begin(), k.end(), [](const MesajKisi& a, const MesajKisi& b) { return a.kisi.empty() != b.kisi.empty() ? b.kisi.empty() : a.son > b.son; });
  return k;
}
// ---- what a sending ended with: one object
struct MesajGitti {
  std::string alici, id;
  long long zaman = 0;
  bool kopya = false, kopyaBelli = true; // whether the node holds one is known
};
static MesajGitti sonGiden; // the last one that has gone
static std::wstring kutuSozu(const std::string& kutu) { // whether answers can arrive
  return kutu == "yok" ? D(L"Posta kutun henüz ağda değil; sana mesaj yazılamaz.") : kutu == "eski" ? D(L"Posta kutun yenilenemedi; mesajlar şimdilik yine gelir.") : L"";
}
static bool mesajSonucu(const std::string& c, DWORD& kod, std::string& y, bool* belirsiz, const std::string& kendi = "") { // false: there is no such object in it, and the output is read like that of other work
  size_t i = 0;
  const std::string s = mesajSatiri(c, i);
  if (s.empty() || !jsonDogru(s)) return false;
  std::map<std::string, std::string> d = jsonAlanlar(s);
  if (d["tamam"] == "true" && !kod) {
    sonGiden = {jsonCoz(d["alici"]), jsonCoz(d["id"]), jsonTam(d["zaman"]), d["kopya"] == "true"};
    if (!kendi.empty() && sonGiden.alici == kendi) sonGiden.kopya = true; // to the own address: the message itself lies there, and has no copy
    sonGiden.kopyaBelli = sonGiden.kopya || (sonGiden.id.empty() && d["kopya"] != "null"); // an id without a copy: the node did not say
    std::wstring w = D(L"Mesaj gönderildi.");
    if (!sonGiden.kopya) w += std::wstring(L" ") + (sonGiden.kopyaBelli ? D(L"Kopyası saklanamadı; sonra yeniden okuyamazsın.") : D(L"Kopyasının saklanıp saklanmadığı bilinmiyor."));
    if (const std::wstring k = kutuSozu(jsonCoz(d["kutu"])); !k.empty()) w += L"\n" + k;
    y = dar(w);
    return true;
  }
  const std::string k = d["tamam"] == "false" ? jsonCoz(d["hata"]) : "";
  const bool gitmedi = mesajGitmedi(k);
  kayit("cuzdan: msg-send olmadi: %s", mesajKelime(k) ? k.c_str() : "?");
  if (!kod) kod = 1;
  if (belirsiz) *belirsiz = !gitmedi;
  y = dar(L"HATA: " + mesajNeden(k, jsonAdet(d["enCok"])) + (gitmedi ? L" " + std::wstring(D(L"Mesaj gönderilmedi.")) : L""));
  return true;
}
