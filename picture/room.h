// ---------------------------------------------------------------- look of the room: frosted glass over the whole screen
// The present image of the desktop is blurred and mixed with the tint of the colour (icons vanish). On top: a large thin title, tabs (each tab one job),
// fields with only a line below, a single main button, the result on the left. The passage (the stage) stays as it is; this window appears on arrival.
// Measure: ow(v) = v * penS; v is a pixel on a 1920x1080 screen.
static int penX = 0, penY = 0, penW = 0, penH = 0, odaSekme = 0, odaSekmeAlt = 0;
static float penS = 1;
static float odaCizgiX = 0, odaCizgiG = 0, odaCizgiX0 = 0, odaCizgiG0 = 0;
static double odaCizgiBas = -1, odaOdakBas = -1;
static int odaOdak = -1, odaOdakZorla = -2;
static RECT odaOdakEski{0, 0, 0, 0}; // drawings on top (odaUstCiz): place and slide of the tab line, the field with the focus
static uint32_t* odaPx = nullptr;
static HBRUSH odaDesen = nullptr;
static HWND ozAna = nullptr;
static WNDPROC alanEski = nullptr;
static RECT odaAlanYeri[3], odaParolaYeri, odaHesapYeri, odaSekmeYeri[5], odaAnaYeri, odaCiktiYeri, odaYineYeri; // odaYineYeri: beside the main button; empty as long as nothing is offered there
static RECT odaAyarYeri[2];
static bool odaAyarAcik = false, odaAlanAcik[3], odaParolaAcik = false, odaHesapAcik = true;
static std::vector<RECT> odaIsikEski;
static RECT odaNotYeri{0, 0, 0, 0}; // line of notes at the bottom
static std::wstring odaIpucu;
static std::wstring odaParolaSoz; // why the password field is empty again: stands until something is typed there
static int odaIpucuX = 0, odaIpucuY = 0, odaIpucuUc = -1; // the tip under the mouse in the room: what on the network it shows
static int ow(float v) { return (int)lroundf(v * penS); }
// size of text: never below 12 points on the screen (12 pixels at 96 dpi); at a scale of 150% that is 18 pixels
static int denemeDpi = 0; // check build: another scale of the screen
static int oyazi(float v) { return std::max(ow(v), MulDiv(12, denemeDpi ? denemeDpi : (int)GetDpiForSystem(), 96)); }
static int odaTusYazi() { return std::max(ow(12), MulDiv(10, denemeDpi ? denemeDpi : (int)GetDpiForSystem(), 96)); } // the letters on a key
static float isiklilik(float r, float g, float b) {
  auto d = [](float v) {
    v /= 255;
    return v <= 0.04045f ? v / 12.92f : powf((v + 0.055f) / 1.055f, 2.4f);
  };
  return 0.2126f * d(r) + 0.7152f * d(g) + 0.0722f * d(b);
}
static bool alanYazilir(int i);
static const wchar_t* odaAlanEtiketi(int i) {
  if (ozRenk == 1 && !i && !alanYazilir(0)) return D(L"Kime"); // it is shown there, not asked for
  const Ozellik& o = OZELLIK[ozRenk];
  const char* k = o.komut[odaSekme] ? o.komut[odaSekme] : "";
  if (!strcmp(k, "name-transfer") && i == 1) return D(L"Kime (isim ya da jj1 adres)");
  if (!strcmp(k, "name-transfer") && i == 0) return D(L"Hangi isim");
  if (!strcmp(k, "#ac") && i == 0) return D(L"İsim (boş bırakırsan cüzdan adresin)");
  return o.alan[i] ? o.alan[i] : L"";
}
// image of the desktop: made smaller, three box blurs, made larger again while mixed with the tint; fine grain on top
static std::shared_ptr<const std::vector<float>> odaBulanik; // the desktop, small and blurred: every room that is entered before the view goes out again has it as its ground
static std::vector<uint32_t> odaBoya(int renk, const std::vector<float>& a, int penW, int penH);
static int bulanikEn(int n) { return (n + 7) / 8; } // of the small image of the desktop
static std::vector<float> bulanikUydur(const std::vector<float>& a, int w0, int h0, int w, int h) { // the same image for another size: what lies behind an open window cannot be taken from the screen again
  std::vector<float> b((size_t)w * h * 3);
  for (int y = 0; y < h; y++) {
    const float sy = std::clamp((y + 0.5f) * h0 / h - 0.5f, 0.f, h0 - 1.f), fy = sy - (int)sy;
    const int j = (int)sy, j1 = std::min(h0 - 1, j + 1);
    for (int x = 0; x < w; x++) {
      const float sx = std::clamp((x + 0.5f) * w0 / w - 0.5f, 0.f, w0 - 1.f), fx = sx - (int)sx;
      const int i = (int)sx, i1 = std::min(w0 - 1, i + 1);
      auto p = [&](int s, int u, int k) { return a[((size_t)s * w0 + u) * 3 + k]; };
      for (int k = 0; k < 3; k++) b[((size_t)y * w + x) * 3 + k] = (p(j, i, k) * (1 - fx) + p(j, i1, k) * fx) * (1 - fy) + (p(j1, i, k) * (1 - fx) + p(j1, i1, k) * fx) * fy;
    }
  }
  return b;
}
static void odaEkranAl() {
  double t0 = simdiMs();
  const int K = 8, kw = (penW + K - 1) / K, kh = (penH + K - 1) / K;
  std::vector<float> a((size_t)kw * kh * 3, 0), b(a.size());
  {
    HDC ek = GetDC(nullptr), dc;
    uint32_t* px = nullptr;
    HBITMAP bm = odaYuzey(dc, penW, penH, &px);
    if (denemeKay) ornekMasaustu(px, penW, penH);
    else BitBlt(dc, 0, 0, penW, penH, ek, penX, penY, SRCCOPY);
    GdiFlush();
    ReleaseDC(nullptr, ek);
    for (int y = 0; y < kh; y++)
      for (int x = 0; x < kw; x++) {
        int r = 0, g = 0, bl = 0, n = 0;
        for (int j = y * K; j < std::min(penH, y * K + K); j += 2)
          for (int i = x * K; i < std::min(penW, x * K + K); i += 2) {
            uint32_t p = px[(size_t)j * penW + i];
            r += (p >> 16) & 255;
            g += (p >> 8) & 255;
            bl += p & 255;
            n++;
          }
        float* h = &a[((size_t)y * kw + x) * 3];
        if (n) {
          h[0] = (float)r / n;
          h[1] = (float)g / n;
          h[2] = (float)bl / n;
        }
      }
    DeleteDC(dc);
    DeleteObject(bm);
  }
  const int R = std::max(2, kw / 36);
  for (int gecis = 0; gecis < 3; gecis++) {
    for (int y = 0; y < kh; y++)
      for (int c = 0; c < 3; c++) {
        float t = 0;
        for (int x = -R; x <= R; x++) t += a[((size_t)y * kw + std::clamp(x, 0, kw - 1)) * 3 + c];
        for (int x = 0; x < kw; x++) {
          b[((size_t)y * kw + x) * 3 + c] = t / (2 * R + 1);
          t += a[((size_t)y * kw + std::min(kw - 1, x + R + 1)) * 3 + c] - a[((size_t)y * kw + std::max(0, x - R)) * 3 + c];
        }
      }
    for (int x = 0; x < kw; x++)
      for (int c = 0; c < 3; c++) {
        float t = 0;
        for (int y = -R; y <= R; y++) t += b[((size_t)std::clamp(y, 0, kh - 1) * kw + x) * 3 + c];
        for (int y = 0; y < kh; y++) {
          a[((size_t)y * kw + x) * 3 + c] = t / (2 * R + 1);
          t += b[((size_t)std::min(kh - 1, y + R + 1) * kw + x) * 3 + c] - b[((size_t)std::max(0, y - R) * kw + x) * 3 + c];
        }
      }
  }
  odaBulanik = std::make_shared<const std::vector<float>>(std::move(a));
  odaEkran = odaBoya(ozRenk, *odaBulanik, penW, penH);
  gunluk("oda zemini: %dx%d, %.0f ms", penW, penH, simdiMs() - t0);
}
static std::vector<uint32_t> odaBoya(int renk, const std::vector<float>& a, int penW, int penH) { // also in a thread: only what it is given
  const int K = 8, kw = (penW + K - 1) / K, kh = (penH + K - 1) / K;
  // tint: the bright form of the colour at the upper right, the dark one in the middle, near-black purple at the edges. Amber is less saturated (easier on the eyes)
  const float* c = R4[renk];
  float doy = renk == 0 ? 0.72f : 1.f, gri = 0.299f * c[0] + 0.587f * c[1] + 0.114f * c[2], zemin[3] = {14, 7, 30}, parlak[3], orta[3], koyu[3];
  for (int k = 0; k < 3; k++) {
    float t = gri + (c[k] - gri) * doy;
    parlak[k] = t * 0.84f + 12;
    orta[k] = t * 0.42f + zemin[k] * 0.9f;
    koyu[k] = t * 0.06f + zemin[k] * 0.95f;
  }
  std::vector<uint32_t> ekran((size_t)penW * penH);
  float mx = penW * 0.80f, my = penH * 0.28f, enUz = hypotf((float)penW, (float)penH) * 0.95f;
  uint32_t tohum = 2463534242u;
  for (int y = 0; y < penH; y++) {
    float sy = (y + 0.5f) / K - 0.5f;
    int j = std::clamp((int)floorf(sy), 0, kh - 1), j1 = std::min(kh - 1, j + 1);
    float fy = std::clamp(sy - j, 0.f, 1.f);
    for (int x = 0; x < penW; x++) {
      float sx = (x + 0.5f) / K - 0.5f;
      int i = std::clamp((int)floorf(sx), 0, kw - 1), i1 = std::min(kw - 1, i + 1);
      float fx = std::clamp(sx - i, 0.f, 1.f);
      float u = hypotf(x - mx, (y - my) * 1.15f) / enUz, g1 = yumusak(u / 0.52f), g2 = yumusak((u - 0.42f) / 0.58f),
            alfa = 0.60f + 0.16f * g1 + 0.17f * g2;
      tohum ^= tohum << 13;
      tohum ^= tohum >> 17;
      tohum ^= tohum << 5;
      float kum = ((tohum & 255) / 255.f - 0.5f) * 5.f;
      uint32_t o = 0xFF000000;
      const float *p00 = &a[((size_t)j * kw + i) * 3], *p01 = &a[((size_t)j * kw + i1) * 3], *p10 = &a[((size_t)j1 * kw + i) * 3],
                  *p11 = &a[((size_t)j1 * kw + i1) * 3];
      for (int k = 0; k < 3; k++) {
        float v = (p00[k] * (1 - fx) + p01[k] * fx) * (1 - fy) + (p10[k] * (1 - fx) + p11[k] * fx) * fy, t = parlak[k] + (orta[k] - parlak[k]) * g1;
        t += (koyu[k] - t) * g2;
        o |= (uint32_t)std::clamp((int)(v * 0.40f * (1 - alfa) + t * alfa + kum), 0, 255) << (16 - 8 * k);
      }
      ekran[(size_t)y * penW + x] = o;
    }
  }
  return ekran;
}
// from room to room (edges.h)
static bool akisVar();
static bool akisYolda();
static void akisSil();
static void akisSaat();
static void akisKes();
static void akisBasla();
static void taslakAl();
static bool taslakKoy();
static bool soruOnde(HWND h);
static HWND denemeOnde = nullptr; // check build: the window that is in front
static bool odaSoruVar();
static HWND denemeOdak = nullptr; // check build: its rooms never get the keys; this is the field that would have
static void odakVer(HWND h) {
  if (denemeKay) denemeOdak = h;
  else SetFocus(h);
}
static bool odaTusBekle = false; // a key that was held down when the room came does nothing in it (odaTusu)
static int hesapOnce = -1; // the account that was chosen before the room went to that of its text (taslakKoy)
static int taslakOdak = -1; // the field that gets the keys when the room is there
static void kenarSifir();
static void kenarSaat();
static void kenarSabit(Gdiplus::Graphics& g);
static int kenarda(POINT p);
static bool kenarTikla(POINT p);
static std::vector<RECT> kenarYazilari();
// The places where texts stand, a little wider. The moving lights stay outside, and there the web is brighter
struct YaziYeri {
  float x0, y0, x1, y1;
};
static RECT odaIpucuYeri{0, 0, 0, 0}; // the text about the tip under the mouse
static RECT odaBaskaYeri{0, 0, 0, 0}; // what odaBaskaYazi says
static int odaCikEn = 0; // how wide the way out is (odaKalip)
static std::vector<YaziYeri> odaYaziYerleri() {
  const int sol = ow(154), sag = penW - ow(154), sx = sag - ow(894), bosluk = ow(20);
  std::vector<YaziYeri> y;
  for (const RECT& r : {RECT{sol, ow(96), sx - ow(40), odaCiktiYeri.bottom}, // name of the colour, title, list
                        RECT{sx, ow(300), sag, penH - ow(76)},               // tabs, fields, button, what became of the work
                        RECT{sag - std::max(ow(180), odaCikEn), ow(54), sag, ow(98)}, // the way out
                        RECT{sol, penH - ow(72), sag, penH - ow(40)},        // state of the network
                        odaIpucuYeri, odaBaskaYeri})
    if (r.right > r.left) y.push_back({(float)(r.left - bosluk), (float)(r.top - bosluk), (float)(r.right + bosluk), (float)(r.bottom + bosluk)});
  for (const RECT& r : kenarYazilari()) y.push_back({(float)r.left, (float)r.top, (float)r.right, (float)r.bottom});
  return y;
}
static float odaYaziUzakligi(const std::vector<YaziYeri>& yer, float x, float y) { // how far a point is from the nearest one (below 0: inside)
  float en = 1e9f;
  for (const YaziYeri& r : yer) {
    const float dx = std::max(r.x0 - x, x - r.x1), dy = std::max(r.y0 - y, y - r.y1);
    en = std::min(en, dx > 0 && dy > 0 ? sqrtf(dx * dx + dy * dy) : std::max(dx, dy));
  }
  return en;
}
// temel = blurred ground + the sharp branches of the stage (dim): the lines are there inside the room too
static void odaTemelKur(const std::vector<uint32_t>& cizgi) {
  struct Kis {
    ~Kis() { // so that text can be read: bright places are darkened until dim text has a contrast of at least 4.5 (the tint stays the same)
      const float UST = 0.125f;
      static float D[256];
      if (!D[255])
        for (int i = 0; i < 256; i++) D[i] = powf(i / 255.f, 2.2f);
      for (uint32_t& h : odaTemel) {
        int r = (h >> 16) & 255, g = (h >> 8) & 255, b = h & 255;
        float L = 0.2126f * D[r] + 0.7152f * D[g] + 0.0722f * D[b];
        if (L <= 0.07f) continue;
        float yeni = 0.07f + (UST - 0.07f) * (1 - expf(-(L - 0.07f) / (UST - 0.07f))), k = powf(yeni / L, 1 / 2.2f);
        h = 0xFF000000 | (uint32_t)(r * k) << 16 | (uint32_t)(g * k) << 8 | (uint32_t)(b * k);
      }
    }
  } kis;
  odaTemel = odaEkran;
  if (cizgi.size() != (size_t)sahneW * sahneH) return;
  int dx = sahneX - penX, dy = sahneY - penY;
  const std::vector<YaziYeri> yazilar = odaYaziYerleri();
  const float gecis = (float)ow(60);
  for (int y = 0; y < sahneH; y++) {
    int ty = y + dy;
    if (ty < 0 || ty >= penH) continue;
    for (int x = 0; x < sahneW; x++) {
      int tx = x + dx;
      if (tx < 0 || tx >= penW) continue;
      uint32_t p = cizgi[(size_t)y * sahneW + x];
      if (!(p >> 24)) continue;
      const int G = 58 + (int)(62 * std::clamp(odaYaziUzakligi(yazilar, (float)tx, (float)ty) / gecis, 0.f, 1.f)), A = (int)(p >> 24) * G / 255;
      if (!A) continue;
      uint32_t& h = odaTemel[(size_t)ty * penW + tx];
      uint32_t o = 0xFF000000;
      for (int k = 0; k < 24; k += 8) o |= (uint32_t)std::min(255, (int)((p >> k) & 255) * G / 255 + (int)((h >> k) & 255) * (255 - A) / 255) << k;
      h = o;
    }
  }
  {
    std::lock_guard<std::mutex> kl(kayitKilit);
    const float* c = R4[ozRenk];
    BYTE tr = (BYTE)(c[0] + (255 - c[0]) * 0.6f), tg = (BYTE)(c[1] + (255 - c[1]) * 0.6f),
         tb = (BYTE)(c[2] + (255 - c[2]) * 0.6f); // tips of real records: bright dot and halo
    Gdiplus::Bitmap b(penW, penH, penW * 4, PixelFormat32bppRGB, (BYTE*)odaTemel.data());
    Gdiplus::Graphics g(&b);
    g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    for (const CanliUc& cu : canliUc[ozRenk]) {
      const Uc& u = uclar[cu.uc];
      float px = oJ1x + (float)(u.x - GX) * oS1 + sahneX - penX, py = oJ1y + (float)(u.y - GY) * oS1 + sahneY - penY;
      if (px < -40 || py < -40 || px > penW + 40 || py > penH + 40) continue;
      for (int h = 3; h >= 1; h--) {
        Gdiplus::SolidBrush f(h == 1 ? Gdiplus::Color(240, 255, 255, 255) : Gdiplus::Color(h == 2 ? 70 : 26, tr, tg, tb));
        float rr = (float)ow(3) * (h == 1 ? 1.f : h == 2 ? 2.0f : 3.6f);
        g.FillEllipse(&f, px - rr, py - rr, 2 * rr, 2 * rr);
      }
    }
  }
}
#ifdef JJ_DENETIM
struct Cizilen {
  Gdiplus::RectF r;
  std::wstring yazi;
};
static std::vector<Cizilen>* cizilenler = nullptr; // check build: where the lines of the room stand, as they are drawn (self_test.h)
#endif
// A line of the room. yer: without a width it goes on to its end
static void yazCiz(Gdiplus::Graphics& g, const std::wstring& s, const Gdiplus::Font& f, const Gdiplus::RectF& yer, const Gdiplus::StringFormat& sf, const Gdiplus::Brush& b) {
  g.DrawString(s.c_str(), -1, &f, yer, &sf, &b);
#ifdef JJ_DENETIM
  if (!cizilenler || s.empty()) return;
  const bool tek = (sf.GetFormatFlags() & Gdiplus::StringFormatFlagsNoWrap) && sf.GetTrimming() < Gdiplus::StringTrimmingEllipsisCharacter;
  Gdiplus::RectF o; // all of it, also what is cut off below its place
  g.MeasureString(s.c_str(), -1, &f, Gdiplus::RectF(0, 0, tek ? 0 : yer.Width, 0), &o);
  const Gdiplus::StringAlignment a = sf.GetLineAlignment();
  o.X = yer.X;
  o.Y = yer.Y + (a == Gdiplus::StringAlignmentCenter ? (yer.Height - o.Height) / 2 : a == Gdiplus::StringAlignmentFar ? yer.Height - o.Height : 0);
  cizilenler->push_back({o, s});
#endif
}
static void yazCiz(Gdiplus::Graphics& g, const std::wstring& s, const Gdiplus::Font& f, float x, float y, const Gdiplus::Brush& b) { yazCiz(g, s, f, Gdiplus::RectF(x, y, 0, 0), Gdiplus::StringFormat(), b); }
static float aralikliBoy(Gdiplus::Graphics& g, const std::wstring& s, const Gdiplus::Font& f, float ara);
// text with spaced letters (small headings)
static void aralikliYaz(Gdiplus::Graphics& g, const std::wstring& s, const Gdiplus::Font& f, float x, float y, float ara, const Gdiplus::Brush& b) {
  Gdiplus::StringFormat sf(Gdiplus::StringFormat::GenericTypographic());
  sf.SetFormatFlags(sf.GetFormatFlags() | Gdiplus::StringFormatFlagsMeasureTrailingSpaces);
#ifdef JJ_DENETIM
  if (cizilenler) cizilenler->push_back({Gdiplus::RectF(x, y, aralikliBoy(g, s, f, ara), f.GetHeight(&g)), s});
#endif
  for (wchar_t c : s) {
    wchar_t t[2] = {c, 0};
    Gdiplus::RectF o;
    g.MeasureString(t, 1, &f, Gdiplus::PointF(0, 0), &sf, &o);
    g.DrawString(t, 1, &f, Gdiplus::PointF(x, y), &sf, &b);
    x += o.Width + ara;
  }
}
static float aralikliBoy(Gdiplus::Graphics& g, const std::wstring& s, const Gdiplus::Font& f, float ara) { // how wide aralikliYaz draws it
  Gdiplus::StringFormat sf(Gdiplus::StringFormat::GenericTypographic());
  sf.SetFormatFlags(sf.GetFormatFlags() | Gdiplus::StringFormatFlagsMeasureTrailingSpaces);
  float x = 0;
  for (wchar_t c : s) {
    Gdiplus::RectF o;
    g.MeasureString(&c, 1, &f, Gdiplus::PointF(0, 0), &sf, &o);
    x += o.Width + ara;
  }
  return x;
}
static std::wstring odaListeBasligi(Gdiplus::Graphics& g, const Gdiplus::Font& f, std::wstring y, float gen) { // above the list; where the room for it is small, only its first part
  const size_t i = y.find(L"   \u00B7   ");
  if (i != std::wstring::npos && aralikliBoy(g, y, f, ow(34) / 10.f) > gen) y.erase(i);
  return y;
}
static std::wstring odaParolaEtiketi(Gdiplus::Graphics& g, const Gdiplus::Font& f) { // above the password: how long it is of use only where there is room for that before the next label
  std::wstring y = ozRenk == 1 ? D(L"Kasa parolası (mesajlar en çok bir saat açık kalır)") : D(L"Kasa parolası (yalnız cüzdan programına gider)");
  if (aralikliBoy(g, buyukHarf(y), f, ow(16) / 10.f) > odaHesapYeri.left - odaParolaYeri.left - ow(16)) y.erase(y.find(L" ("));
  return y;
}
static RECT odaAyakSoz{0, 0, 0, 0}; // the words on the right of the foot
static void odaAyakCiz(Gdiplus::Graphics& g, const Gdiplus::Font& f, const Gdiplus::Font& fSoz, const Gdiplus::Brush& vurgu, const Gdiplus::Brush& soluk, bool cevap, const wchar_t* uzun, const wchar_t* kisa, const wchar_t* enKisa = L"") { // below an open message or mail: the way back, the way to an answer, and what the wheel does, in fewer words where the room is small
  const int sol = odaCiktiYeri.left, alt = odaCiktiYeri.bottom;
  auto en = [&](const wchar_t* y, const Gdiplus::Font& fy) {
    Gdiplus::RectF o;
    g.MeasureString(y, -1, &fy, Gdiplus::PointF(0, 0), &o);
    return (int)ceilf(o.Width);
  };
  const wchar_t *geri = D(L"\u2039  Listeye dön"), *yaz = D(L"Cevap yaz  \u203A");
  odaGeriYeri = RECT{sol, alt - ow(32), sol + std::max(ow(170), en(geri, f)), alt};
  g.DrawString(geri, -1, &f, Gdiplus::PointF((float)sol, (float)(alt - ow(26))), &vurgu);
  int x = odaGeriYeri.right;
  if (cevap) {
    const int bas = x + ow(20);
    odaCevapYeri = RECT{bas - ow(4), alt - ow(32), std::max(bas + en(yaz, f), sol + ow(330)), alt};
    g.DrawString(yaz, -1, &f, Gdiplus::PointF((float)bas, (float)(alt - ow(26))), &vurgu);
    x = bas + en(yaz, f);
  }
  odaAyakSoz = RECT{0, 0, 0, 0};
  for (const wchar_t* y : {uzun, kisa, enKisa}) {
    const int n = en(y, fSoz), bas = odaCiktiYeri.right - n;
    if (!*y || bas < x + ow(12)) continue;
    odaAyakSoz = RECT{bas, alt - ow(26), odaCiktiYeri.right, alt};
    g.DrawString(y, -1, &fSoz, Gdiplus::PointF((float)bas, (float)(alt - ow(26))), &soluk);
    break;
  }
}
static std::wstring odaHesapEtiketi(Gdiplus::Graphics& g, const Gdiplus::Font& f) { // above the narrow field: what is typed there, and which number is the first account, if there is room for that
  const std::wstring uzun = D(L"Hesap (0: ana)");
  return aralikliBoy(g, buyukHarf(uzun), f, ow(16) / 10.f) <= odaHesapYeri.right - odaHesapYeri.left + ow(10) ? uzun : std::wstring(D(L"Hesap"));
}
static Gdiplus::Color odaAcikTon(float a) {
  const float* c = R4[ozRenk];
  return Gdiplus::Color((BYTE)(a * 255), (BYTE)(c[0] + (255 - c[0]) * 0.55f), (BYTE)(c[1] + (255 - c[1]) * 0.55f),
                        (BYTE)(c[2] + (255 - c[2]) * 0.55f));
}
// still texts and lines: on top of the base image (depends on the chosen tab)
// ---- choosing the network. The list: nodes running on this computer (known ports) and node folders under %USERPROFILE%\\JJ (those with a port in join.json). Renewed in the background.
// Choosing one opens the picture again with that port. A closed node is started; the node left behind is stopped only if this picture started it. If mining is on in another network the new node opens without mining.
static HANDLE tekKopya = nullptr;
static std::wstring tekKilit; // its name (wWinMain)
static bool kapiDinliyor(int kapi) { // does anybody listen? Asked before connecting (on Windows connecting to a closed port takes two seconds)
  SOCKET s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
  if (s == INVALID_SOCKET) return false;
  u_long bir = 1;
  ioctlsocket(s, FIONBIO, &bir);
  sockaddr_in a{};
  a.sin_family = AF_INET;
  a.sin_port = htons((u_short)kapi);
  a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
  connect(s, (sockaddr*)&a, sizeof a);
  fd_set y;
  FD_ZERO(&y);
  FD_SET(s, &y);
  timeval t{0, 300000};
  const bool o = select(0, nullptr, &y, nullptr, &t) == 1;
  closesocket(s);
  return o;
}
static std::string dugumOzeti(int kapi) { // digest of the rules of the node that answers at this port now
  return jsonCoz(jsonAlan(kapiIstek(kapi, L"GET", L"/status", ""), 0, "rulesHash"));
}
// What jjnet says about a folder (src/join.rs `describe`): one rule for what a node will do, the node's. Asked again only when one of the files has changed
static std::string klasorBilgisi(const std::wstring& y, bool taze = false) { // taze: asked now, also for how much of a chain is in it
  static std::mutex kilit;
  static std::map<std::wstring, std::pair<std::string, std::string>> bilinen;
  std::string im;
  for (const wchar_t* ad : {L"\\rules.json", L"\\join.json", L"\\kimlik.json", L"\\finality-halt.json"}) {
    WIN32_FILE_ATTRIBUTE_DATA d{};
    GetFileAttributesExW((y + ad).c_str(), GetFileExInfoStandard, &d);
    char t[64];
    snprintf(t, sizeof t, "%lx%08lx.%lx ", d.ftLastWriteTime.dwHighDateTime, d.ftLastWriteTime.dwLowDateTime, d.nFileSizeLow);
    im += t;
  }
  {
    std::lock_guard<std::mutex> l(kilit);
    const auto i = bilinen.find(y);
    if (!taze && i != bilinen.end() && i->second.first == im) return i->second.second;
  }
  DWORD kod = 1;
  std::string c = calistir(jjnetKomutu({L"folder", L"--data", y}), "", kod);
  while (!c.empty() && isspace((unsigned char)c.back())) c.pop_back();
  if (kod || c.empty() || c[0] != '{' || !jsonDogru(c)) c.clear();
  std::lock_guard<std::mutex> l(kilit);
  bilinen[y] = {im, c};
  return c;
}
static bool agOku(int kapi, AgSecenek& a) {
  if (!kapiDinliyor(kapi)) return false;
  const std::string d = kapiIstek(kapi, L"GET", L"/status", ""), k = kapiIstek(kapi, L"GET", L"/rules", "");
  if (d.empty() || d[0] != '{' || jsonAlan(d, 0, "yukseklik").empty() || k.empty() || k[0] != '{') return false;
  a.kapi = kapi;
  a.ad = jsonCoz(jsonAlan(k, 0, "network"));
  a.acik = true;
  a.ozet = jsonCoz(jsonAlan(d, 0, "rulesHash"));
  a.deneme = denemeAgiMi(a.ad, !jsonAlan(d, 0, "testNetwork").empty());
  const std::string m = jsonAlan(d, 0, "mining");
  a.maden = m == "true" ? 1 : m == "false" ? 0 : -1;
  a.asil = a.ad.empty() ? asilZincirMi(kapi) : -1;
  return true;
}
static std::wstring agAdi(const AgSecenek& a) {
  if (a.ad.empty()) return a.asil == 1 ? D(L"JJ ağı") : a.acik ? D(L"Bilinmeyen özel ağ") : D(L"Adı olmayan ağ");
  return genis(a.ad, 40);
}
// a folder on a disk of this computer: no share of another computer, no device path. Written as Windows itself writes it: a path that Windows would read as another one, and one
// with a letter that no folder can have, is none
static bool yerelKlasor(const std::wstring& y) {
  wchar_t tam[1024];
  const DWORD n = GetFullPathNameW(y.c_str(), 1024, tam, nullptr);
  if (!n || n >= 1024 || y != tam || y.find_first_of(L"\"<>|?*:", 2) != std::wstring::npos || std::any_of(y.begin(), y.end(), [](wchar_t c) { return c < 32; })) return false;
  if (y.size() < 4 || y.back() == L'\\' || !iswalpha(y[0]) || y[0] > L'z' || y[1] != L':' || y[2] != L'\\' || y.find(L"\\\\") != std::wstring::npos) return false;
  const UINT t = GetDriveTypeW(y.substr(0, 3).c_str());
  return t == DRIVE_FIXED || t == DRIVE_REMOVABLE || t == DRIVE_RAMDISK;
}
// Does a link (symbolic link, junction) stand on the way to this folder, or is it one itself? From the top down and by name only: what is behind a link is not looked at.
// `ad`: only the last name
static bool baglanti(const std::wstring& y, bool ad = false) {
  for (size_t i = ad ? std::wstring::npos : y.find(L'\\', 3);; i = y.find(L'\\', i + 1)) {
    WIN32_FIND_DATAW b;
    const HANDLE h = FindFirstFileW(y.substr(0, i).c_str(), &b);
    if (h != INVALID_HANDLE_VALUE) {
      FindClose(h);
      if ((b.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) && (i == std::wstring::npos || IsReparseTagNameSurrogate(b.dwReserved0))) return true;
    }
    if (i == std::wstring::npos) return false;
  }
}
static int kapiNo(const std::string& s) { // a port as jjnet reads it: the whole text is the number, or there is none
  if (s.empty() || s.size() > 5) return 0;
  for (char c : s)
    if (!isdigit((unsigned char)c)) return 0;
  const int n = atoi(s.c_str());
  return n <= 65535 ? n : 0;
}
static void agListeBak() {
  std::vector<AgSecenek> l;
  std::wstring kok = agKlasor;
  if (kok.empty()) {
    kok = kasaDosyasi();
    if (!kok.empty()) kok = kok.substr(0, kok.find_last_of(L'\\'));
  }
  std::vector<std::wstring> yerler;
  std::vector<int> kapilar{agKapi, 7801, 7951};
  if (!kok.empty()) {
    WIN32_FIND_DATAW b;
    HANDLE h = FindFirstFileW((kok + L"\\*").c_str(), &b);
    if (h != INVALID_HANDLE_VALUE) {
      do
        if ((b.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && !(b.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) && b.cFileName[0] != L'.')
          if (const std::wstring y = kok + L"\\" + b.cFileName; yerelKlasor(y)) yerler.push_back(y);
      while (FindNextFileW(h, &b));
      FindClose(h);
    }
    const std::string e = baglanti(kok + L"\\nodes.json", true) ? "" : jsonDosya(kok + L"\\nodes.json");
    if (!e.empty())
      for (const std::string& x : jsonDizi(e))
        if (const std::wstring y = yolu(ham(jsonCoz(x))); yerelKlasor(y) && !baglanti(y) && std::none_of(yerler.begin(), yerler.end(), [&](const std::wstring& z) { return !_wcsicmp(z.c_str(), y.c_str()); }))
          yerler.push_back(y);
  }
  std::vector<std::pair<std::wstring, std::string>> kapisiz; // a node started by hand has no port in its join.json, or no join.json: folder + digest of the rules
  for (const std::wstring& y : yerler) {
    if (baglanti(y + L"\\rules.json", true) || baglanti(y + L"\\join.json", true) || baglanti(y + L"\\zincir.jsonl", true)) continue; // it leads out of itself
    if (jsonDosya(y + L"\\rules.json").empty() && jsonDosya(y + L"\\join.json").empty()) continue;
    const std::string b = klasorBilgisi(y);
    if (b.empty()) continue;
    const std::string ozet = jsonCoz(jsonAlan(b, 0, "rulesHash")), ad = jsonCoz(jsonAlan(b, 0, "network")); // just set up: the rules file comes with the first start, only the name is known
    const int kapi = kapiNo(jsonCoz(jsonAlan(b, 0, "port")));
    if (kapi < 1 || kapi > 65535) {
      if (!ozet.empty()) kapisiz.push_back({y, ozet});
      continue;
    }
    AgSecenek a{kapi, Ham(y), "", false, false, -1};
    if (agOku(kapi, a)) {
      if (ozet.empty() || a.ozet != ozet) a.klasor.clear(); // a node with other rules is on this port, or it cannot be told
    } else {
      a.ad = ad;
      a.ozet = ozet;
      a.deneme = denemeAgiMi(a.ad, false);
    }
    l.push_back(a);
  }
  for (int kapi : kapilar) {
    if (kapi < 1) continue;
    bool var = false;
    for (const AgSecenek& a : l) var = var || a.kapi == kapi;
    AgSecenek a{kapi, Ham(), "", false, false, -1};
    if (!var && agOku(kapi, a)) l.push_back(a);
  }
  for (const auto& y : kapisiz) {
    AgSecenek* tek = nullptr;
    int n = 0, m = 0;
    for (AgSecenek& a : l)
      if (a.klasor.empty() && a.acik && a.ozet == y.second) {
        tek = &a;
        n++;
      }
    for (const auto& z : kapisiz) m += z.second == y.second;
    if (n == 1 && m == 1) tek->klasor = Ham(y.first);
  } // only if there is a single possibility: the key must not go to the wrong node
  {
    std::lock_guard<std::mutex> k(agListeKilit);
    agListe = l;
  }
}
// Whose folder is it? `setup`: jjnet setup made it on this computer. `asked`: the user was shown what it will do and said yes. Empty: neither, and then its node is not started
// without asking, wherever the folder lies. The answer comes from jjnet's own list, which is outside of the JJ folder (src/own_folders.rs); it is asked for anew each time
static std::string klasorKimin(const std::wstring& y) { return harfRakam(klasorBilgisi(y, true), "whose"); }
enum class Yanit { hayir, evet, sorulmadi }; // to a question in a window. sorulmadi: another one stood open; nobody has said no
static Yanit klasorIzni(const std::wstring& y, bool* acilmaz = nullptr);
static bool sorVar();
// The folder that jjnet opened the picture with (double-click), as long as its user has not said yes to it: until then nothing of it is written into the settings.
// Set before the threads begin, taken away in the thread of the windows
static std::wstring ilkKlasor;
static int ilkKapi = 0;
static std::wstring baslattigim() { // the folder of the node that belongs to this picture. From the settings file, which lies in the JJ folder: a path like any other
  const std::wstring y = agAyar(L"baslattigim");
  return yerelKlasor(y) ? y : L"";
}
static bool dugumBaslat(const AgSecenek& a, bool kazmasin);
static std::wstring baskaKazan();
static bool kendiBul(AgSecenek& b) { // the node this picture started, or the one it was opened with, if it does not run
  const std::wstring benim = ilkKlasor.empty() ? baslattigim() : yerelKlasor(ilkKlasor) ? ilkKlasor : L"";
  if (benim.empty() || agVar || agAciliyor) return false;
  b.kapi = 0;
  {
    std::lock_guard<std::mutex> k(agListeKilit);
    for (const AgSecenek& a : agListe)
      if (a.klasor == Ham(benim) && a.kapi == agKapi && !a.acik) b = a;
  }
  return b.kapi != 0;
}
static void kendiDugumum() { // it was closed (computer switched off, or stopped with the picture): it is opened again with the picture
  AgSecenek b{0, Ham(), "", false, false, -1};
  if (!kendiBul(b)) return;
  if (klasorKimin(yolu(b.klasor)).empty()) PostMessageW(ana, WM_APP + 6, 0, 0); // from before there was a list, or changed since: the question, in the thread of the windows
  else if (!dugumBaslat(b, !baskaKazan().empty())) kayit("kendi dugumu acilamadi");
}
static bool agAyarYaz(const wchar_t* ad, const std::wstring& v);
static void kurulumAc();
static void kapatSur();
static bool kapanKur = false; // the wish is not only to close: the setup opens then
static void kapanBitti();     // tray.h: no question stands any more, so the wish is done or given up
static int denemeEvet = -1; // check build: the answer to the questions about a folder (klasorIzni, kendiSor)
#ifdef JJ_DENETIM
static std::function<void()> denemeSoruda; // check build: what happens while the question about a folder stands there
static bool denemeKendi = false; // check build: the self-trial runs (kendiniDene)
static int denemeIzin = 0; // check build: how often it was asked whether the node of a folder may start
static int denemeMesgul = 0; // check build: a job of this many ms is waited for when the question at the start is due
#endif
static void kendiSonra() { // the question of kendiSor comes later
  SetTimer(nullptr, 0, 500, [](HWND, UINT, UINT_PTR no, DWORD) {
    KillTimer(nullptr, no);
    PostMessageW(ana, WM_APP + 6, 0, 0);
  });
}
static void kendiSor() {
  static bool soruluyor = false;
  AgSecenek b{0, Ham(), "", false, false, -1};
  if (soruluyor) return;
#ifdef JJ_DENETIM
  if (const int ms = denemeMesgul; ms > 0) {
    denemeMesgul = 0;
    PostMessageW(ana, WM_APP + 6, 0, 0);
    arkada([ms] { Sleep(ms); });
    gunluk("bekleme bitti");
    return;
  }
#endif
  if (beklenen > 0 || !IsWindowEnabled(ana) || sorVar()) { // a job is being waited for, or another window asks or says something: the question comes after it. A refusal too: the setup that follows closes the picture
    kendiSonra();
    return;
  }
  if (!kendiBul(b)) return;
  soruluyor = true;
  bool oldu = true, acilmaz = false; // acilmaz: no question at all, the folder was refused
  const Yanit yanit = klasorIzni(yolu(b.klasor), &acilmaz);
  if (yanit == Yanit::sorulmadi) {
    soruluyor = false;
    if (IsWindow(ana)) kendiSonra();
    return;
  }
  const bool evet = yanit == Yanit::evet, ilk = !ilkKlasor.empty();
  if (evet) {
    if (ilk) { // from now on it is the picture's own node: it starts with the picture, and the picture asks about it when it closes
      agAyarYaz(L"kapi", std::to_wstring(ilkKapi));
      agAyarYaz(L"baslattigim", ilkKlasor);
      ilkKlasor.clear();
    }
    arkada([&] { oldu = dugumBaslat(b, !baskaKazan().empty()); });
  }
  if (!oldu) kayit("kendi dugumu acilamadi");
  if (!IsWindow(ana)) return; // the program was closed while the question stood there: no setup after that
  soruluyor = false; // after a no the folder stays in the menu, and at the next start it is asked about again
  if (evet || !(ilk || acilmaz)) return;
#ifdef JJ_IN_JJNET
  if (!ilk) { // the folder stands in the settings from earlier: the picture does not close over it. It stays, with its list of networks, and the setup is offered
    gunluk("kurulum soruldu");
    soruluyor = true;
    const bool kur = denetim ? denemeEvet == 1
                             : MessageBoxW(ana, D(L"Yeni bir düğüm kurulsun mu?\n\nEvet dersen resim kapanır ve kurulum tarayıcıda açılır; kurulum bitince resim yeniden açılır.\n\nHayır dersen resim açık kalır. Başka bir ağı, ortadaki JJ'ye tıklayınca açılan pencereden seçebilirsin."), L"JJ",
                                           MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2 | MB_TOPMOST | MB_SETFOREGROUND) == IDYES;
    if (!IsWindow(ana)) return;
    soruluyor = false;
    if (!kur) return;
  }
  kapanKur = true; // the setup closes the picture: what runs is asked about as at any other closing, and after the yes it is still the setup that opens
  kapatSur();
  kapanBitti();
#endif
}
static void agListeDongu() {
  WSADATA w;
  WSAStartup(MAKEWORD(2, 2), &w);
  for (int i = 0; calisiyor; i++) {
    agListeBak();
    if (i == 1) kendiDugumum();
    for (int k = 0; k < (i < 3 ? 3 : 12) && calisiyor; k++) Sleep(1000);
  }
}
static std::wstring baskaKazan() {
  std::lock_guard<std::mutex> k(agListeKilit);
  for (const AgSecenek& a : agListe)
    if (a.kapi != agKapi && a.acik && a.maden == 1) return agAdi(a);
  return L"";
} // never mines on two networks at once
static bool dugumBaslat(const AgSecenek& a, bool kazmasin) {
  const std::string kimin = klasorKimin(yolu(a.klasor));
  if (kimin != "setup" && kimin != "asked") {
    kayit("dugum acilmadi: klasoru bu program kurmadi ve sorulmadi");
    return false;
  }
  const std::wstring cikti = yolu(a.klasor) + L"\\dugum.txt";
  HANDLE f = CreateFileW(cikti.c_str(), FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_ALWAYS, 0, nullptr),
         n = CreateFileW(L"NUL", GENERIC_READ, 0, nullptr, OPEN_EXISTING, 0, nullptr);
  std::vector<std::wstring> k{L"node", L"--data", yolu(a.klasor)};
  if (kazmasin) k.insert(k.end(), {L"--mine", L"0"});
  if (kimin != "setup") k.insert(k.end(), {L"--check-entry", L"1"}); // what a folder of somebody else brings does not decide where its chain begins
  PROCESS_INFORMATION pi{};
  const bool o = surecAc(jjnetKomutu(k), false, n, f, f, BELOW_NORMAL_PRIORITY_CLASS, pi);
  if (f != INVALID_HANDLE_VALUE) CloseHandle(f);
  if (n != INVALID_HANDLE_VALUE) CloseHandle(n);
  if (!o) return false;
  CloseHandle(pi.hThread);
  const bool yasiyor = WaitForSingleObject(pi.hProcess, 2500) == WAIT_TIMEOUT;
  CloseHandle(pi.hProcess);
  return yasiyor;
}
static Yanit sorSor(HWND sahip, const std::wstring& yazi, const wchar_t* baslik, const wchar_t* evet);
static void bilgi(const std::wstring& y) {
  kayit("ag secimi: %s", dar(y.substr(0, y.find(L'\n'))).c_str()); // without the path
  if (!denetim && agKlasor.empty()) sorSor(nullptr, y, D(L"Bilgi"), nullptr);
}
static std::wstring agAyar(const wchar_t* ad) {
  wchar_t t[600] = L"";
  const std::wstring y = ayarYolu();
  if (!y.empty()) GetPrivateProfileStringW(L"ag", ad, L"", t, 600, y.c_str());
  return t;
}
static bool agAyarYaz(const wchar_t* ad, const std::wstring& v) {
  const std::wstring y = ayarYolu();
  return !y.empty() && WritePrivateProfileStringW(L"ag", ad, v.c_str(), y.c_str());
}
// ---- the watched address (--izle-adres jj1...) in the settings, [izle]: kept by network, since a port can be another network's tomorrow. The key is the name of the network; "*" for the real chain, which has
// none; "#" and the hash of its rules for another chain without a name. An address that was given for a port stands under "kapi <port>" until the node there has said which network it is.
// There "-" means that nothing is watched any more, and "?" before the address that one which is there already goes before it
static std::mutex izleKilit; // izleAgi, izleAdres, and what was counted for it
static std::string izleAgi;  // the key of the network that is listened to; empty: not known yet
static std::atomic<bool> izleBak{true}, agKaydet{false}; // izleBak: the settings have something new · agKaydet: the network was given with --ag: once it answers it is the one chosen last
static std::wstring izleBekler(int kapi) { return L"kapi " + std::to_wstring(kapi); }
static std::wstring izleOku(const std::wstring& ad) {
  wchar_t t[100] = L"";
  const std::wstring y = ayarYolu();
  if (!y.empty()) GetPrivateProfileStringW(L"izle", ad.c_str(), L"", t, 100, y.c_str());
  return t;
}
static bool izleYaz(const std::wstring& ad, const std::wstring& v) {
  const std::wstring y = ayarYolu();
  return !y.empty() && WritePrivateProfileStringW(L"izle", ad.c_str(), v.empty() ? nullptr : v.c_str(), y.c_str());
}
static std::string izleSade(const std::wstring& a) { return kucukYaz(dar(a)); } // as it is checked, written down and used: a QR code gives it in capitals
static void izleVer(int kapi, const std::wstring& yazilan) { // given on the command line; empty: watch nothing any more
  const std::string a = izleSade(yazilan);
  if (!a.empty() && !jj1Dogru(a)) bilgi(D(L"--izle-adres ile verilen yazı bir JJ adresi değil. İzlenen adres değişmedi."));
  else if (!izleYaz(izleBekler(kapi), a.empty() ? L"-" : genis(a))) bilgi(D(L"İzlenen adres kaydedilemedi; değişiklik olmadı."));
  izleBak = true;
}
// The picture was opened with a folder and its user said no: the setup, as if the folder were not there. jjnet asks in the browser and opens the picture again with the new node
static void kurulumAc() {
#ifdef JJ_IN_JJNET
  std::wstring k = jjnetKomutu({L"picture", L"--setup"}).satir();
  if (tekKopya) {
    ReleaseMutex(tekKopya);
    CloseHandle(tekKopya);
    tekKopya = nullptr;
  }
  STARTUPINFOW si{};
  si.cb = sizeof si;
  PROCESS_INFORMATION pi{};
  kayit("klasor istenmedi: kurulum aciliyor");
  if (!CreateProcessW(nullptr, &k[0], nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) return;
  CloseHandle(pi.hThread);
  CloseHandle(pi.hProcess);
  if (ana && !denetim) DestroyWindow(ana);
#endif
}
static bool agGeciyor = false; // the network is being changed: the window in which it was chosen cannot be left as if that were called off
static void agGec(const AgSecenek& a) {
  if (a.kapi == agKapi && a.acik) return;
  struct Bit {
    const bool once = agGeciyor;
    ~Bit() { agGeciyor = once; }
  } bit;
  agGeciyor = true;
  kapanKur = false;
  if (isDurdurur(&a)) return;
  if (!a.acik) {
    if (klasorIzni(yolu(a.klasor)) != Yanit::evet) return;
    if (isDurdurur(&a)) return; // it began while that question stood there
  }
  if (takasDurdurur(&a)) return;
#ifdef JJ_DENETIM
  if (denemeKendi) return; // it starts no other program: that one would write its own results over these
#endif
  const std::wstring benim = baslattigim();
  std::wstring birakilan;
  AgSecenek eski{};
  {
    std::lock_guard<std::mutex> k(agListeKilit);
    for (const AgSecenek& x : agListe)
      if (x.kapi == agKapi && x.acik) {
        birakilan = yolu(x.klasor);
        eski = x;
      }
  }
  bool durdu = false;
  auto olmadi = [&](std::wstring neden) { // the network stays: its node, which was stopped for the change, runs again. A locked swap needs it
    if (durdu) {
      const bool kazan = !baskaKazan().empty();
      bool acildi = false;
      arkada([&] { acildi = dugumBaslat(eski, kazan); });
      if (!acildi) neden += D(L"\n\nDİKKAT: Şimdiki ağın düğümü durdu ve yeniden açılamadı. Süren bir takasın varsa o düğüm olmadan ilerlemez: resmi kapatıp yeniden aç.");
      agAyarYaz(L"baslattigim", birakilan); // if it does not run, the next start of the picture tries it again
      kayit("ag secimi: eski dugum yeniden acildi: %d", (int)acildi);
    }
    bilgi(neden);
  };
  if (!birakilan.empty() && birakilan == benim) { // this picture had started the node it leaves: that one stops first
    std::string c;
    DWORD kod = 0;
    arkada([&] {
      c = calistirIs(jjnetKomutu({L"stop", L"--data", birakilan, L"--port", std::to_wstring(agKapi)}), "", kod);
    });
    if (kod) {
      kayit("ag secimi: dugum durmadi: %s", kendiSozu(c).c_str());
      bilgi(D(L"Şimdiki ağın düğümü durdurulamadı, ağ değişmedi."));
      return;
    }
    agAyarYaz(L"baslattigim", L"");
    durdu = true;
  }
  if (!a.acik) {
    const bool kazan = !baskaKazan().empty();
    bool oldu = false;
    arkada([&] { oldu = dugumBaslat(a, kazan); });
    if (!oldu) {
      olmadi(D(L"Bu ağın düğümü açılamadı, ağ değişmedi. Nedeni düğümün kaydında yazıyor:\n") + genis(a.klasor, 260) + L"\\dugum.txt");
      return;
    }
  }
  std::vector<std::wstring> l = resimKomutu();
  int n = 0;
  LPWSTR* v = argumanlar(n);
#ifdef JJ_DENETIM
  for (int i = 1; i + 1 < n; i++)
    if (!wcscmp(v[i], L"--gec-dene")) {
      static wchar_t bos[] = L"0";
      v[i + 1] = bos;
    } // passed on once
#endif
  for (int i = 1; i < n; i++) {
    if (!wcscmp(v[i], L"--ag") || !wcscmp(v[i], L"--izle-adres")) { // the watched address stays with its network (izleAyar)
      i++;
      continue;
    }
    l.push_back(v[i]);
  }
  l.insert(l.end(), {L"--ag", std::to_wstring(a.kapi)});
  std::wstring k = Komut(l).satir();
  if (tekKopya) {
    ReleaseMutex(tekKopya);
    CloseHandle(tekKopya);
    tekKopya = nullptr;
  }
  STARTUPINFOW si{};
  si.cb = sizeof si;
  PROCESS_INFORMATION pi{};
  kayit("ag secimi: kapi %d", a.kapi);
  if (CreateProcessW(nullptr, &k[0], nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) {
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    if (!a.acik) agAyarYaz(L"baslattigim", yolu(a.klasor));
    agAyarYaz(L"kapi", std::to_wstring(a.kapi));
    takasKapat(); // only now: until here the change could still fail, and the desk with its swap is there
    if (ana) DestroyWindow(ana);
    return;
  }
  tekKopya = CreateMutexW(nullptr, TRUE, tekKilit.c_str());
  olmadi(D(L"Resim o ağ için yeniden açılamadı, ağ değişmedi."));
}
// ---- watched address (--izle-adres jj1...): the wallet another computer mines for. Blocks are counted back once, after that only new ones are read. Reads only; asks for no key.
struct IzleBlok {
  std::string ozet, kazan;
  long long zaman;
};
static std::map<int, IzleBlok> izleZincir;
static int izleSayi = -1, izleBugun = 0;
static long long izleBakiye = 0;
static std::string jj1Hex(const std::string& a) {
  static const std::string H = "qpzry9x8gf2tvdw0s3jn54khce6mua7l", X = "0123456789abcdef";
  if (!jj1Dogru(a)) return "";
  std::string o = "302a300506032b6570032100";
  uint32_t t = 0;
  int b = 0;
  for (size_t i = 4; i < 56; i++) {
    t = t << 5 | (uint32_t)H.find(a[i]);
    b += 5;
    if (b >= 8) {
      b -= 8;
      const uint32_t v = t >> b & 255;
      o += X[v >> 4];
      o += X[v & 15];
    }
  }
  return o;
}
static void izleSifirla(const std::string& adres) { // izleKilit is held
  izleAdres = adres;
  izleZincir.clear();
  izleSayi = -1;
  izleBugun = 0;
  izleBakiye = 0;
  agNesil++;
}
static void agBaglandi(const std::string& ag, int asil, const std::string& kural) { // the node has said which network it is (agDongu)
  if (agKaydet.exchange(false) && !agAyarYaz(L"kapi", std::to_wstring(agKapi))) kayit("ag secimi yazilamadi");
  const std::string yer = !ag.empty() ? (agAdiGecerli(ag) ? ag : "") : asil == 1 ? "*" : asil == 0 && kural.size() == 64 && kural.find_first_not_of("0123456789abcdef") == std::string::npos ? "#" + kural : "";
  std::lock_guard<std::mutex> k(izleKilit);
  if (yer.empty() || yer == izleAgi) return;
  izleAgi = yer;
  izleSifirla("");
  izleBak = true;
}
static void izleTazele() { // the address for this network, from the settings
  std::lock_guard<std::mutex> k(izleKilit);
  if (izleAgi.empty() || !izleBak.exchange(false)) return;
  const std::wstring yer = genis(izleAgi), bekler = izleBekler(agKapi);
  std::wstring yeni = izleOku(bekler), var = izleOku(yer);
  if (!yeni.empty()) {
    if (yeni[0] == L'?') yeni = var.empty() ? yeni.substr(1) : var;
    if (yeni == L"-") yeni.clear();
    if (yeni == var || izleYaz(yer, yeni)) izleYaz(bekler, L"");
    var = yeni;
    gunluk("izlenen adres: %s", var.empty() ? "yok" : "var");
  }
  std::string a = dar(var);
  if (!jj1Dogru(a)) a.clear();
  if (a != izleAdres) izleSifirla(a);
}
static void izleYeniden() { // another start of the program has written an address into the settings
  izleBak = true;
  izleTazele();
}
static bool izleniyor() {
  std::lock_guard<std::mutex> k(izleKilit);
  return !izleAdres.empty();
}
static void izleBirak() { // the row in the menu
  bool oldu;
  {
    std::lock_guard<std::mutex> k(izleKilit);
    if (izleAdres.empty()) return;
    oldu = izleYaz(genis(izleAgi), L"");
    if (oldu) izleSifirla("");
  }
  if (!oldu) return bilgi(D(L"İzlenen adres kaydedilemedi; değişiklik olmadı."));
  kayit("oteki bilgisayar artik izlenmiyor");
}
static std::string izlenen() { // whose blocks they are; empty: nobody's, or this node's own, which its own list shows
  std::string ben, kim;
  {
    std::lock_guard<std::mutex> k(agKilit);
    ben = agOdul;
  }
  {
    std::lock_guard<std::mutex> k(izleKilit);
    kim = jj1Hex(izleAdres);
  }
  return kim == ben ? "" : kim;
}
static void izleDongu() {
  for (; calisiyor; Sleep(3000)) {
    izleTazele();
    std::string kim;
    {
      std::lock_guard<std::mutex> k(izleKilit);
      kim = jj1Hex(izleAdres);
    }
    if (kim.empty() || !agVar) continue;
    const std::string d = agIstek(L"GET", L"/status", "");
    if (d.empty() || d[0] != '{') continue;
    std::string oz = jsonCoz(jsonAlan(d, 0, "tepe"));
    const std::string bk = jsonAlan(d, 0, "bakiye");
    const long long bakiye = bk.empty() || bk[0] != '{' ? 0 : jsonTam(jsonAlan(bk, 0, kim.c_str()));
    std::map<int, IzleBlok> yeni;
    bool tamam = false;
    int en = -1, ust = 0;
    while (calisiyor && yeni.size() < 200000 && oz.size() == 64 && oz.find_first_not_of("0123456789abcdef") == std::string::npos) {
      const std::string c = agIstek(L"GET", L"/block/" + yolu(ham(oz)), "");
      if (c.empty() || c[0] != '{') {
        tamam = false;
        break;
      }
      const int y = jsonAdet(jsonAlan(c, 0, "yukseklik"));
      if (ust && y >= ust) break; // every block before is lower: an answer that goes round in a circle ends here
      ust = y;
      if (y <= 0) {
        tamam = true;
        break;
      }
      if (en < 0) en = y;
      {
        std::lock_guard<std::mutex> k(izleKilit);
        auto e = izleZincir.find(y);
        if (e != izleZincir.end() && e->second.ozet == oz) {
          tamam = true;
          break;
        }
      }
      yeni[y] = {oz, jsonCoz(jsonAlan(c, 0, "kazan")), jsonTam(jsonAlan(c, 0, "zaman"))};
      const std::string once = jsonCoz(jsonAlan(c, 0, "onceki"));
      if (y == 1 || once.empty()) {
        tamam = true;
        break;
      }
      oz = once;
    }
    if (!tamam) continue;
    SYSTEMTIME st;
    GetLocalTime(&st);
    st.wHour = st.wMinute = st.wSecond = st.wMilliseconds = 0;
    FILETIME ye, ut;
    SystemTimeToFileTime(&st, &ye);
    LocalFileTimeToFileTime(&ye, &ut);
    const long long gun = ((((long long)ut.dwHighDateTime << 32) | ut.dwLowDateTime) - 116444736000000000LL) / 10000;
    std::lock_guard<std::mutex> k(izleKilit);
    if (kim != jj1Hex(izleAdres)) continue; // another one, or none, since the blocks were asked for
    for (auto& x : yeni) izleZincir[x.first] = x.second;
    if (en >= 0) izleZincir.erase(izleZincir.upper_bound(en), izleZincir.end());
    int n = 0, g = 0;
    for (auto& x : izleZincir)
      if (x.second.kazan == kim) {
        n++;
        if (x.second.zaman >= gun) g++;
      }
    if (n != izleSayi || g != izleBugun || bakiye != izleBakiye) {
      izleSayi = n;
      izleBugun = g;
      izleBakiye = bakiye;
      agNesil++;
      gunluk("obur bilgisayar: %d blok, bugun %d, cuzdani %.2f JJ", n, g, bakiye / 1e8);
    }
  }
}
static std::wstring izleOzet() {
  if (izlenen().empty()) return L"";
  const long long arz = agArz;
  const int boy = agBoy;
  const long long odul =
      boy > 0 && arz % boy == 0 ? arz / boy : 0; // if every block made the same amount that is the block reward; otherwise no reward is shown
  std::lock_guard<std::mutex> k(izleKilit);
  return izleSayi <= 0 ? L""
                       : D(L"Öbür bilgisayar bugüne kadar ") + std::to_wstring(izleSayi) + D(L" blok buldu") +
                             (odul ? D(L", ödülü ") + jjYaz(odul * izleSayi) : L"") + D(L". Bugün ") + std::to_wstring(izleBugun) +
                             D(L" blok. Cüzdanında şimdi ") + jjYaz(izleBakiye) + D(L" var.");
}
static std::vector<OdaSatir> kazmaSakla;
static std::wstring kazmaOzet, kazmaMetin; // kazmaSakla: the list of accounts to put back when the tab is left
static std::string kazmaCevap; // agKilit: the last blocks as the node says them (/live), read once a second by the loop of the network while the tab is open
static void kazmaOku() {
  const std::string l = agIstek(L"GET", L"/live", "");
  std::string y;
  if (!l.empty() && l[0] == '{')
    for (const char* a : {"blocks", "mined", "earned"})
      if (std::string v = jsonAlan(l, 0, a); !v.empty()) {
        if (v[0] == '[') { // the last hundred, and no more of each than the list needs
          const std::vector<std::string> b = jsonDizi(v);
          v = "[";
          for (size_t i = 0; i < b.size() && i < 100; i++)
            if (b[i].size() < 2000) v += (v.size() > 1 ? "," : "") + b[i];
          v += "]";
        } else if (!tamMi(v)) continue;
        y += (y.empty() ? "{\"" : ",\"") + std::string(a) + "\":" + v;
      }
  y = y.empty() ? "-" : y + "}";
  std::lock_guard<std::mutex> k(agKilit);
  if (y == kazmaCevap) return;
  kazmaCevap = y;
  agNesil++; // the list is drawn again
}
static std::wstring saatDakika(long long ms) {
  const time_t z = (time_t)(ms / 1000);
  tm t{};
  if (ms <= 0 || localtime_s(&t, &z)) return L"";
  wchar_t s[16];
  swprintf(s, 16, L"%02d:%02d", t.tm_hour, t.tm_min);
  return s;
}
// the last blocks, newest on top; those for this wallet are bright. Asks nothing of the node itself: this runs in the thread of the windows
static bool kazmaBak() {
  if (const std::string kim = izlenen(); !kim.empty() && agVar) { // a computer is being watched: whose block it is stands there
    std::string ben;
    {
      std::lock_guard<std::mutex> k(agKilit);
      ben = agOdul;
    }
    const std::wstring oz = izleOzet();
    std::lock_guard<std::mutex> k(izleKilit);
    if (izleSayi >= 0) {
      odaListeSil();
      odaListeBas = 0;
      odaAcikSatir = -1;
      int n = 0;
      for (auto x = izleZincir.rbegin(); x != izleZincir.rend() && n < 11; ++x, ++n) {
        const std::wstring sa = saatDakika(x->second.zaman);
        const bool o = x->second.kazan == kim, b = x->second.kazan == ben;
        odaSatirlar.push_back({D(L"Blok ") + std::to_wstring(x->first), sa,
                               o   ? D(L"öbür bilgisayar")
                               : b ? D(L"bu bilgisayar")
                                   : D(L"başkası buldu"),
                               0.f, !o && !b});
      }
      if (ozCikti) ShowWindow(ozCikti, SW_HIDE);
      kazmaOzet = oz;
      return true;
    }
  }
  std::string l;
  {
    std::lock_guard<std::mutex> k(agKilit);
    l = kazmaCevap;
  }
  kazmaOzet.clear();
  const std::string bl = l.empty() || l[0] != '{' ? "" : jsonAlan(l, 0, "blocks");
  if (bl.empty() || bl[0] != '[') {
    odaListeSil();
    if (ozCikti) {
      SetWindowTextW(ozCikti, !agVar ? D(L"Düğüme ulaşılamıyor.") : l.empty() ? D(L"Okunuyor…") : D(L"Son bloklar bu düğümden okunamıyor."));
      ShowWindow(ozCikti, SW_SHOWNA);
    }
    return false;
  }
  odaListeSil();
  odaListeBas = 0;
  odaAcikSatir = -1;
  for (const std::string& x : jsonDizi(bl)) {
    if (odaSatirlar.size() >= 100 || x[0] != '{') break;
    const std::string h = jsonAlan(x, 0, "height"), p = jsonAlan(x, 0, "paid");
    if (h.empty() || !isdigit((unsigned char)h[0])) continue;
    const bool benim = !p.empty() && p != "null";
    odaSatirlar.push_back({D(L"Blok ") + std::to_wstring(jsonTam(h)), saatDakika(jsonTam(jsonAlan(x, 0, "time"))),
                           benim ? L"+" + jjYaz(jsonTam(p)) : D(L"başkası buldu"), 0.f, !benim});
  }
  if (ozCikti) {
    SetWindowTextW(ozCikti, odaSatirlar.empty() ? D(L"Henüz blok yok.") : L"");
    ShowWindow(ozCikti, odaSatirlar.empty() ? SW_SHOWNA : SW_HIDE);
  }
  const long long n = jsonTam(jsonAlan(l, 0, "mined")), k = jsonTam(jsonAlan(l, 0, "earned"));
  kazmaOzet =
      n ? D(L"Bu düğüm bugüne kadar ") + std::to_wstring(n) + D(L" blok buldu, ") + jjYaz(k) + D(L" kazandı.") : D(L"Bu düğüm henüz blok bulmadı.");
  return true;
}
// This room was kept although another one was asked for: said above the tabs, where nothing else stands, until the room is left
static int odaBaska = 0;        // the rooms of the notices that were clicked, one bit for each
static int odaSecilen = -1;     // the room that was chosen while a text stood here: chosen again, it opens
static bool odaAnaKutu = false; // the message or mail that was clicked is in the box of the first account, and here another one is chosen
static std::wstring odaBaskaYazi() {
  std::wstring y;
  auto ekle = [&](const std::wstring& s) { y += (y.empty() ? L"" : L"\n") + s; };
  if (odaSecilen >= 0) ekle(yerKoy(D(L"Buradan çıkarsan yazdıkların silinir. Yine de {1} odasına geçmek için onu bir daha seç."), OZELLIK[odaSecilen].baslik)); // first: it is the one that must not be cut
  std::wstring odalar;
  for (int r = 0; r < 4; r++)
    if (odaBaska & (1 << r)) odalar += (odalar.empty() ? L"" : L", ") + std::wstring(OZELLIK[r].baslik);
  if (!odalar.empty()) ekle(yerKoy(D(L"Yeni bir şey var: {1} odası."), odalar));
  if (odaAnaKutu) ekle(D(L"Yeni gelen, ana hesabının kutusunda (hesap 0)."));
  return y;
}
// The first field that is still empty, by its name; nothing: a press of the main button does what it says
static std::wstring odaEksikYazi, odaUzunYazi;
static std::wstring mesajUzunSozu(); // the room of messages: conversation.h
static bool konusmaAcik();
static bool konusmaAdresi();
static float mesajUyariCiz(Gdiplus::Graphics& g, float y, bool ciz);
static int odaListeUst();
static void formGec(const std::wstring& yeni, const std::wstring& ad);
static void formDon(bool kutu);
static void formSil();
static bool formYazili(int hesap);
static void formHesapGec();
static void mesajBosTemiz();
static void mesajSatirlari();
static void mesajKutuGoster(const std::wstring& yazi);
static void konusmaCiz(Gdiplus::Graphics& g);
static void konusmaAc(int i);
static void konusmaKapat();
static void konusmaTikla(POINT p);
static int konusmaBul(POINT p);
static void konusmaTeker(int delta);
static void mesajListeKur(const std::string& c, const KasaYeri& yer);
static void mesajSil();
static bool oturumda(); // the messages that stay open: talk.h
static std::wstring oturumYazi();
static void oturumKapat();
static void oturumBurada();
static void oturumDokundu(HWND alan);
static void oturumYenile(bool yeniye);
static void oturumOdada();
static bool oturumOkuyor();
static void oturumOdadanCik();
static bool oturumOkunacak();
static int oturumBosDakika();
static RECT odaKapatYeri{0, 0, 0, 0}; // "Şimdi kapat"
static bool odaAcikForm = false;      // a sentence stands where the password would be
#ifdef JJ_DENETIM
static std::string mesajDurumu();
#endif
static bool odaOnde();
static bool isimSayfada() { return isimSayfa.hal && isimSekmesi(ozRenk, odaSekme); } // the purchase stands there and not the form
static std::wstring odaEksikBul() {
  if (isimSayfada()) return L"";
  const Ozellik& o = OZELLIK[ozRenk];
  const std::string komut = o.komut[odaSekme] ? o.komut[odaSekme] : "";
  if (komut.empty() || kazmaSekmesi(o.komut[odaSekme])) return L"";
  if (komut == "#ac") return kasaYok() && alanOku(ozAlan[0]).empty() ? D(L"Cüzdan") : L""; // the name may be left out: then it is the site of the wallet
  if (ozRenk == 1 && !odaSekme && odaForm == FORM_YOK) return cevapYokSozu();
  if (kasaYok()) return ozRenk ? D(L"Cüzdan") : L"";                                 // in the wallet's own room the button makes one
  if (komut == "name-register" && isimDolu()) return isimSuruyorSozu();             // no second one
  if (odaIste_()) return L"";                                                       // the work has what it needs
  for (const char* a = o.alanlar[odaSekme]; a && *a; a++)
    if (ozAlan[*a - '0'] && alanOku(ozAlan[*a - '0']).empty()) {
      const std::wstring ad = odaAlanEtiketi(*a - '0');
      return ad.substr(0, ad.find(L" ("));
    }
  if (!o.parola[odaSekme] || !ozParola || GetWindowTextLengthW(ozParola) || oturumda()) return L"";
  if ((komut == "msg-send" || komut == "mail-send") && kucukYaz(alanOku(ozAlan[0])).rfind("jj1", 0) && !kimeBagTutar(kucukYaz(alanOku(ozAlan[0])), parolaYer))
    return L""; // to a name: the first press shows the address, and the password is asked for after that (kimeBagla)
  return D(L"Kasa parolası");
}
static KasaYeri odaListeYer; // the list on the left was read there
// The name that is typed into the form, while that form is open: what an earlier purchase of it means for the button and for the note beside it
static std::string isimFormu() {
  const char* k = OZELLIK[ozRenk].komut[odaSekme];
  const std::string ad = k && !strcmp(k, "name-register") && ozAlan[0] && !kasaYok() && !isimSayfa.hal ? isimSade(alanOku(ozAlan[0])) : "";
  return isimMi(ad) ? ad : "";
}
static bool yarimSurer(const std::string& ad, const KasaYeri& yer) { return yarimHal(isimSade(ad), yer) == YI_SURER; }
static std::wstring isimNotu() { // the price comes from the length; no node is asked
  const std::string ad = isimFormu();
  if (ad.empty()) {
    const char* k = OZELLIK[ozRenk].komut[odaSekme];
    return k && !strcmp(k, "name-register") && ozAlan[0] && !kasaYok() && !isimSayfa.hal && !alanOku(ozAlan[0]).empty() ? D(L"İsimde yalnız küçük harf, rakam ve tire olur; tire başta ve sonda olmaz. En çok 32 karakter.") : L"";
  }
  bool geri = false;
  const int hal = yarimHal(ad, parolaYer, &geri);
  if (hal == YI_SURER) {
    int kalan = -1;
    for (const YarimIsim& y : yarimListe(parolaYer))
      if (y.ad == ad && y.hesap == parolaYer.hesap && yarimNe(y) == YI_SURER) kalan = y.kalan;
    const std::wstring soz = geri ? D(L"Bu ismi başkası aldı. Depozitonu geri getirir; yeni para çıkmaz.") : D(L"Yarım kalan alımı bitirir; yeni depozito kilitlenmez.");
    return kalan < 0 ? soz : soz + L" " + yerKoy(D(L"Kalan süre: {1} blok; geçerse depozito yanar."), std::to_wstring(kalan));
  }
  const std::wstring bedel = genis(miktarYaz(isimBedeli(ad.size()), ondalik()));
  if (const std::string s = isimSatiri(odaIsimListe, ad); !s.empty() && ayniKasa(odaListeYer, parolaYer)) {
    const size_t a = s.find("(account ");
    const int h = a == std::string::npos ? parolaYer.hesap : atoi(s.c_str() + a + 9);
    return h == parolaYer.hesap ? yerKoy(D(L"Bu isim senin. Bir yıl uzatmak {1} JJ."), bedel) : yerKoy(D(L"Bu isim zaten senin: {1}. Uzatmak için o hesabı seç."), hesapSoz(h));
  }
  if (hal == YI_BEKLER) return D(L"Bu ismin kaydı gönderildi; ağın yazması bekleniyor.");
  if (hal == YI_BASKASI) return D(L"Bu ismi başkası aldı. İkinci adımın gönderildi.");
  if (hal == YI_ALIYOR) return D(L"Bu cüzdan bu ismi şu an başka bir pencerede alıyor; bitmesini bekle.");
  int h = 0;
  if (const int baska = yarimBaska(ad, parolaYer, h); baska != YI_YOK)
    return yerKoy(baska == YI_BEKLER || baska == YI_ALIYOR ? D(L"Bu ismi {1} zaten alıyor; bitmesini bekle.") : D(L"Bu ismi {1} almaya başladı. O alımı sürdürmek için o hesabı seç."), hesapSoz(h));
  return yerKoy(D(L"Bir yılı {1} JJ. Boşta olup olmadığı ancak alınca belli olur."), bedel);
}
static bool odaNedenVar() { return !odaParolaSoz.empty() && odaParolaAcik && ozParola && !GetWindowTextLengthW(ozParola) && !odaIste_(); } // why it was emptied: said before anything else that is missing
static bool kazmaKasasiz() { return agVar && agMaden == 0 && kasaYok(); } // the button of the mining tab makes a wallet first
static bool odaSik = false; // the form stands closer together (odaYerlesim)
struct AcikSoz { // the sentence in place of the password, and where it stands
  std::wstring y;
  Gdiplus::RectF yer;
  bool sigar = false;
};
static Gdiplus::RectF odaParolaAlti() { // the line below the password: at least as high as its letters, which do not get smaller with the screen
  return Gdiplus::RectF((float)odaParolaYeri.left - ow(3), (float)(odaParolaYeri.bottom + ow(15)), (float)(penW - ow(154) - odaParolaYeri.left + ow(6)), std::max((float)ow(30), oyazi(14) * 1.4f));
}
// The rows of a list. The letters do not get smaller with the screen, so a line is at least as high as they are and what stands below it moves down
struct SatirOlcu {
  int bas = 0, basB = 0; // the first line of a person or a mail: the name, and the time beside it
  int konu = 0, konuB = 0, metin = 0, metinB = 0, boy = 0; // from the top of the row: the subject (of a transaction the amount) · the last line
};
static int satirBoyu(float harf, float yer) { return std::max(ow(yer), (int)ceilf(oyazi(harf) * 1.4f)); }
static SatirOlcu odaSatirOlcu(int tur) {
  SatirOlcu o;
  o.boy = ow(tur == 0 ? 62.f : tur == 3 ? 82.f : tur == 1 ? 104.f : 118.f);
  o.bas = ow(8), o.basB = satirBoyu(13, 34);
  const int ikinci = std::max(ow(44), o.bas + o.basB);
  if (tur == 1) {
    o.metin = ikinci, o.metinB = ow(52);
    o.boy += ikinci - ow(44);
  }
  if (tur == 2) {
    o.konu = ikinci, o.konuB = satirBoyu(17, 24);
    o.metin = o.konu + std::max(ow(26), o.konuB + ow(2)), o.metinB = satirBoyu(15, 27);
    o.boy = std::max(o.boy, o.metin + o.metinB + ow(20));
  }
  if (tur == 3) {
    o.konu = ow(14), o.konuB = satirBoyu(17, 30);
    o.metin = std::max(ow(48), o.konu + o.konuB), o.metinB = satirBoyu(13, 28);
    o.boy = std::max(o.boy, o.metin + o.metinB + ow(5));
  }
  return o;
}
struct CikisOlcu {
  int tus = 0, en = 0;
};
static CikisOlcu odaCikisOlcu(Gdiplus::Graphics& g) { // the way out: the key, and the whole button
  Gdiplus::FontFamily aile(L"Segoe UI");
  Gdiplus::Font f(&aile, (float)oyazi(15), Gdiplus::FontStyleRegular, Gdiplus::UnitPixel), fk(&aile, (float)odaTusYazi(), Gdiplus::FontStyleRegular, Gdiplus::UnitPixel);
  Gdiplus::RectF a, b;
  g.MeasureString(L"Esc", -1, &fk, Gdiplus::PointF(0, 0), &a);
  g.MeasureString(D(L"Dışarı çık"), -1, &f, Gdiplus::PointF(0, 0), &b);
  CikisOlcu c;
  c.tus = std::max(ow(42), (int)ceilf(a.Width) + ow(6));
  c.en = std::max(ow(180), (int)ceilf(b.Width) + ow(12) + c.tus);
  return c;
}
struct CikisYeri {
  Gdiplus::RectF yazi, tus;
};
static CikisYeri odaCikisYeri(Gdiplus::Graphics& g, int en, int yuk) { // where the words and the key stand in a button of this size
  const int tus = odaCikisOlcu(g).tus;
  return {Gdiplus::RectF(0, 0, (float)(en - tus - ow(12)), (float)yuk), Gdiplus::RectF((float)(en - tus - 2), yuk / 2.f - ow(12), (float)tus, (float)ow(24))};
}
static AcikSoz odaAcikSozu(Gdiplus::Graphics& g, const Gdiplus::Font& f) { // as much of it as there is room for, between the field above and the line with the place
  const std::wstring a = D(L"Mesajlar açık, parola gerekmiyor."), odeme = std::wstring(L" ") + D(L"Bu anahtarla ödeme yapılamaz."), bos = oturumBosDakika() ? L" " + yerKoy(D(L"{1} dakika kullanılmazsa kapanır."), std::to_wstring(oturumBosDakika())) : L"";
  const float ust = odaParolaYeri.top - oyazi(12) * 1.33f - ow(odaSik ? 9.f : 12.f), alt = (float)(odaParolaYeri.bottom + ow(11)), gen = (float)(odaParolaYeri.right - odaParolaYeri.left + ow(6));
  AcikSoz s;
  for (const std::wstring& y : {a + odeme + bos, a + bos, a}) {
    Gdiplus::RectF o;
    g.MeasureString(y.c_str(), -1, &f, Gdiplus::RectF(0, 0, gen, 5000), &o);
    s = {y, Gdiplus::RectF((float)odaParolaYeri.left - ow(3), std::max(ust, std::min((float)(odaParolaYeri.top + ow(6)), alt - o.Height)), gen, o.Height + 1), o.Height <= alt - ust};
    if (s.sigar) break;
  }
  return s;
}
static Gdiplus::RectF odaAltYer() { // below the button: what became of the work, or the address of the recipient to be compared
  const int sag = penW - ow(154), y = odaAnaYeri.bottom + ow(odaSik ? 14.f : 28.f);
  return Gdiplus::RectF((float)(sag - ow(894)), (float)y, (float)ow(894), (float)(penH - ow(76) - y));
}
static const Gdiplus::Color GIRDI_KOYU(150, 14, 7, 30), GIRDI_KENAR(150, 255, 255, 255), ODA_HATA(255, 255, 214, 214);
static void girdiKutusu(Gdiplus::Graphics& g, const Gdiplus::RectF& r, float kose) { // a dark box with an edge: here something can be typed. The same one in every window
  Gdiplus::GraphicsPath yol;
  yuvarlak(yol, r, kose);
  Gdiplus::SolidBrush koyu(GIRDI_KOYU);
  g.FillPath(&koyu, &yol);
  Gdiplus::Pen kenar(GIRDI_KENAR, 1.f);
  g.DrawPath(&kenar, &yol);
}
static RECT odaHataYeri{0, 0, 0, 0}; // the ground of an error below the button
struct IsimAdim {
  const wchar_t *simdi, *sonra; // while it is at work, or still to come · when it is done
  std::wstring alt;
};
static std::vector<IsimAdim> isimAdimlari(const IsimYol& yol) {
  std::vector<IsimAdim> l;
  if (!yol.tek) {
    l.push_back({D(L"Ön kayıt hazırlanıyor"), D(L"Ön kayıt gönderildi"), L""});
    l.push_back({D(L"Ağ ön kaydı bekletiyor"), D(L"Ağ ön kaydı bekletti"),
                 yol.adim == 1 ? std::wstring(D(L"Bir bloğa girmesi bekleniyor")) : !yol.blokEn ? yerKoy(D(L"Kalan blok: {1}. İsmin bu sırada gizli"), std::to_wstring(yol.kalan)) : yerKoy(D(L"{1} / {2} blok geçti, ismin bu sırada gizli"), std::to_wstring(yol.blok), std::to_wstring(yol.blokEn))});
    l.push_back({D(L"İsim ağa açıklanıyor"), D(L"İsim ağa açıklandı"), L""});
  }
  l.push_back({yol.uzar ? D(L"Ağ ismin süresini uzatıyor") : D(L"Ağ ismi sana yazıyor"), L"", yol.adim >= 4 ? D(L"Bir sonraki blokta görünür") : L""});
  if (yol.bekler) l[std::min(isimSirasi(yol), (int)l.size() - 1)].alt = yol.bekler == 1 ? D(L"Düğüm cevap vermedi; yeniden soruluyor") : D(L"Düğüm açılıyor; hazır olması bekleniyor");
  return l;
}
// The purchase of a name, in the place of its form. While it goes on: its steps, each as far as the wallet program or the node has said it. When it has ended: the name, and below the button what became of it
static void isimSayfaCiz(Gdiplus::Graphics& g, int sx, int sag, const Gdiplus::SolidBrush& beyaz, const Gdiplus::SolidBrush& soluk) {
  const IsimYol yol = isimYolu();
  const bool surer = isimSayfa.hal == 1;
  Gdiplus::FontFamily aile(L"Segoe UI"), hafif(L"Segoe UI Light");
  Gdiplus::Font fNot(&aile, (float)oyazi(14), Gdiplus::FontStyleRegular, Gdiplus::UnitPixel), fAdim(&aile, (float)oyazi(19), Gdiplus::FontStyleRegular, Gdiplus::UnitPixel),
      fSimdi(&aile, (float)oyazi(19), Gdiplus::FontStyleBold, Gdiplus::UnitPixel);
  Gdiplus::StringFormat tek;
  tek.SetFormatFlags(Gdiplus::StringFormatFlagsNoWrap);
  float y = (float)(odaSekmeAlt + ow(34));
  const std::wstring ad = genis(isimSayfa.ad) + L".jj", bas = surer ? yerKoy(D(L"{1} alınıyor"), ad) : ad;
  float boy = (float)ow(surer ? 44.f : 72.f);
  for (;; boy *= 0.9f) { // a name can have 32 letters
    Gdiplus::Font f(&hafif, boy, Gdiplus::FontStyleRegular, Gdiplus::UnitPixel);
    Gdiplus::RectF o;
    g.MeasureString(bas.c_str(), -1, &f, Gdiplus::PointF(0, 0), &o);
    if (o.Width > sag - sx && boy > 12) continue;
    yazCiz(g, bas, f, sx - boy * 0.1f, y, beyaz);
    break;
  }
  y += ow(surer ? 62.f : 102.f);
  yazCiz(g, isimSayfa.yer, fNot, Gdiplus::RectF((float)sx - ow(3), y, (float)(sag - sx + ow(6)), (float)ow(30)), tek, soluk);
  if (!surer) return;
  y += ow(50);
  const std::vector<IsimAdim> l = isimAdimlari(yol);
  const int simdi = isimSirasi(yol);
  const float d = (float)ow(18), satir = fAdim.GetHeight(&g), kucuk = fNot.GetHeight(&g);
  Gdiplus::SolidBrush renk(odaAcikTon(1)), bos(Gdiplus::Color(70, 255, 255, 255));
  for (int k = 0; k < (int)l.size(); k++) {
    const bool bitti = k < simdi, bu = k == simdi;
    const float x = (float)sx + ow(2), ic = (float)sx + ow(46), bas0 = y;
    yazCiz(g, bitti ? l[k].sonra : l[k].simdi, bu ? fSimdi : fAdim, ic, y, k > simdi ? soluk : beyaz);
    y += satir;
    if (bu && !l[k].alt.empty()) {
      yazCiz(g, l[k].alt, fNot, ic, y, soluk);
      y += kucuk;
      if (k == 1 && yol.blokEn > 0 && yol.blokEn <= 12) { // one bar for each block
        const float en = (float)ow(64), ara = (float)ow(8);
        for (int b = 0; b < yol.blokEn; b++) g.FillRectangle(b < yol.blok ? &renk : &bos, ic + ow(3) + b * (en + ara), y + ow(8), en, (float)ow(4));
        y += ow(14);
      }
    }
    y += ow(22);
    const float orta = bas0 + satir / 2;
    if (k + 1 < (int)l.size()) g.FillRectangle(bitti ? &renk : &bos, x + d / 2 - 1, orta + d / 2, 2.f, y - bas0 - d);
    if (bitti) g.FillEllipse(&renk, x, orta - d / 2, d, d);
    else if (bu) g.FillEllipse(&beyaz, x, orta - d / 2, d, d);
    else {
      Gdiplus::Pen halka(Gdiplus::Color(170, 255, 255, 255), std::max(1.f, 1.6f * penS));
      g.DrawEllipse(&halka, x, orta - d / 2, d, d);
    }
  }
}
static int isimSayfaBoyu() { // the place it takes below the tabs, with the most that can stand there: nothing jumps when a step moves on
  if (isimSayfa.hal == 2) return ow(34) + ow(102) + (int)ceilf(oyazi(14) * 1.33f) + ow(34);
  const int adim = isimYolu().tek ? 1 : 4;
  return ow(34) + ow(62) + ow(50) + adim * ((int)ceilf(oyazi(19) * 1.33f) + ow(22) + 1) + (int)ceilf(oyazi(14) * 1.33f) + ow(14);
}
static std::wstring odaNotu() { // the note beside the button: the first of these that there is
  if (isimSayfada()) return L""; // no form stands there
  if (kazmaAcik && !kazmaKasasiz()) {
    const wchar_t* k = kazmaNotu();
    return k ? k : L"";
  }
  std::wstring eksik;
  if (odaNedenVar()) eksik = odaParolaSoz;
  else if (!odaUzunYazi.empty()) eksik = odaUzunYazi; // before what is missing: while a text is typed the password always is
  else if (!odaEksikYazi.empty()) eksik = odaEksikYazi == isimSuruyorSozu() || odaEksikYazi == cevapYokSozu() ? odaEksikYazi : D(L"Eksik: ") + odaEksikYazi;
  if (const std::wstring isimN = isimNotu(); !eksik.empty() || !isimN.empty()) return eksik.empty() || isimN.empty() ? eksik + isimN : eksik + L"\n" + isimN; // and what there is to say of the name that is typed
  if (ozRenk == 0 && kasaYok()) return D(L"Bu ağda henüz cüzdanın yok. Kurmak birkaç dakika sürer.");
  if (std::wstring t = takasSekmesi(OZELLIK[ozRenk].komut[odaSekme]) ? takasNotu() : L""; !t.empty()) return t;
  const wchar_t* n = OZELLIK[ozRenk].notlar[odaSekme];
  return n ? n : L"";
}
static bool alanYazilir(int i) { return ozRenk != 1 || odaForm.empty() || (i && odaForm != FORM_YOK); } // beside a conversation the recipient is shown and not typed
static std::wstring odaAltYazi() { // below the button: result of the last job, or what is missing; in the mining tab, if there is nothing, what was earned so far
  const std::wstring y = odaDurumYazi.empty() && kazmaAcik ? kazmaOzet : odaDurumYazi;
  return isimSayfada() && isimSayfa.hal == 1 ? isimSurerYazi() + (y.empty() ? L"" : L"\n" + y) : y; // that one is only drawn: a result does not find it there
}
static void odaStatikCiz() {
  if (!odaPx || odaTemel.size() != (size_t)penW * penH) return;
  GdiFlush();
  memcpy(odaPx, odaTemel.data(), odaTemel.size() * 4);
  Gdiplus::Bitmap b(penW, penH, penW * 4, PixelFormat32bppRGB, (BYTE*)odaPx);
  Gdiplus::Graphics g(&b);
  g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
  g.SetTextRenderingHint(Gdiplus::TextRenderingHintAntiAliasGridFit);
  const Ozellik& o = OZELLIK[ozRenk];
  odaEksikYazi = odaEksikBul();
  odaUzunYazi = ozRenk == 1 && odaSekme == 0 ? mesajUzunSozu() : L"";
  std::wstring bs = o.baslik;
  size_t ay = bs.find(L" \u00B7 ");
  std::wstring renkAdi = buyukHarf(ay == std::wstring::npos ? bs : bs.substr(0, ay)), isAdi = ay == std::wstring::npos ? bs : bs.substr(ay + 3);
  if (!isAdi.empty()) isAdi = buyukHarf(isAdi.substr(0, 1)) + isAdi.substr(1);
  Gdiplus::FontFamily aile(L"Segoe UI"), hafif(L"Segoe UI Light");
  Gdiplus::StringFormat sf;
  Gdiplus::Font fEtiket(&aile, (float)oyazi(12), Gdiplus::FontStyleRegular, Gdiplus::UnitPixel),
      fRenk(&aile, (float)oyazi(13), Gdiplus::FontStyleRegular, Gdiplus::UnitPixel),
      fMetin(&aile, (float)oyazi(19), Gdiplus::FontStyleRegular, Gdiplus::UnitPixel),
      fNot(&aile, (float)oyazi(14), Gdiplus::FontStyleRegular, Gdiplus::UnitPixel);
  Gdiplus::SolidBrush beyaz(Gdiplus::Color(255, 255, 255, 255)), soluk(Gdiplus::Color(224, 255, 255, 255)), vurgu(odaAcikTon(1));
  Gdiplus::Pen cizgi(Gdiplus::Color(90, 255, 255, 255), 1.f), vCizgi(odaAcikTon(1), 1.f);
  int sol = ow(154), sag = penW - ow(154), sx = sag - ow(894);
  // upper left: name of the colour, large title, one sentence
  g.DrawLine(&vCizgi, (float)sol, (float)ow(112), (float)(sol + ow(40)), (float)ow(112));
  aralikliYaz(g, renkAdi, fRenk, (float)(sol + ow(54)), ow(112) - oyazi(13) * 0.68f, ow(34) / 10.f, soluk);
  {
    float boy = (float)ow(104);
    Gdiplus::Font f0(&hafif, boy, Gdiplus::FontStyleRegular, Gdiplus::UnitPixel);
    Gdiplus::RectF olcu;
    g.MeasureString(isAdi.c_str(), -1, &f0, Gdiplus::PointF(0, 0), &olcu);
    float sigan = (float)(sx - sol - ow(40));
    if (olcu.Width > sigan) boy *= sigan / olcu.Width;
    Gdiplus::Font fBaslik(&hafif, boy, Gdiplus::FontStyleRegular, Gdiplus::UnitPixel);
    yazCiz(g, isAdi, fBaslik, (float)(sol - ow(20)), (float)ow(126), beyaz);
  }
  yazCiz(g, o.aciklama, fMetin, Gdiplus::RectF((float)(sol - ow(4)), (float)ow(284), (float)(sx - sol - ow(60)), (float)ow(120)), sf, soluk);
  // left: the list. Accounts and names line by line (odaListeKur); output it does not know (received messages, mail) as plain text in the same place (ozCikti)
  float basligaYer = (float)(odaCiktiYeri.right - sol);
  odaKapatYeri = RECT{0, 0, 0, 0};
  if (const std::wstring acikYazi = ozRenk == 1 ? oturumYazi() : L""; !acikYazi.empty()) { // until when the messages are open, and the way to end it
    const wchar_t* kapat = D(L"Şimdi kapat");
    Gdiplus::RectF ok, oy;
    g.MeasureString(kapat, -1, &fNot, Gdiplus::PointF(0, 0), &ok);
    g.MeasureString(acikYazi.c_str(), -1, &fNot, Gdiplus::PointF(0, 0), &oy);
    const float ky = (float)(odaCiktiYeri.top - ow(12)) - ok.Height, kx = odaCiktiYeri.right - ok.Width;
    Gdiplus::SolidBrush vurguK(odaAcikTon(1));
    g.DrawString(kapat, -1, &fNot, Gdiplus::PointF(kx, ky), &vurguK);
    g.DrawString(acikYazi.c_str(), -1, &fNot, Gdiplus::PointF(kx - ow(14) - oy.Width, ky), &soluk);
    odaKapatYeri = RECT{(int)kx - ow(8), (int)ky - ow(8), odaCiktiYeri.right + ow(8), odaCiktiYeri.top - ow(8)};
    basligaYer = kx - ow(14) - oy.Width - ow(14) - sol;
  }
  aralikliYaz(g, odaListeBasligi(g, fRenk, buyukHarf(kazmaAcik ? D(L"Son bloklar") : odaListeTur == "history" ? D(L"Hareketler") : o.liste), basligaYer), fRenk, (float)sol, (float)(odaCiktiYeri.top - ow(40)), ow(34) / 10.f, soluk);
  g.DrawLine(&cizgi, (float)sol, (float)(odaCiktiYeri.top - ow(10)), (float)odaCiktiYeri.right, (float)(odaCiktiYeri.top - ow(10)));
  {
    const Gdiplus::FontStyle R = Gdiplus::FontStyleRegular;
    const Gdiplus::Unit U = Gdiplus::UnitPixel;
    Gdiplus::Font fAd(&hafif, (float)ow(27), R, U), fSag(&aile, (float)oyazi(17), R, U), fKim(&hafif, (float)ow(23), R, U),
        fKonu(&aile, (float)oyazi(17), R, U), fKonuB(&aile, (float)ow(20), R, U), fOn(&aile, (float)oyazi(15), R, U),
        fKucuk(&aile, (float)oyazi(13), R, U);
    Gdiplus::StringFormat saga, sola, ust, iki;
    saga.SetAlignment(Gdiplus::StringAlignmentFar);
    saga.SetLineAlignment(Gdiplus::StringAlignmentCenter);
    saga.SetFormatFlags(Gdiplus::StringFormatFlagsNoWrap);
    sola.SetLineAlignment(Gdiplus::StringAlignmentCenter);
    sola.SetFormatFlags(Gdiplus::StringFormatFlagsNoWrap);
    sola.SetTrimming(Gdiplus::StringTrimmingEllipsisCharacter);
    ust.SetFormatFlags(Gdiplus::StringFormatFlagsNoWrap);
    ust.SetTrimming(Gdiplus::StringTrimmingEllipsisCharacter);
    iki.SetFormatFlags(Gdiplus::StringFormatFlagsLineLimit);
    iki.SetTrimming(Gdiplus::StringTrimmingEllipsisWord);
    Gdiplus::SolidBrush onB(Gdiplus::Color(232, 255, 255, 255));
    float gen = (float)(odaCiktiYeri.right - sol);
    const int ust0 = odaListeUst(), alt = odaCiktiYeri.bottom, adet = (int)odaSatirlar.size();
    odaSatirYeri.clear();
    odaGeriYeri = odaCevapYeri = RECT{0, 0, 0, 0};
    auto boy = [&](const OdaSatir& r) { return odaSatirOlcu(r.tur).boy; };
    if (ozRenk == 1 && !konusmaAcik()) mesajUyariCiz(g, (float)odaCiktiYeri.top, true);
    if (konusmaAcik()) konusmaCiz(g);
    else if (odaAcikSatir >= 0 &&
        odaAcikSatir <
            adet) { // open record: sender, time, subject on top; the whole text below (ozCikti; its place is in odaSatirAc, with the same sums)
      const OdaSatir& r = odaSatirlar[odaAcikSatir];
      float y = (float)ust0;
      g.DrawString(r.ad.c_str(), -1, &fAd, Gdiplus::RectF((float)(sol - ow(5)), y, gen * 0.62f, (float)ow(44)), &sola, &beyaz);
      g.DrawString(r.sag.c_str(), -1, &fNot, Gdiplus::RectF(sol + gen * 0.5f, y, gen * 0.5f, (float)ow(44)), &saga, &soluk);
      y += ow(46);
      if (!r.orta.empty()) {
        g.DrawString(r.orta.c_str(), -1, &fKucuk, Gdiplus::PointF((float)sol, y), &soluk);
        y += ow(30);
      }
      if (r.uyari) {
        g.DrawString(D(L"İmza tutmuyor: bu kayıt gösterilen kişiden gelmemiş olabilir."), -1, &fOn, Gdiplus::PointF((float)sol, y), &beyaz);
        y += ow(36);
      }
      if (r.tur == 2) {
        const wchar_t* kn = r.konu.empty() ? D(L"(konusuz)") : r.konu.c_str();
        Gdiplus::RectF olcu;
        g.MeasureString(kn, -1, &fKonuB, Gdiplus::RectF(0, 0, gen, (float)ow(84)), &sf, &olcu); // the subject is written in full up to three lines
        float kh = std::clamp(olcu.Height + 2, (float)ow(28), (float)ow(84));
        g.DrawString(kn, -1, &fKonuB, Gdiplus::RectF((float)(sol - ow(2)), y, gen, kh), &iki, &beyaz);
        y += kh + ow(10);
      }
      g.DrawLine(&cizgi, (float)sol, y, (float)odaCiktiYeri.right, y);
      odaAcikMetinUst = (int)y + ow(14);
      odaAyakCiz(g, fNot, fKucuk, vurgu, soluk, !r.uyari, odaAcikTasiyor ? D(L"devamı var   \u00B7   tekerlekle kaydır") : L"", odaAcikTasiyor ? D(L"devamı var") : L""); // uyari: the signature does not say who wrote it: there is nobody to answer
    } else {
      bool sigmaz = odaListeBas > 0;
      {
        int y = ust0;
        for (int k = odaListeBas; k < adet; k++) {
          y += boy(odaSatirlar[k]);
          if (y > alt) {
            sigmaz = true;
            break;
          }
        }
      }
      int y = ust0, son = odaListeBas;
      const int sinir = sigmaz ? alt - ow(30) : alt;
      for (int k = odaListeBas; k < adet; k++) {
        const OdaSatir& r = odaSatirlar[k];
        const int sy = boy(r);
        if (y + sy > sinir && k > odaListeBas) break;
        const float fy = (float)y;
        const SatirOlcu so = odaSatirOlcu(r.tur);
        if (r.tur == 0) {
          Gdiplus::SolidBrush& ad = r.soluk ? soluk : beyaz;
          g.DrawString(r.ad.c_str(), -1, &fAd, Gdiplus::RectF((float)(sol - ow(5)), fy, gen * 0.50f, (float)sy), &sola, &ad);
          g.DrawString(r.orta.c_str(), -1, &fNot, Gdiplus::RectF(sol + gen * 0.30f, fy, gen * 0.40f, (float)sy), &saga, &soluk);
          g.DrawString(r.sag.c_str(), -1, &fSag, Gdiplus::RectF(sol + gen * 0.70f, fy, gen * 0.30f, (float)sy), &saga, &ad);
          if (r.oran > 0) g.FillRectangle(&vurgu, (float)sol, fy + sy - ow(2), gen * std::min(1.f, r.oran), (float)ow(2));
        } else if (r.tur == 3) { // account or transaction: what it is and the amount on top, details and state below
          Gdiplus::SolidBrush& ad = r.soluk ? soluk : beyaz;
          Gdiplus::StringFormat sagUst;
          sagUst.SetAlignment(Gdiplus::StringAlignmentFar);
          sagUst.SetFormatFlags(Gdiplus::StringFormatFlagsNoWrap);
          Gdiplus::RectF od(0, 0, 0, 0);
          if (!r.konu.empty()) g.MeasureString(r.konu.c_str(), -1, &fKucuk, Gdiplus::PointF(0, 0), &od);
          g.DrawString(r.ad.c_str(), -1, &fKim, Gdiplus::RectF((float)(sol - ow(4)), fy + ow(10), gen * 0.62f, (float)ow(34)), &ust, &ad);
          g.DrawString(r.sag.c_str(), -1, &fSag, Gdiplus::RectF(sol + gen * 0.55f, fy + so.konu, gen * 0.45f, (float)so.konuB), &sagUst, &ad);
          g.DrawString(r.orta.c_str(), -1, &fKucuk, Gdiplus::RectF((float)sol, fy + so.metin, gen - od.Width - ow(16), (float)so.metinB), &ust, &soluk);
          g.DrawString(r.konu.c_str(), -1, &fKucuk, Gdiplus::RectF(sol + gen * 0.3f, fy + so.metin, gen * 0.7f, (float)so.metinB), &sagUst, &soluk);
        } else { // a person or a mail: name and time on top, for mail the subject, below it the start of the (last) text
          g.DrawString(r.ad.c_str(), -1, &fKim, Gdiplus::RectF((float)(sol - ow(4)), fy + so.bas, gen * 0.58f, (float)so.basB), &ust, &beyaz);
          std::wstring zs = r.uyari && r.tur == 2 ? D(L"İMZA TUTMUYOR   \u00B7   ") + r.sag : r.sag;
          g.DrawString(zs.c_str(), -1, &fKucuk, Gdiplus::RectF(sol + gen * 0.40f, fy + so.bas, gen * 0.60f, (float)so.basB), &saga,
                       r.yeni ? &vurgu : r.uyari ? &beyaz : &soluk);
          const float yy = fy + so.metin;
          if (r.tur == 2)
            g.DrawString(r.konu.empty() ? D(L"(konusuz)") : r.konu.c_str(), -1, &fKonu, Gdiplus::RectF((float)sol, fy + so.konu, gen, (float)so.konuB), &ust,
                         &beyaz);
          std::wstring on = r.metin.substr(0, 240);
          for (wchar_t& ch : on)
            if (ch == L'\r' || ch == L'\n') ch = L' ';
          float ben = 0;
          if (r.giden || r.taslak) { // our own: said beside the text and in the colour of the room, where no text of somebody else can stand
            Gdiplus::RectF o;
            const wchar_t* kimin = r.taslak ? D(L"Taslak: ") : D(L"Sen: ");
            g.MeasureString(kimin, -1, &fOn, Gdiplus::PointF(0, 0), &o);
            g.DrawString(kimin, -1, &fOn, Gdiplus::PointF((float)sol, yy), &vurgu);
            ben = ceilf(o.Width);
          }
          g.DrawString(on.c_str(), -1, &fOn, Gdiplus::RectF((float)sol + ben, yy, gen - ben, (float)so.metinB), r.tur == 1 ? &iki : &ust,
                       &onB);
        }
        g.DrawLine(&cizgi, (float)sol, fy + sy - 1, (float)odaCiktiYeri.right, fy + sy - 1);
        odaSatirYeri.push_back({RECT{sol, y, (int)odaCiktiYeri.right, y + sy}, k});
        y += sy;
        son = k + 1;
      }
      odaListeSon = son;
      if (sigmaz) {
        wchar_t t[140];
        swprintf(t, 140, D(L"%d kayıttan %d \u2013 %d arası   \u00B7   tekerlekle kaydır"), adet, odaListeBas + 1, son);
        g.DrawString(t, -1, &fKucuk, Gdiplus::PointF((float)sol, (float)(alt - ow(22))), &soluk);
      }
    }
  }
  // at the very bottom: the present state of the network (real numbers read from the node)
  {
    wchar_t t[200];
    int b = agBoy, k = agKilitBoy, bk = agBekleyen;
    bool var = agVar;
    std::vector<AgNot> nl;
    std::string surum;
    {
      std::lock_guard<std::mutex> kl(agKilit);
      nl = agNotlar;
      surum = agSurum;
    }
    if (!var) swprintf(t, 200, agAciliyor ? D(L"Düğüm açılıyor, zincir okunuyor") : agAcilamadi ? D(L"Düğüm açılamadı") : D(L"Düğüme ulaşılamıyor"));
    else {
      std::wstring skisa, suzun;
      const bool iyi = saglik(skisa, suzun);
      std::wstring agi;
      {
        std::lock_guard<std::mutex> kl(agListeKilit);
        for (const AgSecenek& a : agListe)
          if (a.kapi == agKapi) agi = agAdi(a).substr(0, 40) + L"   \u00B7   ";
      }
      int n = swprintf(t, 200, D(L"%s%s   ·   blok %d"), agi.c_str(),
                       agUyari    ? D(L"Kazma durdu")
                       : !iyi     ? skisa.c_str()
                       : agDenemeMi() ? D(L"deneme ağı, para değeri yok")
                                  : skisa.c_str(),
                       b);
      if (k > 0) n += swprintf(t + n, 200 - n, D(L"   ·   kesinleşen %d"), k);
      if (bk > 0) n += swprintf(t + n, 200 - n, D(L"   ·   bekleyen işlem %d"), bk);
      if (!surum.empty()) swprintf(t + n, 200 - n, D(L"   ·   sürüm %s"), genis(surum, 20).c_str());
    }
    float y = (float)(penH - ow(64));
    Gdiplus::SolidBrush nokta(var ? odaAcikTon(1) : Gdiplus::Color(110, 255, 255, 255));
    g.FillEllipse(&nokta, (float)sol, y + (oyazi(14) * 1.33f - ow(8)) / 2, (float)ow(8), (float)ow(8));
    yazCiz(g, t, fNot, (float)(sol + ow(18)), y, soluk);
    odaNotYeri = RECT{
        0, 0, 0,
        0}; // on the right, only if there is something: the most important note and the way to its details (a click opens the window "Ağın durumu")
    if (!nl.empty()) {
      std::wstring kisa = nl[0].kisa, ek = nl.size() > 1 ? std::to_wstring(nl.size() - 1) + D(L" not daha  \u203A") : D(L"Ayrıntı  \u203A");
      Gdiplus::RectF o1, o2;
      g.MeasureString(kisa.c_str(), -1, &fNot, Gdiplus::PointF(0, 0), &o1);
      g.MeasureString(ek.c_str(), -1, &fNot, Gdiplus::PointF(0, 0), &o2);
      const float x = (float)(sx + ow(18)), en = (float)(sag - sx - ow(18)) - o2.Width - ow(16), gen = std::min(o1.Width + 1, en);
      Gdiplus::Pen halka(odaAcikTon(1), std::max(1.f, 1.6f * penS));
      g.DrawEllipse(&halka, (float)sx + 1, y + (oyazi(14) * 1.33f - ow(8)) / 2, (float)ow(8), (float)ow(8));
      Gdiplus::StringFormat nf;
      nf.SetFormatFlags(Gdiplus::StringFormatFlagsNoWrap);
      nf.SetTrimming(Gdiplus::StringTrimmingEllipsisCharacter);
      yazCiz(g, kisa, fNot, Gdiplus::RectF(x, y, gen, o1.Height + 2), nf, beyaz);
      yazCiz(g, ek, fNot, x + gen + ow(14), y, vurgu);
      odaNotYeri = RECT{sx, (LONG)y - ow(8), (LONG)(x + gen + ow(14) + o2.Width), (LONG)(y + o1.Height) + ow(8)};
    }
  }
  // right: the tab line and the light of the chosen tab
  g.DrawLine(&cizgi, (float)sx, (float)odaSekmeAlt, (float)sag, (float)odaSekmeAlt);
  // the bright line of the chosen tab and the line of the field with the focus are not here: odaUstCiz draws them on the window (so that the whole room is not drawn again while they slide)
  auto alanCiz = [&](const RECT& r, const wchar_t* etiket, bool kutu = true) {
    aralikliYaz(g, buyukHarf(etiket), fEtiket, (float)r.left, (float)r.top - oyazi(12) * 1.33f - ow(odaSik ? 9.f : 12.f), ow(16) / 10.f, soluk);
    if (kutu) girdiKutusu(g, Gdiplus::RectF((float)(r.left - ow(10)), (float)(r.top - ow(8)), (float)(r.right - r.left + 2 * ow(10)), (float)(r.bottom - r.top + 2 * ow(8))), (float)ow(10));
  };
  for (int i = 0; i < 3; i++)
    if (odaAlanAcik[i]) alanCiz(odaAlanYeri[i], odaAlanEtiketi(i), alanYazilir(i));
  if (odaAcikForm) {
    const AcikSoz s = odaAcikSozu(g, fNot);
    g.DrawString(s.y.c_str(), -1, &fNot, s.yer, &sf, &beyaz);
  }
  if (odaParolaAcik || odaAcikForm) {
    if (odaParolaAcik) alanCiz(odaParolaYeri, odaParolaEtiketi(g, fEtiket).c_str());
    const std::wstring y = parolaYeriYazi();
    Gdiplus::StringFormat tek;
    tek.SetFormatFlags(Gdiplus::StringFormatFlagsNoWrap);
    yazCiz(g, y, fNot, odaParolaAlti(), tek, beyaz);
  }
  if (odaHesapAcik) alanCiz(odaHesapYeri, odaHesapEtiketi(g, fEtiket).c_str());
  if (odaAyarAcik) {
    alanCiz(odaAyarYeri[0], D(L"Kazan çekirdek"));
    alanCiz(odaAyarYeri[1], D(L"Yalnız bilgisayar boştayken"));
    Gdiplus::Font fA(&aile, (float)ow(18), Gdiplus::FontStyleRegular, Gdiplus::UnitPixel);
    Gdiplus::StringFormat o2;
    o2.SetLineAlignment(Gdiplus::StringAlignmentCenter);
    const RECT& r = odaAyarYeri[0];
    g.DrawString((std::to_wstring(agCekirdek) + L" / " + std::to_wstring(agCekirdekVar)).c_str(), -1, &fA,
                 Gdiplus::RectF((float)r.left - ow(3), (float)r.top, (float)(r.right - r.left - ow(90)), (float)(r.bottom - r.top)), &o2, &beyaz);
  }
  if (isimSayfada()) isimSayfaCiz(g, sx, sag, beyaz, soluk);
  // soft light of the colour below the main button, a short note next to it
  if (!isimSayfada() || isimSayfa.hal == 2) {
    const RECT& r = odaAnaYeri;
    for (int k = odaEksikYazi.empty() ? 6 : 0; k >= 1; k--) { // only when a press does what the button says
      Gdiplus::GraphicsPath yol;
      yuvarlak(yol,
               Gdiplus::RectF((float)(r.left - k * ow(3)), (float)(r.top + ow(6) - k * ow(3)), (float)(r.right - r.left + 2 * k * ow(3)),
                              (float)(r.bottom - r.top + 2 * k * ow(3))),
               (float)(ow(15) + k * ow(3)));
      Gdiplus::SolidBrush f(odaRenk(ozRenk, 0.045f));
      g.FillPath(&f, &yol);
    }
    if (const std::wstring notu = odaNotu(); !notu.empty() && IsRectEmpty(&odaYineYeri)) { // else the other button stands there
      Gdiplus::StringFormat orta;
      orta.SetLineAlignment(Gdiplus::StringAlignmentCenter);
      yazCiz(g, notu, fNot, Gdiplus::RectF((float)(r.right + ow(26)), (float)(r.top - ow(8)), (float)(sag - r.right - ow(26)), (float)(r.bottom - r.top + 2 * ow(8))), orta, soluk);
    }
  }
  // errors in light red
  odaHataYeri = RECT{0, 0, 0, 0};
  const std::wstring altYazi = odaAltYazi();
  if (!altYazi.empty()) {
    bool hata = altYazi.rfind(L"HATA", 0) == 0 || altYazi.find(L"\nHATA") != std::wstring::npos;
    Gdiplus::SolidBrush db(hata ? ODA_HATA : Gdiplus::Color(238, 255, 255, 255));
    Gdiplus::StringFormat df;
    df.SetTrimming(Gdiplus::StringTrimmingEllipsisWord);
    Gdiplus::Font fDurum(&aile, (float)oyazi(17), Gdiplus::FontStyleRegular, Gdiplus::UnitPixel);
    if (hata) { // on a dark ground of its own: light red on amber could hardly be read
      const Gdiplus::RectF yer = odaAltYer();
      Gdiplus::RectF o;
      g.MeasureString(gorunen(altYazi).c_str(), -1, &fDurum, yer, &df, &o);
      odaHataYeri = RECT{(int)yer.X - ow(10), (int)yer.Y - ow(7), (int)(yer.X + o.Width) + ow(10), (int)(yer.Y + std::min(o.Height, yer.Height)) + ow(7)};
      Gdiplus::GraphicsPath yol;
      yuvarlak(yol, Gdiplus::RectF((float)odaHataYeri.left, (float)odaHataYeri.top, (float)(odaHataYeri.right - odaHataYeri.left), (float)(odaHataYeri.bottom - odaHataYeri.top)), (float)ow(10));
      Gdiplus::SolidBrush koyu(GIRDI_KOYU);
      g.FillPath(&koyu, &yol);
    }
    yazCiz(g, gorunen(altYazi), fDurum, odaAltYer(), df, db);
  }
  odaBaskaYeri = RECT{0, 0, 0, 0};
  if (const std::wstring baska = odaBaskaYazi(); !baska.empty()) {
    odaBaskaYeri = RECT{sx, ow(108), sag, ow(286)};
    Gdiplus::StringFormat alta;
    alta.SetLineAlignment(Gdiplus::StringAlignmentFar);
    alta.SetTrimming(Gdiplus::StringTrimmingEllipsisWord);
    Gdiplus::Font f(&aile, (float)oyazi(17), Gdiplus::FontStyleRegular, Gdiplus::UnitPixel);
    yazCiz(g, baska, f, Gdiplus::RectF((float)sx, (float)ow(108), (float)(sag - sx), (float)ow(178)), alta, beyaz);
  }
  kenarSabit(g);
  odaIpucuYeri = RECT{0, 0, 0, 0};
  if (!odaIpucu.empty()) { // the tip under the mouse: a ring around it, what it is next to it
    Gdiplus::Font fI(&aile, (float)oyazi(15), Gdiplus::FontStyleRegular, Gdiplus::UnitPixel);
    Gdiplus::RectF olcu;
    g.MeasureString(odaIpucu.c_str(), -1, &fI, Gdiplus::PointF(0, 0), &olcu);
    float gw = olcu.Width + ow(28), gh = (float)ow(38),
          x = std::clamp((float)odaIpucuX + ow(18), (float)ow(12), std::max((float)ow(12), penW - gw - ow(12))),
          y = std::clamp((float)odaIpucuY - gh - ow(12), (float)ow(12), (float)(penH - gh - ow(12)));
    odaIpucuYeri = RECT{(int)x, (int)y, (int)(x + gw) + 1, (int)(y + gh) + 1};
    Gdiplus::Pen halka(odaAcikTon(1), 1.6f);
    g.DrawEllipse(&halka, (float)(odaIpucuX - ow(12)), (float)(odaIpucuY - ow(12)), (float)ow(24), (float)ow(24));
    Gdiplus::GraphicsPath yol;
    yuvarlak(yol, Gdiplus::RectF(x, y, gw, gh), (float)ow(11));
    Gdiplus::SolidBrush zm(Gdiplus::Color(222, 14, 7, 30));
    g.FillPath(&zm, &yol);
    Gdiplus::Pen kn(odaAcikTon(0.55f), 1.f);
    g.DrawPath(&kn, &yol);
    Gdiplus::StringFormat ic;
    ic.SetAlignment(Gdiplus::StringAlignmentCenter);
    ic.SetLineAlignment(Gdiplus::StringAlignmentCenter);
    ic.SetFormatFlags(Gdiplus::StringFormatFlagsNoWrap);
    g.DrawString(odaIpucu.c_str(), -1, &fI, Gdiplus::RectF(x, y, gw, gh), &ic, &beyaz);
  }
}
// behind the fields: a pattern brush from the window's image (the fields look transparent)
static void odaDesenKur() {
  if (odaDesen) {
    DeleteObject(odaDesen);
    odaDesen = nullptr;
  }
  if (!odaPx) return;
  GdiFlush();
  HDC dc;
  uint32_t* px = nullptr;
  HBITMAP k = odaYuzey(dc, penW, penH, &px);
  memcpy(px, odaPx, (size_t)penW * penH * 4);
  DeleteDC(dc);
  odaDesen = CreatePatternBrush(k);
  DeleteObject(k);
}
static const wchar_t* anaDugmeYazisi() {
  if (isimSayfada()) return D(L"Tamam");
  const Ozellik& o = OZELLIK[ozRenk];
  bool geri = false;
  if (const std::string ad = isimFormu(); !ad.empty() && yarimHal(ad, parolaYer, &geri) == YI_SURER) return geri ? D(L"Depozitoyu geri al") : D(L"Kaldığı yerden sürdür");
  return kazmaSekmesi(o.komut[odaSekme]) && !kazmaKasasiz() ? kazmaDugme() : ozRenk == 0 && kasaYok() ? D(L"Cüzdan kur") : o.dugme[odaSekme];
}
static bool dugmeDurdurur() { // what stands on the button, not what the node has said since: a press does what was read there
  wchar_t y[100] = L"";
  GetWindowTextW(ozAna, y, 100);
  return !wcscmp(y, D(L"Kazmayı durdur"));
}
// places of the fields, the password and the main button for the chosen tab
static void odaYerlesim() {
  const Ozellik& o = OZELLIK[ozRenk];
  int sag = penW - ow(154), sx = sag - ow(894), y = odaSekmeAlt + ow(54);
  bool acik[3] = {false, false, false};
  for (const char* a = o.alanlar[odaSekme]; a && *a; a++) acik[*a - '0'] = true;
  if (o.komut[odaSekme] && !strcmp(o.komut[odaSekme], "#ac")) acik[0] = true;
  const bool sayfa = isimSayfada();
  if (sayfa) {
    acik[0] = acik[1] = acik[2] = false;
    y = odaSekmeAlt + isimSayfaBoyu();
  }
  // Below the form of a message or mail the address of a recipient is asked about (kimeBagla), and it has to stand there to its end: five lines, six where the screen is small.
  // A form that leaves no room for them moves closer together, and the field for the text gives way
  const bool yazilir = (ozRenk == 1 || ozRenk == 2) && o.cokSatir >= 0 && acik[o.cokSatir];
  const int tek = 1 + ozRenk, soruYuk = (ow(894) < 40 * oyazi(17) ? 6 : 5) * ((int)ceilf(oyazi(17) * 1.33f) + 1); // tek: fields of one line, the password included
  const int kalan = penH - ow(76) - soruYuk - ow(58) - tek * ow(36) - y;                                            // for the text and what lies between
  odaSik = yazilir && kalan < ow(100) + tek * ow(62) + ow(64) + ow(28);
  const int parolaAlti = ow(odaSik ? 60.f : 64.f), enAz = std::max(ow(50), (int)ceilf(oyazi(12) * 1.33f) + ow(17) + 2);
  const int ara = odaSik ? std::max(enAz, std::min(ow(59), (kalan - parolaAlti - ow(14) - ow(54)) / tek)) : ow(62); // the names of the fields stand as far from the box above as in the other forms, as long as two lines of the text can be seen
  const int cok = odaSik ? std::clamp(kalan - tek * ara - parolaAlti - ow(14), ow(36), ow(100)) : ow(100);
  for (int i = 0; i < 3; i++) {
    odaAlanAcik[i] = acik[i] && ozAlan[i];
    if (!ozAlan[i]) continue;
    if (!odaAlanAcik[i]) {
      ShowWindow(ozAlan[i], SW_HIDE);
      continue;
    }
    int yuk = o.cokSatir == i ? cok : ow(36);
    odaAlanYeri[i] = RECT{sx, y, sag, y + yuk};
    MoveWindow(ozAlan[i], sx, y, sag - sx, yuk, FALSE);
    ShowWindow(ozAlan[i], SW_SHOWNA);
    y += yuk + ara;
  }
  odaAcikForm = o.parola[odaSekme] && oturumda();
  odaParolaAcik = o.parola[odaSekme] && !sayfa && !odaAcikForm;
  int hg = ow(150);
  odaParolaYeri = RECT{sx, y, sag - hg - ow(36), y + ow(36)};
  odaHesapYeri = RECT{sag - hg, y, sag, y + ow(36)};
  MoveWindow(ozParola, sx, y, sag - hg - ow(36) - sx, ow(36), FALSE);
  ShowWindow(ozParola, odaParolaAcik ? SW_SHOWNA : SW_HIDE);
  MoveWindow(ozHesap, sag - hg, y, hg, ow(36), FALSE);
  odaHesapAcik = (ozRenk != 0 || o.parola[odaSekme]) && !sayfa;
  ShowWindow(ozHesap, odaHesapAcik ? SW_SHOWNA : SW_HIDE);
  if (odaHesapAcik || odaParolaAcik) y += ow(36) + (odaParolaAcik || odaAcikForm ? parolaAlti : ow(44)); // below a password stands where it goes · in the wallet an account is chosen only when sending
  odaAyarAcik = kazmaSekmesi(o.komut[odaSekme]) && agVar && agCekirdekVar > 0; // an old node does not say: the setting is not shown
  if (odaAyarAcik) {
    const int en = (sag - sx - ow(48)) / 2, d = ow(40);
    y += ow(18);
    odaAyarYeri[0] = RECT{sx, y, sx + en, y + ow(36)};
    odaAyarYeri[1] = RECT{sag - en, y, sag, y + ow(36)};
    MoveWindow(ozAyar[0], sx + en - 2 * d - ow(6), y - ow(2), d, d, FALSE);
    MoveWindow(ozAyar[1], sx + en - d, y - ow(2), d, d, FALSE);
    MoveWindow(ozAyar[2], sag - en, y - ow(2), en, d, FALSE);
    y += ow(36) + ow(44);
  }
  for (HWND a : ozAyar)
    if (a) {
      ShowWindow(a, odaAyarAcik ? SW_SHOWNA : SW_HIDE);
      if (odaAyarAcik) InvalidateRect(a, nullptr, FALSE);
    }
  int gen = ow(200);
  {
    Gdiplus::Graphics og(odaDC);
    Gdiplus::FontFamily aile(L"Segoe UI");
    Gdiplus::Font f(&aile, (float)ow(18), Gdiplus::FontStyleBold, Gdiplus::UnitPixel);
    Gdiplus::RectF olcu;
    og.MeasureString(anaDugmeYazisi(), -1, &f, Gdiplus::PointF(0, 0), &olcu);
    gen = (int)ceilf(olcu.Width) + ow(88);
  }
  odaAnaYeri = RECT{sx, y, sx + gen, y + ow(58)};
  MoveWindow(ozAna, sx, y, gen, ow(58), FALSE);
  const wchar_t* dy = anaDugmeYazisi();
  SetWindowTextW(ozAna, dy);
  EnableWindow(ozAna, !(kazmaAcik && (!agVar || agMaden < 0)));
  const bool dugmesiz = sayfa && isimSayfa.hal == 1; // nothing to press while it goes on
  ShowWindow(ozAna, dugmesiz ? SW_HIDE : SW_SHOWNA);
  if (dugmesiz) odaAnaYeri = RECT{sx, y, sx, y - ow(10)}; // what is said stands right below the steps
}
static std::optional<Yine> odaYineTeklif() { // below the button stands a refusal, and an earlier payment can be handed over again in its place
  if (!ozPencere || (ozRenk != 0 && ozRenk != 3) || odaDurumYazi.empty() || isimSayfada()) return {};
  std::lock_guard<std::mutex> k(yineKilit);
  for (auto y = yineler.rbegin(); y != yineler.rend(); ++y)
    if (y->ret && odaDurumYazi.find(genisMetin(y->soz)) != std::wstring::npos) return *y;
  return {};
}
static void odaYineYerles() { // beside the main button, as long as the sentence stands there
  const RECT once = odaYineYeri;
  odaYineYeri = RECT{0, 0, 0, 0};
  if (!ozYine || !odaDC) return;
  if (odaYineTeklif()) {
    Gdiplus::Graphics og(odaDC);
    Gdiplus::FontFamily aile(L"Segoe UI");
    Gdiplus::Font f(&aile, (float)ow(18), Gdiplus::FontStyleRegular, Gdiplus::UnitPixel);
    Gdiplus::RectF olcu;
    og.MeasureString(D(L"Öncekini yeniden ver"), -1, &f, Gdiplus::PointF(0, 0), &olcu);
    const int x = odaAnaYeri.right + ow(22);
    odaYineYeri = RECT{x, odaAnaYeri.top, x + (int)ceilf(olcu.Width) + ow(52), odaAnaYeri.bottom};
  }
  const RECT& r = odaYineYeri;
  if (EqualRect(&once, &r)) return;
  if (IsRectEmpty(&r) && GetFocus() == ozYine) SetFocus(ozAna); // keys that go to a hidden button go nowhere
  if (!IsRectEmpty(&r)) MoveWindow(ozYine, r.left, r.top, r.right - r.left, r.bottom - r.top, FALSE);
  ShowWindow(ozYine, IsRectEmpty(&r) ? SW_HIDE : SW_SHOWNA);
}
static void odaYenile() {
  if (!ozPencere) return;
  odaYineYerles();
  odaStatikCiz();
  odaDesenKur();
  RedrawWindow(ozPencere, nullptr, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN | RDW_UPDATENOW);
}
static void odaSecimSil() { // it was written on: a new choice is asked about again
  if (odaSecilen < 0 || !odaDC || odaSonuyor) return;
  odaSecilen = -1;
  odaYenile();
}
static bool odaDugmeBak() { // the word on the main button is another one by now
  wchar_t dugme[100] = L"";
  GetWindowTextW(ozAna, dugme, 100);
  if (!wcscmp(dugme, anaDugmeYazisi())) return false;
  odaYerlesim(); // it is as wide as its word
  return true;
}
static void odaEksikBak() { // a field has changed: the button and the note beside it follow
  if (!odaDC || odaSonuyor) return;
  static std::wstring not_;
  const bool baska = odaDugmeBak();
  if (baska | (std::exchange(not_, isimNotu()) != not_) | (odaEksikBul() != odaEksikYazi) | (ozRenk == 1 && odaSekme == 0 && mesajUzunSozu() != odaUzunYazi)) odaYenile();
}
static const std::wstring& odaDurumBu() { return odaDurumYazi; }
static void odaDurum(const std::wstring& y) {
  odaDurumYazi = y;
  odaYenile();
}
static bool odaUcYeri(int uc, float& px, float& py) {
  const Uc& u = uclar[uc];
  px = oJ1x + (float)(u.x - GX) * oS1 + sahneX - penX;
  py = oJ1y + (float)(u.y - GY) * oS1 + sahneY - penY;
  return px >= 0 && py >= 0 && px < penW && py < penH;
}
static void odaUcBak(int mx, int my) { // when the mouse comes near the tip of a real record it says what that is
  int en = -1;
  float enUz = (float)ow(26) * ow(26), ex = 0, ey = 0;
  std::wstring yazi;
  {
    std::lock_guard<std::mutex> kl(kayitKilit);
    for (const CanliUc& cu : canliUc[ozRenk]) {
      float px, py;
      if (!odaUcYeri(cu.uc, px, py)) continue;
      float u2 = (px - mx) * (px - mx) + (py - my) * (py - my);
      if (u2 < enUz) {
        enUz = u2;
        en = cu.uc;
        yazi = cu.yazi;
        ex = px;
        ey = py;
      }
    }
  }
  if (en == odaIpucuUc) return;
  odaIpucuUc = en;
  odaIpucu = yabanci(yazi);
  odaIpucuX = (int)ex;
  odaIpucuY = (int)ey;
  odaYenile();
}
static LRESULT odaOkunan = -1, odaOkunanUst = -1; // of an open mail that was laid out anew: the letter that stood at the top when the user last moved it, and the one with which the top line began after that
static void odaAcikYerles() { // the place of the open text, and whether it is longer than that. The text is not touched, and with it what is marked in it
  const RECT& c = odaCiktiYeri;
  odaAcikTasiyor = false;
  odaStatikCiz();
  const int y = odaAcikMetinUst, yuk = std::max(ow(40), (int)c.bottom - ow(44) - y); // the place of the text is computed while drawing (from the number of lines the subject took)
  MoveWindow(ozCikti, c.left, y, c.right - c.left, yuk, FALSE);
  HDC dc = GetDC(ozCikti);
  HGDIOBJ e = SelectObject(dc, odaCiktiYazi);
  TEXTMETRICW tm{};
  GetTextMetricsW(dc, &tm);
  SelectObject(dc, e);
  ReleaseDC(ozCikti, dc);
  odaAcikTasiyor = (int)SendMessageW(ozCikti, EM_GETLINECOUNT, 0, 0) * tm.tmHeight > yuk;
}
// opens a conversation or a mail in the list (i) or goes back to the list (-1). The whole text is in ozCikti and scrolls with the wheel.
static void odaSatirAc(int i) {
  if (i >= 0 && i < (int)odaSatirlar.size() && odaSatirlar[i].tur == 1) return konusmaAc(i);
  if (i < 0 && konusmaAcik()) return konusmaKapat();
  odaAcikSatir = (i >= 0 && i < (int)odaSatirlar.size()) ? i : -1;
  if (!ozCikti) {
    odaYenile();
    return;
  }
  const RECT& c = odaCiktiYeri;
  odaOkunan = odaOkunanUst = -1;
  if (odaAcikSatir < 0) {
    alanIzsiz(ozCikti);
    MoveWindow(ozCikti, c.left, c.top, c.right - c.left, c.bottom - c.top, FALSE);
    ShowWindow(ozCikti, SW_HIDE);
  } else {
    alanKoy(ozCikti, odaSatirlar[odaAcikSatir].metin.c_str());
    odaAcikYerles();
    ShowWindow(ozCikti, SW_SHOWNA);
  }
  odaYenile();
}
static std::vector<std::wstring> ikiBosluk(const std::wstring& l) { // the wallet's lines separate columns by two spaces
  std::vector<std::wstring> p;
  size_t i = 0;
  while (i < l.size()) {
    size_t j = l.find(L"  ", i);
    if (j == std::wstring::npos) j = l.size();
    if (j > i) p.push_back(l.substr(i, j - i));
    i = j;
    while (i < l.size() && l[i] == L' ') i++;
  }
  return p;
}
static std::wstring bastanKes(const std::wstring& w, size_t n) { return w.size() > n ? w.substr(n) : L""; } // a line can be shorter than it should be
// puts the wallet's output into the list on the left: "balance" and "names" are drawn line by line, others (received messages, mail) as plain text
// a line of "history": time · kind · amount · detail · fee · account · state (jjnet, src/history.rs)
static bool hareketSatiri(const std::vector<std::wstring>& p, OdaSatir& r) {
  const struct {
    const wchar_t *tur, *ad;
  } T[] = {{L"sent", D(L"Gönderildi")},
           {L"did-not-go", D(L"Gitmedi")}, // signed, and another transaction took its number: kept in the list for a week (handed.rs)
           {L"received", D(L"Geldi")},
           {L"earned", D(L"Kazanıldı")},
           {L"name-deposit", D(L"İsim için ön ödeme")},
           {L"name", D(L"İsim alındı")},
           {L"name-given", D(L"İsim devredildi")},
           {L"name-taken", D(L"İsim sana geçti")},
           {L"bond", D(L"Üyelik için kilitlendi")},
           {L"unbond", D(L"Üyelikten çıkış başladı")},
           {L"swap-locked", D(L"Takas için kilitlendi")},
           {L"swap-received", D(L"Takastan geldi")},
           {L"swap-returned", D(L"Takastan geri döndü")}};
  if (p.size() != 7) return false;
  const std::wstring &an = p[0], &mik = p[2], &ay = p[3];
  for (const auto& t : T)
    if (p[1] == t.tur) {
      r = OdaSatir{t.ad, an == L"waiting" ? D(L"şimdi") : an, mik == L"?" || mik == L"0,00 JJ" ? L"" : rakam(mik), 0.f, an == L"waiting"};
      r.tur = 3;
      const bool adres = ay.rfind(L"jj1", 0) == 0 && ay.size() == 62;
      if (!wcscmp(t.tur, L"earned")) {
        int n = 0, b = 0;
        if (swscanf(ay.c_str(), L"%d blocks, %d found", &n, &b) == 2)
          r.orta += L"   \u00B7   " + std::to_wstring(n) + D(L" blok, ") + std::to_wstring(b) + D(L" tanesini sen buldun");
      } else if (ay != L"-") {
        r.ad += L": " + (adres ? ay.substr(0, 10) + D(L"…") + ay.substr(56) : ay);
        if (adres) r.adres = ay;
      }
      if (p[5].rfind(L"account ", 0) == 0) r.orta += L"   \u00B7   " + hesapAdi(_wtoi(p[5].c_str() + 8)); // before the fee: the end is cut where the screen is small
      if (p[4].rfind(L"fee ", 0) == 0 && p[4] != L"fee 0,00 JJ") r.orta += D(L"   \u00B7   ağ ücreti ") + rakam(bastanKes(p[4], 4));
      const bool gitmedi = p[6].rfind(L"did not go", 0) == 0;
      r.soluk |= gitmedi;
      r.konu = gitmedi ? D(L"artık gidemez") : p[6].rfind(L"may not go", 0) == 0 ? D(L"gitmeyebilir, bekle") : p[6] == L"final" ? D(L"kesinleşti") : p[6] == L"not final" ? D(L"henüz kesin değil") : D(L"blok bekliyor");
      return true;
    }
  return false;
}
// The payments that the node does not have and that go only when the user says so: a line for each, which hands it over. kalan: what is said below the list. Among the names stand only transfers of names
static std::vector<OdaSatir> yineSatirlari(const std::string& komut, const std::wstring& kalan) {
  std::vector<OdaSatir> s;
  if (komut != "balance" && komut != "history" && komut != "names") return s;
  std::lock_guard<std::mutex> k(yineKilit);
  for (const Yine& y : yineler) {
    if (y.ret || (komut == "names" && !y.odeme.isim) || kalan.find(genisMetin(y.soz)) == std::wstring::npos) continue;
    const Odeme& o = y.odeme;
    const bool belli = !o.ne.empty();
    OdaSatir r{std::wstring(D(L"Henüz gitmedi")) + (belli ? L": " + genis(o.isim ? o.ne : adresOrtasiz(o.kime)) : L""), belli ? genis(o.an) + D(L"   \u00B7   düğümde yok") : std::wstring(D(L"düğümde yok")), belli && !o.isim ? genis(o.ne) : L"", 0.f, false};
    r.tur = 3;
    r.konu = D(L"yeniden ver  \u203A");
    r.yine = y.id;
    s.push_back(r);
  }
  return s;
}
static int odaListeNo = 0;
static void odaListeKur(const std::string& komut, const std::string& c, const KasaYeri& yer) {
  if (komut == "msg-read") return mesajListeKur(c, yer);
  const int no = ++odaListeNo, oda = odaNo;
  odaListeYer = yer;
  odaListeSil();
  std::wstring w = kasaYok() ? std::wstring(D(L"Henüz cüzdanın yok.")) : genisMetin(c), kalan;
  size_t i = 0;
  odaListeBas = 0;
  odaAcikSatir = -1;
  odaListeTur = komut;
  if (ozCikti)
    MoveWindow(ozCikti, odaCiktiYeri.left, odaCiktiYeri.top, odaCiktiYeri.right - odaCiktiYeri.left, odaCiktiYeri.bottom - odaCiktiYeri.top, FALSE);
  if (komut == "mail-read") { // one line of JSON (jjnet, "as": "json"): whatever a text contains, it stays the text of its own message
    std::string veri;
    for (size_t a = 0; a < c.size() && veri.empty();) {
      size_t j = c.find('\n', a);
      if (j == std::string::npos) j = c.size();
      std::string l = c.substr(a, j - a);
      a = j + 1;
      while (!l.empty() && l.back() == '\r') l.pop_back();
      if (!l.empty() && l[0] == '[' && jsonDogru(l)) veri = l;
    }
    if (!veri.empty()) {
      i = w.size();
      for (const std::string& x : jsonDizi(veri)) {
        if (x[0] != '{') continue;
        std::map<std::string, std::string> d = jsonAlanlar(x);
        const std::string adres = jsonCoz(d["kimdenJj"]);
        const long long ms = jsonTam(d["zaman"]);
        const time_t zt = (time_t)(ms / 1000);
        tm z{};
        wchar_t saat[32] = L"?";
        if (ms > 0 && !localtime_s(&z, &zt)) swprintf(saat, 32, L"%04d-%02d-%02d %02d:%02d", z.tm_year + 1900, z.tm_mon + 1, z.tm_mday, z.tm_hour, z.tm_min);
        OdaSatir r{jj1Dogru(adres) ? genis(jsonCoz(d["kimdenAd"])) : std::wstring(D(L"Göndereni belirsiz")), L"", saat, 0.f, false};
        r.tur = 2;
        if (jj1Dogru(adres)) r.adres = genis(adres);
        r.uyari = d["imzaTamam"] != "true" || r.adres.empty();
        if (const size_t pa = r.ad.find(L" ("); pa != std::wstring::npos && r.ad.back() == L')') {
          r.orta = r.ad.substr(pa + 2, r.ad.size() - pa - 3);
          r.ad = r.ad.substr(0, pa);
        }
        r.konu = genis(jsonCoz(d["konu"]));
        r.metin = satirlar(genisMetin(jsonCoz(d["metin"]), 200000));
        while (!r.metin.empty() && (r.metin.back() == L'\n' || r.metin.back() == L'\r' || r.metin.back() == L' ')) r.metin.pop_back();
        odaSatirlar.push_back(r);
      }
      std::reverse(odaSatirlar.begin(), odaSatirlar.end()); // newest on top
      if (odaSatirlar.empty()) kalan = D(L"Kutuda mail yok.");
    }
  }
  while (i < w.size()) {
    size_t j = w.find(L'\n', i);
    if (j == std::wstring::npos) j = w.size();
    std::wstring l = w.substr(i, j - i);
    i = j + 1;
    while (!l.empty() && (l.back() == L'\r' || l.back() == L' ')) l.pop_back();
    if (l.empty()) continue;
    std::vector<std::wstring> p = ikiBosluk(l);
    if (komut == "balance" && l.rfind(L"account ", 0) == 0 && p.size() >= 3) {
      std::wstring m = p[2];
      size_t v = m.find(L','), jj = m.find(L" JJ");
      if (v != std::wstring::npos && jj != std::wstring::npos && jj > v + 3) m = m.substr(0, v + 3) + L" JJ";
      OdaSatir r{hesapAdi(_wtoi(p[0].c_str() + 8)), p[1], rakam(m), 0.f, p[2].rfind(L"0,00 ", 0) == 0};
      r.tur = 3;
      r.metin = bastanKes(p[0], 8); // metin: number of the account (a click asks for its address)
      if (p.size() > 3) {
        size_t a = p[3].find(L"(confirmed "), b = p[3].find(L" \u00B7 pending ");
        if (a == 0 && b != std::wstring::npos && p[3].back() == L')') {
          const std::wstring kesin = p[3].substr(11, b - 11), bekle = p[3].substr(b + 11, p[3].size() - b - 12);
          r.konu = bekle == L"0,00" ? D(L"tamamı kesin") : D(L"kesin ") + rakam(kesin) + D(L"   \u00B7   bekleyen ") + rakam(bekle);
        }
      }
      odaSatirlar.push_back(r);
      continue;
    }
    if (komut == "balance" && l.rfind(L"chain height", 0) == 0) {
      if (l.find(L"no balance is final") != std::wstring::npos || l.find(L"not final yet") != std::wstring::npos)
        for (OdaSatir& r : odaSatirlar)
          if (!r.soluk) r.konu = D(L"henüz kesin değil");
      continue;
    }
    if (komut == "history") {
      OdaSatir r;
      if (hareketSatiri(p, r)) odaSatirlar.push_back(r);
      else if (l.rfind(L"blocks ", 0) == 0) {
        if (odaSatirlar.empty()) kalan += D(L"Okunan bloklarda bu cüzdanın bir hareketi yok.\r\n");
      } else if (l.rfind(L"HATA: ", 0) == 0 || (p.size() == 1 && l.rfind(L"older ones: ", 0))) kalan += l + L"\r\n"; // what is said of a payment that waits
      continue;
    }
    if (komut == "names" && p.size() >= 2 && p[0].size() > 3 && p[0].compare(p[0].size() - 3, 3, L".jj") == 0) {
      std::wstring h = p[1];
      if (h.rfind(L"(account ", 0) == 0) h = h == L"(account 0)" ? std::wstring(D(L"Ana hesap")) : D(L"hesap ") + h.substr(9, h.size() - 10);
      bool gunVar = p.size() >= 3;
      int gun = gunVar ? _wtoi(p[2].c_str()) : 0; // not written if the day could not be read
      odaSatirlar.push_back({p[0], h, gunVar ? std::to_wstring(gun) + D(L" gün") : L"", gunVar ? std::clamp(gun / 365.f, 0.02f, 1.f) : 0.f, false});
      continue;
    }
    kalan += l + L"\r\n";
  }
  const std::vector<OdaSatir> verilmeyen = yineSatirlari(komut, kalan);
  if (komut == "names") { // above them the purchases that were cut off
    std::vector<OdaSatir> y;
    if (isimSayfa.hal == 1) y.push_back({genis(isimSayfa.ad) + L".jj", D(L"satın alınıyor"), L"", isimOrani(isimYolu()), false});
    for (const YarimIsim& b : yarimListe(yer)) {
      if (isimSayfa.hal == 1 && b.ad == isimSayfa.ad) continue;
      const int ne = yarimNe(b);
      const bool surer = ne == YI_BEKLER || ne == YI_ALIYOR || ne == YI_BASKASI; // nothing to do here
      if (surer && !isimSatiri(c, b.ad).empty()) continue; // the network has written it: it stands below
      OdaSatir r{genis(b.ad) + L".jj", ne == YI_BEKLER ? D(L"ağın yazması bekleniyor") : ne == YI_BASKASI ? D(L"başkası aldı") : ne == YI_ALIYOR ? D(L"başka bir pencerede alınıyor") : ne == YI_YENI ? D(L"yarım kaldı, süresi geçti") : b.geri ? D(L"depozito geri alınabilir") : D(L"yarım kaldı"), L"", 0.f, surer};
      if (yarimKesik(b) && b.kalan >= 0) r.sag = std::to_wstring(b.kalan) + D(L" blok"); // so long it can still be finished
      if (b.hesap != yer.hesap) r.orta += L"   \u00B7   " + hesapAdi(b.hesap);
      else if (!surer) r.metin = genis(b.ad); // a click writes it into the form
      y.push_back(r);
    }
    if (!y.empty() && odaSatirlar.empty() && kalan.find(L"HATA: ") == std::wstring::npos) kalan.clear(); // "you have no name yet"
    odaSatirlar.insert(odaSatirlar.begin(), y.begin(), y.end());
    if (!y.empty() ? odaOnde() : yarimKesikYok(yer)) haberGeri(HB_YARIM, 3); // it was seen here, or nothing is cut off any more. A room behind another program has shown it to nobody (WM_ACTIVATE)
  }
  if (komut == "balance" && !odaSatirlar.empty()) { // if the account has a name it stands next to the address
    DWORD kod = 0;
    const std::wstring n = genisMetin(cuzdanHam({"names"}, "", kod, yer));
    if (no != odaListeNo || oda != odaNo || !ozPencere) return; // another list or another room stands there by now
    size_t a = 0;
    while (!kod && a < n.size()) {
      size_t j = n.find(L'\n', a);
      if (j == std::wstring::npos) j = n.size();
      const std::vector<std::wstring> p = ikiBosluk(n.substr(a, j - a));
      a = j + 1;
      if (p.size() < 2 || p[0].size() < 4 || p[0].compare(p[0].size() - 3, 3, L".jj") || p[1].rfind(L"(account ", 0)) continue;
      const std::wstring no = std::to_wstring(_wtoi(p[1].c_str() + 9));
      for (OdaSatir& r : odaSatirlar)
        if (r.metin == no && r.orta.find(L".jj") == std::wstring::npos) r.orta += L"   \u00B7   " + p[0];
    }
  }
  odaSatirlar.insert(odaSatirlar.begin(), verilmeyen.begin(), verilmeyen.end()); // on top: here is something to do
  if (ozCikti) {
    alanKoy(ozCikti, odaSatirlar.empty() ? gorunen(kalan).c_str() : L"");
    ShowWindow(ozCikti, odaSatirlar.empty() ? SW_SHOWNA : SW_HIDE);
  }
  if (!odaSatirlar.empty() && !kalan.empty()) odaDurumYazi += (odaDurumYazi.empty() ? L"" : L"\n") + kalan; // lines with warnings (a name about to expire) go below the button, after a result that stands there
}
static bool odaListeIsi(const std::string& komut) { return komut == "balance" || komut == "history" || komut == "names" || komut == "msg-read" || komut == "mail-read"; }
// The room was left while the wallet worked: what became of the work is said in the room that is open, or in the next one
struct OdaKalan {
  int oda; // it waits for this room
  std::wstring yazi;
  bool buraya = false; // it came while a room was being entered: that one says it, if it is not left before
  bool baska = false;  // the work was that of another room
};
static std::vector<OdaKalan> odaKalan;
static bool odaHaberBekler = false; // work ended while the room was being entered: if nobody looks at it by the time it is there, a notice says it
static bool odaGorulmedi = false; // the result below the button came while another program was in front
static bool isimDendi = false; // a name whose purchase has ended waits behind a question, and a notice was given for it
static std::wstring odaSonucSoz; // the result that stands below the button, as it was written there
static bool odaSonucDurur() { // it still stands there, alone or with the warnings of a list below it (odaListeKur)
  const size_t n = odaSonucSoz.size();
  return n && !odaDurumYazi.compare(0, n, odaSonucSoz) && (odaDurumYazi.size() == n || odaDurumYazi[n] == L'\n');
}
static void odaSonucYaz(const std::wstring& y) { // a second result comes above one that still stands there, so that the newest is never the one that is cut: whoever presses a button has replaced that one with another sentence
  odaDurumYazi = odaSonucSoz = y + (odaSonucDurur() ? L"\n" + odaDurumYazi : std::wstring());
}
static void odaDurumSil() { // for a list; a result that came while it was read stays
  odaDurumYazi = odaSonucDurur() ? odaSonucSoz : std::wstring();
}
static void isHaberi(int renk);
static void isHaberVer(int renk);
static bool haberDuruyor(int kutu, int oda);
static std::wstring isHaberYazi(int renk);
static std::wstring odaBaskaSoz; // what the open room has said of work of other ones
static std::wstring odaHesapSoz; // the room has gone to the account under which its text was written
static size_t satirYeri(const std::wstring& y, const std::wstring& s) { // where s stands as a whole line
  for (size_t a = s.empty() ? std::wstring::npos : y.find(s); a != std::wstring::npos; a = y.find(s, a + 1))
    if ((!a || y[a - 1] == L'\n') && (a + s.size() == y.size() || y[a + s.size()] == L'\n')) return a;
  return std::wstring::npos;
}
static bool satirVar(const std::wstring& y, const std::wstring& s) { return satirYeri(y, s) != std::wstring::npos; }
static bool satirCikar(std::wstring& y, const std::wstring& s) {
  const size_t a = satirYeri(y, s);
  if (a == std::wstring::npos) return false;
  y.erase(a ? a - 1 : 0, s.size() + 1);
  return true;
}
static void odaSatirEkle(const std::wstring& y) { // below what stands there
  if (y.empty() || odaDurumYazi.find(y) != std::wstring::npos) return;
  odaDurum(odaDurumYazi + (odaDurumYazi.empty() ? L"" : L"\n") + y);
}
static void satirKat(std::wstring& y, const std::wstring& soz, const std::wstring& duran = L"") { // the lines of soz that are neither in y nor in duran
  for (size_t a = 0; a < soz.size();) {
    const size_t j = std::min(soz.find(L'\n', a), soz.size());
    const std::wstring s = soz.substr(a, j - a);
    a = j + 1;
    if (!s.empty() && y.find(s) == std::wstring::npos && duran.find(s) == std::wstring::npos) y += (y.empty() ? L"" : L"\n") + s;
  }
}
static void odaSatirlarEkle(const std::wstring& soz) { // odaSatirEkle, line by line: some of them can stand there already
  std::wstring y = odaDurumYazi;
  satirKat(y, soz);
  if (y != odaDurumYazi) odaDurum(y);
}
static void odaKalanSatiri(int renk) { odaSatirEkle(isHaberYazi(renk)); } // the open room says that there is news in another one. It stays there
static void odaGorulmeyen() { // the room goes, and nobody has seen the result: it is said when it is opened again. The two lines above are only true now and are no part of it
  if (!odaGorulmedi) return;
  std::wstring y, baska;
  for (size_t a = 0; a < odaDurumYazi.size();) {
    const size_t j = std::min(odaDurumYazi.find(L'\n', a), odaDurumYazi.size());
    const std::wstring s = odaDurumYazi.substr(a, j - a);
    a = j + 1;
    bool simdilik = s == odaHesapSoz;
    for (int r = 0; r < 4; r++) simdilik |= s == isHaberYazi(r);
    std::wstring& k = satirVar(odaBaskaSoz, s) ? baska : y;
    if (!simdilik) k += (k.empty() ? L"" : L"\n") + s;
  }
  if (!baska.empty()) odaKalan.push_back({ozRenk, baska, false, true});
  if (!y.empty()) odaKalan.push_back({ozRenk, y});
  odaGorulmedi = false; // once: the window can stand there a little longer
}
static void odaIsSozuAlta(int sekme) {
  if (sekme == odaSekme) odaSatirlarEkle(isSozu(ozRenk, sekme));
} // below what the last press was answered with: what became of this text before
static void odaKalanSoz() { // the sentence below the button was replaced: that something waits in another room is still true
  for (const OdaKalan& k : odaKalan)
    if (k.oda != ozRenk && !k.buraya) return odaKalanSatiri(k.oda);
}
static void odaIsSozu() { // what became of the text that stands in this tab, above the warnings of the list. It has been seen before: no notice
  const std::wstring soz = isSozu(ozRenk, odaSekme);
  if (soz.empty() || odaDurumYazi.find(soz) != std::wstring::npos) return;
  const std::wstring uyari = std::exchange(odaDurumYazi, std::wstring());
  odaSonucYaz(soz);
  odaSatirlarEkle(uyari);
  odaYenile();
}
static void odaKalanGoster() { // called again when the room has been entered and its list was read (WM_APP + 2)
  if (!ozPencere || odaSonuyor || odaAciliyor) return;
  const std::wstring soz = isSozu(ozRenk, odaSekme);
  std::wstring y;
  for (auto k = odaKalan.begin(); k != odaKalan.end();)
    if (k->oda == ozRenk || k->buraya) {
      if (k->baska) satirKat(odaBaskaSoz, k->yazi);
      y = k->yazi + (y.empty() ? L"" : L"\n") + y; // the newest first
      k = odaKalan.erase(k);
    } else ++k;
  if (y.empty()) {
    odaIsSozu();
    if (!odaKalan.empty() && (odaDurumYazi.empty() || !soz.empty())) odaKalanSatiri(odaKalan[0].oda);
    return;
  }
  satirKat(y, soz, odaDurumYazi);
  odaSonucYaz(y);
  odaYenile();
  odaGorulmedi = !odaOnde();
  if (odaGorulmedi) isHaberi(ozRenk);
  else haberGeri(HB_SONUC, ozRenk);
}
static void odaKalanVer(int renk, const std::wstring& y) { // work of a room (renk) that was left: the room that is open says it, or that one when it is opened again
  const bool acik = ozPencere && !odaSonuyor;
  odaKalan.push_back({acik && !odaAciliyor ? ozRenk : renk, y, acik && odaAciliyor, acik && renk != ozRenk});
  if (acik) odaKalanGoster();
  else isHaberi(renk);
}
static std::wstring odaSozu(const std::string& c, DWORD kod) {
  std::wstring y = genisMetin(c); // our own sentence, but a name or a path in it can come from elsewhere
  while (!y.empty() && (y.back() == L'\n' || y.back() == L'\r' || y.back() == L' ')) y.pop_back();
  return y.empty() ? (kod ? D(L"Olmadı.") : D(L"Tamam.")) : y;
}
static std::vector<std::wstring> odaYazilan; // what was done, while its room still reads its list again: nobody has seen the sentence yet
static std::wstring odaKalanAl() { // how work ended that nobody has seen: of rooms that were left, below the button of a room that is behind another program, and of a name
  if (ozPencere) odaGorulmeyen();
  std::wstring y;
  for (const OdaKalan& k : odaKalan) y += (y.empty() ? L"" : L"\n") + k.yazi;
  odaKalan.clear();
  odaGorulmedi = false;
  for (const std::wstring& bu : odaYazilan)
    if (y.find(bu) == std::wstring::npos) y += (y.empty() ? L"" : L"\n") + bu;
  odaYazilan.clear();
  {
    std::lock_guard<std::mutex> k(isimKilit);
    if (!isimSonuc.empty()) y += (y.empty() ? L"" : L"\n") + odaSozu(isimSonuc, isimKod);
    else if (isimBakar && !isimAra.empty()) y += (y.empty() ? L"" : L"\n") + odaSozu(isimAra, 0); // sent, and the node has not named the owner yet
    isimSonuc.clear();
    isimAra.clear();
  }
  return y;
}
static void kalanSoyle() { // the picture closes, or goes to another network: said now, or it would be said nowhere
  const std::wstring y = odaKalanAl();
  if (y.empty()) return;
  gunluk("kapanirken soylendi: %s", dar(y).c_str());
  if (!denetim && agKlasor.empty()) MessageBoxW(nullptr, gorunen(D(L"Bıraktığın işin sonucu:\n\n") + y).c_str(), L"JJ", MB_OK | MB_ICONINFORMATION | MB_TOPMOST | MB_SETFOREGROUND);
}
// The list of names, read again for a name that is waited for (OdaYine). In a thread of its own: nobody pressed anything, so the window takes keys and clicks meanwhile
struct YineCevap {
  bool var = false;
  int oda = 0, liste = 0;
  DWORD kod = 0;
  std::string l;
  KasaYeri yer;
};
static std::mutex odaYineKilit;
static YineCevap odaYineCevap;
static std::atomic<bool> odaYineOkunuyor{false};
static int odaYineBoy = 0; // the height at the last reading
static bool odaIsimHata = false; // where the names belong stands why they could not be read
static void odaYineKur() { // the list was read once: go on with the next blocks, if there is something to wait for
  if (!ozPencere || ozRenk != 3) return;
  if (odaYine.empty()) KillTimer(ozPencere, LISTE_SAAT);
  else SetTimer(ozPencere, LISTE_SAAT, 1000, nullptr);
}
static void isimSayfaYaz();
// The list was read, and has the name of which the page says that the network has not shown it: from there on it says what the list shows, wherever that sentence stands or waits
static void isimListede(const std::string& liste, const KasaYeri& yer) {
  const IsimAcik a = isimSayfa.acik;
  if (isimSayfa.hal != 2 || a.yeni.empty() || !ayniKasa(yer, a.yer) || !isimGeldi(liste, a.ad) || isimSatiri(liste, a.ad.ad).find("  (account " + std::to_string(a.yer.hesap) + ")") == std::string::npos) return;
  isimSayfa.acik = {};
  isimSayfa.alindi = true;
  const std::wstring once = odaSozu(a.soz, 0), simdi = odaSozu(a.yeni, 0);
  auto degis = [&](std::wstring& s) {
    if (const size_t j = s.find(once); j != std::wstring::npos) s.replace(j, once.size(), simdi);
  };
  degis(isimSayfa.soz);
  degis(odaDurumYazi);
  degis(odaSonucSoz);
  for (OdaKalan& k : odaKalan) degis(k.yazi);
  gunluk("isim: liste gosteriyor");
  if (!ozPencere || ozRenk != 3 || odaSonuyor || odaAciliyor) return;
  odaYerlesim();
  odaYenile();
  isimSayfaYaz();
}
static void odaYineOku() { // LISTE_SAAT
  if (beklenen > 0 || odaIste || !IsWindowEnabled(ozPencere)) return;
  YineCevap c;
  {
    std::lock_guard<std::mutex> k(odaYineKilit);
    std::swap(c, odaYineCevap);
  }
  if (c.var && c.oda == odaNo && c.liste == odaListeNo && c.yer == simdikiKasa()) {
    for (OdaYine& y : odaYine) y.kac--;
    if (!c.kod) { // an answer that is none leaves the list as it is
      const bool baska = odaIsimHata || c.l != odaIsimListe;
      odaIsimHata = false;
      odaYineBak(c.l);
      if (baska) {
        const std::wstring duran = odaDurumYazi; // what stands below the button stays as it is
        odaListeKur(OZELLIK[ozRenk].acilis, c.l, c.yer);
        odaDurumYazi = duran;
        gunluk("oda listesi yine okundu: %d satir", (int)odaSatirlar.size());
        odaYenile();
      }
      isimListede(c.l, c.yer);
    }
    odaYine.erase(std::remove_if(odaYine.begin(), odaYine.end(), [](const OdaYine& y) { return y.kac <= 0; }), odaYine.end());
    odaYineKur();
  }
  if (odaYine.empty() || odaYineOkunuyor || odaYineBoy == agBoy || !agVar) return;
  odaYineBoy = agBoy;
  odaYineOkunuyor = true;
  isci("isim listesi", [oda = odaNo, liste = odaListeNo, yer = simdikiKasa()] {
    struct Bit {
      ~Bit() { odaYineOkunuyor = false; }
    } bit;
    YineCevap y{true, oda, liste, 0, "", yer};
    y.l = cuzdanKomutu({"names"}, "", y.kod, "", yer);
    std::lock_guard<std::mutex> k(odaYineKilit);
    odaYineCevap = y;
  });
}
// result of a job: list commands to the left, others below the button; if it was done the list on the left is renewed
// arkadan: it was done in the background, while keys and clicks were taken; the list is read there too · dendi: a notice was given for it already
static void odaSonuc(const std::string& komut, const std::string& c, DWORD kod, const KasaYeri& yer, bool arkadan, bool dendi) {
  if (odaListeIsi(komut)) {
    odaDurumSil();
    odaListeKur(komut, c, yer);
  } else {
    const std::wstring bu = odaSozu(c, kod);
    odaSonucYaz(bu);
    const bool yeniden = komut == "send-again"; // whatever came of it, its line in the list can be another one by now
    const char* acilis = yeniden && odaListeTur == "history" ? "history" : OZELLIK[ozRenk].acilis;
    if (!kod && arkadan) {
      odaYineBoy = -1; // now, and not only with the next block
      odaYineKur();
      odaYineOku();
    } else if ((!kod || yeniden) && acilis) {
      DWORD k2;
      const int renk = ozRenk;
      const int no = odaNo;
      const KasaYeri simdi = simdikiKasa();
      const bool isimler = !strcmp(acilis, "names");
      odaYineBoy = agBoy;
      odaYazilan.push_back(bu);
      const std::string l = cuzdanKomutu({acilis}, "", k2, "", simdi);
      if (!odaYazilan.empty()) odaYazilan.pop_back();
      if (no == odaNo && !kazmaAcik && (!k2 || !(isimler || yeniden))) odaListeKur(acilis, l, simdi); // names that could not be read are not gone
      if (no == odaNo && isimler) {
        if (!k2) {
          odaIsimHata = false;
          odaYineBak(l);
        }
        odaYineKur();
      }
      if (no != odaNo) {
        if (std::any_of(odaKalan.begin(), odaKalan.end(), [&](const OdaKalan& k) { return k.oda == renk && k.yazi.find(bu) != std::wstring::npos; })) isHaberi(renk); // it waits already, with one that nobody had seen (ozellikAc)
        else odaKalanVer(renk, bu);
        return;
      }
      std::wstring gitmeyen; // the sending can have ended before it was known: it stays below the result
      for (size_t a = 0; a < odaDurumYazi.size();) {
        const size_t j = std::min(odaDurumYazi.find(L'\n', a), odaDurumYazi.size());
        for (const wchar_t* ne : {D(L"Gitmedi: "), D(L"Gitmeyebilir: "), D(L"Ödenmiş olabilir: "), D(L"Yerinde başka bir işlem bekliyor: "), D(L"UYARI: ")})
          if (!odaDurumYazi.compare(a, wcslen(ne), ne)) satirKat(gitmeyen, odaDurumYazi.substr(a, j - a - (j > a && odaDurumYazi[j - 1] == L'\r')));
        a = j + 1;
      }
      odaDurumYazi = odaSonucSoz; // with those that came meanwhile
      satirKat(odaDurumYazi, gitmeyen);
      if (isimler && !k2) isimListede(l, simdi);
    }
    odaGorulmedi = !odaOnde();
    if (!odaGorulmedi) haberGeri(HB_SONUC, ozRenk);
    else if (!dendi || !haberDuruyor(HB_SONUC, ozRenk)) isHaberi(ozRenk);
  }
  odaYenile();
}
static int isRengi(const std::string& komut) { return komut == "send" || komut == "send-again" ? 0 : komut == "msg-send" ? 1 : komut == "mail-send" ? 2 : 3; } // the room in which that work is done
static void odaBitti(int no, const std::string& komut, const std::string& c, DWORD kod, const KasaYeri& yer, bool belirsiz) { // no: the room in which the work began
  const std::wstring y = isBit(isRengi(komut), komut, kod, odaSozu(c, kod), belirsiz);
  if (no == odaNo) odaSonuc(komut, c, kod, yer);
  else if (!odaListeIsi(komut)) odaKalanVer(isRengi(komut), y);
}
static void odaKopya(int i) { // line of an account or transaction: the full address goes to the clipboard
  std::wstring a = odaSatirlar[i].adres;
  const bool hesap = !odaSatirlar[i].metin.empty();
  if (hesap) {
    DWORD kod = 0;
    const int no = odaNo;
    std::string t = cuzdanHam({"address", dar(odaSatirlar[i].metin)}, "", kod, odaListeYer);
    if (no != odaNo) return;
    while (!t.empty() && isspace((unsigned char)t.back())) t.pop_back();
    if (kod || !jj1Dogru(t)) {
      odaDurum(D(L"Hesabın adresi okunamadı."));
      return;
    }
    a = genis(t);
  }
  if (a.empty()) return;
  if (!panoyaKoy(a)) return odaDurum(D(L"Kopyalanamadı; yeniden dene."));
  odaDurum((hesap ? D(L"Hesabının adresi kopyalandı: ") : D(L"Karşı tarafın adresi kopyalandı: ")) + a);
}
static void odaListeGetir(const char* komut) {
  DWORD k;
  odaDurum(D(L"Okunuyor…"));
  const int no = odaNo;
  const KasaYeri yer = simdikiKasa();
  const std::string c = cuzdanKomutu({komut}, "", k, "", yer);
  if (no == odaNo && ozCikti) {
    odaDurumSil();
    odaListeKur(komut, c, yer);
  }
}
#ifdef JJ_DENETIM
static int denemeYine = -1; // check build: the answer to the question about a payment that is handed over again
static std::wstring denemeYineSoru; // and what was asked
#endif
static bool yineSor(const std::wstring& soru) {
#ifdef JJ_DENETIM
  denemeYineSoru = soru;
  if (denemeYine >= 0) return denemeYine == 1;
#endif
  return sorSor(ozPencere, soru, D(L"Yeniden verilsin mi?"), D(L"Yeniden ver")) == Yanit::evet;
}
// hands a kept payment over again, after a question: a line of a list is clicked easily, and what has gone cannot be called back
static void yineVer(const Yine& y) {
  if (beklenen > 0 || !ozPencere) return;
  const KasaYeri yer = simdikiKasa();
  const int no = odaNo, renk = ozRenk;
  const Odeme& o = y.odeme;
  std::wstring soru = o.ne.empty() ? std::wstring(D(L"Bu cüzdanın önceki işlemi düğüme yeniden verilsin mi?"))
                      : o.isim     ? yerlestir(D(L"{1} için imzaladığın devir düğüme yeniden verilsin mi?\n\nYeni sahibi: {2}\nİmzalandığı an: {3}"), {genis(o.ne), genis(o.kime), genis(o.an)})
                                   : yerlestir(D(L"{1} ödemen düğüme yeniden verilsin mi?\n\nAlıcı: {2}\nİmzalandığı an: {3}"), {genis(o.ne), genis(o.kime), genis(o.an)});
  soru += D(L"\n\nYeni bir işlem değildir: yalnız bir kez yapılır, parola istenmez. Düğüm aldıktan sonra geri çağrılamaz.");
  if (y.yenisiVar) soru += D(L"\n\nOnun yerine bir yenisini istemiştin. İkisinden yalnız biri ödenir; bunu verirsen yenisi gitmeyebilir.");
  if (!yineSor(soru)) return;
  if (!(simdikiKasa() == yer)) { // the network was changed while the question stood there: that is another wallet
    if (no == odaNo) odaDurum(genis(std::string(ZINCIR_BASKA())));
    return;
  }
  if (no == odaNo) odaDurum(D(L"Çalışıyor, birkaç saniye sürer…"));
  DWORD kod = 0;
  const std::string c = cuzdanKomutu({"send-again", y.id}, "", kod, "", yer);
  if (no == odaNo) odaSonuc("send-again", c, kod, yer);
  else odaKalanVer(renk, odaSozu(c, kod));
}
static void yineSec(const std::string& id) { // the line of a list
  std::optional<Yine> y;
  {
    std::lock_guard<std::mutex> k(yineKilit);
    for (const Yine& x : yineler)
      if (x.id == id) y = x;
  }
  if (y) yineVer(*y);
}
static void odaDuranSoz(const std::wstring& duran) { // what was said of the room, and not of a form or a tab, stays: what became of work elsewhere, and that the node is silent as long as it is
  std::wstring soz;
  satirKat(soz, odaBaskaSoz);
  for (size_t a = 0; a < soz.size();) {
    const size_t j = std::min(soz.find(L'\n', a), soz.size());
    if (satirVar(duran, soz.substr(a, j - a))) odaSatirEkle(soz.substr(a, j - a));
    a = j + 1;
  }
  if (odaSustu && satirVar(duran, odaSusSon)) odaSatirEkle(odaSusSon);
}
static void odaSekmeSec(int i) {
  if (i < 0 || i > 4 || !OZELLIK[ozRenk].sekme[i] || !ozPencere) return;
  if (i != odaSekme) {
    odaCizgiX0 = odaCizgiX;
    odaCizgiG0 = odaCizgiG;
    odaCizgiBas = simdiMs();
  } // the line slides from where it is to the new tab
  {
    const bool k = kazmaSekmesi(OZELLIK[ozRenk].komut[i]);
    kazmaEvet = false;
    const bool once = kazmaAcik;
    if (k && !once) {
      kazmaSakla = odaSatirlar;
      kazmaMetin = genisMetin(alanOku(ozCikti));
    }
    kazmaAcik = k;
    if (k) {
      if (!once) {
        std::lock_guard<std::mutex> kl(agKilit);
        kazmaCevap.clear();
      }
      kazmaBak();
    } else if (once) {
      odaListeSil();
      odaSatirlar = kazmaSakla;
      kazmaSakla.clear();
      odaListeBas = 0;
      SetWindowTextW(ozCikti, kazmaMetin.c_str());
      ShowWindow(ozCikti, odaSatirlar.empty() ? SW_SHOWNA : SW_HIDE);
    }
  }
  odaSekme = i;
  const std::wstring duran = std::exchange(odaDurumYazi, std::wstring());
  odaYerlesim();
  if (ozRenk == 0 && !kazmaAcik) {
    const char* liste = !strcmp(OZELLIK[0].komut[i], "history") ? "history" : "balance";
    const int no = odaNo;
    if (odaListeTur != liste) odaListeGetir(liste);
    if (no != odaNo) return;
  } // the list on the left follows the tab
  if (odaHazir) { // and only now, for the reading takes the line for itself: the text in this tab was given to a job already; it was written for another account
    odaIsSozu();
    if (ozRenk == 1) odaDuranSoz(duran);
    if (hesapOnce >= 0) odaSatirEkle(odaHesapSoz);
    odaKalanSoz();
  }
  odaYenile();
  if (odaCizgiBas >= 0) SetTimer(ozPencere, 2, 15, nullptr);
  if (!odaHazir) return; // nobody sees this room yet: no key goes there (odaVar)
  HWND odak = ozAna;
  for (int k = 2; k >= 0; k--)
    if (odaAlanAcik[k] && alanYazilir(k)) odak = ozAlan[k];
  odakVer(odak);
}
// answer to the open message or mail: goes to the "write" tab and puts in the sender's FULL ADDRESS (the name may have changed hands since; the answer
// has to go to whoever wrote), for mail the subject becomes "Yanıt: ...". The open record stays on the left: it can be read while writing.
static void odaCevapYaz() {
  if (odaAcikSatir < 0 || odaAcikSatir >= (int)odaSatirlar.size() || !ozAlan[0]) return;
  const OdaSatir r = odaSatirlar[odaAcikSatir];
  if (r.uyari) return;
  if (r.tur == 1) { // the form beside a conversation is that person's already
    if (odaSekme) odaSekmeSec(0);
    if (!denemeKay && ozAlan[1]) SetFocus(ozAlan[1]);
    return odaYenile();
  }
  std::wstring hedef = !r.adres.empty() ? r.adres
                                        : (r.ad.find(L'.') != std::wstring::npos && r.ad.find(L'\u2026') == std::wstring::npos
                                               ? r.ad
                                               : L""); // an old wallet program gives no address: the name, if there is one
  if (hedef.empty()) {
    odaDurum(D(L"Bu kaydı yazanın tam adresi bilinmiyor; cevap yazılamıyor."));
    return;
  }
  odaSekmeSec(0);
  SetWindowTextW(ozAlan[0], hedef.c_str());
  if (r.tur == 2 && ozAlan[1]) {
    std::wstring k = r.konu.rfind(D(L"Yanıt: "), 0) == 0 ? r.konu : D(L"Yanıt: ") + r.konu;
    SetWindowTextW(ozAlan[1], k.c_str());
  }
  HWND yaz = ozAlan[r.tur == 2 ? 2 : 1];
  if (yaz && !denemeKay) SetFocus(yaz);
  odaDurum(r.ad + D(L" için cevap yazıyorsun; alıcı bu kaydı yazan adres."));
}
// Every way to copy or cut in a field ends in WM_COPY or WM_CUT: Ctrl+C, Ctrl+X, Ctrl+Insert, Shift+Delete and the menu of the field. What is marked goes the way of everything else that is copied (clipboard.h):
// Windows' own field would keep it in the memory of the picture. ozel: a text that is not to stay on the clipboard
enum AlanKopya { AK_DEGIL, AK_BOS, AK_OLDU, AK_OLMADI }; // no copying · nothing is marked · it stands there · it does not, and is not cut either
static AlanKopya alanKopyala(HWND h, UINT m, bool ozel) {
  if ((m != WM_COPY && m != WM_CUT) || SendMessageW(h, EM_GETPASSWORDCHAR, 0, 0)) return AK_DEGIL; // Windows refuses it for a password that is hidden
  DWORD bas = 0, son = 0;
  SendMessageW(h, EM_GETSEL, (WPARAM)&bas, (LPARAM)&son);
  const Silinen<std::wstring> y = alanHam(h);
  if (bas >= son || bas >= y.size()) return AK_BOS;
  const Silinen<std::wstring> parca(y.data() + bas, std::min<size_t>(son, y.size()) - bas);
  if (ozel) panoOda = odaNo; // before it is tried (panoDurur)
  if (!panoyaKoy(parca, ozel)) return AK_OLMADI;
  if (m == WM_CUT && !(GetWindowLongW(h, GWL_STYLE) & ES_READONLY)) SendMessageW(h, WM_CLEAR, 0, 0); // it can be undone, as before
  return AK_OLDU;
}
static bool alanOzel(HWND h) { // the text of a message; subject and text of a mail, also of one that is read
  return h == ozCikti ? ozRenk == 1 || ozRenk == 2 : h && ((ozRenk == 1 && h == ozAlan[1]) || (ozRenk == 2 && (h == ozAlan[1] || h == ozAlan[2])));
}
static void alanKopyaSozu(AlanKopya k, bool ozel) { // below what stands there: that can be the address of a name, or that nobody knows whether something has gone
  const std::wstring oldu = D(L"Kopyalandı; bu odadan çıkınca panodan silinir."), olmadi = D(L"Kopyalanamadı; yeniden dene.");
  satirCikar(odaDurumYazi, oldu);
  satirCikar(odaDurumYazi, olmadi);
  if (k == AK_OLMADI || ozel) odaSatirEkle(k == AK_OLMADI ? olmadi : oldu);
  odaYenile();
}
// text fields: drawn again as a whole at every change because of the pattern behind them (no traces)
static LRESULT CALLBACK alanIslem(HWND h, UINT m, WPARAM w, LPARAM l) {
  if (m == WM_MOUSEWHEEL && (GetWindowLongW(h, GWL_STYLE) & ES_MULTILINE)) {
    SendMessageW(h, EM_LINESCROLL, 0, -3 * GET_WHEEL_DELTA_WPARAM(w) / 120);
    InvalidateRect(h, nullptr, TRUE);
    return 0;
  } // the wheel moves a field with many lines by three
  if (m == WM_COPY || m == WM_CUT) {
    const bool ozel = alanOzel(h);
    if (const AlanKopya k = alanKopyala(h, m, ozel); k != AK_DEGIL) {
      if (k != AK_BOS) alanKopyaSozu(k, ozel);
      InvalidateRect(h, nullptr, TRUE);
      return 0;
    }
  }
  LRESULT s = CallWindowProcW(alanEski, h, m, w, l);
  if (m == WM_SETFOCUS || m == WM_KILLFOCUS)
    SetTimer(GetParent(h), 2, 15, nullptr); // the focus has changed: a line below will light up / go out (odaUstCiz)
  if (m == WM_CHAR || m == WM_KEYDOWN || m == WM_MOUSEWHEEL || m == WM_VSCROLL || m == WM_LBUTTONDOWN || m == WM_LBUTTONUP || m == WM_SETTEXT ||
      m == WM_PASTE || m == WM_CUT || m == WM_KILLFOCUS || m == WM_SETFOCUS || (m == WM_MOUSEMOVE && (w & MK_LBUTTON)))
    InvalidateRect(h, nullptr, TRUE);
  return s;
}
// ---- drawings on top: the sliding line of the chosen tab and the lit line of the field with the focus. Not worked into the window's image but drawn on the window;
// what is below is put back from the image each time. Slide and light go on with timer 2 of ozPencere (15 ms).
static int odaOdakBul() { // 0..2 fields · 3 password · 4 account · -1 none (odaOdakZorla: check build)
  if (odaOdakZorla > -2) return odaOdakZorla;
  HWND f = GetFocus();
  if (!f) return -1;
  for (int i = 0; i < 3; i++)
    if (f == ozAlan[i]) return i;
  if (f == ozParola) return 3;
  if (f == ozHesap) return 4;
  return -1;
}
static bool odaOdakYeri(int o, RECT& r) {
  if (o >= 0 && o < 3 && odaAlanAcik[o]) {
    r = odaAlanYeri[o];
    return true;
  }
  if (o == 3 && odaParolaAcik) {
    r = odaParolaYeri;
    return true;
  }
  if (o == 4 && odaHesapAcik) {
    r = odaHesapYeri;
    return true;
  }
  return false;
}
static void odaUstCiz(HDC dc) {
  if (!odaDC || !ozPencere) return;
  const double simdi = simdiMs();
  {
    int sag = penW - ow(154), sx = sag - ow(894), y0 = odaSekmeAlt - ow(1) - 4, y1 = odaSekmeAlt + ow(1) + 5;
    BitBlt(dc, sx - 4, y0, sag - sx + 8, y1 - y0, odaDC, sx - 4, y0, SRCCOPY); // tab line: slides from its old place to the new one
    const RECT& r = odaSekmeYeri[odaSekme];
    float hx = (float)r.left, hg = (float)(r.right - r.left - ow(6)), k = odaCizgiBas < 0 ? 1.f : yumusak((float)((simdi - odaCizgiBas) / 260));
    odaCizgiX = odaCizgiX0 + (hx - odaCizgiX0) * k;
    odaCizgiG = odaCizgiG0 + (hg - odaCizgiG0) * k;
    if (k >= 1) {
      odaCizgiBas = -1;
      odaCizgiX0 = hx;
      odaCizgiG0 = hg;
    }
    Gdiplus::Graphics g(dc);
    Gdiplus::SolidBrush vurgu(odaAcikTon(1)), hale(odaAcikTon(0.10f));
    for (int h = 3; h >= 1; h--) g.FillRectangle(&hale, odaCizgiX - h, (float)(odaSekmeAlt - ow(1) - h), odaCizgiG + 2 * h, (float)(ow(2) + 2 * h));
    g.FillRectangle(&vurgu, odaCizgiX, (float)(odaSekmeAlt - ow(1)), odaCizgiG, (float)ow(2));
  }
  {
    int o = odaOdakBul();
    if (o != odaOdak) {
      odaOdak = o;
      odaOdakBas = simdi;
    } // field with the focus: its line fills from left to right with the light of the colour
    if (odaOdakEski.right > odaOdakEski.left)
      BitBlt(dc, odaOdakEski.left, odaOdakEski.top, odaOdakEski.right - odaOdakEski.left, odaOdakEski.bottom - odaOdakEski.top, odaDC,
             odaOdakEski.left, odaOdakEski.top, SRCCOPY);
    RECT r;
    if (odaOdakYeri(odaOdak, r)) {
      float k = odaOdakBas < 0 ? 1.f : yumusak((float)((simdi - odaOdakBas) / 240));
      if (k >= 1) odaOdakBas = -1;
      const int y = r.bottom + ow(8);
      odaOdakEski = RECT{r.left - 6, y - 6, r.right + 6, y + 8};
      BitBlt(dc, odaOdakEski.left, odaOdakEski.top, odaOdakEski.right - odaOdakEski.left, odaOdakEski.bottom - odaOdakEski.top, odaDC,
             odaOdakEski.left, odaOdakEski.top, SRCCOPY);
      Gdiplus::Graphics g(dc);
      Gdiplus::SolidBrush vurgu(odaAcikTon(1)), hale(odaAcikTon(0.09f));
      const float gen = (float)(r.right - r.left) * k;
      for (int h = 3; h >= 1; h--) g.FillRectangle(&hale, (float)(r.left - h), (float)(y - h), gen + 2 * h, (float)(1 + 2 * h));
      g.FillRectangle(&vurgu, (float)r.left, (float)y, gen, (float)std::max(1, ow(1.5f)));
    } else {
      odaOdakEski = RECT{0, 0, 0, 0};
      odaOdakBas = -1;
    }
  }
}
static bool odaUstSuruyor() { return odaCizgiBas >= 0 || odaOdakBas >= 0; }
// while the room is open real events of that colour run along the branches (on the window, outside the fields)
static void odaIsikCiz(float dt) {
  if (!ozPencere || !odaDC || (odaIsiklar.empty() && odaIsikEski.empty())) return;
  HDC dc = GetDC(ozPencere);
  const bool silindi = !odaIsikEski.empty();
  for (auto& r : odaIsikEski) BitBlt(dc, r.left, r.top, r.right - r.left, r.bottom - r.top, odaDC, r.left, r.top, SRCCOPY);
  odaIsikEski.clear();
  if (silindi) odaUstCiz(dc);
  const std::vector<YaziYeri> yazilar = odaYaziYerleri();
  {
    Gdiplus::Graphics g(dc);
    g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    Gdiplus::Color ton = odaAcikTon(1);
    for (size_t i = odaIsiklar.size(); i--;) {
      OdaIsik& s = odaIsiklar[i];
      s.t += dt * s.hiz;
      if (s.t >= 1) {
        odaIsiklar.erase(odaIsiklar.begin() + i);
        continue;
      }
      if (s.t < 0) continue;
      float x, y;
      yolda(yollar[s.uc], s.t, x, y);
      float sxp = oJ1x + (float)(x - GX) * oS1, syp = oJ1y + (float)(y - GY) * oS1, yc = (float)ow(4);
      int ix = std::clamp((int)sxp, 0, sahneW - 1), iy = std::clamp((int)syp, 0, sahneH - 1);
      float mk = odaMaske.empty() ? 1.f : odaMaske[(size_t)iy * sahneW + ix] / 255.f;
      float px = sxp + sahneX - penX, py = syp + sahneY - penY;
      const int rr = (int)(yc * 6) + 2;
      mk *= std::clamp((odaYaziUzakligi(yazilar, px, py) - rr) / ow(40), 0.f, 1.f); // never under a text: it goes out before
      if (mk < 0.05f) continue;
      for (int h = 3; h >= 1; h--) {
        Gdiplus::SolidBrush f(
            Gdiplus::Color((BYTE)((h == 1 ? 240 : 34) * mk), h == 1 ? 255 : ton.GetR(), h == 1 ? 255 : ton.GetG(), h == 1 ? 255 : ton.GetB()));
        float rr = yc * (h == 1 ? 0.8f : h * 1.9f);
        g.FillEllipse(&f, px - rr, py - rr, 2 * rr, 2 * rr);
      }
      odaIsikEski.push_back(RECT{(int)px - rr, (int)py - rr, (int)px + rr, (int)py + rr});
    }
  }
  ReleaseDC(ozPencere, dc);
}
static void
odaDugmeCiz(const DRAWITEMSTRUCT* di) { // tabs and "Dışarı çık" are plain text; the main button is filled with the colour, with soft corners
  HWND d = di->hwndItem;
  int g = di->rcItem.right, y = di->rcItem.bottom;
  POINT p{0, 0};
  MapWindowPoints(d, ozPencere, &p, 1);
  HDC dc;
  HBITMAP bm = odaYuzey(dc, g, y, nullptr);
  BitBlt(dc, 0, 0, g, y, odaDC, p.x, p.y, SRCCOPY);
  {
    Gdiplus::Graphics gr(dc);
    gr.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    gr.SetTextRenderingHint(Gdiplus::TextRenderingHintAntiAliasGridFit);
    wchar_t yazi[80] = L"";
    GetWindowTextW(d, yazi, 80);
    bool basili = (di->itemState & ODS_SELECTED) != 0, odak = (di->itemState & ODS_FOCUS) != 0;
    const float* c = R4[ozRenk];
    Gdiplus::FontFamily aile(L"Segoe UI");
    Gdiplus::StringFormat orta;
    orta.SetAlignment(Gdiplus::StringAlignmentCenter);
    orta.SetLineAlignment(Gdiplus::StringAlignmentCenter);
    if (d == ozAna) {
      Gdiplus::GraphicsPath yol;
      yuvarlak(yol, Gdiplus::RectF(1, 1, g - 2.f, y - 2.f), (float)ow(15));
      Gdiplus::LinearGradientBrush dolgu(
          Gdiplus::PointF(0, 0), Gdiplus::PointF((float)g, (float)y),
          Gdiplus::Color(255, (BYTE)(c[0] + (255 - c[0]) * 0.30f), (BYTE)(c[1] + (255 - c[1]) * 0.30f), (BYTE)(c[2] + (255 - c[2]) * 0.30f)),
          Gdiplus::Color(255, (BYTE)(c[0] * 0.86f), (BYTE)(c[1] * 0.86f), (BYTE)(c[2] * 0.86f)));
      if (di->itemState & ODS_DISABLED) {
        Gdiplus::SolidBrush sonuk(Gdiplus::Color(34, 255, 255, 255)), ys(Gdiplus::Color(190, 255, 255, 255));
        gr.FillPath(&sonuk, &yol);
        Gdiplus::Font f(&aile, (float)ow(18), Gdiplus::FontStyleBold, Gdiplus::UnitPixel);
        gr.DrawString(yazi, -1, &f, Gdiplus::RectF(0, 0, (float)g, (float)y), &orta, &ys);
      } else if (!odaEksikYazi.empty()) { // something is still missing: dark, without the colour. A press goes to the empty field
        Gdiplus::SolidBrush koyu(Gdiplus::Color(150, 14, 7, 30)), ys(Gdiplus::Color(224, 255, 255, 255));
        gr.FillPath(&koyu, &yol);
        Gdiplus::Pen k(Gdiplus::Color(odak ? 210 : 90, 255, 255, 255), odak ? 1.6f : 1.f);
        gr.DrawPath(&k, &yol);
        Gdiplus::Font f(&aile, (float)ow(18), Gdiplus::FontStyleRegular, Gdiplus::UnitPixel);
        gr.DrawString(yazi, -1, &f, Gdiplus::RectF(0, 0, (float)g, (float)y), &orta, &ys);
      } else {
        gr.FillPath(&dolgu, &yol);
        Gdiplus::Pen isik(Gdiplus::Color(80, 255, 255, 255), 1.f);
        gr.DrawLine(&isik, (float)ow(15), 1.5f, (float)(g - ow(15)), 1.5f);
        if (basili) {
          Gdiplus::SolidBrush b(Gdiplus::Color(64, 10, 4, 24));
          gr.FillPath(&b, &yol);
        }
        if (odak) {
          Gdiplus::Pen k(Gdiplus::Color(210, 255, 255, 255), 1.6f);
          gr.DrawPath(&k, &yol);
        }
        float parlak = isiklilik(c[0] + (255 - c[0]) * 0.1f, c[1] + (255 - c[1]) * 0.1f, c[2] + (255 - c[2]) * 0.1f);
        Gdiplus::SolidBrush yb(parlak > 0.19f ? Gdiplus::Color(255, 26, 13, 46) : Gdiplus::Color(255, 255, 255, 255));
        Gdiplus::Font f(&aile, (float)ow(18), Gdiplus::FontStyleBold, Gdiplus::UnitPixel);
        gr.DrawString(yazi, -1, &f, Gdiplus::RectF(0, 0, (float)g, (float)y), &orta, &yb);
      }
    } else if (d == ozYine) { // quiet beside the main one: an edge and no colour
      Gdiplus::GraphicsPath yol;
      yuvarlak(yol, Gdiplus::RectF(1, 1, g - 2.f, y - 2.f), (float)ow(15));
      Gdiplus::SolidBrush koyu(Gdiplus::Color(basili ? 190 : 110, 14, 7, 30)), ys(Gdiplus::Color(255, 255, 255, 255));
      gr.FillPath(&koyu, &yol);
      Gdiplus::Pen k(Gdiplus::Color(odak ? 230 : 130, 255, 255, 255), odak ? 1.8f : 1.f);
      gr.DrawPath(&k, &yol);
      Gdiplus::Font f(&aile, (float)ow(18), Gdiplus::FontStyleRegular, Gdiplus::UnitPixel);
      gr.DrawString(yazi, -1, &f, Gdiplus::RectF(0, 0, (float)g, (float)y), &orta, &ys);
    } else if (d == ozAyar[0] || d == ozAyar[1]) { // minus and plus; dim at the limit
      const bool arti = d == ozAyar[1], sinir = arti ? agCekirdek >= agCekirdekVar : agCekirdek <= 1;
      const float m = g / 2.f, u = (float)ow(7);
      Gdiplus::Pen k(Gdiplus::Color(sinir ? 90 : 255, 255, 255, 255), std::max(1.f, 2.f * penS)),
          h(Gdiplus::Color(basili || odak ? 220 : 90, 255, 255, 255), odak ? 1.6f : 1.f);
      Gdiplus::GraphicsPath yol;
      yuvarlak(yol, Gdiplus::RectF(1, 1, g - 2.f, y - 2.f), (float)ow(10));
      gr.DrawPath(&h, &yol);
      gr.DrawLine(&k, m - u, y / 2.f, m + u, y / 2.f);
      if (arti) gr.DrawLine(&k, m, y / 2.f - u, m, y / 2.f + u);
    } else if (d == ozAyar[2]) { // words on the left, switch on the right
      const bool acik = agBosta != 0;
      Gdiplus::Font f(&aile, (float)ow(18), Gdiplus::FontStyleRegular, Gdiplus::UnitPixel);
      Gdiplus::SolidBrush sb(Gdiplus::Color(255, 255, 255, 255));
      Gdiplus::StringFormat sola;
      sola.SetLineAlignment(Gdiplus::StringAlignmentCenter);
      gr.DrawString(acik ? D(L"Açık") : D(L"Kapalı"), -1, &f, Gdiplus::RectF((float)-ow(3), 0, (float)g, (float)y), &sola, &sb);
      const float en = (float)ow(46), yk = (float)ow(24), x0 = g - en - 2, y0 = (y - yk) / 2, t = yk - ow(8);
      Gdiplus::GraphicsPath yol;
      yuvarlak(yol, Gdiplus::RectF(x0, y0, en, yk), yk / 2);
      Gdiplus::SolidBrush z(acik ? odaAcikTon(1) : Gdiplus::Color(60, 255, 255, 255)),
          top(acik ? Gdiplus::Color(255, 26, 13, 46) : Gdiplus::Color(255, 255, 255, 255));
      gr.FillPath(&z, &yol);
      Gdiplus::Pen h(Gdiplus::Color(odak ? 255 : 110, 255, 255, 255), odak ? 1.8f : 1.f);
      gr.DrawPath(&h, &yol);
      gr.FillEllipse(&top, acik ? x0 + en - t - ow(4) : x0 + ow(4), y0 + ow(4), t, t);
    } else if (d == ozCik) {
      Gdiplus::Font f(&aile, (float)oyazi(15), Gdiplus::FontStyleRegular, Gdiplus::UnitPixel),
          fk(&aile, (float)odaTusYazi(), Gdiplus::FontStyleRegular, Gdiplus::UnitPixel);
      const CikisYeri yer = odaCikisYeri(gr, g, y);
      Gdiplus::SolidBrush sb(Gdiplus::Color(odak || basili ? 255 : 224, 255, 255, 255));
      Gdiplus::StringFormat saga;
      saga.SetAlignment(Gdiplus::StringAlignmentFar);
      saga.SetLineAlignment(Gdiplus::StringAlignmentCenter);
      saga.SetFormatFlags(Gdiplus::StringFormatFlagsNoWrap);
      gr.DrawString(yazi, -1, &f, yer.yazi, &saga, &sb);
      orta.SetFormatFlags(Gdiplus::StringFormatFlagsNoWrap);
      Gdiplus::GraphicsPath yol;
      yuvarlak(yol, yer.tus, (float)ow(6));
      Gdiplus::Pen k(Gdiplus::Color(70, 255, 255, 255), 1.f);
      gr.DrawPath(&k, &yol);
      gr.DrawString(L"Esc", -1, &fk, yer.tus, &orta, &sb);
    } else {
      bool secili = d == ozDugme[odaSekme];
      Gdiplus::Font f(&aile, (float)ow(18), Gdiplus::FontStyleRegular, Gdiplus::UnitPixel);
      Gdiplus::SolidBrush sb(Gdiplus::Color(secili || odak || basili ? 255 : 224, 255, 255, 255));
      Gdiplus::StringFormat sola;
      sola.SetLineAlignment(Gdiplus::StringAlignmentCenter);
      sola.SetFormatFlags(Gdiplus::StringFormatFlagsNoWrap);
      gr.DrawString(yazi, -1, &f, Gdiplus::RectF((float)-ow(3), 0, (float)(g + ow(20)), (float)y), &sola, &sb);
      if (ozRenk > 0 && ozRenk < 3 && d == ozDugme[1] && yeniKutu[ozRenk - 1] > 0) {
        Gdiplus::SolidBrush nb(odaAcikTon(1));
        const float n = (float)ow(7);
        gr.FillEllipse(&nb, g - n - 1, y * 0.22f, n, n);
      } // something is unread
    }
  }
  BitBlt(di->hDC, 0, 0, g, y, dc, 0, 0, SRCCOPY);
  DeleteDC(dc);
  DeleteObject(bm);
}
static void yerineOtur();
static void perdeAyarla();
static HWND odaOdakTut = nullptr; // the field of the room that had the keyboard when another program came to the front
// The stage and the room lie above everything only during the passage. Once inside the room is a window like any other, and another program can come to the front.
// Each window by itself: with its owner and what it owns (SWP_NOOWNERZORDER left out) Windows now and then leaves the stage as it was and still answers that it was done
static void odaKat(HWND h, bool ust) {
  if (h) SetWindowPos(h, ust ? HWND_TOPMOST : HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_NOOWNERZORDER);
}
static void odaUstte(bool ust) {
  odaKat(sahne, ust);
  odaKat(ozPencere, ust);
}
static bool denemeArkada = false; // check build: as if another program were in front; its windows are never in front themselves
static bool odaKucuk() { return ozPencere && IsIconic(ozPencere); } // it is in the taskbar: Windows+M, or a click on its button there
static void odaBuyut() { // chosen while it is in the taskbar: it comes back, and its curtain with it (WM_SIZE)
  if (odaKucuk()) ShowWindow(ozPencere, denemeKay ? SW_SHOWNOACTIVATE : SW_RESTORE);
}
static void odayaDon(HWND h) { // a question is over: back to the window that asked it
  if (h == ozPencere) odaBuyut();
  if (!denemeKay) SetForegroundWindow(h);
}
static bool odaOnde() { // the room is in front, or a window that belongs to it
  if (!sahne || !odaHazir || odaKucuk()) return false;
  if (denemeKay) return !denemeArkada;
  const HWND on = GetForegroundWindow();
  return on && GetAncestor(on, GA_ROOTOWNER) == sahne;
}
static void odaPanelBirak() { // before the room is destroyed: Windows would destroy the panels it owns too, and a wallet that is being made or a question is not over because the room is left
  if (!ozPencere) return;
  EnumThreadWindows(
      GetCurrentThreadId(),
      [](HWND h, LPARAM) -> BOOL {
        wchar_t sinif[16] = L"";
        if (GetWindow(h, GW_OWNER) == ozPencere && GetClassNameW(h, sinif, 16) && !wcsncmp(sinif, L"JJ", 2)) {
          SetWindowLongPtrW(h, GWLP_HWNDPARENT, 0);
          odaKat(h, true); // above the stage of the passage
        }
        return TRUE;
      },
      0);
}
static void odaPanelAl() { // arrived: the panels that are open belong to this room from now on. Not the window of a site's request: that one stays above every program
  EnumThreadWindows(
      GetCurrentThreadId(),
      [](HWND h, LPARAM) -> BOOL {
        wchar_t sinif[16] = L"";
        GetClassNameW(h, sinif, 16);
        for (const wchar_t* s : {L"JJOnay", L"JJUcret", L"JJDurum", L"JJTakas", L"JJKasa", L"JJKapanis"})
          if (!wcscmp(sinif, s) && !GetWindow(h, GW_OWNER)) {
            SetWindowLongPtrW(h, GWLP_HWNDPARENT, (LONG_PTR)ozPencere);
            odaKat(h, false);
          }
        return TRUE;
      },
      0);
}
static void odaArkayaKoy(HWND on) { // the user has gone to another program during the passage: the room goes below it, its panels between the two
  static HWND ust;
  ust = on;
  auto koy = [](HWND h) {
    SetWindowPos(h, ust, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_NOOWNERZORDER);
    ust = h;
  };
  std::vector<HWND> panel;
  EnumThreadWindows(
      GetCurrentThreadId(),
      [](HWND h, LPARAM l) -> BOOL {
        if (GetWindow(h, GW_OWNER) == ozPencere) ((std::vector<HWND>*)l)->push_back(h);
        return TRUE;
      },
      (LPARAM)&panel);
  for (HWND h : panel) koy(h);
  koy(ozPencere);
  koy(sahne);
}
static HWND odaBaskasi() { // the window of another program that is in front; not one that is above everything anyway, and not the desktop, which has nothing below it
  HWND on = GetForegroundWindow();
  if (on) on = GetAncestor(on, GA_ROOT);
  DWORD kim = 0;
  if (!on || !GetWindowThreadProcessId(on, &kim) || kim == GetCurrentProcessId() || (GetWindowLongPtrW(on, GWL_EXSTYLE) & WS_EX_TOPMOST)) return nullptr;
  wchar_t sinif[16] = L"";
  GetClassNameW(on, sinif, 16);
  return on == GetShellWindow() || !wcscmp(sinif, L"WorkerW") || !wcscmp(sinif, L"Progman") ? nullptr : on;
}
static void odaZeminKur() { // the web on its ground, for the stage and for the window of the room
  sahneCizgiYalniz = true;
  sahneKare(1);
  std::vector<uint32_t> cizgi(sahnePx, sahnePx + (size_t)sahneW * sahneH);
  sahneCizgiYalniz = false; // the branches without background: worked into the window's image
  sahneKare(1);
  odaDuran.assign(sahnePx, sahnePx + (size_t)sahneW * sahneH);
  sahneSun();
  odaTemelKur(cizgi);
}
static std::atomic<bool> odaKeskinGeldi{false}; // the web was drawn for a larger screen (odaKeskinKur)
static void odaVar() { // arrived inside: the fields appear
  gunluk("oda acildi: %.0f ms, %d kare", simdiMs() - odaBas, odaKareSayisi);
  odaZeminKur();
  odaStatikCiz();
  odaDesenKur();
  odaAciliyor = false;
  odaHazir = true;
  odaYaziBitti = false;
  odaTusBekle = true;
  odaKeskinGeldi = false; // it is what stands here
  odaVaris = simdiMs();
  if (ozPencere) {
    SetLayeredWindowAttributes(ozPencere, 0, 0, LWA_ALPHA);
    const bool soru = soruOnde(denemeKay ? denemeOnde : GetForegroundWindow()); // one that has opened on the way has the keys, and what is typed is the answer to it
    if (denemeKay) ShowWindow(ozPencere, SW_SHOWNA);
    else {
      ShowWindow(ozPencere, soru ? SW_SHOWNA : SW_SHOW);
      if (!soru) SetForegroundWindow(ozPencere);
    }
    HWND odak = ozAna;
    for (int k = 2; k >= 0; k--)
      if (odaAlanAcik[k] && alanYazilir(k)) odak = ozAlan[k];
    if (taslakOdak >= 0 && odaAlanAcik[taslakOdak]) odak = ozAlan[taslakOdak]; // where it was when the room was left
    if (soru) odaOdakTut = odak; // when it gets them (odakGeri)
    else odakVer(odak);
  }
  odaUstte(false); // after the room has come to the front, so that the taskbar does not show in between
  odaPanelAl();
  if (const HWND on = denemeKay ? nullptr : odaBaskasi()) {
    odaArkayaKoy(on);
    FlashWindow(ozPencere, TRUE);
  }
}
static void taslakAl();
static void taslakKal() { // a room that is still being entered goes again: nobody has seen yet that the text stands there, so it waits on
  if (ozPencere && (odaAciliyor || (odaHazir && !odaYaziBitti))) taslakAl();
}
static void odaSondur() { // the fields go
  oturumOdadanCik();
  odaSonuyor = true; // before the password goes: the room is not drawn again because of that
  if (ozParola) SetWindowTextW(ozParola, L"");
  EnableWindow(ozPencere, FALSE);
  KillTimer(ozPencere, 2);
  odaIsiklar.clear();
  odaHazir = false;
  odaSonBas = simdiMs();
  SetTimer(sahne, ODA_SAAT, 15, nullptr);
}
static void odaKapat() { // leave: the fields vanish, the view draws back
  if (!sahne || odaKapaniyor || odaSonuyor) return;
  const bool geride = odaHazir && !odaOnde();
  taslakKal();
  odaNo++;
  odaCikisBas = simdiMs();
  if (!geride) odaUstte(true); // before the panels are let go: they come to lie above it
  odaPanelBirak();
  if (geride) { // closed from the taskbar while another program is in front, or the room is only there: no passage over that program
    odaGorulmeyen();
    gunluk("oda kapandi: onde degildi");
    DestroyWindow(sahne);
    return;
  }
  if (ozPencere && odaHazir && odaYaziBitti) { // first the fields fade out softly (240 ms), then the view draws back
    odaSondur();
    return;
  }
  akisKes();
  if (ozPencere) DestroyWindow(ozPencere);
  odaIsiklar.clear();
  odaAciliyor = false;
  odaHazir = false;
  odaKapaniyor = true;
  odaBas = simdiMs();
  SetTimer(sahne, ODA_SAAT, 15, nullptr);
}
static const wchar_t* odaBosSoz() { // where the messages or mails will stand, as long as none were read
  if (!demo && !agVar) return agAciliyor ? D(L"Düğüm açılıyor") : D(L"Düğüme ulaşılamadı. JJ ağı bu bilgisayarda çalışıyor mu?");
  if (kasaYok()) return D(L"Henüz cüzdanın yok.");
  if (ozRenk == 1 && oturumda()) {
    if (oturumOkuyor()) return D(L"Okunuyor…");
    if (agSessiz()) return D(L"Düğüme ulaşılamadı. JJ ağı bu bilgisayarda çalışıyor mu?");
    return oturumOkunacak() ? D(L"Mesajların birazdan okunacak.") : D(L"Mesajlarını görmek için \"Mesajları oku\"ya bas."); // only what is owed comes by itself
  }
  return ozRenk == 1 ? D(L"Mesajlarını görmek için Konuşmalar'a geç ve kasa parolanı yaz.") : D(L"Maillerini görmek için Gelen kutusu'na geç ve kasa parolanı yaz.");
}
static std::wstring odaBosYazi; // the one that stands there
static void odaBosYaz();
static void odaKutuBasa() { // the room of messages or mails as it opens when something new is there: the received ones, and not the list that was read before
  if (ozRenk == 1) formGec(L"", L"");
  odaSekmeSec(1);
  mesajSil();
  odaListeSil();
  if (ozRenk == 1) mesajSatirlari(); // what was written and not sent stays in the list
  odaListeBas = 0;
  odaAcikSatir = -1;
  MoveWindow(ozCikti, odaCiktiYeri.left, odaListeUst(), odaCiktiYeri.right - odaCiktiYeri.left, odaCiktiYeri.bottom - odaListeUst(), FALSE);
  odaBosYaz();
  ShowWindow(ozCikti, odaSatirlar.empty() ? SW_SHOWNA : SW_HIDE);
  odaYenile();
  if (ozRenk == 1) oturumYenile(true);
}
static void odaBosYaz() {
  odaBosYazi = odaBosSoz();
  alanKoy(ozCikti, odaBosYazi.c_str());
}
static void odaBosBak() { // the network or the wallet is another one: the sentence follows, unless something else was written there meanwhile
  if (ozCikti && !OZELLIK[ozRenk].acilis && !odaBosYazi.empty() && alanOku(ozCikti) == dar(odaBosYazi)) odaBosYaz();
}
static void kartSaat();
static void odaEkranSaat();
static double odaYeniSon = 0, odaYeniAra = 0; // the open room was laid out anew: when, and how long the next one waits after it (odaEkranSaat)
static double odaYerBak = 0; // until then it is looked whether Windows has moved the room
static void odaSaat() {
  kartSaat(); // news of the other rooms
  double simdi = simdiMs();
  if (akisYolda()) return akisSaat();
  if (odaAciliyor) {
    float t = (float)((simdi - odaBas) * denemeGiris / 1500);
    bool kat;
    {
      std::lock_guard<std::mutex> k(odaKilit);
      kat = odaKatVar;
    }
    if (t >= 1 && kat) {
      odaVar();
      return;
    }
    odaKareSayisi++;
    sahneKare(std::min(t, kat ? 1.f : 0.35f));
    sahneSun(); // if the sharp drawing is late the growing waits; nothing blurred is enlarged
    if (!resimGizli && ana) {
      ShowWindow(ana, SW_HIDE);
      resimGizli = true;
      perdeAyarla();
    }
    return;
  }
  if (odaSonuyor) {
    float a = std::clamp((float)((simdi - odaSonBas) / 240), 0.f, 1.f);
    if (ozPencere) SetLayeredWindowAttributes(ozPencere, 0, (BYTE)(255 * (1 - yumusak(a))), LWA_ALPHA);
    if (a >= 1) {
      if (akisVar()) return akisBasla();
      odaSonuyor = false;
      if (ozPencere) DestroyWindow(ozPencere);
      odaAciliyor = false;
      odaKapaniyor = true;
      odaBas = simdi;
      gunluk("oda kapaniyor: alanlar sondu (%.0f ms)", simdi - odaCikisBas);
    }
    return;
  }
  if (odaKapaniyor) {
    float t = 1 - (float)((simdi - odaBas) / 850);
    if (t <= 0) {
      gunluk("oda kapandi: %.0f ms", simdi - odaCikisBas);
      DestroyWindow(sahne);
      return;
    }
    sahneKare(t);
    sahneSun();
    return;
  }
  if (!odaHazir) return;
  if (!odaYaziBitti) { // title and fields appear softly
    float a = std::clamp((float)((simdi - odaVaris) * denemeGiris / 420), 0.f, 1.f);
    if (ozPencere) SetLayeredWindowAttributes(ozPencere, 0, (BYTE)(255 * yumusak(a)), LWA_ALPHA);
    GdiFlush();
    memcpy(sahnePx, odaDuran.data(), odaDuran.size() * 4);
    if (a >= 1) {
      odaDuran.assign(sahnePx, sahnePx + (size_t)sahneW * sahneH);
      odaYaziBitti = true;
      SetTimer(sahne, ODA_SAAT, 33, nullptr);
      if (ozPencere) PostMessageW(ozPencere, WM_APP + 2, 0, 0);
    }
    sahneSun();
    return;
  }
  odaEkranSaat();
  odaIsikCiz(0.033f);
  if (odaSustu && (!agSessiz() || odaSusSon != odaSusYazi())) { // the node answers again, or something else is the matter now: the sentence is no longer true
    odaSustu = false;
    if (satirCikar(odaDurumYazi, odaSusSon)) { // what stands beside it stays
      odaYenile();
      odaIsSozu(); // it had taken the place of what became of the text that stands there
      if (hesapOnce >= 0) odaSatirEkle(odaHesapSoz);
    }
  }
  kenarSaat();
  if (!odaHazir) return; // it led on
  {
    static int sb = -1, sk = -1, sv = -1, sbk = -1, sm = -2, sn = -1;
    int m = agMaden < 0 ? -1
                        : agMaden + (kazmaAcik ? 2 * (agCekirdek + 100 * agBosta + 200 * agBekler + 400 * (agMaden != 1 ? 0 : agKazmaBekler ? -1 : agHiz.load())) : 0),
        b = agBoy, k = agKilitBoy, n = agNesil, v = agVar ? 1 + agUyari : 0, bk = agBekleyen;
    if (b != sb || k != sk || v != sv || bk != sbk || m != sm || n != sn) {
      bool ilk = sb < 0;
      if (kazmaAcik && !ilk) {
        if (b != sb || v != sv || n != sn) kazmaBak();
        odaYerlesim();
      }
      sm = m;
      sn = n;
      sb = b;
      sk = k;
      sv = v;
      sbk = bk;
      if (!ilk) odaBosBak();
      if (!ilk) odaYenile();
    }
  } // when the state of the network changes the line at the bottom is renewed
}
static LRESULT CALLBACK sahneIslem(HWND h, UINT m, WPARAM w, LPARAM l) {
  switch (m) {
  case WM_TIMER:
    if (w == ODA_SAAT) odaSaat();
    return 0;
  case WM_MOUSEACTIVATE: return MA_NOACTIVATE;
  case WM_KEYDOWN: // from room to room the keys are here
    if (w == VK_ESCAPE) odaKapat();
    return 0;
  case WM_CLOSE: odaKapat(); return 0;
  case WM_SYSCOMMAND:
    if ((w & 0xFFF0) == SC_KEYMENU) return 0; // Alt is let go after Alt+arrow
    break;
  case WM_DESTROY:
    KillTimer(h, ODA_SAAT);
    akisSil();
    odaBulanik.reset();
    sahne = nullptr;
    if (ozPencere) DestroyWindow(ozPencere);
    odaAciliyor = odaKapaniyor = odaHazir = odaSonuyor = false;
    haberDondu();
    haberSor();
    odaIsiklar.clear();
    {
      std::lock_guard<std::mutex> k(odaKilit);
      odaNesil++;
      odaKatVar = false;
      std::vector<OdaKat>().swap(odaKatlar);
      std::vector<uint32_t>().swap(odaDiger);
      std::vector<uint32_t>().swap(odaSecili);
    }
    std::vector<uint32_t>().swap(odaDuran);
    std::vector<uint8_t>().swap(odaMaske);
    std::vector<uint32_t>().swap(odaEkran);
    sahnePx = nullptr;
    if (sahneDC) {
      DeleteDC(sahneDC);
      sahneDC = nullptr;
    }
    if (sahneBmp) {
      DeleteObject(sahneBmp);
      sahneBmp = nullptr;
    }
    if (resimGizli && ana) {
      resimGizli = false; // first: the curtain comes back with the picture
      ShowWindow(ana, SW_SHOWNOACTIVATE);
      perdeAyarla();
      yerineOtur();
    }
    resimGizli = false;
    return 0;
  }
  return DefWindowProcW(h, m, w, l);
}
// Back from another program the keyboard is in the field where it was, or in the first open one. Left to Windows it would be in the window itself: letters go nowhere, and Enter presses the main button
static bool odakGeri(HWND h, UINT m, WPARAM w, HWND& tut) { // tut: where it was; h: in the window itself. True: done
  if (m != WM_ACTIVATE) return false;
  if (LOWORD(w) == WA_INACTIVE) {
    const HWND f = GetFocus();
    if (f) tut = IsChild(h, f) ? f : h;
    else if (!tut) tut = HWND_MESSAGE; // not known
    return false;
  }
  if (!tut || tut == h) return false;
  auto acik = [&](HWND c) { return IsChild(h, c) && IsWindowVisible(c) && IsWindowEnabled(c); };
  HWND git = acik(tut) ? tut : nullptr;
  for (HWND c = git ? nullptr : GetWindow(h, GW_CHILD); c && !git; c = GetWindow(c, GW_HWNDNEXT)) {
    wchar_t sinif[8] = L"";
    if (acik(c) && GetClassNameW(c, sinif, 8) && !_wcsicmp(sinif, L"EDIT") && !(GetWindowLongW(c, GWL_STYLE) & ES_READONLY)) git = c;
  }
  if (!git) return false;
  SetFocus(git);
  return true;
}
static bool isimErteli = false; // the result of a name waits for other work (ISIM_SAAT)
static bool odaOkuyor = false; // the room reads the list it opens with: what is typed meanwhile is for the next press
static void yarimSec(const std::wstring& ad) { // a purchase that was cut off is chosen in the list
  if (beklenen > 0 || odaIste || !ozAlan[0]) return;
  odaSekmeSec(0);
  if (isimSayfa.hal) return; // a purchase stands there: first that one
  SetWindowTextW(ozAlan[0], ad.c_str());
  odaEksikBak();
  SetFocus(ozParola);
}
static void isimListeTazele() { // the same names, with what is known of the purchases by now
  if (!ozPencere || ozRenk != 3 || odaListeTur != "names" || odaIsimHata) return;
  const std::wstring duran = odaDurumYazi;
  odaListeKur("names", odaIsimListe, odaListeYer);
  odaDurumYazi = duran;
  odaYineBoy = -1; // an answer that is on its way was for the list before
}
static void isimSayfaYaz() { // check build: what the violet room shows of it
#ifdef JJ_DENETIM
  if (!ozPencere || ozRenk != 3) return;
  const IsimYol y = isimYolu();
  wchar_t d[100] = L"";
  if (GetWindowLongW(ozAna, GWL_STYLE) & WS_VISIBLE) GetWindowTextW(ozAna, d, 100);
  const OdaSatir s = odaSatirlar.empty() ? OdaSatir{} : odaSatirlar[0];
  const IsimAdim bu = isimAdimlari(y)[isimSirasi(y)];
  gunluk("isim sayfasi: hal %d, adim %d, bu [%s|%s], tek %d, blok %d/%d, form %d, dugme [%s], satir [%s %s %d], soz [%s]", isimSayfa.hal, y.adim, dar(bu.simdi).c_str(), dar(bu.alt).c_str(), y.tek, y.blok, y.blokEn, odaAlanAcik[0], dar(d).c_str(), dar(s.ad).c_str(), dar(s.orta).c_str(),
         (int)(s.oran * 100), dar(odaDurumYazi).c_str());
#endif
}
static void isimSayfaAc() { // WM_APP + 20: the wallet program has it from here on
  if (isimSayfa.hal != 1 || !ozPencere || ozRenk != 3 || odaSonuyor) return;
  odaDurumYazi.clear();
  odaKalanSoz();
  isimListeTazele();
  if (isimSayfada() && ozDugme[odaSekme]) SetFocus(ozDugme[odaSekme]); // the fields go
  odaYerlesim();
  odaYenile();
  isimSayfaYaz();
}
static void isimAdimiGoster() { // WM_APP + 19
  static UINT_PTR saat = 0; // "the node did not answer" goes by itself too
  if (isimYolu().bekler && !saat) saat = SetTimer(nullptr, 0, 1000, [](HWND, UINT, UINT_PTR no, DWORD) {
    if (isimYolu().bekler) return;
    KillTimer(nullptr, no);
    saat = 0;
    isimAdimiGoster();
  });
  if (isimSayfa.hal != 1 || !ozPencere || ozRenk != 3 || odaSonuyor || odaAciliyor) return;
  const std::wstring ad = genis(isimSayfa.ad) + L".jj";
  if (odaListeTur == "names" && !odaSatirlar.empty() && odaSatirlar[0].ad == ad) odaSatirlar[0].oran = isimOrani(isimYolu());
  odaYerlesim();
  odaYenile();
  isimSayfaYaz();
}
static void isimTamam() { // the user has read it
  if (isimSayfa.alindi && ozAlan[0] && isimSade(alanOku(ozAlan[0])) == isimSayfa.ad) SetWindowTextW(ozAlan[0], L"");
  isimSayfa = {};
  std::vector<OdaIs>& l = odaIsler[3];
  l.erase(std::remove_if(l.begin(), l.end(), [](const OdaIs& s) { return s.komut == "name-register" && !s.surer; }), l.end());
  odaDurumYazi.clear();
  odaSonucSoz.clear();
  odaKalanSoz();
  odaYerlesim();
  odaYenile();
  if (ozAlan[0]) SetFocus(ozAlan[0]);
  isimSayfaYaz();
}
static void yarimGeldi(bool ilk) { // WM_APP + 18
  static bool soyle = false;
  soyle |= ilk;
  if (yarimKesikYok(simdikiKasa())) { // finished, taken, or of another wallet
    soyle = false;
    haberGeri(HB_YARIM, 3);
  }
  if (!yarimGoster) return;
  const bool burada = ozPencere && ozRenk == 3 && !odaSonuyor;
  if (burada && (odaAciliyor || odaOkuyor || beklenen > 0 || odaIste || !IsWindowEnabled(ozPencere))) return; // asked again (yarimDongu)
  yarimGoster = false;
  if (burada && odaListeTur == "names" && !odaIsimHata) {
    isimListeTazele();
    odaYerlesim();
    odaYenile();
  }
  if (std::exchange(soyle, false) && !(burada && odaOnde())) {
    gunluk("haber: yarim isim");
    haberVer(3, L"JJ", D(L"Yarım kalan bir isim alımı var. Bitirmek için süre sınırlı."), HB_YARIM);
  }
}
// The purchase of a name has ended. Its result belongs to the room of the names and is never lost: that room shows it, or it waits there, and the room that is open says so, or a notice does
static bool isimVar() {
  std::lock_guard<std::mutex> kl(isimKilit);
  return !isimSonuc.empty();
}
// How work of this room ended waits to be read: the room was left, or stands behind another program, or a name was bought meanwhile
static bool odaHaberi(int renk) {
  if (std::any_of(odaKalan.begin(), odaKalan.end(), [&](const OdaKalan& k) { return k.oda == renk; })) return true;
  if (ozPencere && ozRenk == renk && odaGorulmedi && !odaDurumYazi.empty()) return true;
  return renk == 3 && isimVar();
}
static std::wstring odaYeni(int renk, const wchar_t* ara) { // on the right of its row: how many are unread, and that there is news from the wallet
  const int k = renk == 1 || renk == 2 ? yeniKutu[renk - 1].load() : 0;
  std::wstring y = k > 0 ? std::to_wstring(k) + D(L" yeni") : std::wstring();
  if (odaHaberi(renk)) y += (y.empty() ? L"" : L" \u00B7 ") + std::wstring(D(L"haber var"));
  return y.empty() ? y : ara + y;
}
static void taslakVerilen(int renk);
static bool isimSonucAl(std::string& c, DWORD& k) {
  OdaYine biten;
  IsimAcik acik;
  bool belirsiz;
  {
    std::lock_guard<std::mutex> kl(isimKilit);
    c.swap(isimSonuc);
    k = isimKod;
    std::swap(biten, isimBiten);
    std::swap(acik, isimAcik);
    belirsiz = std::exchange(isimBelirsiz, false);
  }
  if (c.empty()) return false;
  isBit(3, "name-register", k, odaSozu(c, k)); // not bought: the name waits in its field again
  const IsimYol yol = isimYolu();
  isimSayfa.hal = isimSayfa.hal && (!k || belirsiz || yol.kilitli || yol.adim == 4) ? 2 : 0; // refused before anything can have gone to the node: the form with the sentence below it, and no page
  isimSayfa.soz = odaSozu(c, k);
  isimSayfa.alindi = !k;
  isimSayfa.acik = acik;
  isimListeTazele();
  if ((!k || !acik.yeni.empty()) && !biten.ad.empty()) odaYineEkle(biten);
  if (!k) taslakVerilen(3);
  else if (!acik.yeni.empty()) { // nobody knows whether it went out: the list is read on for it too
    odaYineBoy = -1;
    odaYineKur();
  }
  return true;
}
static void isimKalsin(const std::string& c, DWORD k, bool dendi) {
  odaKalan.push_back({3, odaSozu(c, k)});
  if (ozPencere) odaKalanSatiri(3);
  if ((!ozPencere || !odaOnde()) && (!dendi || !haberDuruyor(HB_SONUC, 3))) isHaberi(3);
}
static void isimBitti() { // WM_APP + 13
  if (!isimVar()) return;
  if (ozPencere) { // one that is being entered asks for it when it is there; one that goes sends it here again
    if (odaHazir && odaYaziBitti && !odaSonuyor) SendMessageW(ozPencere, WM_APP + 5, 0, 0);
    return;
  }
  std::string c;
  DWORD k;
  if (isimSonucAl(c, k)) isimKalsin(c, k, std::exchange(isimDendi, false));
}
static LRESULT CALLBACK ozIslem(HWND h, UINT m, WPARAM w, LPARAM l) {
  if (m == WM_ACTIVATE && LOWORD(w) != WA_INACTIVE && odaGorulmedi) {
    odaGorulmedi = false;
    haberGeri(HB_SONUC, ozRenk);
  }
  if (m == WM_ACTIVATE && LOWORD(w) != WA_INACTIVE && ozRenk == 3 && odaListeTur == "names" && !yarimListe(odaListeYer).empty()) haberGeri(HB_YARIM, 3); // its line stands in the list
  if (odakGeri(h, m, w, odaOdakTut)) return 0;
  if (ozRenk == 1 && (m == WM_LBUTTONDOWN || m == WM_MOUSEWHEEL || (m == WM_COMMAND && (HIWORD(w) == EN_CHANGE || HIWORD(w) == BN_CLICKED)))) oturumDokundu(m == WM_COMMAND && HIWORD(w) == EN_CHANGE ? (HWND)l : nullptr);
  switch (m) {
  case WM_ERASEBKGND: return 1;
  case WM_PAINT: {
    PAINTSTRUCT p;
    HDC dc = BeginPaint(h, &p);
    BitBlt(dc, 0, 0, penW, penH, odaDC, 0, 0, SRCCOPY);
    odaOdakEski = RECT{0, 0, 0, 0};
    odaUstCiz(dc);
    EndPaint(h, &p);
    odaIsikEski.clear();
    return 0;
  }
  case WM_TIMER:
    if (w == 2) {
      HDC dc = GetDC(h);
      odaUstCiz(dc);
      ReleaseDC(h, dc);
      if (!odaUstSuruyor()) KillTimer(h, 2);
    } else if (w == ISIM_SAAT) {
      KillTimer(h, ISIM_SAAT);
      SendMessageW(h, WM_APP + 5, 0, 0);
    } else if (w == LISTE_SAAT) odaYineOku();
    return 0; // the tab line slides or the line of a field lights up
  case WM_CTLCOLOREDIT:
  case WM_CTLCOLORSTATIC: { // text fields: behind them the window's image (pattern brush, aligned to the place of the field), text on a transparent ground
    HDC dc = (HDC)w;
    POINT p{0, 0};
    MapWindowPoints((HWND)l, h, &p, 1);
    SetTextColor(dc, (HWND)l == ozCikti ? RGB(228, 222, 240) : RGB(255, 255, 255));
    SetBkMode(dc, TRANSPARENT);
    if (!odaDesen) return (LRESULT)GetStockObject(BLACK_BRUSH);
    SetBrushOrgEx(dc, -p.x, -p.y, nullptr);
    return (LRESULT)odaDesen;
  }
  case WM_DRAWITEM: odaDugmeCiz((const DRAWITEMSTRUCT*)l); return TRUE;
  case WM_SIZE:
    if (!sahne || !odaHazir) return 0; // on the way the curtain is all there is to be seen
    if (w == SIZE_MINIMIZED) ShowWindow(sahne, SW_HIDE); // or it covers the desktop alone. The room owns nothing that would stay: Windows takes its panels along
    else if (!IsWindowVisible(sahne)) {
      SetWindowPos(sahne, h, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_NOOWNERZORDER | SWP_SHOWWINDOW);
      odaYerBak = simdiMs() + 3000; // the screen can be another one by now
      if (GetActiveWindow() == h) odakGeri(h, WM_ACTIVATE, WA_ACTIVE, odaOdakTut); // it was told so while it was still small, when no field takes the keyboard
    }
    return 0;
  case WM_DISPLAYCHANGE: odaYerBak = simdiMs() + 3000; return 0; // the rest is done with the next frame (odaEkranSaat)
  case WM_MOUSEMOVE: odaUcBak((int)(short)LOWORD(l), (int)(short)HIWORD(l)); return 0;
  case WM_LBUTTONDOWN: {
    POINT p{(short)LOWORD(l), (short)HIWORD(l)}; // a click on a message or mail in the list opens all of it; while it is open, "Listeye dön"
    if (PtInRect(&odaNotYeri, p)) {
      durumPenceresiAc();
      return 0;
    }
    if (PtInRect(&odaKapatYeri, p)) {
      oturumKapat();
      return 0;
    }
    if (kenarTikla(p)) return 0;
    if (odaAcikSatir >= 0) {
      if (PtInRect(&odaGeriYeri, p)) odaSatirAc(-1);
      else if (PtInRect(&odaCevapYeri, p)) odaCevapYaz();
      else konusmaTikla(p);
      return 0;
    }
    for (const OdaSatirYer& sy : odaSatirYeri)
      if (PtInRect(&sy.r, p) && (odaSatirlar[sy.i].tur != 0 || !odaSatirlar[sy.i].metin.empty())) {
        if (odaSatirlar[sy.i].tur == 0) yarimSec(odaSatirlar[sy.i].metin);
        else if (!odaSatirlar[sy.i].yine.empty()) yineSec(odaSatirlar[sy.i].yine);
        else if (odaSatirlar[sy.i].tur == 3) odaKopya(sy.i);
        else odaSatirAc(sy.i);
        break;
      }
    return 0;
  }
  case WM_MOUSEWHEEL:
    if (konusmaAcik()) konusmaTeker(GET_WHEEL_DELTA_WPARAM(w));
    else if (odaAcikSatir < 0 && !odaSatirlar.empty()) {
      int adim = GET_WHEEL_DELTA_WPARAM(w) > 0 ? -1 : 1; // if the list does not fit, the wheel moves it by one record
      if ((adim < 0 && odaListeBas > 0) || (adim > 0 && odaListeSon < (int)odaSatirlar.size())) {
        odaListeBas += adim;
        odaYenile();
      }
    }
    return 0;
  case WM_SETCURSOR:
    if ((HWND)w == h && LOWORD(l) == HTCLIENT) {
      POINT p;
      GetCursorPos(&p);
      ScreenToClient(h, &p);
      bool el = PtInRect(&odaNotYeri, p) || PtInRect(&odaKapatYeri, p) || kenarda(p) >= 0 || (odaAcikSatir >= 0 && (PtInRect(&odaGeriYeri, p) || PtInRect(&odaCevapYeri, p))) || konusmaBul(p) >= 0;
      if (odaAcikSatir < 0)
        for (const OdaSatirYer& sy : odaSatirYeri)
          if (PtInRect(&sy.r, p) && (odaSatirlar[sy.i].tur != 0 || !odaSatirlar[sy.i].metin.empty()) &&
              (odaSatirlar[sy.i].tur != 3 || !odaSatirlar[sy.i].adres.empty() || !odaSatirlar[sy.i].metin.empty() || !odaSatirlar[sy.i].yine.empty()))
            el = true;
      if (el) {
        SetCursor(LoadCursorW(nullptr, IDC_HAND));
        return TRUE;
      }
    }
    break;
  case DM_GETDEFID: return MAKELONG(O_SEC, DC_HASDEFID);
  case WM_APP + 20: isimSayfaAc(); return 0; // whose number is which: window.h, before its cases
  case WM_APP + 5: { // the name bought in the background is done (isimBitti)
    if (odaSonuyor || odaKapaniyor || odaAciliyor) return 0; // asked for again when the room is there (WM_APP + 2)
    if (beklenen > 0 || odaIste_() || !IsWindowEnabled(h)) { // work or a question of this room is open, and its next sentence would replace this one: asked again when that is over
      isimErteli = true;
      SetTimer(h, ISIM_SAAT, 300, nullptr);
      if (!odaOnde() && !isimDendi) { // a question can stand there for hours: whoever is in another program hears of it now
        std::lock_guard<std::mutex> kl(isimKilit);
        if (!isimSonuc.empty()) {
          isimDendi = true;
          isHaberi(3);
        }
      }
      return 0;
    }
    const bool dendi = std::exchange(isimDendi, false), bekledi = std::exchange(isimErteli, false) && odaDurumYazi.rfind(isimSuruyorSozu(), 0) != 0;
    std::string c;
    DWORD k;
    if (!isimSonucAl(c, k)) return 0;
    if (ozRenk != 3) {
      isimKalsin(c, k, dendi);
      return 0;
    }
    if (bekledi) odaSonucSoz = odaDurumYazi; // what the job it waited for has left there stays, like another result
    odaYerlesim();
    odaSonuc("name-register", c, k, simdikiKasa(), true, dendi);
    isimSayfaYaz();
    return 0;
  }
  case WM_APP + 2: { // what is shown at the start (balance, names); asked for after the room is visible
    const Ozellik& o = OZELLIK[ozRenk];
    if (!ozCikti) return 0;
    if (o.acilis) {
      DWORD kod;
      const int no = odaNo;
      const KasaYeri yer = simdikiKasa();
      odaYineBoy = agBoy;
      const std::wstring okunuyor = D(L"Okunuyor…");
      if (odaDurumYazi.empty()) odaDurum(okunuyor);
      struct Bit {
        ~Bit() { odaOkuyor = false; }
      } bit;
      odaOkuyor = true;
      std::string c = cuzdanKomutu({o.acilis}, "", kod, "", yer);
      if (no != odaNo) return 0;
      if (odaDurumYazi == okunuyor) odaDurumYazi.clear();
      if (ozCikti) odaListeKur(o.acilis, c, yer);
      if (no != odaNo) return 0;
      if (ozRenk == 3) {
        odaIsimHata = kod != 0;
        if (!kod) {
          odaYineBak(c);
          isimListede(c, yer);
        }
        odaYineKur();
      }
    } else {
      odaBosBak(); // not over an answer that was faster than the room
      oturumOdada();
    }
    odaYenile();
    if (std::any_of(odaKalan.begin(), odaKalan.end(), [](const OdaKalan& k) { return k.oda == ozRenk || k.buraya; }) && !odaDurumYazi.empty()) { // before the warnings of the list
      odaKalan.insert(odaKalan.begin(), {ozRenk, odaDurumYazi}); // below them
      odaDurumYazi.clear();
    }
    odaKalanGoster();
    odaSatirEkle(odaHesapSoz);
    if (odaHaberBekler && odaGorulmedi && !odaOnde()) isHaberi(ozRenk);
    odaHaberBekler = false;
    PostMessageW(h, WM_APP + 5, 0, 0); // buying a name that ended while no room was there
    return 0;
  }
  case WM_COMMAND: {
    int kim = LOWORD(w), ne = HIWORD(w);
    if (kim >= O_DUGME && kim < O_DUGME + 5) {
      if (ne == BN_CLICKED) odaSekmeSec(kim - O_DUGME);
    } else if (kim >= O_AYAR && kim < O_AYAR + 3) {
      if (ne == BN_CLICKED) {
        const int n = kim - O_AYAR;
        kazmaAyar(agCekirdek + (n == 0 ? -1 : n == 1 ? 1 : 0), n == 2 ? !agBosta : agBosta.load());
        if (ozPencere) {
          odaYerlesim();
          odaYenile();
        }
      }
    } else if (kim == O_YINE) {
      if (ne == BN_CLICKED)
        if (const auto y = odaYineTeklif()) yineVer(*y);
    } else if (kim == O_SEC || kim == IDOK) {
      if (ne == BN_CLICKED) {
        if (!isimSayfada()) ozCalistir(odaSekme);
        else if (isimSayfa.hal == 2) isimTamam();
      }
    } else if (kim == O_PAROLA) {
      if (ne == EN_CHANGE) {
        odaSecimSil();
        parolaBos();
        parolaYazildi();
        if (!odaParolaSoz.empty() && GetWindowTextLengthW(ozParola)) {
          odaParolaSoz.clear();
          odaYenile();
        }
        odaEksikBak();
      }
    } else if (kim >= O_ALAN && kim < O_ALAN + 3) {
      if (ne == EN_CHANGE) {
        if (formKuruluyor) return 0;
        isAlan(ozRenk, kim - O_ALAN, alanHam(ozAlan[kim - O_ALAN]), odaSekme); // changed: it is not the one that was sent
        odaSecimSil();
        odaEksikBak();
      }
    } else if (kim == O_HESAP) {
      if (ne == EN_CHANGE && ozHesap) {
        hesapOnce = -1; // the user's choice: it stays
        parolaYer.hesap = hesapNo(); // chosen in this window, next to the password
        formHesapGec();
        if (!parolaYer.hesap) odaAnaKutu = false;
        if (odaDC && !odaSonuyor) odaDugmeBak(); // a purchase that was cut off goes on for its own account only
        if (ozRenk == 1) odaYerlesim(); // another account may need the password
        odaYenile(); // its name stands above the number
      }
    } else if (kim == IDCANCEL) odaKapat();
    return 0;
  }
  case WM_CLOSE: odaKapat(); return 0;
  case WM_SYSCOMMAND:
    if ((w & 0xFFF0) == SC_KEYMENU) return 0; // Alt is let go after Alt+arrow
    break;
  case WM_DESTROY:
    isimErteli = false; // its timer goes with the window
    odaBaska = 0;
    odaSecilen = -1;
    odaAnaKutu = false;
    if (ozParola) SetWindowTextW(ozParola, L"");
    for (const HWND a : {ozAlan[0], ozAlan[1], ozAlan[2], ozCikti}) alanIzsiz(a, true); // Windows frees the memory of a field as it is. What waits was taken before (taslakAl)
    hesapNo();
    ozHesap = ozParola = ozCikti = ozCik = ozAna = nullptr;
    if (hesapOnce >= 0) parolaYer.hesap = seciliHesap = std::exchange(hesapOnce, -1); // the account of the text that waited was that of this room only
    odaHesapSoz.clear();
    odaBaskaSoz.clear();
    mesajBosTemiz();
    for (auto& a : ozAyar) a = nullptr;
    ozYine = nullptr;
    odaYineYeri = RECT{0, 0, 0, 0};
    kazmaAcik = false;
    for (auto& a : ozAlan) a = nullptr;
    for (auto& a : ozDugme) a = nullptr;
    ozPencere = nullptr;
    if (odaDC) {
      DeleteDC(odaDC);
      odaDC = nullptr;
    }
    if (odaBmp) {
      DeleteObject(odaBmp);
      odaBmp = nullptr;
    }
    odaPx = nullptr;
    if (odaDesen) {
      DeleteObject(odaDesen);
      odaDesen = nullptr;
    }
    if (odaYazi) {
      DeleteObject(odaYazi);
      odaYazi = nullptr;
    }
    if (odaCiktiYazi) {
      DeleteObject(odaCiktiYazi);
      odaCiktiYazi = nullptr;
    }
    if (odaAlanFirca) {
      DeleteObject(odaAlanFirca);
      odaAlanFirca = nullptr;
    }
    if (odaCiktiFirca) {
      DeleteObject(odaCiktiFirca);
      odaCiktiFirca = nullptr;
    }
    std::vector<uint32_t>().swap(odaTemel);
    odaIsikEski.clear();
    mesajSil();
    oturumOdadanCik();
    if (ozRenk == 1) formSil(); // unless they wait (taslakAl)
    odaListeSil();
    odaListeBas = 0;
    odaAcikSatir = -1;
    odaDurumYazi.clear();
    odaSonucSoz.clear();
    odaGorulmedi = false;
    if (ana && isimVar()) PostMessageW(ana, WM_APP + 13, 0, 0); // the room goes before it could say it
    odaHaberBekler = false;
    odaAciliyor = false;
    for (OdaKalan& k : odaKalan)
      if (k.buraya) { // the room was left before it could say it
        k.buraya = k.baska = false;
        isHaberi(k.oda);
      }
    odaOdakTut = nullptr;
    odaParolaSoz.clear();
    odaIpucu.clear();
    odaIpucuYeri = RECT{0, 0, 0, 0}; // or the web of the next room is dim there
    odaIpucuUc = -1;
    return 0;
  }
  return DefWindowProcW(h, m, w, l);
}
static void odaOrta(int renk, float& x, float& y) { // the middle of the web of a colour, in units from the JJ
  x = y = 0;
  float yari = 0;
  for (int i : renkUclari[renk]) {
    const float ux = uclar[i].x - (float)GX, uy = uclar[i].y - (float)GY;
    x += ux;
    y += uy;
    yari += hypotf(ux, uy);
  }
  const float boy = hypotf(x, y);
  if (boy <= 1) return;
  yari /= (float)renkUclari[renk].size();
  x = x / boy * yari * 0.92f;
  y = y / boy * yari * 0.92f;
}
static void odaHedefKur(int renk) { // where the view stands inside this colour
  float hx, hy;
  odaOrta(renk, hx, hy);
  const float K = oS1 / oS0;
  oJ1x = penW / 2.f - hx * oS1;
  oJ1y = penH / 2.f - hy * oS1;
  oFx = (oJ1x - oJ0x * K) / (1 - K);
  oFy = (oJ1y - oJ0y * K) / (1 - K);
}
static RECT denemeEkran{0, 0, 0, 0}, denemeEkran2{0, 0, 0, 0}; // check build: this is the screen, and a second one beside it; the real one is never changed
static RECT denemeCalisma{0, 0, 0, 0}; // check build: what the taskbar leaves of it
static bool denemeEkranYok = false;    // check build: Windows can name no screen
static bool ekranBilgi(POINT p, MONITORINFO& mi) { // the screen at this place. false: Windows cannot name it, or names one with no place on it: it was pulled out at this moment
  mi = MONITORINFO{};
  mi.cbSize = sizeof mi;
  if (denemeEkranYok) return false;
  if (denemeEkran.right) {
    mi.rcMonitor = mi.rcWork = PtInRect(&denemeEkran2, p) ? denemeEkran2 : denemeEkran;
    if (denemeCalisma.right) mi.rcWork = denemeCalisma;
  } else if (!GetMonitorInfoW(MonitorFromPoint(p, MONITOR_DEFAULTTONEAREST), &mi)) return false;
  return !IsRectEmpty(&mi.rcMonitor) && !IsRectEmpty(&mi.rcWork);
}
static void ekranSec(POINT p, MONITORINFO& mi) { // the same for what is just being opened: it needs one in any case
  if (!ekranBilgi(p, mi)) mi.rcMonitor = mi.rcWork = RECT{0, 0, std::max(GetSystemMetrics(SM_CXSCREEN), 640), std::max(GetSystemMetrics(SM_CYSCREEN), 480)};
}
static bool odaEkrani(MONITORINFO& mi) { // the one on which the open room stands. Asked by its window: when another screen becomes the main one all get new places, and Windows takes the window along
  RECT r;
  if (ozPencere && !odaKucuk() && GetWindowRect(ozPencere, &r) && !IsRectEmpty(&r) && ekranBilgi(POINT{(r.left + r.right) / 2 - denemeKay, (r.top + r.bottom) / 2}, mi)) return true;
  return ekranBilgi(POINT{penX + penW / 2, penY + penH / 2}, mi);
}
static void odaEkranBul(bool acik) { // the screen that the room covers: that of an open one, or for a new one that of the picture
  MONITORINFO mi;
  if (!acik) ekranSec(POINT{merkezX, merkezY}, mi);
  else if (!odaEkrani(mi)) return; // it keeps the one it has, and asks again with its next frame
  penX = mi.rcMonitor.left;
  penY = mi.rcMonitor.top;
  penW = mi.rcMonitor.right - penX;
  penH = mi.rcMonitor.bottom - penY;
  penS = std::clamp(std::min(penW / 1920.f, penH / 1080.f), 0.5f, 2.4f);
}
static void odaSahneOlc(bool yeni = true) { // the stage covers the whole screen. Passage: from the place and scale in the picture (0) to where the DENSE WEB of the colour (its outer belt) fills the screen (1):
  // the web that looks solid from outside is seen thread by thread and knot by knot inside.
  sahneX = penX;
  sahneY = penY;
  sahneW = penW;
  sahneH = penH;
  odaX = 0;
  odaY = 0;
  odaW = penW;
  odaH = penH;
  odaMaske.clear();
  if (yeni) oS0 = ol; // an open room keeps the picture it was entered from, and with it its scale (odaKeskinKur)
  oJ0x = (float)(merkezX - sahneX);
  oJ0y = (float)(merkezY - sahneY);
  oS1 = std::max(penW, penH * 16 / 9) * 0.95f / enUzak * 1.6f;
  float K = oS1 / oS0;
  if (fabsf(K - 1) < 0.06f) {
    K = K < 1 ? 0.94f : 1.06f;
    oS1 = oS0 * K;
  }
  odaHedefKur(ozRenk);
}
static void odaKeskinKur() { // the web at the scale of the room, in a thread; until it is there the view has what it had
  int nesil;
  bool dis; // the picture outside is needed too: not for a room that stands, it has the one it was entered from
  {
    std::lock_guard<std::mutex> k(odaKilit);
    nesil = ++odaNesil;
    dis = !odaKatVar;
  }
  isci("oda", [renk = ozRenk, s = dis ? sabit : std::vector<uint32_t>(), w = PW, h = PH, x = ox, y = oy, o = oS1, nesil, dis] {
    OdaCizim c = odaHazirla(renk, s, w, h, o);
    std::lock_guard<std::mutex> k(odaKilit);
    if (nesil != odaNesil) return;
    c.rx = x;
    c.ry = y;
    odaCizimAl(c, dis);
    odaKeskinGeldi = true;
  });
}
static void odaPencereKur();
static void ozellikAc(int renk) {
  if (ozPencere) odaGorulmeyen(); // whoever opens another room: a result nobody has seen is said when this one is opened again
  taslakKal();
  odaPanelBirak();
  if (sahne) DestroyWindow(sahne);
  if (ozPencere) DestroyWindow(ozPencere);
  static bool kayitli = false;
  if (!kayitli) {
    WNDCLASSW c{};
    c.hInstance = ornek;
    c.lpfnWndProc = korunan<ozIslem>;
    c.lpszClassName = L"JJOda";
    c.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    c.hIcon = LoadIconW(ornek, MAKEINTRESOURCEW(1));
    RegisterClassW(&c);
    WNDCLASSW s{};
    s.hInstance = ornek;
    s.lpfnWndProc = korunan<sahneIslem>;
    s.lpszClassName = L"JJSahne";
    RegisterClassW(&s);
    kayitli = true;
  }
  ozRenk = renk;
  odaNo++;
  odaW = olc(ODA_G);
  odaH = olc(ODA_Y);
  odaRW = PW;
  odaRH = PH;
  oRx = ox;
  oRy = oy;
  odaEkranBul(false);
  odaYeniSon = odaYeniAra = 0;
  odaEkranAl(); // the desktop is captured before our windows are visible
  odaSahneOlc();
  sahneBmp = odaYuzey(sahneDC, sahneW, sahneH, &sahnePx);
  sahne = CreateWindowExW(WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE | WS_EX_TOPMOST, L"JJSahne", L"JJ", WS_POPUP,
                          sahneX + denemeKay, sahneY, sahneW, sahneH, nullptr, nullptr, ornek, nullptr);
  odaPencereKur();
  {
    std::lock_guard<std::mutex> k(odaKilit);
    odaKatVar = false;
  }
  odaKeskinKur();
  odaAciliyor = true;
  odaKapaniyor = false;
  odaHazir = false;
  odaKareSayisi = 0;
  odaIsiklar.clear();
  odaBas = simdiMs();
  sahneKare(0);
  sahneSun();
  ShowWindow(sahne, SW_SHOWNOACTIVATE);
  SetTimer(sahne, ODA_SAAT, 15, nullptr);
}
static void odaYaziKur() {
  odaYazi = CreateFontW(-ow(23), 0, 0, 0, FW_LIGHT, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI Light");
  odaCiktiYazi = CreateFontW(-oyazi(17), 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
}
static void odaKalip() { // the places that are the same in every tab: the tabs, the way out, the list
  Gdiplus::Graphics og(odaDC);
  Gdiplus::FontFamily aile(L"Segoe UI");
  Gdiplus::Font f(&aile, (float)ow(18), Gdiplus::FontStyleRegular, Gdiplus::UnitPixel);
  int x = penW - ow(154) - ow(894), y = ow(300);
  for (int i = 0; i < 5; i++) {
    odaSekmeYeri[i] = RECT{0, 0, 0, 0};
    if (!ozDugme[i]) continue;
    Gdiplus::RectF olcu;
    og.MeasureString(OZELLIK[ozRenk].sekme[i], -1, &f, Gdiplus::PointF(0, 0), &olcu);
    int g = (int)ceilf(olcu.Width) + ow(6);
    odaSekmeYeri[i] = RECT{x, y, x + g, y + ow(44)};
    MoveWindow(ozDugme[i], x, y, g, ow(44), FALSE);
    x += g + ow(34);
  }
  odaSekmeAlt = y + ow(56);
  odaCikEn = odaCikisOlcu(og).en;
  MoveWindow(ozCik, penW - ow(154) - odaCikEn, ow(54), odaCikEn, ow(44), FALSE);
  odaCiktiYeri = RECT{ow(154), ow(448), ow(154) + ow(600), penH - ow(112)};
}
static void odaCizgiKoy() { // the line below the chosen tab, at once
  odaCizgiX0 = odaCizgiX = (float)odaSekmeYeri[odaSekme].left;
  odaCizgiG0 = odaCizgiG = (float)(odaSekmeYeri[odaSekme].right - odaSekmeYeri[odaSekme].left - ow(6));
  odaCizgiBas = odaOdakBas = -1;
  odaOdak = -1;
  odaOdakEski = RECT{0, 0, 0, 0};
}
static void odaPencereKur() { // the window of the room ozRenk; unseen until the view is there
  const int renk = ozRenk;
  const Ozellik& o = OZELLIK[renk];
  kenarSifir();
  // window of the fields: the whole screen; appears when the passage is over. Texts and lines are drawn into the window's image (odaStatikCiz), the fields stand on it.
  odaBmp = odaYuzey(odaDC, penW, penH, &odaPx);
  odaYaziKur();
  ozPencere = CreateWindowExW(WS_EX_LAYERED | WS_EX_CONTROLPARENT | WS_EX_TOPMOST | (denemeKay ? WS_EX_TOOLWINDOW : WS_EX_APPWINDOW), L"JJOda", o.baslik, WS_POPUP | WS_MINIMIZEBOX | WS_CLIPCHILDREN, // without that box Windows+M passes it over, and it goes on covering the desktop
                              penX + denemeKay, penY, penW, penH, sahne, nullptr, ornek, nullptr);
  SetLayeredWindowAttributes(ozPencere, 0, 0, LWA_ALPHA);
  auto koy = [&](const wchar_t* sinif, const wchar_t* yazi, DWORD st, int kimlik, HFONT f) {
    HWND c = CreateWindowExW(0, sinif, yazi, WS_CHILD | st, 0, 0, 10, 10, ozPencere, (HMENU)(INT_PTR)kimlik, ornek, nullptr);
    SendMessageW(c, WM_SETFONT, (WPARAM)f, TRUE);
    return c;
  };
  auto yaziAlani = [&](const wchar_t* yazi, DWORD st, int kimlik, HFONT f) {
    HWND c = koy(L"EDIT", yazi, st, kimlik, f);
    WNDPROC e = (WNDPROC)SetWindowLongPtrW(c, GWLP_WNDPROC, (LONG_PTR)(WNDPROC)korunan<alanIslem>);
    if (!alanEski) alanEski = e;
    return c;
  };
  for (int i = 0; i < 3; i++) {
    ozAlan[i] = nullptr;
    if (!o.alan[i]) continue;
    ozAlan[i] = yaziAlani(L"", WS_TABSTOP | (o.cokSatir == i ? ES_MULTILINE | ES_AUTOVSCROLL | ES_WANTRETURN : ES_AUTOHSCROLL), O_ALAN + i, odaYazi);
    alanIzsiz(ozAlan[i], true); // its whole size from the beginning
  }
  ozParola = yaziAlani(L"", WS_TABSTOP | ES_PASSWORD | ES_AUTOHSCROLL, O_PAROLA, odaYazi);
  SendMessageW(ozParola, EM_SETPASSWORDCHAR, 0x25CF, 0);
  ozHesap = yaziAlani(std::to_wstring(seciliHesap).c_str(), WS_TABSTOP | WS_VISIBLE | ES_NUMBER, O_HESAP, odaYazi);
  for (int i = 0; i < 3; i++)
    ozAyar[i] = ozRenk ? nullptr
                       : koy(L"BUTTON",
                             i == 0   ? D(L"Bir çekirdek az")
                             : i == 1 ? D(L"Bir çekirdek çok")
                                      : D(L"Yalnız bilgisayar boştayken kaz"),
                             WS_TABSTOP | BS_OWNERDRAW, O_AYAR + i, odaCiktiYazi);
  ozAna = koy(L"BUTTON", L"", WS_TABSTOP | WS_VISIBLE | BS_OWNERDRAW, O_SEC, odaCiktiYazi);
  ozYine = ozRenk == 0 || ozRenk == 3 ? koy(L"BUTTON", D(L"Öncekini yeniden ver"), WS_TABSTOP | BS_OWNERDRAW, O_YINE, odaCiktiYazi) : nullptr;
  odaYineYeri = RECT{0, 0, 0, 0};
  for (int i = 0; i < 5; i++) ozDugme[i] = o.sekme[i] ? koy(L"BUTTON", o.sekme[i], WS_TABSTOP | WS_VISIBLE | BS_OWNERDRAW, O_DUGME + i, odaCiktiYazi) : nullptr;
  ozCik = koy(L"BUTTON", D(L"Dışarı çık"), WS_TABSTOP | WS_VISIBLE | BS_OWNERDRAW, IDCANCEL, odaCiktiYazi);
  odaKalip();
  ozCikti = yaziAlani(L"", WS_VISIBLE | ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL, 0, odaCiktiYazi);
  alanIzsiz(ozCikti, true);
  if (!OZELLIK[renk].acilis) odaBosYaz(); // stands there with the room, not a moment later
  MoveWindow(ozCikti, odaCiktiYeri.left, odaCiktiYeri.top, odaCiktiYeri.right - odaCiktiYeri.left, odaCiktiYeri.bottom - odaCiktiYeri.top, FALSE);
  kazmaAcik = kazmaEvet = false;
  kazmaSakla.clear();
  odaSekme = 0;
  odaYerlesim();
  odaCizgiKoy();
  if (renk > 0 && renk < 3 && yeniKutu[renk - 1] > 0) odaSekmeSec(1); // if something is unread the received ones open
  taslakKoy();
  odaCizgiKoy();
}
static void varsayilanYer();
static void boyutHesapla();
static std::wstring denemeListe;
static int denemeTeker = 0, denemeSatir = -1, denemeAra = 350, denemeCikis = 0,
           denemeCevap = 0; // check build: sample file in place of the wallet's output · steps of the wheel · row to be clicked
static int denemeBas = 0;
static std::wstring denemeAlan[3], denemeParola,
    denemeSonuc; // check build: fills in the fields and presses the main button; the result written below the button goes to a file
static std::wstring denemeDon; // check build: with the password typed this file is made, and the button waits for another network (at most 20 s)
static std::wstring denemeArada; // check build: stands in the last field when the wallet is at work
static std::wstring denemeSonra; // check build: beside the row that was clicked this text is written, and the button is pressed so many times
static int denemeSonraBas = 0;
static std::wstring denemeSonraAlici; // check build: this is put into the field of the recipient, which nobody can type there
static int denemeSonraGeri = 0; // check build: back to the list, 1: before it, 2: after the text was written
static bool odaGec(int renk, bool anaHesap);
static std::string denemeSira; // check build: steps in the room of messages, one after the other (attacks.py)
static int denemeOda = -1; // check build: this room is opened while the wallet works for another one
static void oturumDenemesi();
static bool oturumSurer();
static int ozellikDene(int renk, const std::wstring& png,
                       int bekle) { // check build: opens the room, after "bekle" ms writes stage and fields into one image (transparent places grey)
  if (sabit.empty()) {
    varsayilanYer();
    boyutHesapla();
    sabitCiz();
  }
  std::thread ag;
  if (agKapi) {
    surekli("izleme", izleDongu);
    ag = std::thread(agDongu);
    for (int k = 0; k < 40 && !agSoruldu; k++) Sleep(50);
  } // so that the room sees the real node
  denemeKay = 30000;
  {
    std::map<std::string, bool> g1, g2;
    kayitOku(g1, g2, true);
  }
#ifdef JJ_DENETIM
  oturumDenemesi();
#endif
  ozellikAc(renk);
  MSG m;
  DWORD bit = GetTickCount() + (DWORD)bekle;
  while (GetTickCount() < bit) {
    while (GetTickCount() < bit && PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) {
      if (pencereIletisi(ozPencere, m)) continue;
      TranslateMessage(&m);
      DispatchMessageW(&m);
    }
    Sleep(2);
  }
  if (denemeSekme > 0 && ozPencere) {
    odaSekmeSec(denemeSekme);
    bit = GetTickCount() + (DWORD)denemeAra;
    while (GetTickCount() < bit) {
      while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) {
        TranslateMessage(&m);
        DispatchMessageW(&m);
      }
      Sleep(2);
    }
  }
  for (int n = 0; n < denemeTikla && ozPencere; n++) {
    tusaBas(ozAna);
    bit = GetTickCount() + (DWORD)denemeAra;
    while (GetTickCount() < bit) {
      while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) {
        TranslateMessage(&m);
        DispatchMessageW(&m);
      }
      Sleep(2);
    }
  } // check build: press the main button
  if (denemeBas && ozPencere) {
    for (int i = 0; i < 3; i++)
      if (ozAlan[i] && !denemeAlan[i].empty()) SetWindowTextW(ozAlan[i], denemeAlan[i].c_str());
    for (int basis = 0; basis < denemeBas && ozPencere; basis++) { // the password is typed again before each press
      SetWindowTextW(ozParola, denemeParola.c_str());
      if (denemeOda >= 0) // while the wallet works for this room another one is opened, as from the icon beside the clock, and a password is typed there
        SetTimer(nullptr, 0, 1500, [](HWND, UINT, UINT_PTR no, DWORD) {
          KillTimer(nullptr, no);
          ozellikAc(denemeOda);
          SetWindowTextW(ozParola, L"abc");
          for (int i = 1; i < 3; i++)
            if (ozAlan[i]) SetWindowTextW(ozAlan[i], denemeAlan[i].c_str()); // the same text: it was not sent from this room
        });
      if (!denemeArada.empty())
        SetTimer(nullptr, 0, 1500, [](HWND, UINT, UINT_PTR no, DWORD) {
          KillTimer(nullptr, no);
          gunluk("arada: is %d, eksik: %s", odaIste, dar(odaEksikYazi).c_str());
          for (int i = 2; i > 0; i--)
            if (ozAlan[i]) {
              SetWindowTextW(ozAlan[i], denemeArada.c_str());
              break;
            }
        });
      if (!denemeDon.empty() && !basis) {
        if (FILE* f = _wfopen(denemeDon.c_str(), L"wb")) fclose(f);
        const KasaYeri once = simdikiKasa();
        for (bit = GetTickCount() + 20000; GetTickCount() < bit && simdikiKasa() == once; Sleep(2))
          while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) {
            TranslateMessage(&m);
            DispatchMessageW(&m);
          }
        gunluk("don-dene: %s -> %s", once.ag.c_str(), simdikiKasa().ag.c_str());
      }
      gunluk("parolanin altinda: %s", dar(parolaYeriYazi()).c_str());
      tusaBas(ozAna);
      bit = GetTickCount() + 90000;
      int bos = 0;
      while (GetTickCount() < bit && bos < 100) {
        bos = isimSuruyor || oturumSurer() ? 0 : bos + 1;
        while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) {
          TranslateMessage(&m);
          DispatchMessageW(&m);
        }
        Sleep(2);
      }
      gunluk("oda durumu: %s", dar(odaDurumYazi).c_str());
      gunluk("oda parolasi: %d harf", GetWindowTextLengthW(ozParola));
    }
    if (FILE* f = _wfopen(denemeSonuc.c_str(), L"wb")) {
      std::string y = dar(odaDurumYazi);
      fwrite(y.data(), 1, y.size(), f);
      fclose(f);
    }
    auto harf = [](HWND h) { return h ? GetWindowTextLengthW(h) : 0; };
    gunluk("oda alanlari: %d, %d, %d harf", harf(ozAlan[0]), harf(ozAlan[1]), harf(ozAlan[2]));
  }
  if (!denemeYaz.empty() &&
      ozPencere) { // check build: type letter by letter into the fields, delete three (do traces stay?), type into the password too
    for (int i = 0; i < 3; i++)
      if (odaAlanAcik[i]) {
        for (wchar_t ch : denemeYaz) SendMessageW(ozAlan[i], WM_CHAR, ch, 0);
        for (int k = 0; k < 3; k++) SendMessageW(ozAlan[i], WM_CHAR, 8, 0);
        if (OZELLIK[ozRenk].cokSatir == i) {
          SendMessageW(ozAlan[i], WM_CHAR, 13, 0);
          for (wchar_t ch : denemeYaz) SendMessageW(ozAlan[i], WM_CHAR, ch, 0);
        }
      }
    for (wchar_t ch : denemeYaz) SendMessageW(ozParola, WM_CHAR, ch, 0);
    SendMessageW(ozHesap, WM_CHAR, 8, 0);
    SendMessageW(ozHesap, WM_CHAR, L'2', 0);
    bit = GetTickCount() + 400;
    while (GetTickCount() < bit) {
      while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) {
        TranslateMessage(&m);
        DispatchMessageW(&m);
      }
      Sleep(2);
    }
  }
  if ((!denemeListe.empty() || denemeSatir >= 0) && ozPencere) { // check build: puts the sample wallet output into the list, if there is one, moves it with the wheel, clicks a row
    FILE* f = denemeListe.empty() ? nullptr : _wfopen(denemeListe.c_str(), L"rb");
    std::string c;
    if (f) {
      char t[4096];
      size_t n;
      while ((n = fread(t, 1, sizeof t, f)) > 0) c.append(t, n);
      fclose(f);
    }
    const char* km = OZELLIK[ozRenk].komut[odaSekme];
    if (!denemeListe.empty()) odaSonuc(km ? km : "", c, 0, simdikiKasa());
    for (int k = 0; k < abs(denemeTeker); k++) SendMessageW(ozPencere, WM_MOUSEWHEEL, MAKEWPARAM(0, denemeTeker > 0 ? 120 : -120), 0);
    if (denemeSatir >= 0 && denemeSatir < (int)odaSatirYeri.size()) {
      const RECT r = odaSatirYeri[denemeSatir].r;
      SendMessageW(ozPencere, WM_LBUTTONDOWN, 0, MAKELPARAM(r.left + 20, r.top + 20));
    }
    if (denemeCevap && odaAcikSatir >= 0)
      SendMessageW(ozPencere, WM_LBUTTONDOWN, 0, MAKELPARAM(odaCevapYeri.left + 12, odaCevapYeri.top + 12)); // check build: click "Cevap yaz"
    bit = GetTickCount() + 350;
    while (GetTickCount() < bit) {
      while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) {
        TranslateMessage(&m);
        DispatchMessageW(&m);
      }
      Sleep(2);
    }
  }
  if ((denemeSonraBas || denemeSonraGeri) && ozPencere) {
    if (odaSekme) odaSekmeSec(0);
    if (denemeSonraGeri == 1) odaSatirAc(-1);
    if (!denemeSonra.empty() && ozAlan[1]) SetWindowTextW(ozAlan[1], denemeSonra.c_str());
    if (!denemeSonraAlici.empty() && ozAlan[0]) SetWindowTextW(ozAlan[0], denemeSonraAlici.c_str());
    if (denemeSonraGeri == 2) odaSatirAc(-1);
    for (int k = 0; k < denemeSonraBas && ozPencere; k++) {
      SetWindowTextW(ozParola, denemeParola.c_str());
      tusaBas(ozAna);
      bit = GetTickCount() + 400;
      while (GetTickCount() < bit) {
        while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) {
          TranslateMessage(&m);
          DispatchMessageW(&m);
        }
        Sleep(2);
      }
    }
