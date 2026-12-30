// ---------------------------------------------------------------- the window
static HINSTANCE ornek;
static HWND ana = nullptr;
static bool resimGizli = false; // a room is open: the picture is hidden, and its curtain with it
static HDC bellek = nullptr;
static HBITMAP esleme = nullptr;
static bool ustte = false, tamCiz = true, surukleniyor = false;
static int merkezX = 0, merkezY = 0;
static float hedefOl = 0.5f;
static POINT surukBas;
static int surukMX, surukMY;
static std::atomic<bool> kareBekliyor{false};
static LARGE_INTEGER saatHizi, saatBas;
static double sonKare = 0, olcumMs = 0;
static int olcumAdet = 0, olcumTam = 0;
static double simdiMs() {
  LARGE_INTEGER t;
  QueryPerformanceCounter(&t);
  return (t.QuadPart - saatBas.QuadPart) * 1000.0 / saatHizi.QuadPart;
}

// ---- view: the part of the picture that is on the screen. Surface = the picture's box cut with the screen: if the picture is larger only the visible part is drawn.
struct Gorus {
  int sol, ust, w, h;
  float ox, oy;
};
static const float OL_EN_AZ = 0.18f, OL_EN_COK = 5.0f;
static bool gorusKirp = false, gorusKirli = false, onizleme = false;
static RECT gorusEkran{0, 0, 0, 0};
static int penSol = 0, penUst = 0; // onizleme (preview): 'sabit' is the last sharp drawing, scaled (the sharp one is being drawn in the background)
static double sonDegisim = 0, sonKeskinMs = 1000, enUzunKare = 0;
static HWND perde = nullptr;
static POINT tekerYer{0, 0};
static float tekerU = 0, tekerV = 0;
static std::vector<uint32_t> keskinBuf;
static int kPW = 0, kPH = 0;
static float kOl = 1, kOx = 0, kOy = 0; // the last sharp drawing: while the view changes the preview is scaled from it
static Gorus gorusHesapla(float o, int mx, int my) {
  int l = (int)floorf(mx - (float)(GX - enSol + KENAR) * o), t = (int)floorf(my - (float)(GY - enUst + KENAR) * o);
  int r = l + (int)ceilf((enSag - enSol + 2 * KENAR) * o), b = t + (int)ceilf((enAlt - enUst + 2 * KENAR) * o);
  if (gorusKirp) {
    l = std::max(l, (int)gorusEkran.left);
    t = std::max(t, (int)gorusEkran.top);
    r = std::min(r, (int)gorusEkran.right);
    b = std::min(b, (int)gorusEkran.bottom);
  }
  if (r <= l) r = l + 1;
  if (b <= t) b = t + 1;
  return {l, t, r - l, b - t, (float)(mx - l), (float)(my - t)};
}
static RECT butunEkran() { // all monitors together
  const int x = GetSystemMetrics(SM_XVIRTUALSCREEN), y = GetSystemMetrics(SM_YVIRTUALSCREEN);
  return {x, y, x + GetSystemMetrics(SM_CXVIRTUALSCREEN), y + GetSystemMetrics(SM_CYVIRTUALSCREEN)};
}
static void ekranOku() { gorusEkran = butunEkran(); }
static void boyutHesapla() {
  Gorus g = gorusHesapla(ol, merkezX, merkezY);
  penSol = g.sol;
  penUst = g.ust;
  PW = g.w;
  PH = g.h;
  ox = g.ox;
  oy = g.oy;
}
static std::wstring ayarYolu() {
  if (!agKlasor.empty()) return agKlasor + L"\\yasayan-resim.ini";
#ifdef JJ_DENETIM
  return L""; // a check build without a folder of its own has no settings: those of the user are neither read nor written nor deleted
#else
  wchar_t y[MAX_PATH];
  if (FAILED(SHGetFolderPathW(nullptr, CSIDL_PROFILE, nullptr, 0, y))) return L"";
  std::wstring k = std::wstring(y) + L"\\JJ";
  CreateDirectoryW(k.c_str(), nullptr);
  return k + L"\\yasayan-resim.ini";
#endif
}
static bool ilkAcilis = false; // there was no settings file: where the icon is, is said once
static std::wstring yerEkran; // the screen, as it was when the user put the picture where it is: only there does a place past its edge mean anything
static std::wstring ekranYazi() {
  const RECT e = butunEkran();
  return std::to_wstring(e.left) + L"," + std::to_wstring(e.top) + L"," + std::to_wstring(e.right) + L"," + std::to_wstring(e.bottom);
}
static bool resimGorunur(float o, int mx, int my) { // a line of the picture would lie on a monitor. Its box is no answer: the corners of that are empty
  auto var = [&](float x, float y) { return MonitorFromPoint(POINT{mx + (int)lroundf((x - (float)GX) * o), my + (int)lroundf((y - (float)GY) * o)}, MONITOR_DEFAULTTONULL) != nullptr; };
  return std::any_of(dallar.begin(), dallar.end(), [&](const Dal& d) {
    for (size_t i = 0; i + 1 < d.p.size(); i += 2)
      if (var(d.p[i], d.p[i + 1])) return true;
    return false;
  });
}
static void varsayilanYer() {
  yerEkran = ekranYazi();
  merkezX = GetSystemMetrics(SM_CXSCREEN) / 2;
  merkezY = GetSystemMetrics(SM_CYSCREEN) / 2;
  ol = hedefOl = GetSystemMetrics(SM_CYSCREEN) / (float)GH;
} // exactly on top of the shape in the wallpaper
static bool haberAcik = true; // a new message or mail is said by a notice (a row in the window of the icon)
static void ayarOku() {
  varsayilanYer();
  std::wstring y = ayarYolu();
  if (y.empty() || GetFileAttributesW(y.c_str()) == INVALID_FILE_ATTRIBUTES) {
    ilkAcilis = true;
    return;
  }
  int x = GetPrivateProfileIntW(L"pencere", L"x", merkezX, y.c_str()), yy = GetPrivateProfileIntW(L"pencere", L"y", merkezY, y.c_str()),
      o = GetPrivateProfileIntW(L"pencere", L"olcek", 0, y.c_str());
  if (o >= 180 && o <= (int)(OL_EN_COK * 1000)) ol = hedefOl = o / 1000.f;
  wchar_t e[60];
  GetPrivateProfileStringW(L"pencere", L"ekran", L"", e, 60, y.c_str());
  const RECT s = butunEkran();
  if ((x > s.left && x < s.right && yy > s.top && yy < s.bottom) || (yerEkran == e && resimGorunur(ol, x, yy))) { // its middle can lie past the edge: the user has dragged it there. On another screen that can be a monitor that is gone
    merkezX = x;
    merkezY = yy;
    yerEkran = e;
  }
  ustte = GetPrivateProfileIntW(L"pencere", L"ustte", 0, y.c_str()) != 0;
  dalga = GetPrivateProfileIntW(L"pencere", L"dalga", 1, y.c_str()) != 0;
  haberAcik = GetPrivateProfileIntW(L"pencere", L"haber", 1, y.c_str()) != 0;
}
static void ayarYaz() {
  if (denetim) return;
  std::wstring y = ayarYolu();
  if (y.empty()) return;
  auto yaz = [&](const wchar_t* ad, int v) { WritePrivateProfileStringW(L"pencere", ad, std::to_wstring(v).c_str(), y.c_str()); };
  yaz(L"x", merkezX);
  yaz(L"y", merkezY);
  WritePrivateProfileStringW(L"pencere", L"ekran", yerEkran.c_str(), y.c_str());
  yaz(L"olcek", (int)lroundf(ol * 1000));
  yaz(L"ustte", ustte);
  yaz(L"dalga", dalga);
  yaz(L"haber", haberAcik);
  yaz(L"dil", dilAyari);
}
static void sun(const RECT* k) {
  POINT sifir{0, 0}, yer{penSol, penUst};
  SIZE b{PW, PH};
  BLENDFUNCTION bf{AC_SRC_OVER, 0, 255, AC_SRC_ALPHA}; // place, size and image change in one go
  UPDATELAYEREDWINDOWINFO i{};
  i.cbSize = sizeof i;
  i.psize = &b;
  i.hdcSrc = bellek;
  i.pptSrc = &sifir;
  i.pptDst = &yer;
  i.pblend = &bf;
  i.dwFlags = ULW_ALPHA;
  i.prcDirty = k;
  static bool ilk = true, bozuk = false;
  BOOL oldu = UpdateLayeredWindowIndirect(ana, &i);
  if (ilk || (!oldu && !bozuk)) gunluk(oldu ? "ekrana basildi (%dx%d)" : "ekrana basilamadi (%dx%d), hata %lu", PW, PH, oldu ? 0 : GetLastError());
  ilk = false;
  bozuk = !oldu;
}
static DWORD anaBicim() { // above all others from the moment it is made, if that is chosen: to a program behind others (started with Windows) Server 2022 seems to refuse it later, and SetWindowPos says yes all the same
  return WS_EX_LAYERED | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE | (ustte ? WS_EX_TOPMOST : 0);
}
static HWND enAltPencere() { // of the program's own windows that stay above all others the lowest; none: nullptr
  HWND en = nullptr;
  EnumThreadWindows(
      GetCurrentThreadId(),
      [](HWND h, LPARAM l) -> BOOL {
        wchar_t sinif[16] = L"";
        if (h == ana || h == perde || !IsWindowVisible(h) || !(GetWindowLongW(h, GWL_EXSTYLE) & WS_EX_TOPMOST) || !GetClassNameW(h, sinif, 16) || wcsncmp(sinif, L"JJ", 2)) return TRUE;
        HWND& en = *(HWND*)l;
        for (HWND a = en ? GetWindow(en, GW_HWNDNEXT) : h; a; a = GetWindow(a, GW_HWNDNEXT)) // the order in which they are named is not promised
          if (a == h) {
            en = h;
            break;
          }
        return TRUE;
      },
      (LPARAM)&en);
  return en;
}
static void yerineOtur() { // on the desktop, below other windows; on top if "hep üstte" is chosen, but below the program's own: a picture above them hides their buttons
  SetWindowPos(ana, ustte ? HWND_TOPMOST : HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
  if (const HWND en = ustte ? enAltPencere() : nullptr) SetWindowPos(ana, en, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
  if (!ustte) SetWindowPos(ana, HWND_BOTTOM, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
  if (perde && !resimGizli && IsWindowVisible(perde))
    SetWindowPos(perde, ana, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE); // the curtain is always just below the picture
}
static void yerlestir() { SetWindowPos(ana, nullptr, penSol, penUst, PW, PH, SWP_NOZORDER | SWP_NOACTIVATE); }
static void yuzeyKur() { // drawing surface: made again if the size has changed
  static int yw = 0, yh = 0;
  if (esleme && yw == PW && yh == PH) return;
  if (!bellek) bellek = CreateCompatibleDC(nullptr);
  BITMAPINFO bi{};
  bi.bmiHeader.biSize = sizeof bi.bmiHeader;
  bi.bmiHeader.biWidth = PW;
  bi.bmiHeader.biHeight = -PH;
  bi.bmiHeader.biPlanes = 1;
  bi.bmiHeader.biBitCount = 32;
  void* v = nullptr;
  HBITMAP yeni = CreateDIBSection(bellek, &bi, DIB_RGB_COLORS, &v, nullptr, 0);
  if (!yeni) return;
  SelectObject(bellek, yeni);
  if (esleme) DeleteObject(esleme);
  esleme = yeni;
  piksel = (uint32_t*)v;
  yw = PW;
  yh = PH;
}
static void canliSifirla() {
  onceki.clear();
  kirli.clear();
  for (auto& p : parcalar) p.izN = 0;
  tamCiz = true;
}
static void perdeAyarla();
static void keskinCiz() { // draws the visible part sharp at once (and waits for it): start, "duvar kâğıdına oturt"
  boyutHesapla();
  yuzeyKur();
  double t0 = simdiMs();
  sabitCiz();
  sonKeskinMs = simdiMs() - t0;
  double t1 = simdiMs();
  if (dalga && ol <= 1.0f) dalgaKur();
  else dalgaPx.clear(); // when looking closer (scale above 1) the shape stands still
  gunluk("duran katman: %dx%d piksel, olcek %.3f, cizim %.0f ms, dalga %.0f ms", PW, PH, ol, sonKeskinMs, simdiMs() - t1);
  onizleme = false;
  canliSifirla();
}
// sharp drawing in the background: while the view changes the screen goes on with the preview, the sharp one is drawn on other cores and takes its place when ready
struct KeskinIs {
  Hedef h;
  std::atomic<int> durum{0};
  double ms = 0;
}; // state: 0 empty · 1 being drawn · 2 ready
static KeskinIs kIs;
static void keskinIsBaslat() {
  kIs.h.w = PW;
  kIs.h.h = PH;
  kIs.h.ol = ol;
  kIs.h.ox = ox;
  kIs.h.oy = oy;
  kIs.durum = 1;
  isci("cizim", [] {
    double t0 = simdiMs();
    const bool oldu = korumali("cizim", [] { hedefCiz(kIs.h); });
    kIs.ms = simdiMs() - t0;
    kIs.durum = oldu ? 2 : 0;
  });
}
static void
onizleCiz() { // brings the last sharp drawing to the scale and place of the new view (cheap); the sharp one comes when the view has settled
  sabit.assign((size_t)PW * PH, 0);
  if (kPW < 2 || kPH < 2 || keskinBuf.size() != (size_t)kPW * kPH) return;
  const float r = kOl / ol;
  const long long adim = (long long)(r * 65536), bas = (long long)(((.5f - ox) * r + kOx - .5f) * 65536);
  for (int y = 0; y < PH; y++) {
    float fy = (y + .5f - oy) * r + kOy - .5f;
    int iy = (int)floorf(fy);
    if (iy < 0 || iy >= kPH - 1) continue;
    const uint32_t wy = (uint32_t)((fy - iy) * 256), uy = 256 - wy;
    const uint32_t *s0 = keskinBuf.data() + (size_t)iy * kPW, *s1 = s0 + kPW;
    uint32_t* d = sabit.data() + (size_t)y * PW;
    long long fx = bas;
    for (int x = 0; x < PW; x++, fx += adim) {
      long long ix = fx >> 16;
      if (ix < 0 || ix >= kPW - 1) continue;
      uint32_t a = s0[ix], b = s0[ix + 1], c = s1[ix], e = s1[ix + 1];
      if (!(a | b | c | e)) continue;
      uint32_t wx = (uint32_t)((fx >> 8) & 255), ux = 256 - wx;
      uint32_t rb1 = (((a & 0xFF00FF) * ux + (b & 0xFF00FF) * wx) >> 8) & 0xFF00FF,
               ag1 = ((((a >> 8) & 0xFF00FF) * ux + ((b >> 8) & 0xFF00FF) * wx) >> 8) & 0xFF00FF;
      uint32_t rb2 = (((c & 0xFF00FF) * ux + (e & 0xFF00FF) * wx) >> 8) & 0xFF00FF,
               ag2 = ((((c >> 8) & 0xFF00FF) * ux + ((e >> 8) & 0xFF00FF) * wx) >> 8) & 0xFF00FF;
      d[x] = (((rb1 * uy + rb2 * wy) >> 8) & 0xFF00FF) | ((((ag1 * uy + ag2 * wy) >> 8) & 0xFF00FF) << 8);
    }
  }
}
static void boyutKur() {
  keskinCiz();
  gorusKirli = false;
  perdeAyarla();
  yerlestir();
} // scale or place changed directly: draw sharp at once
static void
gorusTasi() { // the middle has moved: if the whole picture is on the screen the window is moved, otherwise the visible part is drawn again
  Gorus g = gorusHesapla(ol, merkezX, merkezY);
  if (!onizleme && !gorusKirli && g.w == PW && g.h == PH && g.ox == ox && g.oy == oy) {
    penSol = g.sol;
    penUst = g.ust;
    yerlestir();
  } else gorusKirli = true;
}
static void gorusGuncelle(
    double
        simdi) { // in every frame: smooth way to the target of the wheel, and moving. The screen goes on with the preview; the sharp one is drawn in the background and takes its place when ready.
  bool degisti = gorusKirli, yenile = false;
  gorusKirli = false;
  float yeni = ol;
  if (fabsf(hedefOl - ol) > ol * 0.0015f) {
    yeni = ol * powf(hedefOl / ol, 0.38f);
    if (fabsf(hedefOl - yeni) < yeni * 0.008f) yeni = hedefOl;
    degisti = true;
  }
  if (degisti) {
    if (!onizleme) {
      keskinBuf.swap(sabit);
      kPW = PW;
      kPH = PH;
      kOl = ol;
      kOx = ox;
      kOy = oy;
      onizleme = true;
    } // the sharp drawing we have becomes the source of the preview
    if (yeni != ol) {
      ol = yeni;
      merkezX = tekerYer.x - (int)lroundf(tekerU * ol);
      merkezY = tekerYer.y - (int)lroundf(tekerV * ol);
    }
    boyutHesapla();
    yuzeyKur();
    dalgaPx.clear();
    canliSifirla();
    perdeAyarla();
    yenile = true;
    sonDegisim = simdi;
  }
  if (kIs.durum == 2) { // the background drawing is ready: it is the new source
    keskinBuf.swap(kIs.h.px);
    kPW = kIs.h.w;
    kPH = kIs.h.h;
    kOl = kIs.h.ol;
    kOx = kIs.h.ox;
    kOy = kIs.h.oy;
    sonKeskinMs = kIs.ms;
    kIs.durum = 0;
    if (onizleme) yenile = true;
  }
  if (yenile && onizleme) {
    if (kPW == PW && kPH == PH && kOl == ol && kOx == ox && kOy == oy &&
        keskinBuf.size() == (size_t)PW * PH) { // the source was drawn for exactly this view: the view has settled
      sabit.swap(keskinBuf);
      onizleme = false;
      canliSifirla();
      if (dalga && ol <= 1.0f) dalgaKur();
      if (!surukleniyor) ayarYaz();
      gunluk("gorus duruldu: %dx%d piksel, olcek %.3f, keskin cizim %.0f ms (arka planda)", PW, PH, ol, sonKeskinMs);
    } else onizleCiz();
  }
  if (onizleme && kIs.durum == 0)
    keskinIsBaslat(); // the view differs from the source: draw it sharp in the background (the image clears step by step even while the mouse moves)
}
// the icon in the notification area (next to the clock): shows that the program runs; a click opens its menu
static NOTIFYICONDATAW tepsi{};
static UINT tepsiYeniden = 0;
static bool tepsiVar = false;
static std::string dar(const std::wstring& w);
static bool denemeHaberYok = false; // check build: Windows takes nothing for the icon
static bool tepsiGonder(DWORD ne, NOTIFYICONDATAW* t);
static std::wstring yeniYazi() { // unread messages and mail in words: "2 yeni mesaj · 1 yeni mail"
  std::wstring y;
  const int m = yeniKutu[0], l = yeniKutu[1];
  if (m > 0) y = std::to_wstring(m) + (ingilizce && m == 1 ? L" new message" : D(L" yeni mesaj"));
  if (l > 0) y += (y.empty() ? L"" : L" · ") + std::to_wstring(l) + D(L" yeni mail");
  return y;
}
static void tepsiYaz() {
  if (!tepsiVar) return;
  wchar_t t[128];
  if (canli && agVar) swprintf(t, 128, D(L"JJ   ·   blok %d   ·   kesinleşen %d"), blok, agKilitBoy.load());
  else
    swprintf(t, 128,
             demo          ? D(L"JJ   ·   DEMO, sayılar gerçek değil")
             : agAciliyor  ? D(L"JJ   ·   düğüm açılıyor")
             : agAcilamadi ? D(L"JJ   ·   düğüm açılamadı")
                           : D(L"JJ   ·   düğüme ulaşılamıyor"));
  {
    std::lock_guard<std::mutex> k(agKilit);
    if (canli && agVar && !agNotlar.empty()) swprintf(t + wcslen(t), 128 - wcslen(t), D(L"   ·   %d not"), (int)agNotlar.size());
  }
  {
    const std::wstring y = yeniYazi();
    if (!y.empty() && wcslen(t) + y.size() + 8 < 128) {
      wcscat(t, L"   ·   ");
      wcscat(t, y.c_str());
    }
  }
  if (wcscmp(t, tepsi.szTip)) {
    wcscpy(tepsi.szTip, t);
    tepsi.uFlags = NIF_TIP;
    tepsiGonder(NIM_MODIFY, &tepsi);
  }
}
static void haberYeniden();
static void tepsiKoy() { // at the start, when the taskbar is there anew, and again as long as Windows does not take it (haberBak)
  static int dendi = -1;
  if (tepsi.hIcon) DestroyIcon(tepsi.hIcon);
  tepsi = NOTIFYICONDATAW{};
  tepsi.cbSize = sizeof tepsi;
  tepsi.hWnd = ana;
  tepsi.uID = 1;
  tepsi.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
  tepsi.uCallbackMessage = WM_APP + 7;
  tepsi.hIcon = (HICON)LoadImageW(ornek, MAKEINTRESOURCEW(1), IMAGE_ICON, GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), 0);
  wcscpy(tepsi.szTip, L"JJ");
  tepsiGonder(NIM_DELETE, &tepsi); // one that is still there would be in the way of the new one
  tepsiVar = tepsiGonder(NIM_ADD, &tepsi);
  const DWORD hata = GetLastError();
  if (!tepsiYeniden) tepsiYeniden = RegisterWindowMessageW(L"TaskbarCreated");
  if (dendi != (int)tepsiVar) kayit(tepsiVar ? D("bildirim alani simgesi kondu") : D("bildirim alani simgesi KONAMADI (hata %lu)"), hata);
  dendi = tepsiVar;
  haberYeniden();
}
static void kare() {
  double simdi = simdiMs();
  float dt = (float)std::min(100.0, simdi - sonKare) / 1000;
  sonKare = simdi;
  gorusGuncelle(simdi);
  olaylar(dt);
  bool tam = tamCiz;
  tamCiz = false;
  kareCiz(simdi, dt, tam);
  sun(nullptr);
  olcumMs += simdiMs() - simdi;
  enUzunKare = std::max(enUzunKare, simdiMs() - simdi);
  if (++olcumAdet == 300) {
    tepsiYaz();
    gunluk("kare: ortalama %.2f ms, 300 karenin %d tanesi genis alan, %d parca", olcumMs / 300, olcumTam, (int)parcalar.size());
    olcumAdet = olcumTam = 0;
    olcumMs = 0;
  }
}
static void kasaPenceresiAc();
static void durumPenceresiAc();
static std::wstring kasaDosyasi();
static bool kasaYok();
static bool agDenemeMi();
static std::wstring cuzdanKasasi();
static void ozellikAc(int renk);
static void odaKapat();
static void kendiSor();
static void kapiPenceresiAc();
static void kutuHaber(int ne);
enum { HB_MESAJ = 1, HB_MAIL = 2, HB_SONUC = 4, HB_SORU = 8, HB_TAKAS = 16, HB_YARIM = 32, HB_UYARI = 64 }; // news.h: a message, a mail, work that has ended, a question of the swap desk, anything else of that desk, a purchase of a name that was cut off
static void haberVer(int oda, const wchar_t* ust, const std::wstring& y, int kutu = 0);
static bool haberGeri(int kutu, int oda = -1);
static void acikBasla(HWND pencere, bool resimde = false), acikBitti(HWND pencere); // tray.h: a menu (nullptr; resimde: the one on the picture) or the window of the icon opens · it is closed
static std::wstring odaYeni(int renk, const wchar_t* ara = L"\t"); // room.h: what a row that leads to this room says of it; in a menu a tab is no more than a space (menuYazi)
static void haberGeldi();
static void odaSec(int renk);
static void zincirKart(bool baska);
static void kartSil(int odalar, bool isikDa);
static bool haberTiklandi(UINT ne);
static void haberDondu(), haberSor(); // news.h: the user is back at this program · asks soon whether the screen is free
enum { PAROLA_SAAT = 3 }; // timer of the main window: watch.h
static void parolaBekci(ULONGLONG simdi, bool ayrildi);
static void parolaBos();
static bool kasaAyrildi();
static void oturumDinle(HWND h);
static void ayrilisBak(UINT m, WPARAM w);
static void oturumDagit(); // talk.h
static void oturumTam(int no);
static void oturumHaber();
static void moGeldi(int w, LPARAM no);
struct AgSecenek {
  int kapi;
  Ham klasor;
  std::string ad;
  bool acik, deneme;
  int maden;
  int asil = -1; // a chain without a name: 1 the real one, 0 another, -1 not known
  std::string ozet; // digest of the rules: of the folder if there is one, otherwise of the node
};
static std::mutex agListeKilit;
static std::vector<AgSecenek> agListe;
static std::wstring agAdi(const AgSecenek& a);
static void agGec(const AgSecenek& a);
static void kapat();
static bool acilisVar();
static void acilisYaz(bool ac);
static std::wstring dugumKaydiYolu();
static std::wstring dugumGunlugu() {
  std::wstring k;
  {
    std::lock_guard<std::mutex> l(agListeKilit);
    for (const AgSecenek& a : agListe)
      if (a.kapi == agKapi && !a.klasor.empty()) k = yolu(a.klasor) + L"\\dugum.txt";
  }
  return !k.empty() && GetFileAttributesW(k.c_str()) != INVALID_FILE_ATTRIBUTES ? k : dugumKaydiYolu();
} // output of the node the picture started, otherwise that of the supervisor
static void dilKur();
static bool pencereAcik();
static void isimBitti();
static void yarimGeldi(bool ilk);
static void isimAdimiGoster();
static void kalanSoyle();
static void haberKapan(), haberGider();
static bool izleniyor();
static void izleBirak();
static void izleYeniden();
static void menuYap(int c, POINT p);
static int secimSuruyor = 0; // a notice or a row of the menu is being followed: the mouse at an edge of a room means nothing then
struct Sayan { // counts as long as it is there
  int& n;
  explicit Sayan(int& sayi) : n(sayi) { n++; }
  ~Sayan() { n--; }
};
static void takasAc();
static void tepsiPenceresiAc(POINT f, bool dugme);
#ifdef JJ_DENETIM
static bool denemeMenu = false; // check build: where the mouse is when the menu opens; on a desktop that nobody sees it is nowhere
static POINT denemeMenuYer{0, 0};
#endif
static HMENU menuKur() {
  const bool mesgul = beklenen > 0; // what would begin a second job waits until the first is done
  HMENU m = CreatePopupMenu();
  wchar_t s[200];
  swprintf(s, 200, D(L"%d blok · %d JJ basıldı · %d işlem · %d mesaj · %d mail · %d site ve isim"), blok, basilan, islemSayisi, mesajSayisi,
           mailSayisi, siteSayisi);
  if (canli || demo) menuEkle(m, MF_STRING | MF_GRAYED, 0, s); // without a node there are no numbers yet: not known is not 0
  std::string ad, odul, surum;
  int notSayisi;
  {
    std::lock_guard<std::mutex> k(agKilit);
    ad = agAd;
    odul = agOdulAdres;
    surum = agSurum;
    notSayisi = (int)agNotlar.size();
  }
  {
    std::lock_guard<std::mutex> k(agListeKilit);
    for (const AgSecenek& a : agListe)
      if (a.kapi == agKapi) {
        menuEkle(m, MF_STRING | MF_GRAYED, 0, (D(L"Ağ: ") + agAdi(a)).c_str());
        break;
      }
  }
  if (canli && !agVar) swprintf(s, 200, D(L"Düğüm cevap vermiyor; sayılar son görülen"));
  else if (canli)
    swprintf(s, 200, agDenemeMi() ? D(L"Deneme ağı: buradaki JJ'lerin para değeri yok · düğüm %s") : D(L"Düğüm: %s (sayılar ağdan)"), genis(ad, 40).c_str());
  else if (demo) swprintf(s, 200, D(L"DEMO: olaylar ve sayılar gerçek değil"));
  else swprintf(s, 200, D(L"Düğüm bulunamadı (kapı %d); resim bekliyor"), agKapi);
  menuEkle(m, MF_STRING | MF_GRAYED, 0, s);
  if (canli && agKazdigi > 0) {
    swprintf(s, 200, D(L"Bu düğüm açıldığından beri %d blok buldu"), agKazdigi.load());
    menuEkle(m, MF_STRING | MF_GRAYED, 0, s);
  }
  if (canli && jj1Dogru(odul)) {
    if (agKesin >= 0)
      swprintf(s, 200, D(L"Kazma cüzdanı: %s · %.2f JJ (kesin %.2f)"), adresKisa(odul).c_str(),
               agBakiye.load() / 1e8, std::min(agKesin.load(), agBakiye.load()) / 1e8);
    else
      swprintf(s, 200, D(L"Kazma cüzdanı: %s · %.2f JJ"), adresKisa(odul).c_str(),
               agBakiye.load() / 1e8);
    menuEkle(m, MF_STRING | MF_GRAYED, 0, s);
  }
  if (const std::wstring iz = izleOzet(); canli && !iz.empty()) menuEkle(m, MF_STRING | MF_GRAYED, 0, iz.c_str());
  if (izleniyor()) menuEkle(m, MF_STRING, 15, D(L"Öbür bilgisayarı izlemeyi bırak"));
  if (canli && agKilitBoy > 0) {
    swprintf(s, 200, D(L"Kesinleşen blok: %d / %d (geri alınamaz)"), agKilitBoy.load(), blok);
    menuEkle(m, MF_STRING | MF_GRAYED, 0, s);
  }
  if (agAcilamadi) wcscpy(s, D(L"Ağın durumu: düğüm açılamadı…"));
  else if (notSayisi) swprintf(s, 200, D(L"Ağın durumu: %d not…"), notSayisi);
  else wcscpy(s, D(L"Ağın durumu…"));
  menuEkle(m, MF_STRING | (mesgul ? MF_GRAYED : 0), 8, s);
  menuEkle(m, MF_SEPARATOR, 0, nullptr);
  menuEkle(m, MF_STRING | (mesgul ? MF_GRAYED : 0), 20, (D(L"Kehribar: cüzdan ve kazma…") + odaYeni(0, L" \u00B7 ")).c_str());
  menuEkle(m, MF_STRING | (mesgul ? MF_GRAYED : 0), 21, (D(L"Turkuaz: mesaj…") + odaYeni(1, L" \u00B7 ")).c_str());
  menuEkle(m, MF_STRING | (mesgul ? MF_GRAYED : 0), 22, (D(L"Yeşil: mail…") + odaYeni(2, L" \u00B7 ")).c_str());
  menuEkle(m, MF_STRING | (mesgul ? MF_GRAYED : 0), 23, (D(L"Menekşe: site ve isim…") + odaYeni(3, L" \u00B7 ")).c_str());
  menuEkle(m, MF_SEPARATOR, 0, nullptr);
  menuEkle(m, MF_STRING, 4, D(L"Büyüt"));
  menuEkle(m, MF_STRING, 5, D(L"Küçült"));
  menuEkle(m, MF_STRING, 3, D(L"Duvar kâğıdına oturt"));
  menuEkle(m, MF_STRING | (dalga ? MF_CHECKED : 0), 7, D(L"Dalgalanma"));
  menuEkle(m, MF_STRING | (ustte ? MF_CHECKED : 0), 2, D(L"Hep üstte"));
  menuEkle(m, MF_STRING | (haberAcik ? MF_CHECKED : 0), 14, D(L"Yeni mesaj ve maili bildir"));
  menuEkle(m, MF_STRING | (acilisVar() ? MF_CHECKED : 0) | (mesgul ? MF_GRAYED : 0), 10, D(L"Windows açılınca başla"));
  menuEkle(m, MF_SEPARATOR, 0, nullptr);
  if (kasaYok()) menuEkle(m, MF_STRING | (mesgul ? MF_GRAYED : 0), 6, D(L"Cüzdan kur…"));
  else menuEkle(m, MF_STRING | MF_GRAYED, 0, cuzdanKasasi().empty() ? agAsil == 0 ? D(L"Cüzdan: bu ağ tanınmıyor") : D(L"Cüzdan: düğüm cevap vermiyor") : D(L"Bu ağdaki cüzdanın kurulu"));
  menuEkle(m, MF_STRING | (pencereAcik() ? MF_GRAYED : 0), 13, ingilizce ? L"Türkçe" : L"English");
  menuEkle(m, MF_STRING, 11, D(L"Günlüğü aç"));
  if (GetFileAttributesW(dugumGunlugu().c_str()) != INVALID_FILE_ATTRIBUTES) menuEkle(m, MF_STRING, 12, D(L"Düğümün günlüğünü aç"));
  menuEkle(m, MF_SEPARATOR, 0, nullptr);
  menuEkle(m, MF_STRING, 9, D(L"Kapat"));
  return m;
}
static bool klavyeGeriMi(HWND once, HWND simdi) { // a window of the program had the keyboard before the menu, and the picture, which does nothing with it, has it now
  return once && once != ana && simdi == ana && GetWindowThreadProcessId(once, nullptr) == GetCurrentThreadId() && IsWindowVisible(once) && IsWindowEnabled(once);
}
static void menuAc(bool simge) { // simge: opened at the icon next to the clock, otherwise on the picture
  kayit("menu acildi: %s", simge ? D("simgede") : D("resimde")); // first of all: a click that brings no menu and not this line has not reached the program
  POINT p{merkezX, merkezY};
  GetCursorPos(&p);
#ifdef JJ_DENETIM
  if (denemeMenu) p = denemeMenuYer;
#endif
  const Sayan secim(secimSuruyor); // while it stands open too
  const HMENU m = menuKur();
  acikBasla(nullptr, !simge);
  const HWND once = GetForegroundWindow(); // the picture takes the keyboard for the menu
  SetForegroundWindow(ana); // refused while a notice of Windows has the keyboard: the menu opens without it then (acikBak)
  int c = TrackPopupMenu(m, TPM_RETURNCMD | TPM_RIGHTBUTTON, p.x, p.y, 0, ana, nullptr);
  acikBitti(nullptr);
  DestroyMenu(m);
  if (simge) p = POINT{merkezX, merkezY}; // the mouse is beside the clock: the picture grows where it stands and does not wander towards that corner
  menuYap(c, p);
  if (klavyeGeriMi(once, GetForegroundWindow())) SetForegroundWindow(once); // the menu has opened nothing: Esc closes that window again, as before the menu
}
static bool isBaslatir(int c) { return c == 6 || c == 8 || c == 10 || c >= 20; } // the rows that open a window with work of its own (8 asks jjnet for its version; 10 a box if Windows refuses, and with a box every window takes presses): not while a job is waited for
static void menuYap(int c, POINT p) { // the right-click menu and the window of the icon do the same things
  if (beklenen > 0 && isBaslatir(c)) return; // a job began while the menu was open
  const Sayan secim(secimSuruyor);
  if (c == 2) ustte = !ustte;
  if (c == 14) {
    haberAcik = !haberAcik;
    if (!haberAcik) {
      haberGeri(HB_MESAJ | HB_MAIL);
      kartSil(15, false);
    }
  }
  if (c == 7) {
    dalga = !dalga;
    if (dalga && dalgaPx.empty() && !onizleme && ol <= 1.0f) dalgaKur();
  }
  if (c == 3) {
    varsayilanYer();
    boyutKur();
  }
  if (c == 4 || c == 5) {
    tekerYer = p;
    tekerU = (p.x - merkezX) / ol;
    tekerV = (p.y - merkezY) / ol;
    yerEkran = ekranYazi();
    hedefOl = std::clamp(hedefOl * (c == 4 ? 1.3f : 1 / 1.3f), OL_EN_AZ, OL_EN_COK);
  } // towards the point where the menu was opened; gorusGuncelle moves smoothly
  if (c == 6) kasaPenceresiAc();
  if (c == 8) durumPenceresiAc();
  if (c >= 20 && c <= 23) odaSec(c - 20);
  if (c == 24) takasAc();
  if (c == 11 || c == 12)
    ShellExecuteW(nullptr, L"open", (sistemKlasoru() + L"\\notepad.exe").c_str(), Komut({c == 11 ? kayitYolu() : dugumGunlugu()}).satir().c_str(), nullptr, SW_SHOWNORMAL);
  if (c == 13) {
    dilAyari = ingilizce ? 1 : 2;
    dilKur();
  }
  if (c == 15) izleBirak();
  if (c == 9) {
    kapat();
    return;
  }
  if (c == 10) {
    acilisYaz(!acilisVar());
    return;
  }
  yerineOtur();
  if (c) ayarYaz();
}
static void resimUcBak(int mx, int my);
static bool perdeden = false; // perdeden: the press came from an empty place (the curtain) and does not count as a click
static const wchar_t* kapanmaz();
static LRESULT CALLBACK anaIslem(HWND h, UINT m, WPARAM w, LPARAM l) { // grab a line: drag · right click: menu · wheel: size
  if (tepsiYeniden && m == tepsiYeniden) {
    tepsiKoy();
    return 0;
  } // the taskbar has started again: the icon is put back
  auto ekranda = [&]() {
    POINT p{(short)LOWORD(l), (short)HIWORD(l)};
    if (denetim) ClientToScreen(h, &p);
    else GetCursorPos(&p);
    return p;
  }; // the window can move between frames: what counts is the mouse's place on the screen
  // Whose WM_APP number is which. A new one takes the next that nobody has, whichever window it goes to: the compiler does not see the same number in two windows
  //   this window: 1 a frame · 4 a site asks · 6 the own node · 7 the icon · 9 started a second time · 12 a message or mail · 13 a purchase has ended · 14 a notice of another thread
  //                15 JJ or a name has come · 16 a line of the open messages · 17 the reading behind a sent message · 18 purchases that were cut off · 19 a step of a purchase; check build: 3, 10, 11
  //   a room (room.h): 2 its first list · 5 the result of a purchase · 20 a purchase has begun
  //   the swap desk (swaps.h, TKM_...): 1 to 6, from before this list
  switch (m) {
  case WM_APP + 1:
    kareBekliyor = false;
    kare();
    return 0;
#ifdef JJ_DENETIM
  case WM_APP + 11: kapat(); return 0;
  case WM_APP + 10: {
    std::vector<AgSecenek> l;
    {
      std::lock_guard<std::mutex> k(agListeKilit);
      l = agListe;
    }
    for (const AgSecenek& x : l)
      if (x.kapi == (int)w) {
        agGec(x);
        break;
      }
    return 0;
  }
#endif
  case WM_TIMER:
    if (w == PAROLA_SAAT) {
      oturumDinle(h);
      parolaBekci(GetTickCount64(), false);
    }
    return 0;
  case WM_WTSSESSION_CHANGE: ayrilisBak(m, w); return 0;
  case WM_POWERBROADCAST: ayrilisBak(m, w); return TRUE;
  case WM_APP + 4: kapiPenceresiAc(); return 0;
  case WM_APP + 18: yarimGeldi(w != 0); return 0; // the purchases that were cut off were read (yarimDongu)
  case WM_APP + 6: kendiSor(); return 0; // the node that belongs to the picture is in a folder that has to be asked about first (kendiDugumum)
  case WM_APP + 12: // a message or mail has come (w), or was read, or another wallet is looked at (l): said by kutuDongu and kutuOkundu
    if (l & 3) {
      haberGeri((int)l & 3);
      kartSil(((int)l & 3) << 1, true);
    }
    kutuHaber((int)w);
    if (w & 1) oturumHaber();
    return 0;
  case WM_APP + 19: isimAdimiGoster(); return 0; // a step of the purchase
  case WM_APP + 13: isimBitti(); return 0; // the purchase of a name has ended
  case WM_APP + 14: haberGeldi(); return 0; // a notice from another thread
  case WM_APP + 15: zincirKart(w != 0); return 0; // JJ or a name has come (said by zincirHaber)
  case WM_APP + 16: moGeldi((int)w, l); oturumDagit(); return 0; // a line of the messages that stay open (session.h)
  case WM_APP + 17: oturumTam((int)w); return 0; // the reading behind a message that was sent with the password (talk.h)
  case WM_APP + 7:
    if (haberTiklandi(LOWORD(l))) return 0;
    if (LOWORD(l) == WM_RBUTTONUP) menuAc(true);
    else if (LOWORD(l) == WM_LBUTTONUP || LOWORD(l) == NIN_BALLOONUSERCLICK) {
      POINT f;
      GetCursorPos(&f);
      tepsiPenceresiAc(f, LOWORD(l) == WM_LBUTTONUP);
    }
    return 0; // the icon in the notification area was clicked      // a site wants something from the wallet (said by kapiDongu)
  case WM_APP + 9: { // w: 2: which port is listened to · 1: with an address to watch, which is written down already (izleVer)
    if (w == 2) return agKapi;
    if (w == 1) izleYeniden();
    RECT r{};
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &r, 0);
    tepsiPenceresiAc(POINT{r.right, r.bottom}, false);
    return 0;
  } // the program was started a second time: this window instead of a second copy
#ifdef JJ_DENETIM
  case WM_APP + 3:
    if (w <= 3) ozellikAc((int)w);
    else odaKapat();
    return 0; // check build: open the room from outside (0..3) or close it
#endif
  case WM_MOUSEACTIVATE: return MA_NOACTIVATE;
  case WM_LBUTTONDOWN:
    perdeden = false;
    resimUcBak(-1, -1);
    SetCapture(h);
    surukleniyor = true;
    surukBas = ekranda();
    surukMX = merkezX;
    surukMY = merkezY;
    return 0;
  case WM_MOUSEMOVE:
    if (surukleniyor) {
      POINT p = ekranda();
      merkezX = surukMX + p.x - surukBas.x;
      merkezY = surukMY + p.y - surukBas.y;
      yerEkran = ekranYazi();
      gorusTasi();
    } else {
      TRACKMOUSEEVENT t{sizeof t, TME_LEAVE, h, 0};
      TrackMouseEvent(&t);
      resimUcBak((short)LOWORD(l), (short)HIWORD(l));
    }
    return 0;
  case WM_MOUSELEAVE: resimUcBak(-1, -1); return 0;
  case WM_LBUTTONUP:
    if (surukleniyor) {
      POINT p = ekranda();
      surukleniyor = false;
      ReleaseCapture();
      if (abs(p.x - surukBas.x) + abs(p.y - surukBas.y) < 5) { // not dragged: a click. The feature of the colour that was clicked opens
        haberDondu();
        if (merkezX != surukMX || merkezY != surukMY) {
          merkezX = surukMX;
          merkezY = surukMY;
          gorusTasi();
        }
        float ux = (p.x - merkezX) / ol, uy = (p.y - merkezY) / ol;
        if (perdeden || beklenen > 0) { // while a job is waited for the picture can be moved, but nothing opens
        } else if (hypotf(ux, uy) > 70) {
          float a = atan2f(uy, ux);
          if (a < 0) a += 2 * PI;
          odaSec(std::min(3, (int)(a / (PI / 2))));
        } else durumPenceresiAc(); // the JJ in the middle: the window of the network (which one, its state, choosing one)

      } else {
        ayarYaz();
        gunluk("tasindi: merkez %d,%d", merkezX, merkezY);
      }
    }
    return 0;
  case WM_CAPTURECHANGED: surukleniyor = false; return 0;
  case WM_RBUTTONUP: menuAc(false); return 0;
  case WM_SETCURSOR:
    if (beklenen > 0) {
      SetCursor(LoadCursorW(nullptr, IDC_APPSTARTING));
      return TRUE;
    }
    break;
  case WM_MOUSEWHEEL: {
    POINT c{(short)LOWORD(l), (short)HIWORD(l)};
    tekerYer = c;
    yerEkran = ekranYazi();
    tekerU = (c.x - merkezX) / ol;
    tekerV =
        (c.y - merkezY) / ol; // wheel: the point under the mouse stays where it is and the picture grows towards it (gorusGuncelle moves smoothly)
    hedefOl = std::clamp(hedefOl * powf(1.12f, GET_WHEEL_DELTA_WPARAM(w) / 120.f), OL_EN_AZ, OL_EN_COK);
    resimUcBak(-1, -1);
    return 0;
  }
  case WM_QUERYENDSESSION: // Windows is about to end: while something runs that must not be cut off it shows this sentence, and its user decides
    if (const wchar_t* neden = kapanmaz()) {
      ShutdownBlockReasonCreate(h, neden);
      return FALSE;
    }
    return TRUE;
  case WM_ENDSESSION:
    if (!w) ShutdownBlockReasonDestroy(h);
    return 0;
  case WM_DISPLAYCHANGE:
    if (gorusKirp && !denetim) {
      ekranOku();
      gorusKirli = true;
    }
    return 0;
  case WM_WINDOWPOSCHANGING: {
    WINDOWPOS* p = (WINDOWPOS*)l;
    if (p->flags & SWP_NOZORDER) return 0;
    if (!ustte) p->hwndInsertAfter = HWND_BOTTOM;
    else if (p->hwndInsertAfter == HWND_TOP) // Windows lifts it when it gets the keyboard: not above the program's own windows
      if (const HWND en = enAltPencere()) p->hwndInsertAfter = en;
    return 0;
  }
  case WM_DESTROY:
    haberKapan();
    kalanSoyle();
    haberGider();
    PostQuitMessage(0);
    return 0;
  }
  return DefWindowProcW(h, m, w, l);
}
// curtain: a dark cover that comes down below the picture when looking closer (scale above 1). It darkens the desktop (so that the wallpaper does not interfere); wheel and dragging work on empty places too.
static LRESULT CALLBACK perdeIslem(HWND h, UINT m, WPARAM w, LPARAM l) {
  switch (m) {
  case WM_MOUSEACTIVATE: return MA_NOACTIVATE;
  case WM_LBUTTONDOWN:
  case WM_RBUTTONUP: {
    POINT p{(short)LOWORD(l), (short)HIWORD(l)};
    MapWindowPoints(h, ana, &p, 1);
    LRESULT s = SendMessageW(ana, m, w, MAKELPARAM(p.x, p.y));
    if (m == WM_LBUTTONDOWN) perdeden = true;
    return s;
  }
  case WM_MOUSEWHEEL: return SendMessageW(ana, m, w, l);
  }
  return DefWindowProcW(h, m, w, l);
}
static void perdeAyarla() {
  if (!ana || !gorusKirp) return;
  float k = std::clamp((ol - 1.0f) / 0.45f, 0.f, 1.f);
  int g = gorusEkran.right - gorusEkran.left, y = gorusEkran.bottom - gorusEkran.top;
  if (k < 0.02f || resimGizli) {
    if (perde && IsWindowVisible(perde)) ShowWindow(perde, SW_HIDE);
    return;
  }
  if (!perde) {
    WNDCLASSW c{};
    c.hInstance = ornek;
    c.lpfnWndProc = korunan<perdeIslem>;
    c.lpszClassName = L"JJPerde";
    c.hbrBackground = CreateSolidBrush(RGB(9, 8, 14));
    c.hCursor = LoadCursorW(nullptr, IDC_SIZEALL);
    RegisterClassW(&c);
    perde = CreateWindowExW(WS_EX_LAYERED | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, L"JJPerde", L"JJ", WS_POPUP, gorusEkran.left, gorusEkran.top, g, y,
                            nullptr, nullptr, ornek, nullptr);
  }
  SetLayeredWindowAttributes(perde, 0, (BYTE)lroundf(k * 226), LWA_ALPHA);
  SetWindowPos(perde, ana, gorusEkran.left, gorusEkran.top, g, y, SWP_NOACTIVATE | SWP_SHOWWINDOW); // always just below the picture
}
static void zamanDongu() { // 30 frames a second; sends the main window a "draw" message
  HANDLE z = CreateWaitableTimerExW(nullptr, nullptr, 0x00000002 /* high resolution */, TIMER_ALL_ACCESS);
  if (!z) z = CreateWaitableTimerW(nullptr, FALSE, nullptr);
  LARGE_INTEGER ilk;
  ilk.QuadPart = -330000;
  SetWaitableTimer(z, &ilk, 33, nullptr, nullptr, FALSE);
  while (calisiyor) {
    WaitForSingleObject(z, 1000);
    if (calisiyor && !kareBekliyor.exchange(true)) PostMessageW(ana, WM_APP + 1, 0, 0);
  }
}
