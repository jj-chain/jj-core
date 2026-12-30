// ---------------------------------------------------------------- notices of Windows
// Every notice of the program goes through haberVer: a message or mail, work that has ended behind another program, the swap desk, the first start. Windows is given one at a time,
// the next when that one is over; and a click is taken for the one that stands there. One in the list of Windows opens its room if only one can be meant, otherwise the window of the icon (haberTiklandi). Not tried on Windows yet: whether an older one that is still to be seen in its list can be clicked. None says who wrote, an amount or a name: whoever stands beside the computer reads it too. Only the one about an open swap says an hour.
struct Haber {
  int oda = -1;  // the room that a click opens; -1: the window of the icon
  int kutu = 0;  // what it is about: HB_MESAJ, HB_MAIL, HB_SONUC, HB_SORU, HB_TAKAS, HB_YARIM, HB_UYARI; 0: it is not taken back
  std::wstring ust, yazi;
  int kopya = 0;       // so many of its earlier tries can stand in the list of Windows: each is taken out before the next, but on Server 2022 that failed in 2 of 7 rounds
  int kez = 0, deneme = 0; // so often Windows has ended it before anybody saw it · of these tries, those that the clock made
  ULONGLONG sonra = 0;  // such a one is owed: it is given again from then on. 0: only when the user is back at this program
  bool bekledi = false; // it could not be given at once: before it is given, it is looked where it belongs now
  bool menude = false;  // it waited behind a menu, or was taken back for one
  ULONGLONG tutAn = 0;  // since when it is held back for what Windows says or for a window that covers its monitor (ekranDolu)
  bool zorla = false, geri = false; // it is tried because that has lasted long enough · because the user is back
  ULONGLONG geriAn = 0; // when it was last tried because the user is back
  bool sessiz = false;  // Windows never said that it shows it (haberSessiz)
  long long son = 0;    // a warning: the hour that it says. Once that has passed another sentence is given
  int onem = 0;         // a warning: how urgent (takasOnem)
  std::wstring masa;    // a warning: the wallet whose swaps it is about
  std::vector<std::string> neler; // the questions it stands for (haberSoruGoruldu)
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
static bool takasMi(const Haber& h) { return h.kutu & (HB_SORU | HB_TAKAS | HB_UYARI); }
static int haberRengi(const Haber& h) { return h.oda >= 0 && h.oda < 4 ? h.oda : takasMi(h) ? 0 : 4; } // the desk belongs to the amber room · 4: about no room, the mark in its own colours
static HICON haberSimgesi(int renk) { // the mark of JJ in the colour of the room the notice is about: one arm in the colour itself, the other one lighter. nullptr: Windows takes the icon beside the clock
  static HICON hazir[5] = {};
  if (hazir[renk]) return hazir[renk];
  const int g = GetSystemMetrics(SM_CXICON), y = GetSystemMetrics(SM_CYICON); // the only size that Windows takes as a large one
  const HICON oz = (HICON)LoadImageW(ornek, MAKEINTRESOURCEW(1), IMAGE_ICON, g, y, 0);
  if (!oz || renk == 4) return hazir[renk] = oz;
  ICONINFO bilgi{};
  if (GetIconInfo(oz, &bilgi)) {
    BITMAPINFO b{};
    b.bmiHeader.biSize = sizeof b.bmiHeader;
    b.bmiHeader.biWidth = g;
    b.bmiHeader.biHeight = -y;
    b.bmiHeader.biPlanes = 1;
    b.bmiHeader.biBitCount = 32;
    std::vector<uint32_t> px((size_t)g * y);
    const HDC dc = GetDC(nullptr);
    if (bilgi.hbmColor && GetDIBits(dc, bilgi.hbmColor, 0, y, px.data(), &b, DIB_RGB_COLORS) == y) {
      for (uint32_t& p : px) {
        const float beyaz = (p >> 16 & 255) > (p & 255) ? 0.45f : 0; // the red arm of the mark, the blue one
        uint32_t r = p & 0xFF000000;
        for (int k = 0; k < 3; k++) r |= (uint32_t)lroundf(R4[renk][k] + (255 - R4[renk][k]) * beyaz) << (16 - 8 * k);
        p = r;
      }
      if (SetDIBits(dc, bilgi.hbmColor, 0, y, px.data(), &b, DIB_RGB_COLORS) == y) hazir[renk] = CreateIconIndirect(&bilgi);
    }
    ReleaseDC(nullptr, dc);
    if (bilgi.hbmColor) DeleteObject(bilgi.hbmColor);
    if (bilgi.hbmMask) DeleteObject(bilgi.hbmMask);
  }
  DestroyIcon(oz);
  return hazir[renk];
}
static void haberDoldur(NOTIFYICONDATAW& t, const std::wstring& ust, const std::wstring& y, int renk) {
  t = tepsi;
  t.uFlags = NIF_INFO;
  wcsncpy_s(t.szInfoTitle, ust.c_str(), _TRUNCATE);
  wcsncpy_s(t.szInfo, y.c_str(), _TRUNCATE); // empty: the notice is taken back
  t.dwInfoFlags = NIIF_USER;
  if (renk < 0) return;
  static bool once = true;
  if ((t.hBalloonIcon = haberSimgesi(renk)) != nullptr) t.dwInfoFlags |= NIIF_LARGE_ICON;
  else if (std::exchange(once, false)) kayit("bildirim: %d renginin simgesi yapilamadi (hata %lu)", renk, GetLastError()); // tried again with the next one, said once
}
static bool haberListede = false; // one that nobody saw can still stand in the list of Windows: this one
static Haber haberSonKayip;
static bool haberSessiz = false; // the last one was never said to be shown, and is owed for that: it can still come up
static int haberYerSay[6] = {};  // so many notices for each place (haberYer) can stand in the list of Windows besides the one that was given last
static bool haberGonder(const std::wstring& ust, const std::wstring& y, int renk = -1) {
  haberDoldur(haberSon, ust, y, renk);
  if (!tepsiVar) return false; // haberBak puts it there
  static bool once = true;
  const bool oldu = tepsiGonder(NIM_MODIFY, &haberSon);
  if (!oldu && once) kayit(D("bildirim verilemedi (hata %lu)"), GetLastError()); // tried again every five seconds, said once
  once = oldu;
  if (oldu && y.empty()) haberListede = false;
  return oldu;
}
static bool odaOnde();
static bool odaKucuk();
static void odaBuyut();
static void kutuKart(int& ne);
static bool haberGec = false; // the one that was given last is to go, and Windows does not have it on the screen yet (haberCekBak)
static int haberBakis = 0;         // 1: looked for on the screen, for it was taken back · 2: it stood there all the same, and the icon was put there anew
static bool haberBakildi = false;  // it was looked at least once: a busy thread must not let the time pass unseen
static ULONGLONG haberCekAn = 0;   // since when
static UINT_PTR haberSaat = 0;     // the timer that looks
static std::vector<Haber> haberBorc;                      // Windows has ended these before anybody saw them
static const ULONGLONG haberAra[3] = {30000, 120000, 600000}; // so long after each of the first three times it is given again
static ULONGLONG haberGosterAn = 0;                       // when Windows said that it shows the last one
static bool haberEkranda = false, haberBaskasi = false;   // this one was on the screen · another one stood there as it was given, and has not gone yet
static UINT_PTR haberGoz = 0;                             // the timer that looks for it
static void haberIleri();
static constexpr size_t HABER_EN = 12;                    // so many wait at most, while a film goes on for hours
#ifdef JJ_DENETIM
static int denemeTut = 0;                          // check build: what holds a notice back (ekranTut)
static DWORD denemeMesajAn = 0, denemeAdim = 3000; // and so many ms lie between two things that Windows says
#endif
static void haberSor() { // soon, and once: a timer that lives only as long as one waits for the screen
  static UINT_PTR saat = 0;
  if (!saat) saat = SetTimer(nullptr, 0, 250, [](HWND, UINT, UINT_PTR no, DWORD) {
    KillTimer(nullptr, no);
    saat = 0;
    haberIleri();
  });
}
static DWORD kabukSurec() {
  DWORD k = 0;
  if (const HWND h = GetShellWindow()) GetWindowThreadProcessId(h, &k);
  return k;
}
static bool kabukMu(HWND h, DWORD kabuk) { // the desktop or the taskbar, what else their program puts in front for a moment (the switcher of Alt and Tab, the hidden icons), or nothing at all. Not a folder
  wchar_t ad[32] = L"";
  if (!h || h == GetShellWindow() || !GetClassNameW(h, ad, 32)) return true;
  for (const wchar_t* k : {L"Progman", L"WorkerW", L"Shell_TrayWnd", L"Shell_SecondaryTrayWnd"})
    if (!wcscmp(ad, k)) return true;
  DWORD kim = 0;
  return kabuk && GetWindowThreadProcessId(h, &kim) && kim == kabuk && wcscmp(ad, L"CabinetWClass") && wcscmp(ad, L"ExploreWClass");
}
// The window in front covers the whole monitor on which it is, and has neither a title bar nor a frame to drag: a film, a game, a presentation. A maximised window has them. The desktop does not count, nor a window of this program
static bool onDoldurur(HWND h, DWORD biz) {
  DWORD kim = 0;
  if (!h || !IsWindowVisible(h) || IsIconic(h) || !GetWindowThreadProcessId(h, &kim) || kim == biz) return false;
  const LONG_PTR bicim = GetWindowLongPtrW(h, GWL_STYLE);
  if ((bicim & WS_CAPTION) == WS_CAPTION || (bicim & WS_THICKFRAME)) return false;
  if (kabukMu(h, kabukSurec())) return false;
  RECT r;
  MONITORINFO m{sizeof m};
  return GetWindowRect(h, &r) && GetMonitorInfoW(MonitorFromWindow(h, MONITOR_DEFAULTTONEAREST), &m) && r.left <= m.rcMonitor.left && r.top <= m.rcMonitor.top && r.right >= m.rcMonitor.right && r.bottom >= m.rcMonitor.bottom;
}
// What Windows says of notices: https://learn.microsoft.com/en-us/windows/win32/api/shellapi/ne-shellapi-query_user_notification_state. On a new computer it says QUNS_QUIET_TIME for an hour, also while a window fills the screen; so it is only one reason more to wait
static int windowsDurum() {
  QUERY_USER_NOTIFICATION_STATE d{};
  return SUCCEEDED(SHQueryUserNotificationState(&d)) ? (int)d : 0;
}
// The curtain of a room lies over the whole screen. Windows ends every notice then, unless a window of another program is in front; the taskbar and the desktop are none (Server 2022 and 2025), and one that stays above all others (a pinned video) changes nothing: the room is still the full screen for Windows. Not measured: such a window that covers the whole curtain. While the room comes and goes it is in front, whatever Windows says
static bool perdeOrter(HWND on, DWORD biz) {
  DWORD kim = 0;
  return !odaHazir || kabukMu(on, kabukSurec()) || !GetWindowThreadProcessId(on, &kim) || kim == biz || (GetWindowLongPtrW(on, GWL_EXSTYLE) & WS_EX_TOPMOST);
}
static bool durumDolu(int d) { return d == QUNS_BUSY || d == QUNS_RUNNING_D3D_FULL_SCREEN || d == QUNS_PRESENTATION_MODE; } // not for "do not disturb": that can last for days, and Windows says nothing of it here
enum { TUT_PERDE = 1, TUT_WINDOWS = 2, TUT_ON = 4, TUT_YOK = 8 }; // why Windows would show no notice now, or nobody would see it: the curtain of a room · it says so itself · a window covers its monitor · nobody is there: locked, a screen saver, another user
static const int TUT_KESIN = TUT_PERDE | TUT_YOK; // these are no guess: a notice given then is lost
static int tutar(HWND on, DWORD biz, int durum) { return (sahne && !odaKucuk() && perdeOrter(on, biz) ? TUT_PERDE : 0) | (durum == QUNS_NOT_PRESENT ? TUT_YOK : durumDolu(durum) ? TUT_WINDOWS : 0) | (onDoldurur(on, biz) ? TUT_ON : 0); }
static int ekranTut() {
#ifdef JJ_DENETIM
  if (denemeKay) return denemeTut;
#endif
  return tutar(GetForegroundWindow(), GetCurrentProcessId(), windowsDurum());
}
static const ULONGLONG HABER_TUT = 600000; // what Windows says and a window that covers its monitor hold a notice back for so long at most: it can be another monitor, and it can last all day
static bool ekranDolu(ULONGLONG simdi, size_t kac) { // Windows would show no notice now: it ends one after some tens of milliseconds, and says all the same that it was shown. So they wait, and it is asked again soon. kac: so many of them could be given
  static int dendi = 0;
  const int tut = ekranTut();
  if (tut && tut != dendi) kayit("bildirim bekliyor: oda %d, Windows %d, tam ekran %d", !!(tut & TUT_PERDE), !!(tut & (TUT_WINDOWS | TUT_YOK)), !!(tut & TUT_ON));
  dendi = tut;
  if (!tut) {
    for (Haber& h : haberSira) h.zorla = false, h.tutAn = 0;
    return false;
  }
  if (!(tut & TUT_KESIN)) { // under the curtain every one was lost, and it goes when another program is in front; and whoever has locked the computer comes back
    for (Haber& h : haberSira)
      if (!h.tutAn) h.tutAn = simdi;
    for (size_t n = 0; n < kac; n++)
      if (simdi - haberSira[n].tutAn >= HABER_TUT) { // each has its own time: this one now, though another is before it. Once all the same: whether it was seen is known then
        std::rotate(haberSira.begin(), haberSira.begin() + n, haberSira.begin() + n + 1);
        haberSira[0].zorla = true;
        return false;
      }
  }
  haberSor();
  return true;
}
static void haberSirala(const Haber& h) { // money that waits for its user comes before a message of a stranger, and money that can be lost before everything
  haberSira.insert(h.kutu & HB_UYARI ? haberSira.begin() : takasMi(h) ? std::find_if_not(haberSira.begin(), haberSira.end(), takasMi) : haberSira.end(), h);
}
static const ULONGLONG HABER_GERI = 60000; // one is tried only so often because the user is back: with "do not disturb" on every click would lose it once more
static void haberBorcBak(ULONGLONG simdi, bool dondu = false) {
  for (size_t n = 0; n < haberBorc.size();) {
    const Haber& o = haberBorc[n];
    if (dondu ? o.geriAn && simdi - o.geriAn < HABER_GERI : !o.sonra || simdi < o.sonra) n++;
    else {
      Haber h = o;
      haberBorc.erase(haberBorc.begin() + n);
      h.bekledi = true;
      h.geri = dondu;
      if (dondu) h.geriAn = simdi;
      haberSirala(h);
    }
  }
}
static void haberDondu() { haberBorcBak(GetTickCount64(), true); } // the user is back at this program: what is owed is given again. Not at once, for what was just opened can take it back (haberBak)
static int haberYer(const Haber& h) { return h.oda >= 0 ? 1 + h.oda : takasMi(h) ? 5 : 0; } // where a click leads: the window of the icon, a room, the desk
static void haberYerDus(const Haber& h) { // it was clicked, answered or read: it counts no more
  int& n = haberYerSay[haberYer(h)];
  n = std::max(0, n - h.kopya);
}
static int haberYerler() { // a bit for each place to which one in the list of Windows can lead, besides the last one
  int l = 0;
  for (int n = 0; n < 6; n++) l |= haberYerSay[n] ? 1 << n : 0;
  return l;
}
static int uyariOnem(const Haber& h) { return h.son && _time64(nullptr) * 1000 >= h.son ? 3 : h.onem; }
static bool uyariGecer(const Haber& yeni, const Haber& eski) { // the newer warning takes the place of the older: it is about the same wallet, or about another one where no less is at stake
  if (yeni.masa == eski.masa) return true;
  const int y = uyariOnem(yeni), e = uyariOnem(eski);
  return y != e ? y > e : !eski.son || y == 3 || yeni.son <= eski.son;
}
static bool haberEskidi(const Haber& h) { // a newer warning waits that takes its place. If not, this one takes the place of those
  if (!(h.kutu & HB_UYARI)) return false;
  auto uyari = [](const Haber& s) { return s.kutu & HB_UYARI; };
  if (std::any_of(haberSira.begin(), haberSira.end(), [&](const Haber& s) { return uyari(s) && uyariGecer(s, h); })) return true;
  haberSira.erase(std::remove_if(haberSira.begin(), haberSira.end(), uyari), haberSira.end());
  return false;
}
static bool haberGorulmedi(bool ekranda, DWORD ms, bool dolu) { // it was on the screen · so long after Windows had shown it it was over · the screen is taken now. The X of a notice says the same as this, but only after it was on the screen, and on a screen that is free
  return (!ekranda && ms < 500) || (dolu && ms < 2000);
}
static void haberBorclu(bool sessiz = false) { // Windows has ended it and nobody saw it; sessiz: or never said that it shows it. Server 2022 keeps it in its list until it is given again, Server 2025 does not
  Haber h = haberBu;
  haberVar = haberVerildi = false;
  haberListede = !sessiz; // one that can still come up is not taken back before that: it would stay for good on Server 2022 (haberCekBak)
  haberSonKayip = h;
  haberYerSay[haberYer(h)]++;
  h.kopya++;
  haberSessiz = sessiz;
  for (Haber& s : haberBorc) s.sessiz = false;
  for (Haber& s : haberSira) s.sessiz = false;
  h.sessiz = sessiz;
  if (sessiz) kayit("bildirim: Windows gosterdigini soylemedi, beklenmiyor");
  const ULONGLONG simdi = GetTickCount64();
  h.kez++;
  if (h.zorla) h.sonra = simdi + haberAra[0]; // the screen was taken: the tries by the clock are for later
  else if (!h.geri) {                         // one that was tried because the user is back leaves the clock as it was
    h.sonra = h.deneme < 3 ? simdi + haberAra[h.deneme] : 0;
    h.deneme = std::min(h.deneme + 1, 4);
  }
  h.zorla = h.geri = h.menude = false;
  h.tutAn = 0;
  if (!haberEskidi(h)) haberBorc.push_back(h);
  if (h.sonra) kayit("bildirim gorulmeden bitti: %d. kez, %d sn sonra yeniden", h.kez, h.sonra > simdi ? (int)((h.sonra - simdi) / 1000) : 0);
  else kayit("bildirim gorulmeden bitti: %d. kez, kullanici donunce yeniden", h.kez);
  haberSor(); // not at once: Windows says it twice
}
static bool haberSessizAl(Haber& h) { // the one that Windows has never said to be shown, if it is still owed and none was given since
  if (!std::exchange(haberSessiz, false) || haberVar) return false;
  for (std::vector<Haber>* l : {&haberSira, &haberBorc})
    if (const auto s = std::find_if(l->begin(), l->end(), [](const Haber& o) { return o.sessiz; }); s != l->end()) {
      h = *s;
      l->erase(s);
      h.sessiz = false; // that try is not over
      h.kez--;
      h.kopya--;
      if (haberYerSay[haberYer(h)]) haberYerSay[haberYer(h)]--;
      return true;
    }
  return false;
}
static bool bildirimVar();
static DWORD mesajAn() { // when Windows said what is being handled now: this thread can have been busy since
#ifdef JJ_DENETIM
  if (denemeKay) return denemeMesajAn += denemeAdim;
#endif
  return (DWORD)GetMessageTime();
}
static DWORD haberDediAn = 0; // as Windows said that it shows this one
static void haberGozle() { // for half a second after Windows has said that it shows it: is it on the screen. At once too, for a busy thread may not come to look again
  const bool burada = bildirimVar();
  if (!burada) haberBaskasi = false;
  haberEkranda = burada && !haberBaskasi;
  if (!haberGoz) haberGoz = SetTimer(nullptr, 0, 15, [](HWND, UINT, UINT_PTR no, DWORD) {
    const bool var = bildirimVar();
    if (!var) haberBaskasi = false;
    else if (!haberBaskasi) haberEkranda = true;
    if (haberVerildi && !haberEkranda && GetTickCount64() - haberGosterAn < 500) return;
    KillTimer(nullptr, no);
    haberGoz = 0;
  });
}
static std::wstring takasHemen();
static const wchar_t* kutuYazi(int ne);
static bool bizOnde() { // a window of this program is in front
#ifdef JJ_DENETIM
  if (denemeKay) return !denemeArkada;
#endif
  DWORD kim = 0;
  const HWND on = GetForegroundWindow();
  return on && GetWindowThreadProcessId(on, &kim) && kim == GetCurrentProcessId();
}
static void haberIleri() { // the next one, if none is on the screen
  if (haberDurur || haberVerildi || (haberGec && haberGoruldu)) return; // one that is about to go: a second at most
  while (!haberSira.empty() && haberSira[0].bekledi && (haberSira[0].kutu & (HB_MESAJ | HB_MAIL)) && odaOnde()) { // a room is in front by now: a message or a mail is said there, as if it had just come. Its own room needs nothing more
    int ne = haberSira[0].kutu;
    haberSira.erase(haberSira.begin());
    kutuKart(ne);
  }
  // of a purchase that was cut off: not on the way into the room that lists it, which takes it back once it stands there. And one that waited behind a menu or was taken back for it does not come up over a window
  // of this program: what was chosen in the menu can be that window. It has time until the window is closed or another program is in front
  const bool yolda = ozPencere && ozRenk == 3 && !odaSonuyor && (!odaHazir || odaOnde()), acik = pencereAcik() && bizOnde();
  auto durur = [&](const Haber& h) { return (h.kutu & HB_YARIM) && (yolda || (h.menude && acik)); };
  const size_t kac = std::stable_partition(haberSira.begin(), haberSira.end(), [&](const Haber& h) { return !durur(h); }) - haberSira.begin(); // it holds up no other one
  if (!kac || ekranDolu(GetTickCount64(), kac)) return;
  Haber h = haberSira[0];
  if (h.son && _time64(nullptr) * 1000 >= h.son) { // the hour has passed while it waited
    h.yazi = takasHemen();
    h.son = 0;
    h.onem = 3;
  }
  haberBaskasi = bildirimVar();
  // It counts as given before Windows is asked: should Windows answer within the call, the same one is not given twice
  haberSira.erase(haberSira.begin());
  const Haber once = std::exchange(haberBu, h);
  const bool vardi = std::exchange(haberVar, true), goruldu = std::exchange(haberGoruldu, false);
  const ULONGLONG an = std::exchange(haberAn, GetTickCount64());
  haberVerildi = true;
  if (haberListede) haberGonder(L"", L""); // the one that nobody saw goes out of the list of Windows
  if (!haberGonder(h.ust, h.yazi, haberRengi(h))) { // not taken (the taskbar is gone): it waits for haberBak or tepsiKoy
    haberSira.insert(haberSira.begin(), h);
    haberBu = once;
    haberVar = vardi, haberGoruldu = goruldu, haberVerildi = false;
    haberAn = an;
    return;
  }
  if (vardi || haberGec) haberYerSay[haberYer(once)]++; // haberGec: taken back before Windows had shown it. Nothing empty was sent for it, and it can stand in the list
  haberSessiz = haberGec = false;
  haberBu.menude = true; // if it is ever given again
  // haberBakis stays: accepted is not shown, and until then the one before it can be what stands there (haberTiklandi, haberKaldir). Which of two Windows shows it does not say: the next to come is taken for this one
}
static bool birKezMi(const Haber& h) { return takasMi(h) || (h.kutu & HB_YARIM); } // said only once, and money waits for its user: a deposit is locked in a purchase that was cut off too
static void haberYeniden() { // the icon was put there again: what stood on the screen is gone with the old one, and what Windows still held back too. One that nobody has seen is given again; of the others only one that is said only once
  if (haberVar && (!haberGoruldu || (haberVerildi && birKezMi(haberBu)))) {
    if (!haberEskidi(haberBu)) haberSira.insert(haberSira.begin(), haberBu);
    haberVar = false;
  }
  haberVerildi = haberGec = false;
  if (Haber h; haberSessizAl(h)) haberSira.insert(haberSira.begin(), h);
  haberIleri();
}
static void haberCekBak(ULONGLONG simdi);
static void haberBak(ULONGLONG simdi) { // Windows does not always say that a notice is over, and in its quiet time it does not show one: that must not hold up the others
  if (haberVerildi && haberVar && !haberGoruldu && simdi - haberAn >= 20000) haberBorclu(true);
  if (haberVerildi && simdi - haberAn >= (!haberGoruldu ? 20000u : !haberSira.empty() && takasMi(haberSira[0]) ? 30000u : 300000u)) haberVerildi = false;
  int ne = 0;
  for (int n = 0; n < 2; n++)
    if (kutuBorc & (1 << n) && simdi - kutuDendi[n] >= KUTU_ARA) ne |= 1 << n;
  if (ne) kutuHaber(ne);
  haberBorcBak(simdi);
  haberCekBak(simdi); // should its timer ever fail (haberSaatKur): the next one waits for it
  if (!tepsiVar && (haberSimge || !haberSira.empty()) && calisiyor) tepsiKoy();
  haberIleri();
}
static bool haberDuruyor(int kutu, int oda) { // one of these waits, or was given and can still be clicked
  auto bu = [&](const Haber& h) { return (h.kutu & kutu) && h.oda == oda; };
  return (haberVar && bu(haberBu)) || std::any_of(haberSira.begin(), haberSira.end(), bu) || std::any_of(haberBorc.begin(), haberBorc.end(), bu) || (kutu & HB_SONUC && oda >= 0 && haberCekilen & 1 << oda);
}
// Windows shows a notice for as long as nobody moves the mouse, and it lies over the lowest rows of the icon's window and menu. So ours goes when one of them opens, and none comes until it is closed.
// Nothing is lost: the row of a room says what is new there, and a result itself waits on. Not haberGeri: nothing was read. When nothing of ours is out, Windows is told nothing
static void haberKaldir(ULONGLONG simdi);
static void haberSaatKur() { // looks for what is to go, and for what was taken back
  if (!haberSaat) haberSaat = SetTimer(nullptr, 0, 20, [](HWND, UINT, UINT_PTR no, DWORD) { // it goes on in the loop of a menu too
    const bool gidecek = haberGec;
    haberCekBak(GetTickCount64());
    if (gidecek && !haberGec) haberIleri(); // that one has waited for it
    haberKaldir(GetTickCount64());
    if (haberBakis || (haberGec && haberGoruldu)) return;
    KillTimer(nullptr, no);
    haberSaat = 0;
  });
}
static void haberIzle() { // it should leave the screen now: looked for soon (haberKaldir)
  haberBakildi = false;
  haberBakis = 1; // whatever it is over for: one that stays lies over everything that opens later, and over the next program
  haberCekAn = GetTickCount64();
  haberSaatKur();
}
static void haberBosalt() {
  haberGec = false;
  haberIzle();
  const bool oldu = haberGonder(L"", L"");
  kayit("bildirim geri alindi: %d ms sonra, Windows gostermisti %d, kabul %d", (int)(GetTickCount64() - haberAn), (int)haberGoruldu, (int)oldu);
}
static bool haberBurada();
// One that is taken back before it is on the screen can stay for good on Server 2022 (Windows 10 itself was not tried), and Server 2025 says that it shows one up to 0.2 s before it does. So it goes when it is really there, or a second
// after Windows has said so; and one that Windows shows only after the menu was closed goes then. Until Windows has said it nothing is sent: on Server 2022 the window of one that was taken back that
// early outlived the icon (5 of 7, and none of 5 after Windows had said it; Server 2025 none of 12, 29.12.2026). So one can still be seen once in the few ms before Windows says it, and one that is never said to be shown ("do not disturb") can stand in the list of Windows: until it comes up, or for good if another one is given before that (haberYerSay)
static void haberCekBak(ULONGLONG simdi) {
  if (haberGec && haberGoruldu && (simdi - haberGosterAn >= 1000 || haberBurada())) haberBosalt();
}
static void haberGitsin() {
  haberGec = true;
  haberCekBak(GetTickCount64());
  if (haberGec && haberGoruldu) haberSaatKur();
}
static bool haberBitmis() { return haberGoruldu && !haberVerildi && !bildirimVar(); } // it was shown and has left the screen, perhaps long ago: one that comes up from now on is somebody else's. If somebody else's stands there at this moment, it is taken for ours, and the icon is put there anew once for nothing: that Windows 10 calls one of ours over is no proof that it left the screen
static void haberCek(bool resimde) { // resimde: the menu on the picture. Whoever opens the icon's own window or menu has found what the notice of the first start is about
  haberDurur++;
  auto ilk = [](const Haber& h) { return !h.kutu && h.oda < 0; };
  if (!resimde)
    for (std::vector<Haber>* l : {&haberSira, &haberBorc}) l->erase(std::remove_if(l->begin(), l->end(), [&](const Haber& h) {
        if (ilk(h)) haberYerDus(h);
        return ilk(h);
      }), l->end());
  if (!resimde && haberListede && ilk(haberSonKayip)) haberGonder(L"", L"");
  if (!haberVar) return; // one that was taken back a moment ago is looked for all the same (haberBakis)
  const Haber h = haberBu;
  if (birKezMi(h) && haberBitmis()) return; // it stays in the list of Windows, where a click still leads to what it is about
  if ((birKezMi(h) && !haberEskidi(h)) || (resimde && haberVerildi && ilk(h))) haberSira.insert(haberSira.begin(), h); // said only once: given again after that, if it still holds (haberGeri)
  if (h.kutu & HB_SONUC) haberCekilen |= 1 << h.oda;
  const bool bitmis = haberBitmis();
  haberVar = haberVerildi = false;
  if (bitmis) haberGonder(L"", L"");
  else haberGitsin();
}
static void haberSal() {
  if (--haberDurur) return;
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
  if (haberVar || haberGec || haberBakis || haberSessiz) {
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
static void haberAyikla(const std::function<bool(Haber&)>& bitti) { // bitti: this one goes, wherever it is
  auto gider = [&](Haber& h) {
    const Haber once = h;
    if (!bitti(h)) return false;
    haberYerDus(once);
    return true;
  };
  for (std::vector<Haber>* l : {&haberSira, &haberBorc}) l->erase(std::remove_if(l->begin(), l->end(), gider), l->end());
  if (haberListede && bitti(haberSonKayip) && !haberVar) haberGonder(L"", L""); // out of the list of Windows
  if (haberVar && gider(haberBu)) {
    const bool bitmis = haberBitmis();
    haberVar = haberVerildi = false;
    if (bitmis) haberGonder(L"", L""); // out of the list of Windows, and nothing to look for
    else haberGitsin();
  }
}
static void masaKoy(const Haber& h), masaGeri(int kutu); // desk_strip.h: the same inside an open room
static void haberKoy(Haber h) {
  if (takasMi(h)) masaKoy(h);
  auto ayni = [&](const Haber& o) { return o.kutu == h.kutu && o.oda == h.oda && o.ust == h.ust && o.yazi == h.yazi; };
  auto ekle = [](Haber& nereye, const Haber& o) {
    for (const std::string& n : o.neler)
      if (std::find(nereye.neler.begin(), nereye.neler.end(), n) == nereye.neler.end()) nereye.neler.push_back(n);
  };
  if (h.kutu & HB_UYARI && h.yazi.empty()) { // no new one: no more than this is at stake in that wallet now, and what says more goes
    haberAyikla([&](Haber& o) { return o.kutu & HB_UYARI && o.masa == h.masa && uyariOnem(o) > h.onem; });
    return haberIleri();
  }
  if (h.kutu & HB_UYARI) { // only one of the warnings waits: of one wallet the newest, for the hour in an older one can have passed; of two the more urgent
    for (const std::vector<Haber>* l : {&haberSira, &haberBorc})
      if (std::any_of(l->begin(), l->end(), [&](const Haber& o) { return o.kutu & HB_UYARI && !uyariGecer(h, o); })) return;
    for (std::vector<Haber>* l : {&haberSira, &haberBorc})
      for (size_t n = 0; n < l->size();) {
        const Haber& o = (*l)[n];
        if (!(o.kutu & HB_UYARI)) n++;
        else {
          h.kopya += o.kopya;
          if (o.tutAn && (!h.tutAn || o.tutAn < h.tutAn)) h.tutAn = o.tutAn; // held back since then
          l->erase(l->begin() + n);
        }
      }
  }
  if (takasMi(h)) { // two swaps ask: one sentence, not the same one twice in a row
    Haber* o = haberVerildi && haberVar && ayni(haberBu) ? &haberBu : nullptr;
    if (const auto s = std::find_if(haberSira.begin(), haberSira.end(), ayni); !o && s != haberSira.end()) o = &*s;
    if (o) return ekle(*o, h);
  }
  for (size_t n = 0; n < haberBorc.size();) { // the new one says it, and has its own times
    const Haber& o = haberBorc[n];
    if (!ayni(o) && !(o.kutu & h.kutu & 3)) n++;
    else {
      ekle(h, o);
      h.kopya += o.kopya;
      if ((o.kutu | h.kutu) & 3 && o.kutu != h.kutu) { // a message and a mail, and one of them again
        h.kutu |= o.kutu;
        h.oda = h.kutu & 1 ? 1 : 2;
        h.yazi = kutuYazi(h.kutu);
      }
      haberBorc.erase(haberBorc.begin() + n);
    }
  }
  haberSirala(h);
  haberIleri();
  while (haberSira.size() > HABER_EN) { // the oldest that says no more than a room says itself; of the desk and of a purchase the newest is enough
    const auto eski = std::find_if_not(haberSira.begin(), haberSira.end(), birKezMi);
    haberSira.erase(eski != haberSira.end() ? eski : haberSira.begin());
  }
  for (Haber& s : haberSira) {
    s.bekledi = true;
    s.menude |= haberDurur > 0;
  }
  static UINT_PTR saat = 0; // a timer of its own: nobody else has to know about it
  if (!saat) saat = SetTimer(nullptr, 0, 5000, [](HWND, UINT, UINT_PTR, DWORD) { haberBak(GetTickCount64()); });
}
static void haberYolla(const Haber& h) { // from any thread
  if (GetCurrentThreadId() == anaIs) return haberKoy(h);
  std::lock_guard<std::mutex> k(haberKilit);
  haberGelen.push_back(h);
  PostMessageW(ana, WM_APP + 14, 0, 0);
}
static void haberVer(int oda, const wchar_t* ust, const std::wstring& y, int kutu) { // from any thread
  Haber h;
  h.oda = oda;
  h.kutu = kutu;
  h.ust = ust;
  h.yazi = y;
  haberYolla(h);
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
static bool takasVar();
// One question of the swap desk was seen, and not by its notice: that one says it no more. One that stands for another question too stays. no: takasSoruNo
static bool haberSoruGoruldu(const std::string& no) {
  bool vardi = false;
  auto bitti = [&](Haber& h) {
    const auto n = std::find(h.neler.begin(), h.neler.end(), no);
    if (n == h.neler.end()) return false;
    vardi = true;
    h.neler.erase(n);
    return h.neler.empty();
  };
  haberAyikla(bitti);
  {
    std::lock_guard<std::mutex> k(haberKilit);
    haberGelen.erase(std::remove_if(haberGelen.begin(), haberGelen.end(), bitti), haberGelen.end());
  }
  haberIleri();
  return vardi;
}
static bool haberGeri(int kutu, int oda) { // true: there was one. It was read, or belongs to another wallet: its notice goes. oda: only a notice for this room; -1: any
  masaGeri(kutu);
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
  haberAyikla(bitti);
  if (kutu & (HB_SORU | HB_TAKAS | HB_UYARI)) { // and what another thread has just said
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
  odaBuyut();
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
  if (beklenen > 0 && (masa ? !takasVar() : !ozPencere || odaSonuyor)) { // no room and no desk opens while a job is waited for (menuYap): this one after it. What is open says it itself, below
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
static bool haberTiklandi(UINT ne) { // true: a room or the swap desk was opened or brought to the front. Any other notice opens the window of the icon
  if (ne == NIN_BALLOONSHOW || ne == NIN_BALLOONHIDE || ne == NIN_BALLOONTIMEOUT) kayit("bildirim: Windows dedi %d, %d ms sonra", (int)(ne - NIN_BALLOONSHOW), (int)(GetTickCount64() - haberAn)); // 0 shown, 1 gone, 2 its time was over
  if (ne == NIN_BALLOONSHOW) {
    haberGoruldu = true;
    haberDediAn = mesajAn();
    haberGosterAn = GetTickCount64();
    if (haberDurur) haberSessiz = false; // not over a menu: it is taken back below, and stays owed
    else if (Haber gec; haberSessizAl(gec)) { // it comes up only now
      haberBu = gec;
      haberVar = haberVerildi = true;
    }
    if (haberVar) haberGozle();
    if (!haberVar) haberGitsin(); // it comes up only now, however long ago it was taken back. The empty one is not said to be shown, so this does not go in a circle
    else haberBakis = 0;          // what stands there from now on is this one
  }
  if ((ne == NIN_BALLOONTIMEOUT || ne == NIN_BALLOONHIDE) && haberGoruldu) { // one that was not shown yet is not over: this is said about the one before it
    const int tut = ekranTut();
    if (haberVar && haberVerildi && haberGorulmedi(haberEkranda, mesajAn() - haberDediAn, (haberBu.zorla ? tut & TUT_KESIN : tut) != 0)) { // zorla: given although a window covered its monitor, which says nothing any more
      haberBorclu();
      return false;
    }
    haberVerildi = false;
    haberIleri();
  }
  if (ne != NIN_BALLOONUSERCLICK) return false;
  const Sayan secim(secimSuruyor);
  Haber h = haberVar ? haberBu : Haber{};
  if (!haberVerildi) { // in the list of Windows, which does not say which one: it is known only if all that can stand there lead to the same place
    const int yer = haberYerler() | (haberVar || haberGec ? 1 << haberYer(haberBu) : 0);
    auto kayip = [&](const Haber& s) { return s.kez && 1 << haberYer(s) == yer; };
    if (!haberVar && !(yer & (yer - 1)) && std::none_of(haberSira.begin(), haberSira.end(), kayip) && std::none_of(haberBorc.begin(), haberBorc.end(), kayip))
      for (int& n : haberYerSay) n = std::max(0, n - 1); // one that was only followed by another: that place alone has any
    if (yer & (yer - 1)) h = Haber{}; // the window of the icon, and nothing is over
    else
      for (std::vector<Haber>* l : {&haberSira, &haberBorc}) {
        if (const auto s = std::find_if(l->begin(), l->end(), kayip); s != l->end()) h = *s;
        for (const Haber& s : *l)
          if (kayip(s)) haberYerDus(s);
        l->erase(std::remove_if(l->begin(), l->end(), kayip), l->end());
      }
    if (yer & (yer - 1)) {
      haberIleri();
      return false;
    }
    haberListede = false; // Windows takes it away itself
  }
  if (haberVar) haberYerDus(haberBu);
  haberVar = haberVerildi = false;
  if (bildirimVar()) haberIzle(); // Windows takes away the one that was clicked, but on Server 2022 it stayed once until the program ended. Clicked in the list of Windows: none stands there, and one that comes up later is not touched
  if (h.oda >= 0 || takasMi(h)) haberAc(h);
  haberIleri();
  return h.oda >= 0 || takasMi(h);
}