#ifdef JJ_DENETIM
    gunluk("sonra: %d harf; alici acik konusmanin: %d", GetWindowTextLengthW(ozAlan[1]), konusmaAdresi());
#endif
  }
#ifdef JJ_DENETIM
  for (size_t a = 0; a < denemeSira.size() && ozPencere;) { // row:n (-1: back to the list) · text:t · to:t · account:n · press:1 · read:1 · room:n · wait:ms
    const size_t j = std::min(denemeSira.find(';', a), denemeSira.size()), iki = denemeSira.find(':', a);
    const std::string ne = denemeSira.substr(a, iki - a), deger = denemeSira.substr(iki + 1, j - iki - 1);
    a = j + 1;
    auto bekle = [&](DWORD enAz, auto tamam) {
      const DWORD bas = GetTickCount();
      while (GetTickCount() - bas < enAz || (!tamam() && GetTickCount() - bas < 20000)) {
        while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) {
          TranslateMessage(&m);
          DispatchMessageW(&m);
        }
        Sleep(2);
      }
    };
    if (ne == "row") odaSatirAc(atoi(deger.c_str()));
    else if (ne == "text" || ne == "to") SetWindowTextW(ozAlan[ne == "text"], genis(deger).c_str());
    else if (ne == "account") SetWindowTextW(ozHesap, genis(deger).c_str());
    else if (ne == "wait") bekle(atoi(deger.c_str()), [] { return true; });
    else if (ne == "room") {
      odaGec(atoi(deger.c_str()), false);
      bekle(200, [&] { return ozPencere && odaHazir && odaYaziBitti && ozRenk == atoi(deger.c_str()); });
    } else {
      if (ne == "read") odaSekmeSec(1);
      else if (odaSekme) odaSekmeSec(0);
      SetWindowTextW(ozParola, denemeParola.c_str());
      tusaBas(ozAna);
      bekle(400, [] { return !beklenen; });
    }
    int taslak = 0;
    for (const OdaSatir& r : odaSatirlar) taslak += r.taslak;
    gunluk("step %s: room %d, account %d, conversation %d, %d letters, %d drafts in the list", ne.c_str(), ozRenk, hesapNo(), konusmaAcik() ? odaAcikSatir : -1, ozAlan[1] ? GetWindowTextLengthW(ozAlan[1]) : -1, taslak);
  }
