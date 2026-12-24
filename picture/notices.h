// ---------------------------------------------------------------- news of another room, said in the room that is open
// A small card in the colour of the other room, from the side on which that colour lies in the picture. A click goes there. After seven seconds the card shrinks
// to a light at the edge, which stays until that room is visited. One card at a time; the next one waits. A mined block gives only the light.
// Card and lights are windows of their own above the room: they never take the keyboard, and every other window of the program stays above them.
static const double KART_SURE = 7000, KART_GELIS = 380, KART_GIDIS = 320;
struct Kart {
  int renk;
  std::wstring ust, alt;
};
static std::vector<Kart> kartSira; // [0]: the one shown, or the next one
static double kartT = -1;          // how long it has been shown (ms); -1: not yet
static bool kartIsik[4];           // something new is in that room
static HWND kartPen[5];            // 0..3 the lights, 4 the card
static HDC kartDC[5];
static HBITMAP kartBm[5];
static SIZE kartBoy[5];
static bool kartCizili = false;

// the side: every colour lies in its own corner of the picture
static void kartYon(int oda, int renk, int& dx, int& dy) {
  const int sx[4] = {1, -1, -1, 1}, sy[4] = {1, 1, -1, -1};
  dx = (sx[renk] - sx[oda]) / 2;
  dy = (sy[renk] - sy[oda]) / 2;
}
static RECT kartYer(int oda, int renk, int w, int h) { // in the room; never over the form, its tabs or the way out
  int dx, dy;
  kartYon(oda, renk, dx, dy);
  const int form = penW - ow(154) - ow(894);
  int x, y;
  if (dx > 0 && dy >= 0) { // right: above the tabs, below the way out
    x = penW - ow(26) - w;
    y = dy ? ow(292) - h : ow(112);
  } else if (dy < 0) {
    x = !dx ? form : dx < 0 ? ow(400) : penW - ow(400) - w;
    y = ow(12);
  } else {
    x = !dy ? ow(26) : dx ? std::min(ow(400), form - ow(12) - w) : form - ow(12) - w;
    y = penH - ow(12) - h;
  }
  return RECT{x, y, x + w, y + h};
}
static int kartAdEni(int renk) { // how wide the name of a room at the edge is
  HDC dc = CreateCompatibleDC(nullptr);
  Gdiplus::RectF r;
  {
    Gdiplus::Graphics g(dc);
    Gdiplus::FontFamily aile(L"Segoe UI");
    Gdiplus::Font f(&aile, (float)oyazi(17), Gdiplus::FontStyleRegular, Gdiplus::UnitPixel);
    g.MeasureString(kenarAdi(renk).c_str(), -1, &f, Gdiplus::PointF(0, 0), &r);
  }
  DeleteDC(dc);
  return (int)ceilf(r.Width);
}
static POINT kartIsikYer(int oda, int renk) { // middle of the light, in the margin
  int dx, dy;
  kartYon(oda, renk, dx, dy);
  POINT p{dx < 0 ? ow(32) : penW - ow(32), dy < 0 ? ow(32) : penH - ow(32)};
  if (!dy) p.y = kenarYaziYeri(dx < 0 ? SOL : SAG).top - ow(30); // above the name of that room, which stands at the edge
  if (!dx) { // beside it
    const int x = penW / 2 - kartAdEni(renk) / 2 - ow(34);
    p = POINT{dy < 0 ? x : std::min(x, penW - ow(154) - ow(894) - ow(46)), dy < 0 ? ow(22) : penH - ow(22)};
  }
  return p;
}
static Gdiplus::Color kartTon(int renk, float beyaz, BYTE a = 255) {
  auto t = [&](int k) { return (BYTE)lroundf(R4[renk][k] + (255 - R4[renk][k]) * beyaz); };
  return Gdiplus::Color(a, t(0), t(1), t(2));
}
static Gdiplus::Color kartZemin(int renk) {
  auto t = [&](int k, float z) { return (BYTE)lroundf(R4[renk][k] * 0.34f + z * 0.66f); };
  return Gdiplus::Color(255, t(0, 12), t(1, 6), t(2, 24));
}
static void kartSaat();
static bool kartGit(int renk);
static LRESULT CALLBACK kartIslem(HWND h, UINT m, WPARAM w, LPARAM l) {
  const int i = (int)GetWindowLongPtrW(h, GWLP_USERDATA) - 1;
  switch (m) {
  case WM_MOUSEACTIVATE: return MA_NOACTIVATE;
  case WM_TIMER: kartSaat(); return 0;
  case WM_LBUTTONUP:
    if (i == 4 && !kartSira.empty()) kartGit(kartSira[0].renk);
    else if (i >= 0 && i < 4) kartGit(i);
    return 0;
  case WM_NCDESTROY:
    if (i >= 0 && kartPen[i] == h) {
      kartPen[i] = nullptr;
      if (kartDC[i]) DeleteDC(kartDC[i]);
      if (kartBm[i]) DeleteObject(kartBm[i]);
      kartDC[i] = nullptr;
      kartBm[i] = nullptr;
      if (i == 4) kartCizili = false;
    }
    break;
  }
  return DefWindowProcW(h, m, w, l);
}
static bool kartPenKur(int i, int w, int h, uint32_t** px) { // the window and an empty image of that size
  static bool kayitli = false;
  if (!kayitli) {
    WNDCLASSW c{};
    c.hInstance = ornek;
    c.lpfnWndProc = korunan<kartIslem>;
    c.lpszClassName = L"OdaKart"; // not JJ...: it belongs to the room and goes with it (odaPanelBirak)
    c.hCursor = LoadCursorW(nullptr, IDC_HAND);
    RegisterClassW(&c);
    kayitli = true;
  }
  if (!kartPen[i]) {
    kartPen[i] = CreateWindowExW(WS_EX_LAYERED | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW, L"OdaKart", L"", WS_POPUP, penX + denemeKay, penY, 1, 1, ozPencere, nullptr, ornek, nullptr);
    if (!kartPen[i]) return false;
    SetWindowLongPtrW(kartPen[i], GWLP_USERDATA, i + 1);
  }
  if (kartDC[i]) DeleteDC(kartDC[i]);
  if (kartBm[i]) DeleteObject(kartBm[i]);
  kartBm[i] = odaYuzey(kartDC[i], w, h, px);
  kartBoy[i] = SIZE{w, h};
  return kartBm[i] != nullptr;
}
static void kartGoster(int i, int x, int y, float a) { // x, y in the room; what would lie on the next screen is cut off
  const RECT r{std::max(x, 0), std::max(y, 0), std::min<LONG>(x + kartBoy[i].cx, penW), std::min<LONG>(y + kartBoy[i].cy, penH)};
  if (r.right <= r.left || r.bottom <= r.top) return;
  POINT s{r.left - x, r.top - y}, d{penX + denemeKay + r.left, penY + r.top};
  SIZE b{r.right - r.left, r.bottom - r.top};
  BLENDFUNCTION bf{AC_SRC_OVER, 0, (BYTE)lroundf(255 * std::clamp(a, 0.f, 1.f)), AC_SRC_ALPHA};
  UpdateLayeredWindow(kartPen[i], nullptr, &d, &b, kartDC[i], &s, 0, &bf, ULW_ALPHA);
  if (IsWindowVisible(kartPen[i])) return;
  HWND on = GetWindow(ozPencere, GW_HWNDPREV); // right above the room, below whatever else lies above it
  if (on == kartPen[i]) on = GetWindow(on, GW_HWNDPREV);
  SetWindowPos(kartPen[i], on ? on : HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_NOOWNERZORDER | SWP_SHOWWINDOW);
}
static void kartGizle(int i) {
  if (i == 4 && kartPen[4]) KillTimer(kartPen[4], 1);
  if (kartPen[i] && IsWindowVisible(kartPen[i])) ShowWindow(kartPen[i], SW_HIDE);
}
struct KartOlcu {
  int w, h, kenar, ust, alt; // kenar: the text's margin; ust, alt: heights of the two lines
  bool sigar;                // both lines stand there to their end
};
static KartOlcu kartOlc(const Kart& k) {
  HDC dc = CreateCompatibleDC(nullptr);
  KartOlcu o{};
  {
    Gdiplus::Graphics g(dc);
    Gdiplus::FontFamily aile(L"Segoe UI"), hafif(L"Segoe UI Light");
    Gdiplus::Font f1(&hafif, (float)oyazi(27), Gdiplus::FontStyleRegular, Gdiplus::UnitPixel), f2(&aile, (float)oyazi(17), Gdiplus::FontStyleRegular, Gdiplus::UnitPixel);
    Gdiplus::RectF a, b;
    g.MeasureString(k.ust.c_str(), -1, &f1, Gdiplus::PointF(0, 0), &a);
    g.MeasureString(k.alt.c_str(), -1, &f2, Gdiplus::PointF(0, 0), &b);
    o.kenar = ow(20);
    o.ust = (int)ceilf(oyazi(27) * 1.33f);
    o.alt = (int)ceilf(oyazi(17) * 1.33f);
    const int en = (int)ceilf(std::max(a.Width, b.Width)) + 2 * o.kenar + 2, cok = std::min(ow(690), penW - ow(154) - ow(894) - ow(38));
    o.sigar = en <= cok;
    o.w = std::clamp(en, ow(260), cok);
    o.h = o.ust + o.alt + 2 * ow(12);
  }
  DeleteDC(dc);
  return o;
}
static bool kartCiz() {
  const Kart& k = kartSira[0];
  const KartOlcu o = kartOlc(k);
  uint32_t* px = nullptr;
  if (!kartPenKur(4, o.w, o.h, &px)) return false;
  SetWindowTextW(kartPen[4], (k.ust + L". " + k.alt).c_str());
  Gdiplus::Bitmap bm(o.w, o.h, o.w * 4, PixelFormat32bppPARGB, (BYTE*)px);
  Gdiplus::Graphics g(&bm);
  g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
  g.SetTextRenderingHint(Gdiplus::TextRenderingHintAntiAlias);
  Gdiplus::GraphicsPath yol;
  yuvarlak(yol, Gdiplus::RectF(1, 1, o.w - 3.f, o.h - 3.f), (float)ow(16));
  Gdiplus::SolidBrush z(kartZemin(k.renk)), beyaz(Gdiplus::Color(255, 255, 255, 255));
  Gdiplus::Pen kn(kartTon(k.renk, 0.55f), std::max(1.f, penS));
  g.FillPath(&z, &yol);
  g.DrawPath(&kn, &yol);
  Gdiplus::FontFamily aile(L"Segoe UI"), hafif(L"Segoe UI Light");
  Gdiplus::Font f1(&hafif, (float)oyazi(27), Gdiplus::FontStyleRegular, Gdiplus::UnitPixel), f2(&aile, (float)oyazi(17), Gdiplus::FontStyleRegular, Gdiplus::UnitPixel);
  Gdiplus::StringFormat s;
  s.SetFormatFlags(Gdiplus::StringFormatFlagsNoWrap);
  s.SetTrimming(Gdiplus::StringTrimmingEllipsisCharacter);
  const float en = (float)(o.w - 2 * o.kenar + 2);
  g.DrawString(k.ust.c_str(), -1, &f1, Gdiplus::RectF((float)o.kenar - ow(2), (float)ow(11), en, (float)o.ust + 2), &s, &beyaz);
  g.DrawString(k.alt.c_str(), -1, &f2, Gdiplus::RectF((float)o.kenar, (float)(ow(12) + o.ust), en, (float)o.alt + 2), &s, &beyaz);
  return kartCizili = true;
}
static void kartIsikCiz(int renk) {
  const int r = ow(24);
  uint32_t* px = nullptr;
  if (!kartPenKur(renk, 2 * r, 2 * r, &px)) return;
  Gdiplus::Bitmap bm(2 * r, 2 * r, 8 * r, PixelFormat32bppPARGB, (BYTE*)px);
  Gdiplus::Graphics g(&bm);
  g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
  Gdiplus::GraphicsPath yol;
  yol.AddEllipse(0, 0, 2 * r, 2 * r);
  Gdiplus::PathGradientBrush hale(&yol);
  hale.SetCenterColor(kartTon(renk, 0.25f, 235));
  Gdiplus::Color dis = kartTon(renk, 0, 0);
  int n = 1;
  hale.SetSurroundColors(&dis, &n);
  g.FillPath(&hale, &yol);
  Gdiplus::SolidBrush ic(kartTon(renk, 0.55f)), beyaz(Gdiplus::Color(255, 255, 255, 255));
  const float a = (float)ow(8), b = (float)ow(6);
  g.FillEllipse(&ic, r - a, r - a, 2 * a, 2 * a);
  g.FillEllipse(&beyaz, r - b, r - b, 2 * b, 2 * b);
}
static void kartSaat() { // every 33 ms while a room is there (odaSaat), and every 15 ms while a card is shown
  static double son = 0;
  static int kazilan = -1;
  const double simdi = simdiMs(), gecen = std::clamp(simdi - son, 0.0, 100.0);
  son = simdi;
  const int k = agKazdigi;
  if (kazilan >= 0 && k > kazilan) kartIsik[0] = true;
  kazilan = k;
  if (ozPencere && !odaAciliyor) { // this room is visited
    kartIsik[ozRenk] = false;
    if (!kartSira.empty() && kartSira[0].renk == ozRenk) kartT = -1, kartCizili = false;
    kartSira.erase(std::remove_if(kartSira.begin(), kartSira.end(), [](const Kart& x) { return x.renk == ozRenk; }), kartSira.end());
  }
  if (!ozPencere || !odaHazir || !odaYaziBitti || !IsWindowEnabled(ozPencere)) { // a question is open, or the room is being left: the card waits and comes again
    for (int i = 0; i < 5; i++) kartGizle(i);
    kartT = -1;
    return;
  }
  const bool onde = odaOnde();
  if (!kartSira.empty()) {
    if (kartT < 0 && onde) kartT = 0;
    if (kartT >= 0 && (kartCizili || kartCiz())) {
      const RECT r = kartYer(ozRenk, kartSira[0].renk, kartBoy[4].cx, kartBoy[4].cy);
      POINT f{};
      GetCursorPos(&f);
      const RECT ek{penX + denemeKay + r.left, penY + r.top, penX + denemeKay + r.right, penY + r.bottom};
      const bool ustunde = kartT >= KART_GELIS && kartT < KART_SURE && PtInRect(&ek, f);
      if (onde && !ustunde) kartT += gecen; // nobody sees it behind another program; under the mouse it does not run away
      if (kartT >= KART_SURE + KART_GIDIS) {
        kartGizle(4);
        kartSira.erase(kartSira.begin());
        kartT = -1;
        kartCizili = false;
      } else {
        const float g = yumusak((float)(kartT / KART_GELIS)), a = kartT < KART_SURE ? g : 1 - yumusak((float)((kartT - KART_SURE) / KART_GIDIS));
        int dx, dy;
        kartYon(ozRenk, kartSira[0].renk, dx, dy);
        const float yol = (1 - g) * ow(70);
        kartGoster(4, r.left + (int)lroundf(dx * yol), r.top + (int)lroundf(dy * yol), a);
        SetTimer(kartPen[4], 1, 15, nullptr);
      }
    }
  }
  if (kartSira.empty()) kartGizle(4);
  const RECT kart = kartT >= 0 && kartT < KART_SURE ? kartYer(ozRenk, kartSira[0].renk, kartBoy[4].cx, kartBoy[4].cy) : RECT{};
  for (int i = 0; i < 4; i++) {
    const POINT p = kartIsikYer(ozRenk, i);
    const RECT isik{p.x - ow(24), p.y - ow(24), p.x + ow(24), p.y + ow(24)};
    RECT kesen;
    if (!kartIsik[i] || i == ozRenk || (kart.right && kartSira[0].renk == i) || IntersectRect(&kesen, &isik, &kart)) { // a light never lies on a card
      kartGizle(i);
      continue;
    }
    if (!kartPen[i]) kartIsikCiz(i);
    if (!kartPen[i] || IsWindowVisible(kartPen[i])) continue;
    kartGoster(i, p.x - kartBoy[i].cx / 2, p.y - kartBoy[i].cy / 2, 1);
  }
}
static bool kartVer(int renk, const std::wstring& ust, const std::wstring& alt) { // true: it is said in the room that is in front
  if (ozPencere && ozRenk == renk && odaOnde()) return true; // there already
  kartIsik[renk] = true;
  if (!odaOnde()) return false;
  gunluk("kart: %d", renk);
  for (size_t i = 0; i < kartSira.size(); i++)
    if (kartSira[i].renk == renk) { // the newer one stands in its place
      kartSira[i] = Kart{renk, ust, alt};
      if (!i) {
        kartCizili = false;
        if (kartT > KART_GELIS) kartT = KART_GELIS;
      }
      return true;
    }
  kartSira.push_back(Kart{renk, ust, alt});
  return true;
}
static bool kartGit(int renk) { // a click on the card or on the light: the same way as from a notice of Windows. What is written here waits; where that way is closed the room stays and says it. True: it leads there
  if (!ozPencere || !odaHazir || !IsWindowEnabled(ozPencere) || beklenen > 0 || renk == ozRenk) return false;
  if (!kartSira.empty() && kartSira[0].renk == renk) {
    kartGizle(4);
    kartT = -1;
    kartCizili = false;
  }
  kartSira.erase(std::remove_if(kartSira.begin(), kartSira.end(), [&](const Kart& x) { return x.renk == renk; }), kartSira.end());
  const HWND once = ozPencere;
  haberAc(Haber{renk, renk == 1 ? HB_MESAJ : renk == 2 ? HB_MAIL : 0}); // the boxes of the first account are the ones that are counted
  return akisVar() || ozPencere != once;
}
static void kutuKart(int& ne) { // message (1) and mail (2): what is said here needs no notice of Windows
  if ((ne & 1) && kartVer(1, D(L"Yeni mesaj"), D(L"Açmak için parolan gerekir."))) ne &= ~1;
  if ((ne & 2) && kartVer(2, D(L"Yeni mail"), D(L"Açmak için parolan gerekir."))) ne &= ~2;
}

