// ---------------------------------------------------------------- news of another room, said in the room that is open
// A small card in the colour of the other room, from the side on which that colour lies in the picture. A click goes there. After seven seconds the card shrinks
// to a light at the edge, which stays until that room is visited. One card at a time; the next one waits, and what comes in meanwhile is added to it. A mined block gives only the light.
// Card and lights are windows of their own above the room: they never take the keyboard, and every other window of the program stays above them.
static const double KART_SURE = 7000, KART_GELIS = 380, KART_GIDIS = 320;
struct Kart {
  int renk;
  std::wstring ust, alt;
  long long para = 0;            // what the text says: a newer one is added to it while the card is there
  std::vector<std::string> isim;
  bool yarim = false;            // it is about a purchase that was cut off
  bool goruldu = false;          // of such a one: it was seen here, and Windows does not say it any more
  double gor = 0;
};
static std::vector<Kart> kartSira; // [0]: the one shown, or the next one
static double kartT = -1;          // how long it has been shown (ms); -1: not yet
static bool kartIsik[4];           // something new is in that room
static const int KART_MASA = 5;
static HWND kartPen[6];            // 0..3 the lights, 4 the card, 5 what the swap desk says (desk_strip.h)
static HDC kartDC[6];
static HBITMAP kartBm[6];
static SIZE kartBoy[6];
static bool kartCizili = false;
static float kartKoyu = 0;            // how much of the card is there now (0..1)
static const double KART_TUT = 30000; // the longest time that the mouse holds a card
static double kartTutulan = 0;
static bool kartDisi = false;         // since the card came the mouse was somewhere else: one that lay there already holds nothing
static int kartBas = -1, kartBasRenk = -1; // the button went down on this one, and the room it stood for then