#endif
  if (odaOdakZorla > -2 && ozPencere) {
    SetTimer(ozPencere, 2, 15, nullptr);
    bit = GetTickCount() + (DWORD)denemeAra;
    while (GetTickCount() < bit) {
      while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) {
        TranslateMessage(&m);
        DispatchMessageW(&m);
      }
      Sleep(2);
    }
  } // check build: as if a field had the focus
  if (denemeUc && ozPencere) {
    float px = -1, py = -1;
    {
      std::lock_guard<std::mutex> kl(kayitKilit);
      for (const CanliUc& cu : canliUc[ozRenk])
        if (odaUcYeri(cu.uc, px, py)) break;
    }
    if (px >= 0) odaUcBak((int)px + 3, (int)py + 2);
  } // check build: move to the first real tip on the screen
  {
    GdiFlush();
    CLSID c = pngKodlayici();
    if (ozPencere && IsWindowVisible(ozPencere)) {
      HDC ek = GetDC(nullptr), b = CreateCompatibleDC(ek);
      HBITMAP bm = CreateCompatibleBitmap(ek, penW, penH);
      HGDIOBJ es = SelectObject(b, bm);
      PrintWindow(ozPencere, b, 2);
      SelectObject(b, es);
      {
        Gdiplus::Bitmap hb(bm, nullptr);
        hb.Save(png.c_str(), &c);
      }
      DeleteDC(b);
      DeleteObject(bm);
      ReleaseDC(nullptr, ek);
    } else {
      Gdiplus::Bitmap cikti(sahneW, sahneH, PixelFormat32bppPARGB);
      Gdiplus::Graphics g(&cikti);
      g.Clear(Gdiplus::Color(255, 84, 88, 96));
      Gdiplus::Bitmap sb(sahneW, sahneH, sahneW * 4, PixelFormat32bppPARGB, (BYTE*)sahnePx);
      g.DrawImage(&sb, 0, 0);
      cikti.Save(png.c_str(), &c);
    }
  }
#ifdef JJ_DENETIM
  if (denemeOda == 1 || ozRenk == 1) gunluk("%s", mesajDurumu().c_str());
#endif
  if (denemeOda >= 0) gunluk("oda %d: parola %d harf; soz: %s", ozRenk, ozParola ? GetWindowTextLengthW(ozParola) : -1, dar(odaDurumYazi).c_str());
  if (denemeCikis && sahne) {
    odaKapat();
    bit = GetTickCount() + 2500;
    while (sahne && GetTickCount() < bit) {
      while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) {
        TranslateMessage(&m);
        DispatchMessageW(&m);
      }
      Sleep(2);
    }
  } // check build: leaving (times are in the log)
  calisiyor = false;
  if (ag.joinable()) ag.join();
  if (sahne) DestroyWindow(sahne);
  return 0;
}
