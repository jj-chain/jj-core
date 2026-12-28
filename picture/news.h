// ---------------------------------------------------------------- notices of Windows
// Every notice of the program goes through haberVer: a message or mail, work that has ended behind another program, the swap desk, the first start. Windows is given one at a time,
// the next when that one is over; and a click is taken for the one that was given last. Not tried on Windows yet: whether an older one that is still to be seen in its list can be clicked. None says who wrote, an amount or a name: whoever stands beside the computer reads it too. Only the one about an open swap says an hour.
struct Haber {
  int oda = -1;  // the room that a click opens; -1: the window of the icon
  int kutu = 0;  // what it is about: HB_MESAJ, HB_MAIL, HB_SONUC, HB_SORU, HB_TAKAS; 0: it is not taken back
  std::wstring ust, yazi;
  int deneme = 0;       // so often Windows has ended it before anybody saw it
  ULONGLONG sonra = 0;  // such a one is owed: it is given again from then on. 0: only when the user is back at this program
  bool bekledi = false; // it could not be given at once: before it is given, it is looked where it belongs now
};
static std::vector<Haber> haberSira; // these wait
static Haber haberBu;                // Windows has this one
static bool haberVar = false, haberVerildi = false, haberGoruldu = false; // haberBu can still be clicked · it is not over yet · Windows has shown it
static ULONGLONG haberAn = 0, kutuDendi[2] = {0, 0}; // when it was given to Windows · when that a message (0) or a mail (1) has come was last said
static int haberDurur = 0;      // the window or the menu of the icon is open: none is given
static bool haberSimge = false; // the icon was taken away for a notice that stayed (haberKaldir): put back until Windows takes it
static int haberCekilen = 0;    // of these rooms (a bit for each) the notice about a result was taken back for that: the row has said it
static int kutuBorc = 0;                             // 1 a message, 2 a mail came within that time: said when it has passed, if it is not read by then
static const ULONGLONG KUTU_ARA = 600000;            // the same is not said again before the box was read or this time has passed: anybody can write to an address
static NOTIFYICONDATAW haberSon{}; // what Windows was given last
static std::mutex haberKilit;
static std::vector<Haber> haberGelen; // from other threads
static bool denemeHaberOnde = false;                       // check build: its rooms are never really in front
static void haberDoldur(NOTIFYICONDATAW& t, const std::wstring& ust, const std::wstring& y) {
  t = tepsi;
  t.uFlags = NIF_INFO;
  wcsncpy_s(t.szInfoTitle, ust.c_str(), _TRUNCATE);
  wcsncpy_s(t.szInfo, y.c_str(), _TRUNCATE); // empty: the notice is taken back
  t.dwInfoFlags = NIIF_USER;
}
static bool haberGonder(const std::wstring& ust, const std::wstring& y) {
  haberDoldur(haberSon, ust, y);
  if (!tepsiVar) return false; // haberBak puts it there
  static bool once = true;
  const bool oldu = tepsiGonder(NIM_MODIFY, &haberSon);
  if (!oldu && once) kayit(D("bildirim verilemedi (hata %lu)"), GetLastError()); // tried again every five seconds, said once
  once = oldu;
  return oldu;
}
static bool odaOnde();
static void kutuKart(int& ne);
static int haberBakis = 0;         // 1: looked for on the screen, for it was taken back · 2: it stood there all the same, and the icon was put there anew
static bool haberBakildi = false;  // it was looked at least once: a busy thread must not let the time pass unseen
static ULONGLONG haberCekAn = 0;   // since when
static UINT_PTR haberSaat = 0;     // the timer that looks
static std::vector<Haber> haberBorc;                      // Windows has ended these before anybody saw them
static ULONGLONG haberAra[3] = {30000, 120000, 600000};   // so long after each of the first three times it is given again
static ULONGLONG haberGosterAn = 0;                       // when Windows said that it shows this one
static bool haberEkranda = false, haberBaskasi = false;   // this one was on the screen · another one stood there as it was given, and has not gone yet
static UINT_PTR haberGoz = 0;                             // the timer that looks for it
static bool haberOnBak = true; // THROWAWAY: false: what fills the screen is not looked at before
static void haberIleri();
static void ispatOl(const char* bicim, long long a = 0, long long b = 0);
static void haberSor() { // soon, and once: a timer that lives only as long as one waits for the screen
  static UINT_PTR saat = 0;
  if (!saat) saat = SetTimer(nullptr, 0, 250, [](HWND, UINT, UINT_PTR no, DWORD) {
    KillTimer(nullptr, no);
    saat = 0;
    haberIleri();
  });
}
// The window in front has no frame and covers the whole monitor on which it is: a film, a game, a presentation. A maximised window has a frame and leaves the taskbar free, or it has at least the frame. The desktop itself does not count, nor a window of this program
static bool onDoldurur() {
  const HWND h = GetForegroundWindow();
  DWORD kim = 0;
  if (!h || !IsWindowVisible(h) || IsIconic(h) || !GetWindowThreadProcessId(h, &kim) || kim == GetCurrentProcessId()) return false;
  const LONG_PTR bicim = GetWindowLongPtrW(h, GWL_STYLE);
  if ((bicim & WS_CAPTION) == WS_CAPTION || (bicim & WS_THICKFRAME)) return false;
  wchar_t ad[32] = L"";
  GetClassNameW(h, ad, 32);
  if (h == GetShellWindow() || !wcscmp(ad, L"Progman") || !wcscmp(ad, L"WorkerW")) return false;
  RECT r;
  MONITORINFO m{sizeof m};
  return GetWindowRect(h, &r) && GetMonitorInfoW(MonitorFromWindow(h, MONITOR_DEFAULTTONEAREST), &m) && r.left <= m.rcMonitor.left && r.top <= m.rcMonitor.top && r.right >= m.rcMonitor.right && r.bottom >= m.rcMonitor.bottom;
}
// What Windows says of notices: https://learn.microsoft.com/en-us/windows/win32/api/shellapi/ne-shellapi-query_user_notification_state. On a new computer it says QUNS_QUIET_TIME for an hour, also while a window fills the screen; so it is only one reason more to wait
static int windowsDurum() {
  QUERY_USER_NOTIFICATION_STATE d{};
  return SUCCEEDED(SHQueryUserNotificationState(&d)) ? (int)d : 0;
}
static bool ekranDolu() { // Windows shows no notice now: it ends one after some tens of milliseconds, and says that it was shown. So it waits
  if (denemeKay) return false;
  bool dolu = sahne && (!odaHazir || odaOnde()); // the room fills the screen, also while it comes and goes. Behind another program it does not
  if (!dolu && haberOnBak) {
    const int d = windowsDurum();
    dolu = d == QUNS_NOT_PRESENT || d == QUNS_BUSY || d == QUNS_RUNNING_D3D_FULL_SCREEN || d == QUNS_PRESENTATION_MODE || onDoldurur();
  }
  if (dolu) haberSor();
  return dolu;
}
static void haberSirayaKoy(Haber h) { // an owed one waits for the screen again
  h.sonra = 0;
  h.bekledi = true;
  const bool para = h.kutu & (HB_SORU | HB_TAKAS);
  haberSira.insert(para ? std::find_if_not(haberSira.begin(), haberSira.end(), [](const Haber& s) { return s.kutu & (HB_SORU | HB_TAKAS); }) : haberSira.end(), h);
}
static void haberBorcBak(ULONGLONG simdi, bool dondu = false) {
  for (size_t n = 0; n < haberBorc.size();) {
    if (!dondu && (!haberBorc[n].sonra || simdi < haberBorc[n].sonra)) n++;
    else {
      haberSirayaKoy(haberBorc[n]);
      haberBorc.erase(haberBorc.begin() + n);
    }
  }
}
static void haberDondu() { haberBorcBak(0, true); } // what is owed is given again: not at once, for what was just opened can take it back (haberBak)
static void haberGorulmedi() { // Windows has ended it and nobody saw it. It stays in the list of Windows until it is given again
  Haber h = haberBu;
  haberVar = haberVerildi = false;
  h.sonra = h.deneme < 3 ? GetTickCount64() + haberAra[h.deneme] : 0;
  h.deneme = std::min(h.deneme + 1, 4);
  haberBorc.push_back(h);
  ispatOl("borc: deneme %lld, sonraki %lld ms sonra", h.deneme, h.sonra ? (long long)(h.sonra - GetTickCount64()) : -1);
  haberSor(); // not at once: Windows says it twice
}
static bool bildirimVar();
static void haberGozle() { // for half a second after Windows has said that it shows it: is it on the screen
  haberEkranda = false;
  haberGosterAn = GetTickCount64();
  if (!haberGoz) haberGoz = SetTimer(nullptr, 0, 15, [](HWND, UINT, UINT_PTR no, DWORD) {
    const bool var = bildirimVar();
    if (!var) haberBaskasi = false;
    else if (!haberBaskasi) haberEkranda = true;
    if (haberVerildi && !haberEkranda && GetTickCount64() - haberGosterAn < 500) return;
    KillTimer(nullptr, no);
    haberGoz = 0;
  });
}
static void haberIleri() { // the next one, if none is on the screen
  if (haberDurur || haberVerildi) return;
  while (!haberSira.empty() && haberSira[0].bekledi && (haberSira[0].kutu & (HB_MESAJ | HB_MAIL)) && odaOnde()) { // a room is in front by now: a message or a mail is said there, as if it had just come. Its own room needs nothing more
    int ne = haberSira[0].kutu;
    haberSira.erase(haberSira.begin());
    kutuKart(ne);
  }
  // of a purchase that was cut off: not on the way into the room that lists it, which takes it back once it stands there. And one that waited or was taken back does not come up over a window of this
  // program: a menu takes it back, and what was chosen in the menu can be that window. It has time until the window is closed
  const bool yolda = ozPencere && ozRenk == 3 && !odaSonuyor && (!odaHazir || odaOnde()), acik = pencereAcik();
  auto durur = [&](const Haber& h) { return (h.kutu & HB_YARIM) && (yolda || (h.bekledi && acik)); };
  std::stable_partition(haberSira.begin(), haberSira.end(), [&](const Haber& h) { return !durur(h); }); // it holds up no other one
  if (!haberSira.empty() && durur(haberSira[0])) return;
  if (haberSira.empty() || ekranDolu()) return;
  haberBaskasi = !denemeKay && bildirimVar();
  if (haberSira[0].deneme) haberGonder(L"", L""); // the time before goes out of the list of Windows
  if (!haberGonder(haberSira[0].ust, haberSira[0].yazi)) return; // not taken (the taskbar is gone): it waits for haberBak or tepsiKoy
  haberBu = haberSira[0];
  if (haberBu.kutu & HB_YARIM) haberBu.bekledi = true; // if it is ever given again
  haberSira.erase(haberSira.begin());
  haberAn = GetTickCount64();
  haberGoruldu = false;
  // haberBakis stays: accepted is not shown, and until then the one before it can be what stands there (haberTiklandi, haberKaldir). Which of two Windows shows it does not say: the next to come is taken for this one
  haberVar = haberVerildi = true;
  ispatOl("verildi: deneme %lld, durum %lld", haberBu.deneme, windowsDurum());
}
static bool takasMi(const Haber& h) { return h.kutu & (HB_SORU | HB_TAKAS); }
static bool birKezMi(const Haber& h) { return takasMi(h) || (h.kutu & HB_YARIM); } // said only once, and money waits for its user: a deposit is locked in a purchase that was cut off too
static void haberYeniden() { // the icon was put there again: what stood on the screen is gone with the old one, and what Windows still held back too. One that nobody has seen is given again; of the others only one that is said only once
  if (haberVar && (!haberGoruldu || (haberVerildi && birKezMi(haberBu)))) {
    haberSira.insert(haberSira.begin(), haberBu);
    haberVar = false;
  }
  haberVerildi = false;
  haberIleri();
}
static void haberBak(ULONGLONG simdi) { // Windows does not always say that a notice is over, and in its quiet time it does not show one: that must not hold up the others
  if (haberVerildi && simdi - haberAn >= (!haberGoruldu ? 20000u : !haberSira.empty() && takasMi(haberSira[0]) ? 30000u : 300000u)) haberVerildi = false;
  int ne = 0;
  for (int n = 0; n < 2; n++)
    if (kutuBorc & (1 << n) && simdi - kutuDendi[n] >= KUTU_ARA) ne |= 1 << n;
  if (ne) kutuHaber(ne);
  haberBorcBak(simdi);
  if (!tepsiVar && (haberSimge || !haberSira.empty()) && calisiyor) tepsiKoy();
  haberIleri();
}
static bool haberDuruyor(int kutu, int oda) { // one of these waits, or was given and can still be clicked
  auto bu = [&](const Haber& h) { return (h.kutu & kutu) && h.oda == oda; };
  return (haberVar && bu(haberBu)) || std::any_of(haberSira.begin(), haberSira.end(), bu) || std::any_of(haberBorc.begin(), haberBorc.end(), bu) || (kutu & HB_SONUC && oda >= 0 && haberCekilen & 1 << oda);
}
// Windows shows a notice for as long as nobody moves the mouse, and it lies over the lowest rows of the icon's window and menu. So ours goes when one of them opens, and none comes until it is closed.
// Nothing is lost: the row of a room says what is new there, and a result itself waits on. Not haberGeri: nothing was read. When nothing of ours is out, Windows is told nothing
static bool haberGec = false;    // Windows has not shown it yet: taken back before that it stayed for good on Windows 10. So it goes when it is shown, or with the closing
static void haberKaldir(ULONGLONG simdi);
static void haberBosalt() {
  haberGec = false;
  haberBakildi = false;
  haberBakis = 1; // whatever it was taken back for: one that stays lies over everything that opens later, and over the next program
  haberCekAn = GetTickCount64();
  if (!haberSaat) haberSaat = SetTimer(nullptr, 0, 20, [](HWND, UINT, UINT_PTR no, DWORD) { // it goes on in the loop of a menu too
    haberKaldir(GetTickCount64());
    if (haberBakis) return;
    KillTimer(nullptr, no);
    haberSaat = 0;
  });
  const bool oldu = haberGonder(L"", L"");
  kayit("bildirim geri alindi: %d ms sonra, Windows gostermisti %d, kabul %d", (int)(GetTickCount64() - haberAn), (int)haberGoruldu, (int)oldu);
}
static bool bildirimVar();
static bool haberBitmis() { return haberGoruldu && !haberVerildi && !bildirimVar(); } // it was shown and has left the screen, perhaps long ago: one that comes up from now on is somebody else's. If somebody else's stands there at this moment, it is taken for ours, and the icon is put there anew once for nothing: that Windows 10 calls one of ours over is no proof that it left the screen
static void haberCek(bool resimde) { // resimde: the menu on the picture. Whoever opens the icon's own window or menu has found what the notice of the first start is about
  haberDurur++;
  auto ilk = [](const Haber& h) { return !h.kutu && h.oda < 0; };
  if (!resimde) haberSira.erase(std::remove_if(haberSira.begin(), haberSira.end(), ilk), haberSira.end());
  if (!haberVar) return;
  const Haber h = haberBu;
  if (birKezMi(h) && haberBitmis()) return; // it stays in the list of Windows, where a click still leads to what it is about
  if (birKezMi(h) || (resimde && haberVerildi && ilk(h))) haberSira.insert(haberSira.begin(), h); // said only once: given again after that, if it still holds (haberGeri)
  if (h.kutu & HB_SONUC) haberCekilen |= 1 << h.oda;
  const bool bitmis = haberBitmis();
  haberVar = haberVerildi = false;
  haberGec = !haberGoruldu;
  if (bitmis) haberGonder(L"", L"");
  else if (!haberGec) haberBosalt();
}
static void haberSal() {
  if (--haberDurur) return;
  if (haberGec) haberBosalt();
  haberDondu();
} // the next one comes with haberBak: what was just chosen may take it back
static void haberKapan() { // the program closes: its last words stand in a box, and no notice comes up beside it
  haberDurur++;
  haberSira.clear();
  haberBorc.clear();
}
#ifdef JJ_DENETIM
static void (*denemeUyu)() = nullptr; // check build: what happens on the screen meanwhile
#endif
// Every window of this program that is to be seen, and that is not the picture's own: a room, the desk, a panel, the curtain. Not ShowWindow: the room below would become the active one, which takes
// notices back (ozIslem). They are told nothing by this
static void pencereOrt(bool ort) {
  using Koy = HRESULT(WINAPI*)(HWND, DWORD, LPCVOID, DWORD);
  static const HMODULE dwm = LoadLibraryExW(L"dwmapi.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
  static const Koy koy = dwm ? (Koy)(void*)GetProcAddress(dwm, "DwmSetWindowAttribute") : nullptr;
  if (koy) EnumThreadWindows(GetCurrentThreadId(), [](HWND h, LPARAM l) -> BOOL {
    const BOOL evet = (BOOL)l;
    if (IsWindowVisible(h)) koy(h, 13 /* DWMWA_CLOAK */, &evet, sizeof evet);
    return TRUE;
  }, ort);
}
// The icon goes, and the program with it. On Server 2025 a notice that stands there when its icon goes stays, and no later program can take it away: so it is taken back first, and it is waited for
// that it has gone. One taken back before it is on the screen comes up after that: up to a second after it was given it is waited for. A notice that stands there can be another one, so Windows has to have said that it shows ours too. On Server 2022 it can stay until the icon goes, so not for long
static void haberGider() {
  auto uyu = [] {
#ifdef JJ_DENETIM
    if (denemeUyu) return denemeUyu();
#endif
    Sleep(10);
  };
  if (!tepsiVar) return;
  if (haberVar || haberGec || haberBakis) {
    if (GetTickCount64() - haberAn < 1000 || bildirimVar()) pencereOrt(true); // it is waited for, and they would take no click meanwhile
    bool dedi = haberGoruldu;
    auto ekranda = [&] {
      MSG m;
      while (PeekMessageW(&m, ana, WM_APP + 7, WM_APP + 7, PM_REMOVE)) dedi |= LOWORD(m.lParam) == NIN_BALLOONSHOW;
      return dedi && bildirimVar();
    };
    while (GetTickCount64() - haberAn < 1000 && !ekranda()) uyu();
    const bool vardi = bildirimVar();
    haberGonder(L"", L"");
    for (int n = 0; n < 30 && bildirimVar(); n++) uyu();
    if (vardi) kayit("kapanirken bildirim geri alindi: ekranda %d", (int)bildirimVar());
    haberVar = haberVerildi = haberGec = false;
    haberBakis = 0;
  }
  tepsiGonder(NIM_DELETE, &tepsi);
  tepsiVar = false;
}
static void haberKoy(const Haber& h) {
  auto ayni = [&](const Haber& o) { return o.kutu == h.kutu && o.oda == h.oda && o.ust == h.ust && o.yazi == h.yazi; };
  if (takasMi(h) && ((haberVerildi && haberVar && ayni(haberBu)) || std::any_of(haberSira.begin(), haberSira.end(), ayni))) return; // two swaps ask: one sentence, not the same one twice in a row
  haberBorc.erase(std::remove_if(haberBorc.begin(), haberBorc.end(), [&](const Haber& o) { return ayni(o) || (o.kutu & 3 && (o.kutu & h.kutu) == o.kutu); }), haberBorc.end()); // the new one says it, and has its own times
  haberSira.insert(takasMi(h) ? std::find_if_not(haberSira.begin(), haberSira.end(), takasMi) : haberSira.end(), h); // money that waits for its user comes before a message of a stranger
  haberIleri();
  for (Haber& s : haberSira) s.bekledi = true;
  static UINT_PTR saat = 0; // a timer of its own: nobody else has to know about it
  if (!saat) saat = SetTimer(nullptr, 0, 5000, [](HWND, UINT, UINT_PTR, DWORD) { haberBak(GetTickCount64()); });
}
static void haberVer(int oda, const wchar_t* ust, const std::wstring& y, int kutu) { // from any thread
  Haber h;
  h.oda = oda;
  h.kutu = kutu;
  h.ust = ust;
  h.yazi = y;
  if (GetCurrentThreadId() == anaIs) return haberKoy(h);
  std::lock_guard<std::mutex> k(haberKilit);
  haberGelen.push_back(h);
  PostMessageW(ana, WM_APP + 14, 0, 0);
}
static void haberGeldi() { // WM_APP + 14
  std::vector<Haber> l;
  {
    std::lock_guard<std::mutex> k(haberKilit);
    l.swap(haberGelen);
  }
  for (const Haber& h : l) haberKoy(h);
}
// The texts: the title is JJ, and below it stands one short sentence that says what has happened. No second one, and nothing about what to do or to click
static const wchar_t* kutuYazi(int ne) { return ne == 3 ? D(L"Yeni mesaj ve mail var.") : ne == 1 ? D(L"Yeni mesaj var.") : D(L"Yeni mail var."); }
// THROWAWAY: the trial writes "<number> <kind> <window> <ms> <look> <short>." into a file. ms < 0: a notice at once, while that window is there; otherwise so many ms after it has gone. look 0: what fills the screen is not
// looked at before; short 1: three seconds between the tries. kind -1: the round is over
static struct {
  int no = 0, kutu = 0, ms = 0, durum = -1;
  bool ver = false, ekran = false, perde = false;
  HWND dolduran = nullptr;
  ULONGLONG bas = 0, gitti = 0;
} isp;
static void ispatOl(const char* bicim, long long a, long long b) {
  if (!isp.no) return;
  char y[200], z[260];
  snprintf(y, sizeof y, bicim, a, b);
  snprintf(z, sizeof z, "ispat: %d +%lld %s", isp.no, (long long)(GetTickCount64() - isp.bas), y);
  kayit("%s", z);
}
static void ispatBak() {
  const ULONGLONG s = GetTickCount64();
  static ULONGLONG son = 0;
  if (s - son >= 100) {
    son = s;
    wchar_t y[MAX_PATH];
    char c[80] = "";
    if (FILE* f = GetTempPathW(MAX_PATH, y) ? _wfopen((std::wstring(y) + L"jj-proof-owed").c_str(), L"rb") : nullptr) {
      fread(c, 1, 79, f);
      fclose(f);
    }
    int no = 0, kutu = 0, ms = 0, bak = 0, kisa = 0;
    long long pencere = 0;
    if (sscanf_s(c, "%d %d %lld %d %d %d.", &no, &kutu, &pencere, &ms, &bak, &kisa) == 6 && strchr(c, '.') && (kutu < 0 ? no == isp.no && isp.kutu >= 0 : no > isp.no)) {
      if (kutu < 0) {
        ispatOl("bitti: sirada %lld, borcta %lld", (long long)haberSira.size(), (long long)haberBorc.size());
        isp.kutu = -1;
        haberGeri(HB_SORU | HB_TAKAS);
      } else {
        isp = {};
        isp.no = no, isp.kutu = kutu, isp.ms = ms, isp.dolduran = (HWND)(intptr_t)pencere, isp.bas = s, isp.ver = true;
        haberOnBak = bak != 0;
        for (int n = 0; n < 3; n++) haberAra[n] = kisa ? 3000 : n ? n == 1 ? 120000 : 600000 : 30000;
        ispatOl("basladi");
      }
    }
  }
  if (!isp.no || isp.kutu < 0) return;
  if (const int d = windowsDurum(); d != isp.durum) ispatOl("durum %lld", isp.durum = d);
  if (const bool p = sahne != nullptr; p != isp.perde) ispatOl("perde %lld", isp.perde = p);
  if (!isp.gitti && isp.dolduran && !(IsWindow(isp.dolduran) && IsWindowVisible(isp.dolduran))) {
    isp.gitti = s;
    ispatOl("pencere gitti");
  }
  if (const bool v = bildirimVar(); v != isp.ekran) ispatOl("ekran %lld", isp.ekran = v);
  if (isp.ver && (isp.ms < 0 || (isp.gitti && s - isp.gitti >= (ULONGLONG)isp.ms))) {
    isp.ver = false;
    ispatOl("istendi: oda onde %lld, on doldurur %lld", odaOnde(), onDoldurur());
    haberVer(-1, L"JJ", L"Quokka " + std::to_wstring(isp.no), isp.kutu);
  }
  const size_t borc = haberBorc.size();
  haberBorcBak(s); // haberBak does it every five seconds
  if (borc != haberBorc.size()) haberIleri();
}
static void ispatBasla() { SetTimer(nullptr, 0, 15, [](HWND, UINT, UINT_PTR, DWORD) { ispatBak(); }); }
static void ilkAcilisHaberi() { // once, at the very first start. An icon that Windows does not take yet does not matter: the notice waits for it (haberBak)
  if (!ilkAcilis) return;
  ilkAcilis = false;
  ayarYaz(); // first: what cannot be written down would be said at every start
  if (GetFileAttributesW(ayarYolu().c_str()) == INVALID_FILE_ATTRIBUTES) return;
  gunluk("ilk haber");
  haberVer(-1, L"JJ", D(L"Ayarlar saatin yanındaki simgede."));
}
static void takasAc();
static HWND takasPencere = nullptr; // the window of the swap desk
static DWORD denemeBiz = 0; // check build: as if this program were another one
static bool soruOnde(HWND h) { // the window that has the keys keeps them when a room arrives: a question of this program, or its swap desk, where the question before closing can stand and a password is typed
  DWORD kim = 0;
  if (!h || !GetWindowThreadProcessId(h, &kim) || kim != (denemeBiz ? denemeBiz : GetCurrentProcessId())) return false; // the class of a dialog is the same in every program
  return h == takasPencere || soruMu(h);
}
static bool takasOnde();
static bool haberGeri(int kutu, int oda) { // true: there was one. It was read, or belongs to another wallet: its notice goes. oda: only a notice for this room; -1: any
  for (int n = 0; n < 2; n++)
    if (kutu & (1 << n)) kutuDendi[n] = 0;
  kutuBorc &= ~kutu;
  if (kutu & HB_SONUC) haberCekilen &= oda < 0 ? 0 : ~(1 << oda);
  bool vardi = false;
  auto bitti = [&](Haber& h) {
    if (!(h.kutu & kutu) || (oda >= 0 && h.oda != oda)) return false;
    vardi = true;
    h.kutu &= ~kutu;
    if (h.kutu & 3) { // a message and a mail, one of them read: the other is left
      h.oda = h.kutu;
      h.yazi = kutuYazi(h.kutu);
    }
    return !h.kutu;
  };
  haberSira.erase(std::remove_if(haberSira.begin(), haberSira.end(), bitti), haberSira.end());
  const size_t borc = haberBorc.size();
  haberBorc.erase(std::remove_if(haberBorc.begin(), haberBorc.end(), bitti), haberBorc.end());
  if (borc != haberBorc.size() && !haberVar) haberGonder(L"", L""); // out of the list of Windows
  if (haberVar && bitti(haberBu)) {
    const bool bitmis = haberBitmis();
    haberVar = haberVerildi = false;
    if (bitmis) haberGonder(L"", L""); // out of the list of Windows, and nothing to look for
    else haberBosalt();
  }
  if (kutu & (HB_SORU | HB_TAKAS)) { // and what another thread has just said
    std::lock_guard<std::mutex> k(haberKilit);
    haberGelen.erase(std::remove_if(haberGelen.begin(), haberGelen.end(), [&](const Haber& h) { return takasMi(h) && !(h.kutu & ~kutu); }), haberGelen.end());
  }
  haberIleri();
  return vardi;
}
static bool kutuOnde(int n) {
  if (!ozPencere || ozRenk != n + 1) return false;
  if (denemeKay) return denemeHaberOnde;
  const HWND on = GetForegroundWindow();
  return on && GetAncestor(on, GA_ROOTOWNER) == GetAncestor(ozPencere, GA_ROOTOWNER);
}
static void kutuHaber(int ne) { // thread of the windows (WM_APP + 12)
  const ULONGLONG simdi = GetTickCount64();
  if (!haberAcik) ne = 0;
  for (int n = 0; n < 2; n++) {
    const int bit = 1 << n;
    if (!(ne & bit)) continue;
    const bool erken = kutuDendi[n] && simdi - kutuDendi[n] < KUTU_ARA, soyle = yeniKutu[n] && !kutuOnde(n);
    kutuBorc = soyle && erken ? kutuBorc | bit : kutuBorc & ~bit;
    if (!soyle || erken || std::any_of(haberSira.begin(), haberSira.end(), [&](const Haber& h) { return h.kutu & bit; })) ne &= ~bit; // or one that says it still waits
  }
  if (!(ne & 3)) return;
  for (int n = 0; n < 2; n++)
    if (ne & (1 << n)) kutuDendi[n] = simdi;
  kutuKart(ne); // in the room that is in front
  if (!(ne & 3)) return;
  gunluk("haber: %d", ne & 3);
  haberVer(ne & 1 ? 1 : 2, L"JJ", kutuYazi(ne & 3), ne & 3);
}
// A piece of work has ended and nobody looks at its room: that there is something to see, and where; not what it was, nor how it ended
static std::wstring isHaberYazi(int renk) { return yerKoy(D(L"Cüzdandan haber var: {1} odası."), OZELLIK[renk].baslik); }
static void isHaberVer(int renk) {
  gunluk("is haberi: %d", renk);
  haberGeri(HB_SONUC, renk); // one for each room
  haberVer(renk, L"JJ", isHaberYazi(renk), HB_SONUC);
}
static void isHaberi(int renk) {
  if (odaAciliyor) { // a room is just being entered: it says it (WM_APP + 2)
    odaHaberBekler = true;
    return;
  }
  isHaberVer(renk);
}
static bool odaYazili() { // a text or a password that is lost with the room
  for (HWND a : {ozAlan[0], ozAlan[1], ozAlan[2], ozParola})
    if (a && GetWindowTextLengthW(a) && !(a == ozAlan[0] && konusmaAdresi())) return true;
  return ozRenk == 1 && formYazili(-1);
}
static bool odaMesgul() { return beklenen > 0 || !IsWindowEnabled(ozPencere) || (odaGorulmedi && !odaDurumYazi.empty()); } // work, a question, a result nobody has seen
static bool odaDolu() { // something would be lost if another room took its place
  return ozPencere && !odaSonuyor && (odaMesgul() || odaYazili());
}
static HWND odaUstu() { // the window that takes the keys: the question that stands open over the room, or the room
  HWND on = ozPencere;
  if (!IsWindowEnabled(ozPencere))
    EnumThreadWindows(GetCurrentThreadId(), [](HWND h, LPARAM l) -> BOOL {
      if (GetWindow(h, GW_OWNER) != ozPencere || !IsWindowVisible(h) || !IsWindowEnabled(h)) return TRUE;
      *(HWND*)l = h;
      return FALSE;
    }, (LPARAM)&on);
  return on;
}
static int denemeOne = 0; // check build: how often the room was to come to the front
static void odaOne() {
  denemeOne += denemeKay != 0;
  if (!denemeKay && IsWindowVisible(ozPencere)) SetForegroundWindow(odaUstu());
}
static void odaGecOne() { // chosen outside of the room, maybe while another program was in front
  if (!denemeKay && sahne) SetForegroundWindow(akisVar() ? ozPencere : sahne); // opened anew (odaGec): it comes to the front by itself when it is there
}
static void odaSec(int renk) { // a room was chosen from the icon or in the picture. The one that is open only comes forward; from it the view goes over to the other one
  if (ozPencere && !odaSonuyor && (ozRenk == renk || (odaYazili() && odaSecilen != renk && odaHazir && odaYaziBitti && !gecOlur(false)))) { // from room to room the text waits; only where that way is closed is it lost
    if (ozRenk != renk) {
      odaSecilen = renk;
      odaYenile();
    }
    return odaOne();
  }
  if (odaGec(renk)) return odaGecOne();
  ozellikAc(renk);
}
static void haberAc(const Haber& h) {
  const bool masa = h.oda < 0; // the swap desk
  if (beklenen > 0 && (masa ? !takasOnde() : !ozPencere || odaSonuyor)) { // no room and no desk opens while a job is waited for (menuYap): this one after it. What is open says it itself, below
    static std::vector<Haber> sonra; // the last click on a room counts, and the desk beside it
    static UINT_PTR saat = 0;
    sonra.erase(std::remove_if(sonra.begin(), sonra.end(), [&](const Haber& s) { return (s.oda < 0) == masa; }), sonra.end());
    sonra.push_back(h);
    if (!saat)
      saat = SetTimer(nullptr, 0, 200, [](HWND, UINT, UINT_PTR no, DWORD) {
        if (beklenen > 0) return;
        KillTimer(nullptr, no);
        saat = 0;
        std::vector<Haber> l;
        l.swap(sonra);
        for (const Haber& s : l) haberAc(s);
      });
    return;
  }
  if (masa) {
    if (!denemeKay) SetForegroundWindow(ana); // while the click counts
    takasAc();
    return;
  }
  const bool burasi = ozPencere && !odaSonuyor && ozRenk == h.oda, baskaHesap = burasi && (h.kutu & 3) && hesapNo(); // the boxes of the first account are the ones that are counted
  if (ozPencere && !burasi && gecOlur(false) && !(odaGorulmedi && !odaDurumYazi.empty())) { // what is written here waits
    odaKutuIste = h.kutu & 3 ? h.oda : -1;
    if (odaGec(h.oda, h.kutu & 3)) odaGecOne();
    return;
  }
  if (odaDolu() || (burasi && !baskaHesap)) { // what is written there stays
    if (!burasi) odaBaska |= 1 << h.oda;
    else if ((h.kutu & 3) && !baskaHesap && !(h.oda == 1 ? odaMesgul() || GetWindowTextLengthW(ozParola) : odaDolu())) odaKutuBasa();
    if ((h.kutu & 3) && hesapNo()) odaAnaKutu = true;
    if (!burasi || baskaHesap) odaYenile();
    return odaOne();
  }
  if (h.kutu & 3) {
    if (ozHesap) SetWindowTextW(ozHesap, L"0");
    seciliHesap = 0;
    odaKutuIste = h.oda;
  }
  if (!denemeKay) SetForegroundWindow(ana); // now, while the click counts: after the passage Windows may refuse it
  ozellikAc(h.oda);
  if (!denemeKay && sahne) SetForegroundWindow(sahne);
}
static bool haberTiklandi(UINT ne) {
  if (ne >= WM_USER) ispatOl("ileti 0x%llx", ne);
  // true: a room or the swap desk was opened or brought to the front. Any other notice opens the window of the icon
  if (ne == NIN_BALLOONSHOW || ne == NIN_BALLOONHIDE || ne == NIN_BALLOONTIMEOUT) kayit("bildirim: Windows dedi %d, %d ms sonra", (int)(ne - NIN_BALLOONSHOW), (int)(GetTickCount64() - haberAn)); // 0 shown, 1 gone, 2 its time was over
  if (ne == NIN_BALLOONSHOW) {
    haberGoruldu = true;
    if (haberVar) haberGozle();
    if (!haberVar) haberBosalt(); // it comes up only now, however long ago it was taken back. The empty one is not said to be shown, so this does not go in a circle
    else haberBakis = 0;          // what stands there from now on is this one
  }
  if ((ne == NIN_BALLOONTIMEOUT || ne == NIN_BALLOONHIDE) && haberGoruldu) { // one that was not shown yet is not over: this is said about the one before it
    if (haberVar && haberVerildi && !denemeKay && !haberEkranda && GetTickCount64() - haberGosterAn < 500) {
      haberGorulmedi();
      return false;
    }
    haberVerildi = false;
    haberIleri();
  }
  if (ne != NIN_BALLOONUSERCLICK) return false;
  const Sayan secim(secimSuruyor);
  const Haber h = haberVar ? haberBu : Haber{};
  haberVar = haberVerildi = false; // one that was clicked is not looked for: Windows takes it away itself
  if (h.oda >= 0 || takasMi(h)) haberAc(h);
  haberIleri();
  return h.oda >= 0 || takasMi(h);
}
