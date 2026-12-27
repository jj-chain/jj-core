// ---------------------------------------------------------------- closing: if the node this picture started is running the user is asked what to do with it. A node somebody else started is not touched
enum { KP_KALSIN = 471, KP_DURSUN, KP_VAZGEC, KP_BIRAK };
static Panel kapanPan;
static HWND kapanPencere = nullptr;
static std::wstring kapanKlasor, kapanDurum;
static std::wstring kapanAd = L"JJ"; // the node that is asked about: its folder, its port, and what its network is called
#ifdef JJ_DENETIM
static const std::wstring& kapanisAdi() { return kapanAd; }
#endif
static int kapanKapi = 0;
static bool pencereAcik() {
  return ozPencere || kasaPan.p || kapiPan.p || ucretPan.p || onayPan.p || durumPan.p || sorPan.p || kapanPan.p || takasPan.p;
} // the language does not change while it is open: half of it would stay in the old one
// ---------------------------------------------------------------- the window of the icon in the notification area: what the right-click menu does, as a plain list. Closes on a click elsewhere or with Esc.
static Panel tepsiPan;
static HWND tepsiPencere = nullptr;
static DWORD tepsiKapandi = 0, tepsiAcildi = 0;
#ifdef JJ_DENETIM
static int denemeCift = 0;
static DWORD ciftSure() { return denemeCift ? (DWORD)denemeCift : GetDoubleClickTime(); }
#else
static DWORD ciftSure() { return GetDoubleClickTime(); }
#endif
static POINT tepsiKose{0, 0};
enum { KT_BAS = 600 }; // KT_BAS + the number in menuYap
struct TepsiSatir {
  int is, tur;
  std::wstring yazi;
  bool ayrac;
};
static std::vector<TepsiSatir> tepsiSatirlari() {
  int notlar;
  {
    std::lock_guard<std::mutex> k(agKilit);
    notlar = (int)agNotlar.size();
  }
  auto ac = [](bool a) { return a ? 6 : 5; };
  std::vector<TepsiSatir> s;
  s.push_back({20, 10, D(L"Cüzdan ve kazma") + odaYeni(0), false});
  s.push_back({21, 11, D(L"Mesajlar") + odaYeni(1), false});
  s.push_back({22, 12, D(L"Mailler") + odaYeni(2), false});
  s.push_back({23, 13, D(L"Site ve isim") + odaYeni(3), false});
  if (takasAcikMasa)
    s.push_back({24, 10, D(L"Takas masası") + (takasSayi ? L"\t" + std::to_wstring(takasSayi.load()) + D(L" süren takas") : std::wstring()), false});
  s.push_back({8, 4, D(L"Ağın durumu") + (notlar ? L"\t" + std::to_wstring(notlar) + D(L" not") : std::wstring()), true});
  if (kasaYok()) s.push_back({6, 4, D(L"Cüzdan kur"), false});
  s.push_back({4, 4, D(L"Büyüt"), true});
  s.push_back({5, 4, D(L"Küçült"), false});
  s.push_back({3, 4, D(L"Duvar kâğıdına oturt"), false});
  s.push_back({7, ac(dalga), D(L"Dalgalanma"), false});
  s.push_back({2, ac(ustte), D(L"Hep üstte"), false});
  s.push_back({14, ac(haberAcik), D(L"Yeni mesaj ve maili bildir"), false});
  s.push_back({10, ac(acilisVar()), D(L"Windows açılınca başla"), false});
  if (izleniyor()) s.push_back({15, 4, D(L"Öbür bilgisayarı izlemeyi bırak"), false});
  s.push_back({13, 4, std::wstring(D(L"Dil")) + L"\t" + (ingilizce ? L"English" : L"Türkçe"), false});
  s.push_back({11, 4, D(L"Günlüğü aç"), true});
  if (GetFileAttributesW(dugumGunlugu().c_str()) != INVALID_FILE_ATTRIBUTES) s.push_back({12, 4, D(L"Düğümün günlüğünü aç"), false});
  s.push_back({9, 4, D(L"Kapat"), true});
  return s;
}
static void tepsiAcikMi() { // while a job is waited for, the rows that would begin another one, and the language, are not to be pressed
  for (int i = 1; i < 30; i++)
    if (HWND d = GetDlgItem(tepsiPencere, KT_BAS + i)) {
      const bool acik = !(beklenen > 0 && (isBaslatir(i) || i == 13)) && !(i == 13 && pencereAcik());
      if (!!IsWindowEnabled(d) != acik) EnableWindow(d, acik);
    }
}
static void tepsiCizim(Panel& P, Gdiplus::Graphics& g) {
  Gdiplus::FontFamily aile(L"Segoe UI"), hafif(L"Segoe UI Light");
  auto F = [&](float v) { return (float)pw(P, v); };
  Gdiplus::SolidBrush beyaz(Gdiplus::Color(255, 255, 255, 255)), soluk(Gdiplus::Color(205, 255, 255, 255));
  Gdiplus::Font fB(&hafif, F(30), Gdiplus::FontStyleRegular, Gdiplus::UnitPixel),
      f(&aile, (float)pyazi(P, 14), Gdiplus::FontStyleRegular, Gdiplus::UnitPixel);
  Gdiplus::StringFormat tek;
  tek.SetFormatFlags(Gdiplus::StringFormatFlagsNoWrap);
  tek.SetTrimming(Gdiplus::StringTrimmingEllipsisCharacter);
  std::wstring ad = demo ? D(L"Gösteri") : L"JJ", alt;
  {
    std::lock_guard<std::mutex> k(agListeKilit);
    for (const AgSecenek& a : agListe)
      if (a.kapi == agKapi) ad = agAdi(a);
  }
  if (demo) alt = D(L"Olaylar ve sayılar gerçek değil");
  else if (agVar) {
    std::wstring u;
    saglik(alt, u);
    alt = D(L"Blok ") + std::to_wstring(agBoy) + L"   \u00B7   " + alt;
  } else alt = agAciliyor ? D(L"Düğüm açılıyor") : D(L"Düğüm çalışmıyor");
  g.DrawString(ad.c_str(), -1, &fB, Gdiplus::RectF(F(26), F(20), P.g - F(46), F(44)), &tek, &beyaz);
  g.DrawString(alt.c_str(), -1, &f, Gdiplus::RectF(F(29), F(62), P.g - F(48), F(26)), &tek, &soluk);
  Gdiplus::Pen c(Gdiplus::Color(46, 255, 255, 255), 1.f);
  float y = 104;
  for (const TepsiSatir& s : tepsiSatirlari()) {
    if (s.ayrac) {
      g.DrawLine(&c, F(30), F(y + 6), P.g - F(30), F(y + 6));
      y += 13;
    }
    if (s.is != 5) y += 34;
  }
}
static void tepsiYenile() {
  if (!tepsiPencere) return;
  for (const TepsiSatir& s : tepsiSatirlari())
    if (HWND d = GetDlgItem(tepsiPencere, KT_BAS + s.is)) {
      SetWindowLongPtrW(d, GWLP_USERDATA, s.tur);
      SetWindowTextW(d, s.yazi.c_str());
      InvalidateRect(d, nullptr, FALSE);
    }
  panelCiz(tepsiPan);
}
// ---- a menu or the window of the icon is open. Windows gives the keyboard to one of its notices, and then to nobody who asks for it: Esc and a click elsewhere do not come to us, and neither would ever
// close. So as long as one is open and the keyboard is not with this program, it looks itself. The arrow keys and Enter do nothing in a menu then; the mouse does
struct AcikGirdi {
  HWND onde = nullptr;                                             // the window that has the keyboard
  bool bizde = true, bildirim = false;                             // it is ours · it is a notice of Windows, or there is none
  bool esc = false, fare = false, escArada = false, fareArada = false; // down now · went down since the last look (Windows does not promise that one)
  bool icinde = false;                                             // the mouse is over what is open
};
static HWND acikPencere = nullptr, acikOnde = nullptr;
static int acikMenu = 0, acikKac = 0; // acikKac: for how many looks acikOnde has had the keyboard
static const int ACIK_BILDIRIM = 2, ACIK_KIMSE = 15; // so many looks later the keyboard is asked for: a notice has it · nobody has it, which is also so on the way to a program that is busy (0.3 s)
static bool acikEsc = false, acikFare = false; // they were down at the last look
static UINT_PTR acikSaat = 0;
#ifdef JJ_DENETIM
static const AcikGirdi* denemeAcik = nullptr; // check build: what is seen there; it never looks at the keys of whoever sits here
static bool denemeVar = false;                // a notice is on the screen
static int denemeIstendi = 0;                 // how often the keyboard was asked for
#endif
static bool bildirimMi(HWND h) { // a notice of Windows, ours or another one. Its title is in the language of Windows, so it is known by its program and its size: the list of all notices is as high as the screen
  DWORD kim = 0;
  RECT r{};
  if (!h || !GetWindowRect(h, &r) || r.right - r.left < 50 || r.bottom - r.top < 50 || r.bottom - r.top >= GetSystemMetrics(SM_CYSCREEN) / 2 || !GetWindowThreadProcessId(h, &kim)) return false;
  wchar_t yol[MAX_PATH] = L"";
  DWORD n = MAX_PATH;
  if (const HANDLE p = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, kim)) {
    if (!QueryFullProcessImageNameW(p, 0, yol, &n)) *yol = 0;
    CloseHandle(p);
  }
  const wchar_t* const ad = wcsrchr(yol, L'\\');
  return ad && !_wcsicmp(ad + 1, L"ShellExperienceHost.exe");
}
static bool gorunurMu(const RECT& r, const RECT& ekran) { // so much of it lies on the screen that it can be a notice. An empty one can stay beside it
  RECT o;
  return IntersectRect(&o, &r, &ekran) && o.right - o.left >= 50 && o.bottom - o.top >= 50;
}
static bool bildirimVar() { // one is on the screen
#ifdef JJ_DENETIM
  if (denemeKay) return denemeVar;
#endif
  using Sor = HRESULT(WINAPI*)(HWND, DWORD, PVOID, DWORD);
  static const HMODULE dwm = LoadLibraryExW(L"dwmapi.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
  static const Sor sor = dwm ? (Sor)(void*)GetProcAddress(dwm, "DwmGetWindowAttribute") : nullptr;
  for (HWND h = nullptr; (h = FindWindowExW(nullptr, h, L"Windows.UI.Core.CoreWindow", nullptr)) != nullptr;) {
    DWORD gizli = 0;
    if (!IsWindowVisible(h) || !sor || sor(h, 14 /* DWMWA_CLOAKED: there, but not on the screen */, &gizli, sizeof gizli) || gizli) continue;
    RECT r;
    MONITORINFO mi{sizeof mi};
    if (!GetWindowRect(h, &r) || !GetMonitorInfoW(MonitorFromRect(&r, MONITOR_DEFAULTTONEAREST), &mi) || !gorunurMu(r, mi.rcMonitor)) continue;
    if (bildirimMi(h)) return true;
  }
  return false;
}
// On Windows 10 and its servers a notice that was taken back stays now and then, and saying it again does nothing: for Windows it has gone. It goes with its icon. Once for each that was taken back, and only if one stands there
static void haberKaldir(ULONGLONG simdi) {
  const ULONGLONG ms = simdi - haberCekAn;
  if (haberVerildi && !haberGoruldu) return; // the next one was given and has not come up: it takes the place of this one, or is held up by it (20 s, haberBak)
  if (!haberBakis || ms < (haberDurur || haberBakis == 2 ? 300 : 1000)) return; // it needs a moment to go. Nothing is open that it lies over: more of it, for the icon is better left alone
  if (haberBakis == 2) {
    haberBakis = 0;
    kayit("bildirim: simge yenilendikten sonra ekranda %d", (int)bildirimVar());
  } else if (haberBakildi && ms > 3000) haberBakis = 0;
  else if (haberBakildi = true; bildirimVar()) {
    haberBakis = 2;
    haberCekAn = simdi;
    haberSimge = true;
    static ULONGLONG yeniAn = 0;
    const char yol = ispatYol();
    if (yol == 'C') haberGonder(L"", L"");
    else if (yol == 'E') {
      tepsiGonder(NIM_DELETE, &tepsi);
      SetTimer(nullptr, 0, 1500, [](HWND, UINT, UINT_PTR no, DWORD) {
        KillTimer(nullptr, no);
        tepsiKoy();
      });
    } else if (yol == 'F' && simdi - yeniAn > 15000) { // as Windows says that it shows this one it is taken back (haberTiklandi)
      yeniAn = simdi;
      haberGonder(L"JJ", L"JJ");
    } else tepsiKoy();
    kayit("bildirim ekranda kaldi: simge kaldirildi ve yeniden kondu, kabul %d", (int)tepsiVar);
  }
}
static AcikGirdi acikOku() {
#ifdef JJ_DENETIM
  if (denemeAcik) return *denemeAcik;
#endif
  AcikGirdi g;
  if (denemeKay) return g;
  DWORD kim = 0;
  g.onde = GetForegroundWindow();
  g.bizde = g.onde && GetWindowThreadProcessId(g.onde, &kim) && kim == GetCurrentProcessId();
  g.bildirim = !g.onde || (!g.bizde && g.onde == acikOnde && acikKac == ACIK_BILDIRIM - 1 && bildirimMi(g.onde)); // asked only when it counts (acikBak)
  const SHORT e = GetAsyncKeyState(VK_ESCAPE);
  g.esc = e < 0;
  g.escArada = e & 1;
  for (const int k : {VK_LBUTTON, VK_RBUTTON, VK_MBUTTON}) {
    const SHORT f = GetAsyncKeyState(k);
    g.fare |= f < 0;
    g.fareArada |= (f & 1) != 0;
  }
  POINT p;
  if (GetCursorPos(&p))
    if (const HWND u = WindowFromPoint(p); u && GetWindowThreadProcessId(u, &kim) && kim == GetCurrentProcessId()) {
      wchar_t s[16] = L"";
      g.icinde = acikMenu ? GetClassNameW(u, s, 16) && !wcscmp(s, L"#32768") : GetAncestor(u, GA_ROOT) == acikPencere;
    }
  return g;
}
static bool acikBak() { // true: it is closed by this
  const AcikGirdi g = acikOku();
  const bool esc = !std::exchange(acikEsc, g.esc) && (g.esc || g.escArada), fare = !std::exchange(acikFare, g.fare) && (g.fare || g.fareArada); // one that is held since before is no press
  acikKac = std::exchange(acikOnde, g.onde) == g.onde ? acikKac + 1 : 0;
  if (g.bizde) return false;
  if (acikMenu) { // while a menu is open Windows gives the keyboard to nobody: not asked for
    if (!esc && !(fare && !g.icinde)) return false;
    EndMenu();
    return true;
  }
  if (!acikPencere) return false;
  if (esc || (fare && !g.icinde && GetTickCount() - tepsiAcildi >= ciftSure())) { // not the second half of the double click that opened it
    tepsiKapandi = GetTickCount();
    PostMessageW(acikPencere, WM_CLOSE, 0, 0);
    return true;
  }
  if (g.bildirim && acikKac == (g.onde ? ACIK_BILDIRIM : ACIK_KIMSE)) { // once each time, for a taskbar button would flash with every one that is refused; and not at once, for between two programs nobody has it for a moment
#ifdef JJ_DENETIM
    denemeIstendi++;
#endif
    if (!denemeKay) SetForegroundWindow(acikPencere);
  }
  return false;
}
static void acikBasla(HWND pencere, bool resimde) {
  haberCek(resimde);
  if (pencere) acikPencere = pencere;
  else acikMenu++;
  const AcikGirdi g = acikOku();
  acikEsc = g.esc;
  acikFare = g.fare;
  acikOnde = (HWND)INVALID_HANDLE_VALUE; // whoever has the keyboard now is new
  if (!acikSaat) acikSaat = SetTimer(nullptr, 0, 20, [](HWND, UINT, UINT_PTR, DWORD) { acikBak(); }); // it goes on in the loop of a menu too
}
static void acikBitti(HWND pencere) { // the window can go while a menu is open: which of them it was has to be said
  if (pencere) acikPencere = nullptr;
  else acikMenu--;
  haberSal();
  if (acikMenu || acikPencere) return;
  if (acikSaat) KillTimer(nullptr, acikSaat);
  acikSaat = 0;
}
static LRESULT CALLBACK tepsiIslem(HWND h, UINT m, WPARAM w, LPARAM l) {
  if (m == WM_NCHITTEST) return HTCLIENT; // stays in its place, cannot be moved
  LRESULT s;
  if (panelOrtak(tepsiPan, h, m, w, l, s)) return s;
  switch (m) {
  case WM_TIMER: {
    if (w == 2) { // the time of a double click is over
      KillTimer(h, 2);
      if (GetActiveWindow() == h) return 0;
      tepsiKapandi = GetTickCount();
      DestroyWindow(h);
      return 0;
    }
    for (const TepsiSatir& r : tepsiSatirlari())
      if (HWND d = GetDlgItem(h, KT_BAS + r.is)) {
        wchar_t e[80] = L"";
        GetWindowTextW(d, e, 80);
        if (r.yazi != e) SetWindowTextW(d, r.yazi.c_str());
      }
    tepsiAcikMi();
    panelCiz(tepsiPan);
    return 0;
  }
  case WM_SETCURSOR: {
    HWND u = (HWND)w == h ? nullptr : (HWND)w;
    if (u != tepsiUzerinde) {
      HWND e = tepsiUzerinde;
      tepsiUzerinde = u;
      if (e) InvalidateRect(e, nullptr, FALSE);
      if (u) InvalidateRect(u, nullptr, FALSE);
    }
    break;
  }
  case WM_ACTIVATE:
    if (LOWORD(w) == WA_INACTIVE && !denemeKay) {
      if (const DWORD acik = GetTickCount() - tepsiAcildi, cift = ciftSure(); acik < cift) { // it can be the second half of the double click that opened it: looked at when that is known
        SetTimer(h, 2, cift - acik + 50, nullptr);
        return 0;
      }
      tepsiKapandi = GetTickCount();
      PostMessageW(h, WM_CLOSE, 0, 0);
    }
    return 0;
  case WM_COMMAND: {
    const int is = LOWORD(w) - KT_BAS;
    if (LOWORD(w) == IDCANCEL) {
      DestroyWindow(h);
      return 0;
    }
    if (is <= 0 || is >= 100) return 0;
    POINT p{merkezX, merkezY};
    if (is == 2 || is == 3 || is == 4 || is == 5 || is == 7 || is == 10 || is == 14) {
      menuYap(is, p);
      tepsiYenile();
      return 0;
    } // a setting: the window stays open
    DestroyWindow(h);
    menuYap(is, p);
    if (is == 13 || is == 15) tepsiPenceresiAc(tepsiKose, false);
    return 0;
  }
  case WM_CLOSE: DestroyWindow(h); return 0;
  case WM_DESTROY:
    if (tepsiPencere) acikBitti(h);
    tepsiPencere = nullptr;
    tepsiUzerinde = nullptr;
    panelKapat(tepsiPan);
    return 0;
  }
  return DefWindowProcW(h, m, w, l);
}
static void tepsiPenceresiAc(POINT f, bool dugme) { // dugme: a click on the icon; a second one closes it, unless both are one double click. Otherwise it is wanted: open, or in front
  if (tepsiPencere && (!dugme || GetTickCount() - tepsiAcildi < ciftSure())) {
    if (!denemeKay) SetForegroundWindow(tepsiPencere);
    return;
  }
  if (dugme && (tepsiPencere || GetTickCount() - tepsiKapandi < 300)) {
    if (tepsiPencere) DestroyWindow(tepsiPencere);
    return;
  }
  const std::vector<TepsiSatir> sl = tepsiSatirlari();
  float yuk = 104 + 14;
  for (const TepsiSatir& s : sl) yuk += (s.is == 5 ? 0 : 34) + (s.ayrac ? 13 : 0);
  tepsiKose = f;
  if (!panelAc(tepsiPan, L"JJTepsi", korunan<tepsiIslem>, L"JJ", 380, yuk, 3, tepsiCizim, &f)) return;
  tepsiPencere = tepsiPan.p;
  acikBasla(tepsiPencere);
  tepsiAcildi = GetTickCount();
  SetWindowLongPtrW(tepsiPencere, GWL_EXSTYLE, (GetWindowLongPtrW(tepsiPencere, GWL_EXSTYLE) & ~WS_EX_APPWINDOW) | WS_EX_TOOLWINDOW);
  float y = 104;
  HWND ilk = nullptr;
  for (const TepsiSatir& s : sl) {
    if (s.ayrac) y += 13;
    HWND d = panelDugme(tepsiPan, s.yazi.c_str(), KT_BAS + s.is, s.tur, s.is == 5 ? 190.f : 14.f, y, s.is == 4 || s.is == 5 ? 176.f : 352.f, 34);
    if (!ilk) ilk = d;
    if (s.is != 4) y += 34;
  } // larger and smaller stand side by side
  tepsiAcikMi();
  panelCiz(tepsiPan);
  SetTimer(tepsiPencere, 1, 1000, nullptr);
  panelGoster(tepsiPan);
  if (!denemeKay) SetFocus(ilk);
}
// What must not be cut off without a question, besides a locked swap: a name that is being bought (1) and money that is on its way (2)
static int surenIs() { return (isimSuruyor || paraYolda[3] ? 1 : 0) | (paraGidiyor() ? 2 : 0); }
// Closing the program also cuts off a message, a mail or a page (8), and takes what was written in a room and not sent (4). So does another network: the program begins anew there
static int birakilan() { return surenIs() | (paraYolda[4] ? 8 : 0) | (yaziBekler() ? 4 : 0); }
static std::wstring kapanYazi; // the texts of which it was said that they may go
static int kapanKalan() {        // and is not agreed to yet. The yes for the texts was for those: one that was written after it is asked about like any other
  if ((kapanEvet & 4) && yaziHepsi() != kapanYazi) kapanEvet &= ~4;
  return birakilan() & ~kapanEvet;
}
static int kapanIs = 0;       // the one that the window asks about
static bool kapanDevir = false, kapanGec = false; // the money is a name that is handed over; after the yes to the network kapanAg, otherwise the program closes
static AgSecenek kapanAg;
static void kapanBitti() {
  if (kapanPencere || takasCikis) return;
  kapanEvet = 0;
  takasBirak = kapanKur = false;
}
static void takasVazgec() {
  if (!takasCikis) return;
  takasCikis = false;
  kapanBitti();
}
static void kapat();
static void kapanCizim(Panel& P, Gdiplus::Graphics& g) {
  Gdiplus::FontFamily aile(L"Segoe UI");
  Gdiplus::SolidBrush soluk(Gdiplus::Color(200, 255, 255, 255)), beyaz(Gdiplus::Color(255, 255, 255, 255));
  Gdiplus::StringFormat sf;
  auto F = [&](float v) { return (float)pw(P, v); };
  Gdiplus::Font f(&aile, F(17), Gdiplus::FontStyleRegular, Gdiplus::UnitPixel);
  if (kapanIs == 2) {
    panelBaslik(P, g, D(L"İŞ SÜRÜYOR"), kapanDevir ? D(L"Bir isim devrediliyor") : D(L"Bir ödeme gönderiliyor"));
    g.DrawString(D(L"İşlem başladı, sonucu daha gelmedi. Program şimdi kapanırsa ya da ağ değişirse işlem geri alınmış olmaz, sonucu da burada gösterilmez. Yeniden denemeden önce Hareketler'e bak."), -1,
                 &f, Gdiplus::RectF(F(56), F(146), F(608), F(130)), &sf, &soluk);
    return;
  }
  if (kapanIs == 8) {
    panelBaslik(P, g, D(L"İŞ SÜRÜYOR"), D(L"Yazdığın gönderiliyor"));
    g.DrawString(D(L"Gönderme başladı, sonucu daha gelmedi. Program şimdi kapanırsa ya da ağ değişirse gidip gitmediği burada gösterilmez, yazı da burada kalmaz."), -1, &f, Gdiplus::RectF(F(56), F(146), F(608), F(130)), &sf, &soluk);
    return;
  }
  if (kapanIs == 4) {
    panelBaslik(P, g, kapanGec ? D(L"AĞ DEĞİŞİYOR") : D(L"JJ KAPANIYOR"), D(L"Yazdıkların silinecek"));
    g.DrawString(yerKoy(kapanGec ? D(L"Ağ değişince yazıp göndermediklerin silinir. Beklediği yer: {1}.") : D(L"Yazıp göndermediklerin yalnız program açıkken durur. Beklediği yer: {1}."), kapanAd).c_str(), -1, &f, Gdiplus::RectF(F(56), F(146), F(608), F(130)), &sf, &soluk);
    return;
  }
  if (kapanIs) {
    panelBaslik(P, g, D(L"İŞ SÜRÜYOR"), D(L"Bir isim alınıyor"));
    g.DrawString(yerKoy(D(L"{1} daha alınmadı. Program şimdi kapanırsa ya da ağ değişirse iş yarım kalabilir: ayırdığın depozito kilitli kalır. Aynı cüzdanla ismi yeniden alırsan iş kaldığı yerden sürer; ağın verdiği süre içinde almazsan depozito yanar."),
                        kapanAd)
                     .c_str(),
                 -1, &f, Gdiplus::RectF(F(56), F(146), F(608), F(130)), &sf, &soluk);
    return;
  }
  panelBaslik(P, g, D(L"JJ KAPANIYOR"), D(L"Düğüm de dursun mu?"));
  g.DrawString(
      yerKoy(D(L"{1} için çalışan düğümü bu resim başlattı. Çalışmaya devam ederse zinciri izler, kazma açıksa kazar. Durursa resmi yeniden açtığında o da açılır."), kapanAd).c_str(),
      -1, &f, Gdiplus::RectF(F(56), F(146), F(608), F(80)), &sf, &soluk);
  if (!kapanDurum.empty()) g.DrawString(kapanDurum.c_str(), -1, &f, Gdiplus::RectF(F(56), F(226), F(608), F(52)), &sf, &beyaz);
}
static void kapanDursunMu() { // a node that still opens its chain takes no order to stop: the button waits for it
  const HWND d = GetDlgItem(kapanPencere, KP_DURSUN);
  if (!d || !IsWindowEnabled(GetDlgItem(kapanPencere, KP_KALSIN)) || !!IsWindowEnabled(d) != agAciliyor) return;
  EnableWindow(d, !agAciliyor);
  kapanDurum = agAciliyor ? D(L"Düğüm daha açılıyor; açılınca durdurulabilir.") : L"";
  panelCiz(kapanPan);
}
static LRESULT CALLBACK kapanIslem(HWND h, UINT m, WPARAM w, LPARAM l) {
  LRESULT s;
  if (panelOrtak(kapanPan, h, m, w, l, s)) return s;
  switch (m) {
  case DM_GETDEFID: return MAKELONG(kapanIs ? KP_VAZGEC : KP_KALSIN, DC_HASDEFID);
  case WM_COMMAND:
    if (LOWORD(w) == KP_BIRAK) {
      kapanEvet |= kapanIs;
      if (kapanIs == 4) kapanYazi = yaziHepsi();
      const KapanSoz soz;
      const bool gec = kapanGec;
      const AgSecenek ag = kapanAg;
      DestroyWindow(h);
      kayit("suren is birakiliyor");
      soz.geri();
      if (gec) agGec(ag);
      else kapatSur();
      kapanBitti();
    } else if ((LOWORD(w) == KP_KALSIN || LOWORD(w) == KP_DURSUN) && kapanKalan()) { // it began while the question about the node stood here
      const KapanSoz soz;
      DestroyWindow(h);
      soz.geri();
      kapatSur();
      kapanBitti();
    } else if (LOWORD(w) == KP_KALSIN) {
      DestroyWindow(h);
      if (ana) DestroyWindow(ana);
    } else if (LOWORD(w) == KP_DURSUN) {
      for (int i = KP_KALSIN; i <= KP_VAZGEC; i++) EnableWindow(GetDlgItem(h, i), FALSE);
      std::string c;
      DWORD kod = 0;
      arkada([&] {
        c = calistirIs(jjnetKomutu({L"stop", L"--data", kapanKlasor, L"--port", std::to_wstring(kapanKapi)}), "", kod);
      });
      if (!kod) {
        if (kapanPencere) DestroyWindow(kapanPencere);
        if (ana) DestroyWindow(ana);
      } else {
        kayit("kapanis: dugum durmadi: %s", kendiSozu(c).c_str());
        if (!kapanPencere) return 0;
        kapanDurum = D(L"Düğüm durdurulamadı, hâlâ çalışıyor. Yeniden dene ya da çalışır bırak.");
        for (int i = KP_KALSIN; i <= KP_VAZGEC; i++) EnableWindow(GetDlgItem(h, i), TRUE);
        panelCiz(kapanPan);
        InvalidateRect(h, nullptr, FALSE);
      }
    } else if (LOWORD(w) == KP_VAZGEC || LOWORD(w) == IDCANCEL) DestroyWindow(h);
    return 0;
  case WM_TIMER:
    if (kapanIs && !(birakilan() & kapanIs)) DestroyWindow(h); // it is done meanwhile: the question is no longer true
    else if (!kapanIs) kapanDursunMu();
    return 0;
  case WM_CLOSE: DestroyWindow(h); return 0;
  case WM_DESTROY:
    kapanPencere = nullptr;
    kapanIs = 0;
    kapanBitti();
    panelKapat(kapanPan);
    return 0;
  }
  return DefWindowProcW(h, m, w, l);
}
static bool kapanPenceresi() {
  if (kapanPencere) {
    SetForegroundWindow(kapanPencere);
    return true;
  }
  kapanDurum.clear();
  if (!panelAc(kapanPan, L"JJKapanis", korunan<kapanIslem>, D(L"JJ kapanıyor"), 720, 392, 0, kapanCizim)) return false;
  kapanPencere = kapanPan.p;
  HWND v = panelDugme(kapanPan, D(L"Çalışsın, resim kapansın"), KP_KALSIN, 1, 56, 290, 256, 52);
  panelDugme(kapanPan, D(L"Düğümü de durdur"), KP_DURSUN, 0, 328, 290, 190, 52);
  panelDugme(kapanPan, D(L"Vazgeç"), KP_VAZGEC, 0, 534, 290, 130, 52);
  kapanDursunMu();
  SetTimer(kapanPencere, 1, 500, nullptr);
  panelCiz(kapanPan);
  panelGoster(kapanPan);
  if (!denemeKay) SetFocus(v);
  return true;
}
static bool kapanisIletisi(MSG& m) {
  const bool tus = m.message >= WM_KEYFIRST && m.message <= WM_KEYLAST, fare = m.message >= WM_MOUSEFIRST && m.message <= WM_MOUSELAST;
  if (!kapanPencere || (!tus && !fare) || (m.hwnd != kapanPencere && !IsChild(kapanPencere, m.hwnd))) return false;
  if (!pencereIletisi(kapanPencere, m)) {
    TranslateMessage(&m);
    DispatchMessageW(&m);
  }
  return true;
}
// What is let through while a job is waited for: the question before closing; leaving a room or a window with Esc, except where that would hide how the job ends; hiding the desk; moving and sizing
// the picture; in the window of the icon the rows for size, place, waves, always on top, the watched address, the two logs and closing (which asks); the key Tab in a room; and letters for a room that
// is only reading its list. None of it begins a job; whoever waits looks afterwards whether his window and his room are still there
static bool kartMi(HWND h);
static bool beklerkenIletisi(MSG& m) {
  if (kapanisIletisi(m) || (m.message == WM_NCMOUSEMOVE && kapanPencere && m.hwnd == kapanPencere)) return true;
  const bool tus = m.message == WM_KEYDOWN || m.message == WM_KEYUP || m.message == WM_CHAR || m.message == WM_DEADCHAR,
             fare = m.message == WM_MOUSEMOVE || m.message == WM_LBUTTONDOWN || m.message == WM_LBUTTONUP || m.message == WM_LBUTTONDBLCLK;
  if (!tus && !fare && m.message != WM_MOUSEWHEEL) return false;
  auto icinde = [&](HWND p) { return p && (m.hwnd == p || IsChild(p, m.hwnd)) && IsWindowEnabled(p); };
  auto gonder = [&] {
    TranslateMessage(&m);
    DispatchMessageW(&m);
    return true;
  };
  if (!tus && kartMi(m.hwnd)) return gonder(); // a card or a light of another room: a click there begins no job (haberAc)
  if (!tus && ((ana && m.hwnd == ana) || (perde && m.hwnd == perde))) return gonder();
  if (m.message == WM_MOUSEWHEEL) return false;
  if (tus && icinde(ozPencere) && odaTusu(m)) return true; // held down since before the room was there; and every key counts for the edges, as in the main loop
  if (m.message == WM_KEYDOWN && m.wParam == VK_ESCAPE && sahne && m.hwnd == sahne) { // on the way the keys are there (sahneIslem)
    odaKapat();
    return true;
  }
  if (m.message == WM_KEYDOWN && m.wParam == VK_ESCAPE)
    for (HWND p : {ozPencere, durumPencere, tepsiPencere, takasPencere})
      if (icinde(p)) {
        if ((p == durumPencere && agGeciyor) || (p == takasPencere && takasIlanVeriliyor())) return false;
        SendMessageW(p, WM_COMMAND, IDCANCEL, 0);
        return true;
      }
  const int kim = GetDlgCtrlID(m.hwnd), ayar = kim - KT_BAS;
  const bool sekme = (m.message == WM_KEYDOWN || m.message == WM_KEYUP) && m.wParam == VK_TAB; // only moves the focus
  if (icinde(takasPencere) && kim == TK_GIZLE) return fare ? gonder() : pencereIletisi(takasPencere, m) || gonder();
  if (icinde(tepsiPencere) && (sekme || (ayar > 0 && ayar != 13 && !isBaslatir(ayar)))) return fare ? gonder() : pencereIletisi(tepsiPencere, m) || gonder();
  if (!icinde(ozPencere) || m.hwnd == ozPencere) return false;
  bool olur = m.hwnd == ozCik || sekme;
  if (!olur && odaOkuyor) {
    const LONG_PTR st = GetWindowLongPtrW(m.hwnd, GWL_STYLE);
    olur = m.hwnd == ozParola || m.hwnd == ozHesap || m.hwnd == ozAlan[0] || m.hwnd == ozAlan[1] || m.hwnd == ozAlan[2];
    if (tus && (m.wParam == VK_RETURN && !(st & ES_WANTRETURN))) olur = false; // it would press the button
  }
  return olur && (fare ? gonder() : pencereIletisi(ozPencere, m) || gonder());
}
// Why Windows should not end now; nullptr: nothing runs that must not be cut off
static const wchar_t* kapanmaz() {
  if (takasYaz && (takasSuren() || (takasBekler && takasG == TG_ONAY && takasSart.adim != "take-offer"))) return D(L"Bir takas sürüyor. Bilgisayar kapanırsa takas ilerlemez, para kaybedilebilir.");
  const int is = surenIs();
  if (is & 1) return D(L"Bir isim alınıyor. Yarıda kalırsa depozito yanabilir.");
  return is ? D(L"Bir ödeme ya da isim devri gönderiliyor. Sonucu daha gelmedi.") : nullptr;
}
// While such work runs, closing and changing the network ask first. true: not now. ag: the network to go to, nothing: the program closes
static bool isDurdurur(const AgSecenek* ag) {
  const int kalan = kapanKalan();
  if (!kalan) return false;
  const KapanSoz soz;
  if (kapanPencere) DestroyWindow(kapanPencere);
  soz.geri();
  kapanIs = kalan & 1 ? 1 : kalan & 2 ? 2 : kalan & 8 ? 8 : 4;
  kapanDevir = !paraYolda[1];
  if (kapanIs == 4) kapanAd = yaziYeri();
  else {
    std::lock_guard<std::mutex> k(isimKilit);
    kapanAd = isimYaz(isimAdi);
  }
  kapanGec = ag != nullptr;
  if (ag) kapanAg = *ag;
  if (!panelAc(kapanPan, L"JJKapanis", korunan<kapanIslem>, kapanIs != 4 ? D(L"JJ: iş sürüyor") : ag ? D(L"JJ: ağ değişiyor") : D(L"JJ kapanıyor"), 720, 392, 0, kapanCizim)) {
    kapanIs = 0;
    kapanBitti();
    return true;
  }
  kapanPencere = kapanPan.p;
  HWND v = panelDugme(kapanPan, kapanIs == 4 ? D(L"Vazgeç") : D(L"Bitmesini bekle"), KP_VAZGEC, 1, 56, 290, 200, 52);
  panelDugme(kapanPan, ag ? D(L"Yine de ağı değiştir") : D(L"Yine de kapat"), KP_BIRAK, 0, 272, 290, 210, 52);
  panelCiz(kapanPan);
  panelGoster(kapanPan);
  if (!denemeKay) SetFocus(v);
  SetTimer(kapanPencere, 1, 500, nullptr);
  kayit("is suruyor (%d): once soruluyor", kapanIs);
  return true;
}
static void kapat() {
  kapanKur = false;
  kapatSur();
}
static void kapatSur() { // the wish as it stands: begun above, or after a yes to one of its questions
  if (isDurdurur(nullptr)) return;
  if (takasDurdurur()) return; // while a swap is locked its window asks first
  if (kapanKur) {
    kapanKur = false;
    kurulumAc();
    return;
  }
  kapanKlasor.clear();
  const std::wstring benim = baslattigim();
  if (!benim.empty() && (agVar || agAciliyor || kapiDinliyor(agKapi))) { // it also runs while it opens its chain, and when it answers late
    std::lock_guard<std::mutex> k(agListeKilit);
    for (const AgSecenek& a : agListe)
      if (a.kapi == agKapi && a.klasor == Ham(benim)) {
        kapanKlasor = benim;
        kapanKapi = a.kapi;
        kapanAd = agAdi(a);
      }
  }
  if (kapanKlasor.empty() || !kapanPenceresi()) DestroyWindow(ana);
}
// ---------------------------------------------------------------- starting with Windows: off at first, switched on only in the menu (the user's own Run entry; it starts the picture without options, which then goes to the network chosen last and to the address watched there)
#ifdef JJ_DENETIM
static const wchar_t* ACILIS = L"Software\\JJDeneme\\Run"; // the check build does not touch the real entry
#else
static const wchar_t* ACILIS = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
#endif
static std::wstring acilisKomut() { return Komut(resimKomutu()).satir(); }
static std::wstring acilisOku() {
  DWORD n = 0;
  if (RegGetValueW(HKEY_CURRENT_USER, ACILIS, L"JJ", RRF_RT_REG_SZ, nullptr, nullptr, &n) != ERROR_SUCCESS || n > 65536) return L"";
  std::wstring t(n / sizeof(wchar_t) + 1, L'\0');
  n = (DWORD)(t.size() * sizeof(wchar_t));
  if (RegGetValueW(HKEY_CURRENT_USER, ACILIS, L"JJ", RRF_RT_REG_SZ, nullptr, &t[0], &n) != ERROR_SUCCESS) return L"";
  return t.c_str();
}
static bool acilisVar() { // the entry is ours if it starts this file as the picture, whatever options stand behind that. One for a copy somewhere else does not count as "on"
  const std::wstring t = acilisOku();
  if (t.empty()) return false;
  int k = 0;
  LPWSTR* v = CommandLineToArgvW(t.c_str(), &k);
  const std::vector<std::wstring> l = resimKomutu();
  bool ayni = v && k >= (int)l.size();
  for (size_t i = 0; ayni && i < l.size(); i++) ayni = !_wcsicmp(v[i], l[i].c_str());
  LocalFree(v);
  return ayni;
}
static LSTATUS acilisKoy(bool ac) {
  const std::wstring k = acilisKomut();
  const LSTATUS s = ac ? RegSetKeyValueW(HKEY_CURRENT_USER, ACILIS, L"JJ", REG_SZ, k.c_str(), (DWORD)((k.size() + 1) * sizeof(wchar_t)))
                       : RegDeleteKeyValueW(HKEY_CURRENT_USER, ACILIS, L"JJ");
  kayit("acilista baslama: %s, sonuc %ld", ac ? D("acik") : D("kapali"), (long)s);
  return s;
}
static void acilisDuzelt() { // an entry with options would go before what was chosen since: only the plain one stays, and what the old one said goes into the settings first
  const std::wstring t = acilisOku();
  if (!acilisVar() || t == acilisKomut()) return;
  int n = 0, kapi = 0;
  std::string adres;
  LPWSTR* v = CommandLineToArgvW(t.c_str(), &n);
  for (int i = (int)resimKomutu().size(); v && i + 1 < n; i++)
    if (!wcscmp(v[i], L"--ag")) kapi = _wtoi(v[++i]);
    else if (!wcscmp(v[i], L"--izle-adres")) adres = izleSade(v[++i]);
  LocalFree(v);
  if (kapi < 1 || kapi > 65535) kapi = 0;
  const int secilen = _wtoi(agAyar(L"kapi").c_str());
  bool oldu = !kapi || secilen || agAyarYaz(L"kapi", std::to_wstring(kapi));
  if (jj1Dogru(adres))
    if (const std::wstring yer = izleBekler(kapi ? kapi : secilen ? secilen : 7801); izleOku(yer).empty()) oldu = izleYaz(yer, L"?" + genis(adres)) && oldu;
  if (oldu) acilisKoy(true);
  else kayit("acilista baslama: eski kaydin secenekleri yazilamadi, kayit oldugu gibi kaldi");
}
static void acilisYaz(bool ac) {
  if (acilisKoy(ac) != ERROR_SUCCESS) bilgi(D(L"Windows bu ayarı kaydetmedi; değişiklik olmadı."));
}
