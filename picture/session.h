// ---------------------------------------------------------------- messages that stay open for a while: the password is given once, and a process of the wallet program goes on without it
// The picture starts the opener, a short run of jjnet: it gets the password, makes a key that can sign messages only and hands it to a second process, which has no way to the account key.
// From then on JSON line by line (PROTOCOL.md, "Messages that stay open"): every line of ours has a number (nr), every answer says which one it is for (to); the program does one at a time.
// Both processes belong to a job object of ours. It is closed together with the pipe, in one function (moKapat), and with the end of the picture: nothing stays that could still sign.
// What is not known is said so: a message counts as not sent only when the program says so with a code that stands in the list of moKesin, or when it was never given to the program.
enum MoNeden { MO_ISTEK = 1, MO_AYRILDI, MO_YER, MO_BOS, MO_SURE, MO_SAAT, MO_AG, MO_COKTU, MO_SUSTU, MO_ACILMADI }; // why a session ended
enum MoTur { MO_OKU = 1, MO_GONDER, MO_BURADA };
enum MoOlan { MO_ACIK = 1, MO_OKUNDU, MO_OKUNAMADI, MO_GITTI, MO_GITMEDI, MO_BILINMEZ, MO_KOPYA, MO_KAPANDI };
struct MoHaber { // what the room hears, on the thread of the windows
  int olan = 0, no = 0;            // no: which of our lines
  int neden = 0;                   // MO_KAPANDI
  std::string kod;                 // the program's own word for a refusal; for MO_KAPANDI why it could not be opened
  std::vector<std::string> mesaj;  // MO_OKUNDU: the messages as they came, raw objects
  std::vector<std::string> atlanan; // MO_OKUNDU: envelopes that are no message to show; they count as read
  bool gidenEksik = false, dahaVar = false;
  long long zaman = 0;             // MO_GITTI: the time that was signed
  std::string id;                  // MO_KOPYA: of the copy; empty: there is none
  bool kopyaBelli = true;          // MO_KOPYA: whether there is one is known
};
struct MoIs { // a line of ours that has no last answer yet
  int no = 0, tur = 0;
  std::string satir;               // empty once it was given to the program
  size_t boy = 0;
  bool verildi = false, gitti = false; // gitti: the node holds the message; only the word about the copy is missing
  MoHaber h;                       // a reading comes in several lines
  size_t gelen = 0;
};
static const ULONGLONG MO_ACILIS = 120000, MO_SUSKUN = 90000, MO_BURADA_ARA = 60000;
static const size_t MO_SATIR = 1 << 20, MO_OKUMA = 16 << 20, MO_BORU = 256 << 10; // one line of the program, one whole reading, and what the pipe to it holds: we never wait for it
static HANDLE moYaz = nullptr, moGrup = nullptr;
static int moNesil = 0, moNo = 0;
static bool moHazir = false;
static ULONGLONG moSon = 0;        // the last sign of life for the line that is worked on
static ULONGLONG moKullanim = 0;   // when we last said that the user is there
static KasaYeri moYeri;            // the wallet that it was opened for
static std::string moAdres, moKutu;
static long long moBiter = 0, moBosluk = 0;
static int moEnCok = 0;            // the longest text, in bytes; a guide, the program decides
static std::deque<MoIs> moIsler;
static std::deque<MoHaber> moHaberler; // what has happened and the room has not taken yet; it may ask for the next thing or open another session while it takes them
static void moSoyle(MoHaber h) { moHaberler.push_back(std::move(h)); }
static bool moAl(MoHaber& h) {
  if (moHaberler.empty()) return false;
  h = std::move(moHaberler.front());
  moHaberler.pop_front();
  return true;
}
static bool moVar() { return moYaz != nullptr; }                                   // it is open or being opened
static bool moAcik(const KasaYeri& y) { return moHazir && moVar() && moYeri == y; } // for this wallet: no password is asked
static bool moKesin(const std::string& k) { // a message was refused with this word: nothing has gone out, for certain. Any other word, also one that we do not know: it may have gone out
  for (const char* x : {"parola", "saat", "uzun", "eski-cuzdan", "kutu-yok", "bitti", "dugum", "kasa", "ag", "ret", "adres"})
    if (k == x) return true;
  return false;
}
static bool moKelime(const std::string& k) { // a word of the program goes to the log only if it looks like one
  return !k.empty() && k.size() <= 20 && k.find_first_not_of("abcdefghijklmnopqrstuvwxyz-") == std::string::npos;
}
static bool moTamAdres(const std::string& a) { return a.size() == 88 && a.find_first_not_of("0123456789abcdef") == std::string::npos; }
// ---- the texts between the threads: the message to the window carries only a number, and what is in here goes with the session
static std::mutex moPostaKilit;
static std::map<LPARAM, std::string> moPostasi;
static int moPostaNesil = 0;       // whose lines are still taken
static void moPosta(int nesil, std::string& s, bool son) { // son: the pipe has ended
  static LPARAM no = 0;
  LPARAM bu;
  {
    std::lock_guard<std::mutex> k(moPostaKilit);
    if (nesil != moPostaNesil) return;
    bu = ++no;
    moPostasi[bu] = s;
  }
  if (!ana || !PostMessageW(ana, WM_APP + 16, son ? -nesil : nesil, bu)) gunluk("oturum: satir verilemedi");
}
// The one way to end a session, whatever the reason: at once, with every text that was kept for it
static void moKapat(int neden, const std::string& kod = "", bool hicbiri = false) { // hicbiri: the program has said that what still waited did not go out
  if (!moVar()) return;
  CloseHandle(moYaz);
  if (moGrup) CloseHandle(moGrup); // ends its processes
  moYaz = moGrup = nullptr;
  const bool acildi = moHazir;
  moHazir = false;
  moNesil++;
  {
    std::lock_guard<std::mutex> k(moPostaKilit);
    moPostaNesil = moNesil;
    for (auto& p : moPostasi) sil(p.second);
    moPostasi.clear();
  }
  moYeri = KasaYeri();
  moAdres.clear();
  moKutu.clear();
  moBiter = moBosluk = 0;
  moEnCok = 0;
  kayit("mesaj oturumu kapandi, neden %d %s", neden, moKelime(kod) ? kod.c_str() : "");
  for (MoHaber& h : moHaberler) // a reading that was not shown yet goes with the session
    if (h.olan == MO_OKUNDU) {
      for (std::string& m : h.mesaj) sil(m);
      h = [&] {
        MoHaber y;
        y.olan = MO_OKUNAMADI;
        y.no = h.no;
        y.kod = "bitti";
        return y;
      }();
    }
  std::deque<MoIs> kalan;
  kalan.swap(moIsler);
  for (MoIs& i : kalan) { // each hears how it ended before the room hears that the session has
    MoHaber h;
    h.no = i.no;
    if (i.tur == MO_OKU) h.olan = MO_OKUNAMADI, h.kod = "bitti";
    else if (i.tur == MO_GONDER && i.gitti) h.olan = MO_KOPYA, h.kopyaBelli = false;
    else if (i.tur == MO_GONDER) h.olan = !i.verildi || !acildi || hicbiri ? MO_GITMEDI : MO_BILINMEZ, h.kod = "bitti";
    for (std::string& m : i.h.mesaj) sil(m);
    sil(i.satir);
    if (h.olan) moSoyle(std::move(h));
  }
  MoHaber h;
  h.olan = MO_KAPANDI;
  h.neden = neden;
  h.kod = kod;
  moSoyle(std::move(h));
}
static bool moVer() { // gives the program what waits, as much as the pipe takes for certain
  size_t yolda = 0;
  bool ilk = true;
  for (MoIs& i : moIsler) {
    if (!i.verildi) {
      if (yolda && yolda + i.boy > MO_BORU) return true;
      DWORD n = 0;
      const bool oldu = WriteFile(moYaz, i.satir.data(), (DWORD)i.satir.size(), &n, nullptr) && n == i.satir.size();
      sil(i.satir);
      i.verildi = true; // also a part of it: it may have been read
      if (!oldu) return false;
      if (ilk) moSon = GetTickCount64();
    }
    yolda += i.boy;
    ilk = false;
  }
  return true;
}
static int moIste(int tur, const std::string& govde) { // the number of the line, or 0: it was not taken
  if (!moVar()) return 0;
  MoIs i;
  i.no = ++moNo;
  i.tur = tur;
  i.satir = "{\"nr\":" + std::to_string(i.no) + ",\"is\":" + govde + "}\n";
  i.boy = i.satir.size();
  if (i.boy > MO_BORU || moIsler.size() >= 32) {
    sil(i.satir);
    return 0;
  }
  const int no = i.no;
  moIsler.push_back(std::move(i));
  if (moHazir && !moVer()) moKapat(MO_COKTU);
  return no;
}
static void moBurada(ULONGLONG simdi) { // the user types or clicks in the room; said once a minute at most
  if (!moHazir || (moKullanim && simdi - moKullanim < MO_BURADA_ARA)) return;
  moKullanim = simdi;
  moIste(MO_BURADA, "\"burada\"");
}
static int moOku(bool kullanici, ULONGLONG simdi) { // kullanici: the user has asked for it. A reading that the room begins by itself holds no session open
  if (kullanici) moBurada(simdi);
  for (const MoIs& i : moIsler)
    if (i.tur == MO_OKU && !i.verildi) return i.no; // one that has not begun yet brings the same
  return moIste(MO_OKU, "\"oku\"");
}
static int moGonder(const std::string& kime, const std::string& metin, ULONGLONG simdi) { // kime: the whole address, the one that was shown
  if (!moTamAdres(kime) || metin.empty()) return 0;
  std::string m = jsonMetin(metin), g;
  Silen mSil(m), gSil(g);
  g.reserve(m.size() + 200);
  g += "\"gonder\",\"kime\":\"" + kime + "\",\"metin\":";
  g += m;
  const int no = moIste(MO_GONDER, g);
  if (no) moKullanim = simdi; // it counts as use by itself
  return no;
}
// a line of the program. false: it is none that can come here, and nothing after it can be trusted
static bool moSatir(const std::string& s, ULONGLONG simdi, long long saat) {
  if (!jsonDogru(s) || s[0] != '{') return false;
  std::map<std::string, std::string> d = jsonAlanlar(s);
  if (d.count("bitti")) {
    const std::string n = jsonCoz(d["bitti"]);
    const int neden = n == "bos" ? MO_BOS : n == "sure" ? MO_SURE : n == "istek" ? MO_ISTEK : n == "saat" ? MO_SAAT : n == "ag" ? MO_AG : 0;
    if (!neden || !moHazir) return false;
    moKapat(neden, "", true);
    return true;
  }
  const bool tamam = d["tamam"] == "true";
  if (!moHazir) { // the first answer
    if (d["tamam"] == "false") {
      moKapat(MO_ACILMADI, jsonCoz(d["hata"]));
      return true;
    }
    moAdres = jsonCoz(d["adres"]);
    moKutu = jsonCoz(d["kutu"]);
    moBiter = jsonTam(d["biter"]);
    moBosluk = jsonTam(d["bosluk"]);
    moEnCok = jsonAdet(d["enCok"]);
    if (!tamam || !moTamAdres(moAdres) || (moKutu != "yeni" && moKutu != "eski" && moKutu != "yok") || moBiter <= saat || moBiter - saat > 3660000 || moBosluk <= 0 || moEnCok <= 0) return false;
    moHazir = true;
    moSon = moKullanim = simdi;
    kayit("mesaj oturumu acildi");
    MoHaber h;
    h.olan = MO_ACIK;
    moSoyle(std::move(h));
    return !moVar() || moVer();
  }
  if (moIsler.empty() || !moIsler.front().verildi || !tamMi(d["to"]) || jsonTam(d["to"]) != moIsler.front().no) return false; // it does one at a time, in the order in which it was asked
  moSon = simdi;
  MoIs& i = moIsler.front();
  MoHaber h;
  h.no = i.no;
  bool son = true;
  if (i.tur == MO_BURADA) {
    if (!tamam) return false;
  } else if (d.count("hata")) {
    h.kod = jsonCoz(d["hata"]);
    if (!moKelime(h.kod) || i.gitti) return false;
    h.olan = i.tur == MO_OKU ? MO_OKUNAMADI : moKesin(h.kod) ? MO_GITMEDI : MO_BILINMEZ;
    gunluk("oturum: %d: %s", i.tur, h.kod.c_str());
  } else if (i.tur == MO_OKU) {
    i.gelen += s.size();
    if (d["mesajlar"].empty() || d["mesajlar"][0] != '[' || i.gelen > MO_OKUMA) return false;
    for (std::string& m : jsonDizi(d["mesajlar"])) {
      if (m[0] != '{') return false;
      i.h.mesaj.push_back(std::move(m));
    }
    if (d.count("gosterilmeyen"))
      for (const std::string& m : jsonDizi(d["gosterilmeyen"])) i.h.atlanan.push_back(jsonCoz(m));
    i.h.gidenEksik |= d["gidenEksik"] == "true";
    i.h.dahaVar |= d["dahaVar"] == "true";
    if (const int n = jsonAdet(d["enCok"])) moEnCok = n;
    if (const std::string k = jsonCoz(d["kutu"]); k == "yeni" || k == "eski" || k == "yok") moKutu = k;
    son = d["son"] == "true"; // without it a program that was stopped half way would look like a short list
    if (son) {
      h = std::move(i.h);
      h.no = i.no;
      h.olan = MO_OKUNDU;
    }
  } else if (!i.gitti) {
    h.zaman = jsonTam(d["zaman"]);
    if (!tamam || h.zaman <= 0) return false;
    h.olan = MO_GITTI;
    i.gitti = true;
    son = false;
  } else {
    if (d["kopya"] != "true" && d["kopya"] != "false") return false;
    h.olan = MO_KOPYA;
    if (d["kopya"] == "true") h.id = jsonCoz(d["id"]);
  }
  if (son) moIsler.pop_front(); // before the room hears it: it may ask for the next thing at once
  const int nesil = moNesil;
  if (h.olan) moSoyle(std::move(h));
  return nesil != moNesil || moVer();
}
static void moGeldi(int w, LPARAM no) { // WM_APP + 16
  std::string s;
  Silen sSil(s);
  {
    std::lock_guard<std::mutex> k(moPostaKilit);
    auto p = moPostasi.find(no);
    if (p == moPostasi.end()) return;
    s.swap(p->second);
    moPostasi.erase(p);
  }
  if (!moVar() || std::abs(w) != moNesil) return;
  if (w < 0) moKapat(moHazir ? MO_COKTU : MO_ACILMADI); // the pipe ended, and it had not said why
  else if (const int nesil = moNesil; !moSatir(s, GetTickCount64(), _time64(nullptr) * 1000) && nesil == moNesil) {
    kayit("mesaj oturumu: cuzdan programinin cevabi anlasilmadi");
    moKapat(moHazir ? MO_COKTU : MO_ACILMADI);
  }
}
static void moSaat(ULONGLONG simdi) { // every two seconds
  if (!moVar()) return;
  if (baskaYer(moYeri)) moKapat(MO_YER);
  else if (!moHazir && simdi - moSon > MO_ACILIS) moKapat(MO_ACILMADI, "surec");
  else if (moHazir && !moIsler.empty() && simdi - moSon > MO_SUSKUN) moKapat(MO_SUSTU);
}
static bool moAc(const std::string& parola, const KasaYeri& yer) { // false: the program could not be started; else the room hears what becomes of it
  moKapat(MO_ISTEK);
  std::string g = cuzdanGirdi({"msg-room"}, parola, "", yer);
  Silen gSil(g);
  g += "\n"; // room was kept for it
  HANDLE u[4] = {};
  PROCESS_INFORMATION pi{};
  HANDLE grup = CreateJobObjectW(nullptr, nullptr), bos = CreateFileW(L"NUL", GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
  JOBOBJECT_EXTENDED_LIMIT_INFORMATION sinir{};
  sinir.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
  bool oldu = grup && bos != INVALID_HANDLE_VALUE && SetInformationJobObject(grup, JobObjectExtendedLimitInformation, &sinir, sizeof sinir) &&
              CreatePipe(&u[0], &u[1], nullptr, (DWORD)(g.size() + 2 * MO_BORU)) && CreatePipe(&u[2], &u[3], nullptr, 65536) &&
              surecAc(jjnetKomutu(), true, u[0], u[3], bos, CREATE_SUSPENDED, pi);
  if (oldu) { // it belongs to the job before it has done anything: what it starts belongs to it too
    DWORD n = 0;
    oldu = AssignProcessToJobObject(grup, pi.hProcess) && WriteFile(u[1], g.data(), (DWORD)g.size(), &n, nullptr) && n == g.size() && ResumeThread(pi.hThread) != (DWORD)-1;
    if (!oldu) TerminateProcess(pi.hProcess, 998);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess); // it ends soon, and the second one goes on: the end is the end of the pipe
  }
  if (bos != INVALID_HANDLE_VALUE) CloseHandle(bos);
  for (int i : {0, 3})
    if (u[i]) CloseHandle(u[i]);
  if (!oldu) {
    kayit("mesaj oturumu acilamadi (hata %lu)", GetLastError());
    for (HANDLE h : {u[1], u[2], grup})
      if (h) CloseHandle(h);
    return false;
  }
  moYaz = u[1];
  moGrup = grup;
  moYeri = yer;
  moSon = GetTickCount64();
  const int nesil = ++moNesil;
  {
    std::lock_guard<std::mutex> k(moPostaKilit);
    moPostaNesil = nesil;
  }
  isci("mesaj oturumu", [nesil, cikti = u[2]] {
    std::string bir;
    Silen birSil(bir);
    char t[8192];
    DWORD n;
    bool uzun = false;
    while (!uzun && ReadFile(cikti, t, sizeof t, &n, nullptr) && n) {
      for (DWORD i = 0; i < n && !uzun; i++)
        if (t[i] == '\n') {
          moPosta(nesil, bir, false);
          bir.clear();
        } else if (bir.size() < MO_SATIR + 1024) bir += t[i];
        else uzun = true;
      SecureZeroMemory(t, n);
    }
    CloseHandle(cikti);
    std::string son;
    moPosta(nesil, son, true);
  });
  return true;
}