// ---- JJ that came in and names that became ours: read from the blocks themselves, not from the balance (which also grows by mining) and not from what still waits
struct ZincirHaber {
  long long para = 0;
  std::vector<std::string> isim;
};
static std::mutex zincirKilit;
static ZincirHaber zincirGelen; // written by kayitDongu, read by the window thread
static void blokHaberi(const std::string& b, const std::vector<std::string>& ben, std::map<std::string, bool>& gorulen, ZincirHaber& h) {
  auto benim = [&](const std::string& a) { return std::find(ben.begin(), ben.end(), a) != ben.end(); };
  for (const std::string& t : jsonDizi(jsonAlan(b, 0, "txler"))) {
    if (t.empty() || t[0] != '{') continue;
    const std::string tur = jsonCoz(jsonAlan(t, 0, "tur")), imza = jsonCoz(jsonAlan(t, 0, "imza"));
    if (tur != "para" && tur != "isim" && tur != "devir") continue;
    const bool gon = benim(jsonCoz(jsonAlan(t, 0, "gon"))), al = benim(jsonCoz(jsonAlan(t, 0, "al")));
    if (tur == "isim" ? !gon : gon || !al) continue; // from one of our accounts to another is no news
    if (imza.empty() || !gorulen.emplace(imza, true).second) continue; // the same one in another block, after the chain has changed its end
    if (tur == "para") {
      const long long m = jsonTam(jsonAlan(t, 0, "miktar"));
      if (m > 0 && m < 9000000000000000000LL - h.para) h.para += m;
    } else if (const std::string ad = jsonCoz(jsonAlan(t, 0, "isim")); isimMi(ad)) h.isim.push_back(ad);
  }
}
static void zincirHaber() { // thread of kayitDongu, every four seconds
  static std::string onceki;
  static std::map<std::string, bool> bloklar, gorulen; // blocks that have been looked at, transactions that have been said
  std::string ad;
  bool isaret;
  if (demo || !agVar || !agAdiBu(ad, isaret)) return;
  const std::wstring kasa = cuzdanKasasi();
  if (kasa.empty()) return;
  std::vector<std::string> ben;
  {
    std::string k = jsonDosya(kasa); // only the addresses that are plainly written there
    if (!k.empty() && k[0] == '{')
      for (const std::string& a : jsonDizi(jsonAlan(k, 0, "adresler")))
        if (const std::string x = jsonCoz(a); x.size() == 88) ben.push_back(x);
    sil(k);
  }
  if (ben.empty()) return;
  auto ozetMi = [](const std::string& o) { return o.size() == 64 && o.find_first_not_of("0123456789abcdef") == std::string::npos; };
  std::string oz = jsonCoz(jsonAlan(agIstek(L"GET", L"/tip", ""), 0, "tepe"));
  if (!ozetMi(oz)) return;
  const std::string bu = ad + "|" + ben[0];
  if (bu != onceki) { // the first look after a start, or another wallet: what stands there already is no news
    onceki = bu;
    bloklar.clear();
    gorulen.clear();
    bloklar[oz] = true;
    return;
  }
  std::vector<std::string> yeni;
  ZincirHaber h;
  std::map<std::string, bool> g = gorulen;
  while (!bloklar.count(oz)) {
    if (yeni.size() >= 60 || !ozetMi(oz)) { // far behind (the node was catching up): begins anew from here
      onceki.clear();
      return;
    }
    const std::string b = agIstek(L"GET", L"/block/" + yolu(ham(oz)), "");
    if (b.empty() || b[0] != '{' || jsonCoz(jsonAlan(b, 0, "hash")) != oz) return; // next time from the beginning
    blokHaberi(b, ben, g, h);
    yeni.push_back(oz);
    oz = jsonCoz(jsonAlan(b, 0, "onceki"));
  }
  if (yeni.empty()) return;
  for (size_t i = 0; i < h.isim.size();) { // a name is ours only when the node names our address as its owner
    const std::string isim = h.isim[i], c = i < 8 ? agIstek(L"GET", L"/name/" + yolu(ham(isim)), "") : "", s = c.empty() || c[0] != '{' ? "" : jsonCoz(jsonAlan(c, 0, "sahip"));
    if (std::find(ben.begin(), ben.end(), s) != ben.end()) i++;
    else h.isim.erase(h.isim.begin() + i);
  }
  if (g.size() > 4000) g.clear();
  if (bloklar.size() > 4000) bloklar.clear();
  gorulen.swap(g);
  for (const std::string& y : yeni) bloklar[y] = true;
  if (!h.para && h.isim.empty()) return;
  {
    std::lock_guard<std::mutex> k(zincirKilit);
    zincirGelen.para += h.para;
    zincirGelen.isim.insert(zincirGelen.isim.end(), h.isim.begin(), h.isim.end());
  }
  PostMessageW(ana, WM_APP + 15, 0, 0);
}
static void zincirKart() { // thread of the windows (WM_APP + 15)
  ZincirHaber h;
  {
    std::lock_guard<std::mutex> k(zincirKilit);
    std::swap(h, zincirGelen);
  }
  gunluk("zincir haberi: JJ %d, isim %d", h.para > 0, (int)h.isim.size()); // never how much, and no name
  if (h.para > 0) kartVer(0, yerKoy(D(L"{1} geldi"), jjYaz(h.para)), D(L"Bakiyen arttı. Hareketler'de görünür."));
  if (!h.isim.empty())
    kartVer(3, h.isim.size() == 1 ? yerKoy(D(L"{1} artık senin"), genis(h.isim[0]) + L".jj") : yerKoy(D(L"{1} isim artık senin"), std::to_wstring(h.isim.size())),
            D(L"Ağ, sahibi olarak seni gösteriyor."));
}