// the side: every colour lies in its own corner of the picture
static void kartYon(int oda, int renk, int& dx, int& dy) {
  const int sx[4] = {1, -1, -1, 1}, sy[4] = {1, 1, -1, -1};
  dx = (sx[renk] - sx[oda]) / 2;
  dy = (sy[renk] - sy[oda]) / 2;
}
static int kartAdEni(int renk) { // how wide the name of a room at the edge is
  if (renk < 0) return 0;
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
static bool kartAcik(const RECT& r) { // nothing that can be clicked lies there. The form and the way out never do (kartYer); the list has rows or not
  RECT k;
  for (const OdaSatirYer& s : odaSatirYeri)
    if (IntersectRect(&k, &r, &s.r)) return false;
  return !IntersectRect(&k, &r, &odaNotYeri) && (odaAcikSatir < 0 || !IntersectRect(&k, &r, &odaCiktiYeri)); // an open message: its text, and the ways back and to an answer
}
static RECT kartYer(int oda, int renk, int w, int h) { // in the room; never over the form, its tabs or the way out
  int dx, dy;
  kartYon(oda, renk, dx, dy);
  const int form = penW - ow(154) - ow(894);
  const int serit = std::max(0, std::min(ow(12), ow(96) - h)); // above the title; on a small screen the letters are larger than their share
  int x, y;
  if (dx > 0 && dy >= 0) { // right: above the tabs, below the way out
    x = penW - ow(26) - w;
    y = dy ? ow(292) - h : ow(112);
  } else if (dy < 0) {
    x = !dx ? form : dx < 0 ? std::max(ow(26), std::min(ow(400), penW / 2 - kartAdEni(KOMSU[oda][UST]) / 2 - ow(12) - w)) : penW - ow(400) - w;
    y = dx < 0 ? serit : kenarYaziYeri(UST).bottom + ow(2); // beside the name of the room above, or below it
  } else if (!dy) { // left: above the title, from the left side
    x = ow(70); // beside the light in the corner
    y = serit;
  } else {
    x = dx ? std::min(ow(400), form - ow(12) - w) : form - ow(12) - w;
    y = penH - ow(76) - h; // above the state of the network and the name of the room below
  }
  return RECT{x, y, x + w, y + h};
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
static bool masaGit(), masaKarti(); // desk_strip.h
static RECT masaSaat(double gecen, bool onde, const RECT& kart);
static void masaGizle();
static std::wstring masaCizilen; // what its window holds: k or s for a card or a line, and the text
static void kartSil(int odalar, bool isikDa);
static bool kartMi(HWND h) { return h && std::find(std::begin(kartPen), std::end(kartPen), h) != std::end(kartPen); }
static int kartRenk(int i) { return i == KART_MASA ? 0 : i < 4 ? i : kartSira.empty() ? -1 : kartSira[0].renk; } // for which room it stands
static LRESULT CALLBACK kartIslem(HWND h, UINT m, WPARAM w, LPARAM l) {
  const int i = (int)GetWindowLongPtrW(h, GWLP_USERDATA) - 1;
  switch (m) {
  case WM_MOUSEACTIVATE: return MA_NOACTIVATE;
  case WM_TIMER: kartSaat(); return 0;
  case WM_LBUTTONDOWN:
    kartBas = i;
    kartBasRenk = kartRenk(i);
    if (!denemeKay) SetCapture(h); // let go somewhere else, it is no click
    return 0;
  case WM_CAPTURECHANGED: kartBas = -1; return 0;
  case WM_LBUTTONUP: {
    const int bas = kartBas, renk = kartRenk(i);
    kartBas = -1;
    if (GetCapture() == h) ReleaseCapture();
    RECT r;
    GetClientRect(h, &r);
    if (i >= 0 && bas == i && renk >= 0 && renk == kartBasRenk && PtInRect(&r, POINT{(short)LOWORD(l), (short)HIWORD(l)})) i == KART_MASA ? masaGit() : kartGit(renk);
    return 0;
  }
  case WM_NCDESTROY:
    if (i >= 0 && kartPen[i] == h) {
      kartPen[i] = nullptr;
      if (kartDC[i]) DeleteDC(kartDC[i]);
      if (kartBm[i]) DeleteObject(kartBm[i]);
      kartDC[i] = nullptr;
      kartBm[i] = nullptr;
      if (i == 4) kartCizili = false;
      if (i == KART_MASA) masaCizilen.clear();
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
  if (kartBas == i) kartBas = -1;
  if (i >= 4 && kartPen[i]) KillTimer(kartPen[i], 1);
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
static void kartYerles() { // the room has another size: the card and the lights are drawn anew for it
  masaCizilen.clear();
  for (int i = 0; i < 6; i++) {
    if (!kartPen[i]) continue;
    kartGizle(i);
    if (i < 4) kartIsikCiz(i);
  }
  kartCizili = false;
}
// A purchase that was cut off waits for its user: what Windows cannot say while a room is open is said there, at the corner of its room
static bool yarimMi(const Haber& h) { return (h.kutu & HB_YARIM) != 0; }
static void yarimKart() {
  const bool borc = std::any_of(haberSira.begin(), haberSira.end(), yarimMi) || std::any_of(haberBorc.begin(), haberBorc.end(), yarimMi) || (haberVar && yarimMi(haberBu));
  if (!borc && !kartSira.empty() && std::any_of(kartSira.begin(), kartSira.end(), [](const Kart& k) { return k.yarim && !k.goruldu; })) { // finished or read meanwhile
    kartSil(1 << 3, true);
    return;
  }
  if (!borc || ozRenk == 3 || (haberVar && yarimMi(haberBu)) || std::any_of(kartSira.begin(), kartSira.end(), [](const Kart& k) { return k.renk == 3; }) || !odaOnde()) return;
  kartIsik[3] = true;
  if (!haberAcik) return;
  Kart k{3, D(L"Yarım kalan isim alımı"), kenarAdi(3)};
  k.yarim = true;
  kartSira.push_back(k);
}
static void kartSaat() { // every 33 ms while a room is there (odaSaat), and every 15 ms while a card is shown
  static double son = 0;
  const double simdi = simdiMs(), gecen = std::clamp(simdi - son, 0.0, 100.0);
  son = simdi;
  if (agKazildi.exchange(false)) kartIsik[0] = true;
  if (ozPencere && !odaAciliyor && !odaSonuyor) { // this room is visited
    kartIsik[ozRenk] = false;
    if (!kartSira.empty() && kartSira[0].renk == ozRenk) kartT = -1, kartCizili = false;
    kartSira.erase(std::remove_if(kartSira.begin(), kartSira.end(), [](const Kart& x) { return x.renk == ozRenk; }), kartSira.end());
  }
  if (!ozPencere || !odaHazir || !odaYaziBitti || !IsWindowEnabled(ozPencere)) { // a question is open, or the room is being left: the card waits and comes again
    for (int i = 0; i < 5; i++) kartGizle(i);
    masaGizle();
    kartT = -1;
    return;
  }
  const bool onde = odaOnde();
  yarimKart();
  const RECT masa = masaSaat(gecen, onde, kartT >= 0 && !kartSira.empty() && kartCizili ? kartYer(ozRenk, kartSira[0].renk, kartBoy[4].cx, kartBoy[4].cy) : RECT{});
  if (!kartSira.empty()) {
    POINT f = denemeFare;
    if (!denemeKay) {
      GetCursorPos(&f);
      f.x -= penX;
      f.y -= penY;
    }
    if (kartT < 0 && onde && !masaKarti()) {
      kartT = kartTutulan = 0;
      kartDisi = false;
    }
    if (kartT >= 0 && (kartCizili || kartCiz())) {
      const RECT r = kartYer(ozRenk, kartSira[0].renk, kartBoy[4].cx, kartBoy[4].cy);
      kartDisi |= !PtInRect(&r, f);
      const bool ustunde = kartT >= KART_GELIS && kartT < KART_SURE && PtInRect(&r, f) && kartDisi && kartTutulan < KART_TUT;
      if (onde) (ustunde ? kartTutulan : kartT) += gecen; // nobody sees it behind another program; under a mouse that was moved there it does not run away, for a while
      if (Kart& k = kartSira[0]; k.yarim && !k.goruldu && onde && kartT >= KART_GELIS && kartT < KART_SURE && kartAcik(r) && (k.gor += gecen) >= 2000) {
        if (ekranTut() & TUT_YOK) k.gor = 0;
        else {
          k.goruldu = true;
          haberAyikla(yarimMi);
          haberIleri();
        }
      }
      if (!kartAcik(r)) kartSil(1 << kartSira[0].renk, false); // only its light
      else if (kartT >= KART_SURE + KART_GIDIS) {
        kartGizle(4);
        kartSira.erase(kartSira.begin());
        kartT = -1;
        kartCizili = false;
      } else {
        const float g = yumusak((float)(kartT / KART_GELIS)), a = kartT < KART_SURE ? g : 1 - yumusak((float)((kartT - KART_SURE) / KART_GIDIS));
        int dx, dy;
        kartYon(ozRenk, kartSira[0].renk, dx, dy);
        const float yol = (1 - g) * ow(70);
        kartKoyu = a;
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
    if (!kartIsik[i] || i == ozRenk || (kart.right && kartSira[0].renk == i) || IntersectRect(&kesen, &isik, &kart) || IntersectRect(&kesen, &isik, &masa)) { // a light never lies on a card
      kartGizle(i);
      continue;
    }
    if (!kartPen[i]) kartIsikCiz(i);
    if (!kartPen[i] || IsWindowVisible(kartPen[i])) continue;
    kartGoster(i, p.x - kartBoy[i].cx / 2, p.y - kartBoy[i].cy / 2, 1);
  }
}
static void kartSil(int odalar, bool isikDa) { // the cards of these rooms (one bit for each) are taken back; isikDa: their lights too
  if (!kartSira.empty() && (odalar & (1 << kartSira[0].renk))) {
    kartGizle(4);
    kartT = -1;
    kartCizili = false;
  }
  kartSira.erase(std::remove_if(kartSira.begin(), kartSira.end(), [&](const Kart& x) { return (odalar & (1 << x.renk)) != 0; }), kartSira.end());
  for (int i = 0; i < 4; i++)
    if (isikDa && (odalar & (1 << i))) kartIsik[i] = false;
}
static std::wstring kartYazi(int renk, long long para, const std::vector<std::string>& isim) {
  if (renk == 0) return para < 1000000 ? D(L"JJ geldi") : yerKoy(D(L"{1} geldi"), jjYaz(para)); // less than 0.01 JJ would be written as nothing
  if (renk == 3) return isim.size() == 1 ? yerKoy(D(L"{1} artık senin"), genis(isim[0]) + L".jj") : yerKoy(D(L"{1} isim artık senin"), std::to_wstring(isim.size()));
  return renk == 1 ? D(L"Yeni mesaj") : D(L"Yeni mail");
}
static bool kartVer(int renk, long long para = 0, const std::vector<std::string>& isim = {}) { // what happened, and below it the name of the room that a click leads to. True: it is said in the room that is in front
  if (ozPencere && ozRenk == renk && odaOnde()) return true; // there already
  kartIsik[renk] = true;
  if (!haberAcik) return true; // notices are off: only the light
  const bool onde = odaOnde();
  auto s = std::find_if(kartSira.begin(), kartSira.end(), [&](const Kart& k) { return k.renk == renk; });
  if (s == kartSira.end() && !onde) return false;
  gunluk("kart: %d", renk);
  if (s == kartSira.end()) s = kartSira.insert(s, Kart{renk, L"", kenarAdi(renk)});
  else if (s == kartSira.begin()) { // it stands there: its text changes, and its time begins anew
    kartCizili = false;
    if (kartT > KART_GELIS) kartT = KART_GELIS;
  }
  s->para += std::min(para, 9000000000000000000LL - s->para);
  for (const std::string& i : isim)
    if (std::find(s->isim.begin(), s->isim.end(), i) == s->isim.end()) s->isim.push_back(i);
  s->ust = kartYazi(renk, s->para, s->isim);
  return onde;
}
static bool kartGit(int renk) { // a click on the card or on the light: the same way as from a notice of Windows. What is written here waits; where that way is closed the room stays and says it. True: it leads there
  if (!ozPencere || !odaHazir || !IsWindowEnabled(ozPencere) || renk == ozRenk) return false; // while a job is waited for the room says where the news is (haberAc)
  kartSil(1 << renk, false);
  const HWND once = ozPencere;
  haberAc(Haber{renk, renk == 1 ? HB_MESAJ : renk == 2 ? HB_MAIL : 0}); // the boxes of the first account are the ones that are counted
  return akisVar() || ozPencere != once;
}
static void kutuKart(int& ne) { // message (1) and mail (2): what is said here needs no notice of Windows
  if ((ne & 1) && kartVer(1)) ne &= ~1;
  if ((ne & 2) && kartVer(2)) ne &= ~2;
}

// ---- JJ that came in and names that became ours: read from the blocks themselves, not from the balance (which also grows by mining) and not from what still waits
struct ZincirHaber {
  long long para = 0;
  std::vector<std::string> isim;
};
static std::mutex zincirKilit;
static ZincirHaber zincirGelen; // written by kayitDongu, read by the window thread
// benimdi: the names that were ours before; to extend one of them is no news. nullptr: not known yet; then only the second step of a purchase counts, which has a salt
static void blokHaberi(const std::string& b, const std::vector<std::string>& ben, const std::vector<std::string>* benimdi, std::map<std::string, bool>& gorulen, ZincirHaber& h) {
  auto var = [](const std::vector<std::string>& l, const std::string& a) { return std::find(l.begin(), l.end(), a) != l.end(); };
  for (const std::string& t : jsonDizi(jsonAlan(b, 0, "txler"))) {
    if (t.empty() || t[0] != '{') continue;
    const std::string tur = jsonCoz(jsonAlan(t, 0, "tur")), imza = jsonCoz(jsonAlan(t, 0, "imza"));
    if (tur != "para" && tur != "isim" && tur != "devir") continue;
    const bool gon = var(ben, jsonCoz(jsonAlan(t, 0, "gon"))), al = var(ben, jsonCoz(jsonAlan(t, 0, "al")));
    if (tur == "isim" ? !gon : gon || !al) continue; // from one of our accounts to another is no news
    if (imza.empty() || !gorulen.emplace(imza, true).second) continue; // the same one in another block, after the chain has changed its end
    if (tur == "para") {
      const long long m = jsonTam(jsonAlan(t, 0, "miktar"));
      if (m > 0 && m < 9000000000000000000LL - h.para) h.para += m;
    } else if (const std::string ad = jsonCoz(jsonAlan(t, 0, "isim")); isimMi(ad) && (benimdi ? !var(*benimdi, ad) : tur == "devir" || !jsonAlan(t, 0, "tuz").empty()) && !var(h.isim, ad)) h.isim.push_back(ad);
  }
}
static const int ZINCIR_TUR = 200, ZINCIR_ILK = 20, ZINCIR_SAKIN = 5; // blocks in one round; remembered at the first look; rounds without a new block, then the node is not catching up
struct ZincirYol {                 // what is known, and a walk back from the newest block that can take several rounds: after a long sleep, or when the node was away
  std::string kim;                 // the network and the wallet
  long long basla = 0;             // older blocks were there before we looked; and
  long long ilkBoy = 0;            // so were those up to this height, where blocks do not say their time
  std::map<std::string, bool> bloklar, gorulen; // blocks that have been looked at, transactions that have been said
  std::vector<std::string> isimler;             // the names that were ours at the last look
  bool isimVar = false;            // they are known
  std::string uc, sira;            // this walk: the block it began at, and the next one
  long long ucZaman = 0, ucBoy = 0;
  int tur = 0, sakin = 0;          // rounds of this walk; rounds without a new block
  std::vector<std::string> yeni;
  std::map<std::string, bool> g;
  ZincirHaber h;
  int olmadi = 0;                  // rounds in a row in which the node did not give something
};
static bool isimlerimiz(const std::vector<std::string>& ben, const std::string& uc, std::vector<std::string>& l) { // the names that are ours at this block; false: not known
  std::vector<std::string> y;
  for (size_t i = 0; i < ben.size(); i++) {
    const std::string biri = ben[i], c = agIstek(L"GET", L"/names/" + yolu(ham(biri)), "");
    if (c.empty() || c[0] != '[') return false;
    for (const std::string& a : jsonDizi(c)) y.push_back(jsonCoz(a));
  }
  if (jsonCoz(jsonAlan(agIstek(L"GET", L"/tip", ""), 0, "tepe")) != uc) return false; // a block has come meanwhile, and one of them can be news
  l.swap(y);
  return true;
}
static void zincirHaber() { // thread of kayitDongu, every four seconds
  static ZincirYol z;
  std::string ad;
  bool isaret;
  if (demo || !agVar || agSaat <= 0 || !agAdiBu(ad, isaret)) return;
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
  const std::string bu = ad + "|" + ben[0];
  if (bu != z.kim) { // the first look after a start, or another wallet: what stands there already is no news
    if (!z.kim.empty()) {
      {
        std::lock_guard<std::mutex> k(zincirKilit);
        zincirGelen = ZincirHaber{};
      }
      PostMessageW(ana, WM_APP + 15, 1, 0); // what was said was about the other one
    }
    z = ZincirYol{};
    z.kim = bu;
    z.basla = agSaat;
  }
  z.basla = std::min(z.basla, agSaat - 600000); // also when the clock is put back later
  auto sakin = [&] { // what comes after this block is new, whatever the clock of this computer says. One that is more than a day old: the node has yet to catch up
    if (z.ucZaman > 0 && agSaat - z.ucZaman < 86400000) z.basla = std::min(z.basla, z.ucZaman);
  };
  const bool ilk = z.bloklar.empty();
  if (z.uc.empty()) {
    const std::string oz = jsonCoz(jsonAlan(agIstek(L"GET", L"/tip", ""), 0, "tepe"));
    if (!ozetMi(oz)) return;
    if (z.bloklar.count(oz)) { // nothing new
      if (++z.sakin == ZINCIR_SAKIN) sakin();
      if (!z.isimVar) z.isimVar = isimlerimiz(ben, oz, z.isimler);
      return;
    }
    z.uc = z.sira = oz;
    z.ucZaman = z.ucBoy = 0;
    z.tur = z.sakin = 0;
    z.yeni.clear();
    z.g = z.gorulen;
    z.h = ZincirHaber{};
  }
  auto sonra = [&] { // the node did not give it: asked again in the next round, and after some rounds from the newest block on
    if (++z.olmadi < 5) return;
    z.olmadi = 0;
    z.uc.clear();
  };
  z.tur++;
  for (int n = 0; !z.sira.empty() && !z.bloklar.count(z.sira); n++) {
    if (n >= ZINCIR_TUR || !calisiyor) return; // goes on in the next round
    const std::string bak = z.sira, b = agIstek(L"GET", L"/block/" + yolu(ham(bak)), "");
    if (b.empty() || b[0] != '{' || jsonCoz(jsonAlan(b, 0, "hash")) != z.sira) return sonra();
    z.olmadi = 0;
    const long long zaman = jsonTam(jsonAlan(b, 0, "zaman")), boy = jsonTam(jsonAlan(b, 0, "yukseklik"));
    if (z.yeni.empty()) {
      z.ucZaman = zaman;
      z.ucBoy = boy;
    }
    z.yeni.push_back(z.sira);
    if (!ilk && (zaman > 0 ? zaman < z.basla : z.ucZaman > 0 || boy <= z.ilkBoy)) break;
    blokHaberi(b, ben, z.isimVar ? &z.isimler : nullptr, z.g, z.h);
    z.sira = jsonCoz(jsonAlan(b, 0, "onceki"));
    if (!ozetMi(z.sira) || boy <= 1 || (ilk && z.yeni.size() >= (size_t)ZINCIR_ILK)) z.sira.clear(); // the first block of all, or far enough
  }
  z.sira.clear();
  if (z.tur > 1 && (z.h.para || !z.h.isim.empty())) { // a walk of several rounds: the chain can have changed its end meanwhile, and what we read is on a branch that was left
    std::string t = jsonCoz(jsonAlan(agIstek(L"GET", L"/tip", ""), 0, "tepe"));
    for (int n = 0; t != z.uc && n < ZINCIR_TUR; n++) {
      const std::string bak = t, b = ozetMi(t) ? agIstek(L"GET", L"/block/" + yolu(ham(bak)), "") : "";
      if (b.empty() || b[0] != '{') return sonra();
      if (jsonTam(jsonAlan(b, 0, "yukseklik")) <= z.ucBoy) { // another block stands in its place: read again from the new end
        z.uc.clear();
        return;
      }
      t = jsonCoz(jsonAlan(b, 0, "onceki"));
    }
  }
  if (z.h.isim.size() > 50) z.h.isim.resize(50);
  for (size_t i = 0; !ilk && i < z.h.isim.size();) { // a name is ours only when the node names our address as its owner
    const std::string isim = z.h.isim[i], c = agIstek(L"GET", L"/name/" + yolu(ham(isim)), ""), s = c.empty() || c[0] != '{' ? "" : jsonCoz(jsonAlan(c, 0, "sahip"));
    if (s.empty() && (c.empty() || c[0] != '{' || jsonCoz(jsonAlan(c, 0, "hata")) != "none")) return sonra(); // no answer is not another owner
    if (std::find(ben.begin(), ben.end(), s) != ben.end()) i++;
    else z.h.isim.erase(z.h.isim.begin() + i);
  }
  z.olmadi = 0;
  z.gorulen.swap(z.g);
  if (z.bloklar.size() > 20000) { // what lies more than a day behind has been read
    z.bloklar.clear();
    z.basla = std::max(z.basla, z.ucZaman - 86400000);
  }
  for (const std::string& y : z.yeni) z.bloklar[y] = true;
  if (isimlerimiz(ben, z.uc, z.isimler)) z.isimVar = true;
  else if (!ilk && z.isimVar) z.isimler.insert(z.isimler.end(), z.h.isim.begin(), z.h.isim.end());
  if (ilk) {
    z.ilkBoy = z.ucBoy;
    if (!agYetisiyor) sakin();
  }
  z.uc.clear();
  if (ilk || (!z.h.para && z.h.isim.empty())) return;
  {
    std::lock_guard<std::mutex> k(zincirKilit);
    zincirGelen.para += std::min(z.h.para, 9000000000000000000LL - zincirGelen.para);
    zincirGelen.isim.insert(zincirGelen.isim.end(), z.h.isim.begin(), z.h.isim.end());
  }
  PostMessageW(ana, WM_APP + 15, 0, 0);
}
static void zincirKart(bool baska) { // thread of the windows (WM_APP + 15); baska: another wallet or network is looked at
  if (baska) kartSil(1 | 8, true);
  ZincirHaber h;
  {
    std::lock_guard<std::mutex> k(zincirKilit);
    std::swap(h, zincirGelen);
  }
  if (h.para <= 0 && h.isim.empty()) return;
  gunluk("zincir haberi: JJ %d, isim %d", h.para > 0, (int)h.isim.size()); // never how much, and no name
  if (h.para > 0) kartVer(0, h.para);
  if (!h.isim.empty()) kartVer(3, 0, h.isim);
}
