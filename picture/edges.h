// ---------------------------------------------------------------- from room to room: by the edge of the screen, by a click on its light, by Alt+arrow, or chosen in the menu
// Each colour of the picture has two neighbours, and the edges of its room lead to them. The view runs round the ring over the seam between the two colours, never through the JJ; to the
// opposite colour it goes over the one between. The desktop is not seen meanwhile: the stage stays, and only the window of the fields is made anew.
// What was written waits in its room, in the memory of this program and nowhere else; every password goes.
static const double KENAR_BEKLE = 450;                              // ms: so long the mouse waits at an edge until it leads on
static const ULONGLONG KENAR_TUS = 2000;                            // ms after a key: whoever writes does not mean the edge
static const double AKIS_BIR = 1200, AKIS_IKI = 1900; // ms: to a neighbour · to the opposite colour
enum { SOL, SAG, UST, ALT };
static const int KOMSU[4][4] = {{1, -1, 3, -1}, {-1, 0, 2, -1}, {-1, 3, -1, 1}, {2, -1, -1, 0}}; // of each colour: left, right, above, below; as the colours lie in the picture

// ---- a text that waits in its room
struct OdaTaslak {
  bool var = false;
  std::array<std::wstring, 3> alan;
  int sekme = 0, odak = -1, hesap = 0;
  DWORD bas = 0, son = 0;
};
static OdaTaslak odaTaslak[4];
static int odaKutuIste = -1; // a notice leads to the received ones of this room
static void taslakVerilen(int renk) { // what was given to a job, and is done, does not wait
  OdaTaslak& t = odaTaslak[renk];
  const std::array<int, 3> y = isAlanlari(renk, t.alan, t.sekme);
  t.var = false;
  for (int i = 0; i < 3; i++) {
    if (y[i] == IS_BITTI) sil(t.alan[i]);
    t.var |= !t.alan[i].empty(); // of one that still runs: it may come back
  }
  if (renk == 1) formVerilen();
  if (!t.var && (renk != 1 || !formYazili(-1))) t = OdaTaslak{};
}
static void gidenBitti(int renk, const std::string& komut) { // a message or a mail has gone, wherever the user is by now: its text stays neither with the job nor with what waits. Only in a field in which it stands again it is seen, and stays until that changes
  const bool burada = ozPencere && !odaSonuyor && ozRenk == renk; // one that fades is left
  if (!burada) taslakVerilen(renk);
  else if (renk == 1) formVerilen();
  for (OdaIs& s : odaIsler[renk])
    for (int i = 1; i < 3; i++)
      if (s.komut == komut && !s.surer && s.soz.empty() && !(burada && s.form == isForm(renk) && alanHam(ozAlan[i]) == s.alan[i])) sil(s.alan[i]);
  if (!burada || renk != 1 || mesajVar || std::none_of(odaSatirlar.begin(), odaSatirlar.end(), [](const OdaSatir& r) { return r.taslak; })) return;
  const std::wstring form = odaForm; // the messages have ended while it was on its way: the list was made when its text still waited, and shows it as a draft
  mesajSatirlari();
  mesajBosGoster();
  mesajYenidenAc(form);
  if (const auto f = formlar.find({formHesap, form}); f != formlar.end() && odaForm != form) { // its row is gone with the draft: that it was sent is said where the user stands now
    odaSatirEkle(std::exchange(f->second.soz, L""));
    formVerilen();
  }
  odaYenile();
}
static void isGeriKoy(int renk, const std::optional<OdaIs>& eski, int no) { // the user said no: it is again as it was, done, if no other one began meanwhile and the text is still the same. no: the room of the press
  if (!eski || std::any_of(odaIsler[renk].begin(), odaIsler[renk].end(), [&](const OdaIs& s) { return s.komut == eski->komut; })) return;
  const bool burada = ozPencere && ozRenk == renk;
  if (burada && no != odaNo) return; // left, and opened again: what stands there was written anew
  for (int i = 0; i < 3; i++)
    if (!eski->alan[i].empty() && !eski->baska[i] && eski->alan[i] != (burada ? alanHam(ozAlan[i]) : odaTaslak[renk].alan[i])) return;
  odaIsler[renk].push_back(*eski);
  if (!burada) taslakVerilen(renk);
}
static void taslakAl() { // the room is left for another one
  OdaTaslak t;
  t.sekme = odaSekme;
  t.hesap = hesapNo();
  const HWND odak = GetFocus();
  for (int i = 0; i < 3; i++) {
    if (!ozAlan[i]) continue;
    if (!i && konusmaAdresi()) continue; // nobody has written that
    t.alan[i] = alanHam(ozAlan[i]);
    t.var |= !t.alan[i].empty();
    if (ozAlan[i] != (odak ? odak : odaOdakTut)) continue;
    t.odak = i;
    SendMessageW(ozAlan[i], EM_GETSEL, (WPARAM)&t.bas, (LPARAM)&t.son);
  }
  odaTaslak[ozRenk] = std::move(t);
  for (std::wstring& s : t.alan) sil(s); // a short one is still there
  if (ozRenk == 1) formKalir = true;
  taslakVerilen(ozRenk);
}
static bool taslakKoy() { // a room is made: what waited there stands in it again
  taslakOdak = -1;
  OdaTaslak t = std::exchange(odaTaslak[ozRenk], OdaTaslak{});
  struct Sil {
    OdaTaslak& t;
    ~Sil() {
      for (std::wstring& s : t.alan) sil(s);
    }
  } tSil{t};
  const bool gorunen = t.var || (ozRenk == 1 && odaForm.empty() && formYazili(formHesap)); // in the fields, or in a row of the list
  t.var |= ozRenk == 1 && formYazili(-1); // also if nothing was written in the conversation that was open
  const bool kutu = std::exchange(odaKutuIste, -1) == ozRenk;
  for (int i = 0; i < 3; i++)
    isAlan(ozRenk, i, t.alan[i], -1); // where the field is empty by now, what is written there is a new text, also when it is the same one
  if (kutu && ozRenk == 1) oturumYeniye = moVar(); // the room reads by itself when it is there
  if (kutu && odaSekme != 1) odaSekmeSec(1); // also when they were counted as read meanwhile
  if (!t.var) return formDon(kutu), false;
  if (const int once = hesapNo(); gorunen && t.hesap != once) { // the text was written for this account. It is that of this room only
    SetWindowTextW(ozHesap, std::to_wstring(t.hesap).c_str());
    seciliHesap = t.hesap;
    hesapOnce = once;
    odaHesapSoz = yerKoy(D(L"Bu yazı {1} ile yazılmıştı; oda o hesaba geçti."), hesapSoz(t.hesap));
    if (kutu) odaAnaKutu = true; // and the received ones that the notice meant are in the box of the first one: that is said
  }
  for (int i = 0; i < 3; i++)
    if (ozAlan[i]) SetWindowTextW(ozAlan[i], t.alan[i].c_str());
  if (ozRenk && !kutu) odaSekmeSec(t.sekme); // the first room has fields only in its first tab
  if (t.odak >= 0 && ozAlan[t.odak]) {
    taslakOdak = t.odak;
    SendMessageW(ozAlan[t.odak], EM_SETSEL, t.bas, t.son);
  }
  formDon(kutu);
  return true;
}

static bool odadaBekler(int r) { // something was written in this room and not sent
  std::array<std::wstring, 3> a;
  if (ozPencere && ozRenk == r)
    for (int i = konusmaAdresi(); i < 3; i++) a[i] = alanHam(ozAlan[i]);
  const bool burada = isBekler(r, a, ozPencere && ozRenk == r ? odaSekme : 0);
  for (std::wstring& s : a) sil(s);
  return burada || isBekler(r, odaTaslak[r].alan, odaTaslak[r].sekme) || (r == 1 && std::any_of(formlar.begin(), formlar.end(), [](const auto& f) {
                                                                               const std::array<int, 3> y = formIsi(f);
                                                                               return std::count(y.begin(), y.end(), (int)IS_YENI) > 0;
                                                                             }));
}
static bool yaziBekler() { // and would be gone with the program
  for (int r = 0; r < 4; r++)
    if (odadaBekler(r)) return true;
  return false;
}
static std::wstring yaziHepsi() { // all of it, in the same way whether its room is open or not
  std::wstring y;
  for (int r = 0; r < 4; r++) {
    if (!odadaBekler(r)) continue;
    for (int i = 0; i < 3; i++)
      for (const std::wstring& a : {ozPencere && ozRenk == r ? alanHam(ozAlan[i]) : std::wstring(), odaTaslak[r].alan[i]})
        if (!a.empty()) y += (wchar_t)(L'0' + r) + std::to_wstring(i) + a + L'\1';
    for (const auto& f : formlar)
      if (r == 1) y += std::to_wstring(f.first.first) + f.first.second + L'\2' + f.second.kime + L'\2' + f.second.metin + L'\1';
  }
  return y;
}
static std::wstring yaziYeri() { // the rooms where it is
  std::wstring y;
  for (int r = 0; r < 4; r++)
    if (odadaBekler(r)) y += (y.empty() ? L"" : L", ") + std::wstring(OZELLIK[r].baslik);
  return y;
}

// ---- the way over the seam
struct AkisDikis { // the links between two neighbouring colours; inside a room they are not drawn
  int w = 0, h = 0;
  std::vector<uint32_t> p;
  float qx = 0, qy = 0;
};
struct AkisIsik { // a light that runs from tip to tip, from one colour to the next
  int ayak;
  std::vector<int> uc;
  float once, r;
};
struct OdaAkis {
  std::vector<int> yol;          // the colours, two or three
  std::vector<OdaCizim> cizim;   // of each: its branches at the scale of the room, and its ground. The first are those of the room that is left
  std::vector<AkisDikis> dikis;  // between them
  std::vector<AkisIsik> isik;
  std::vector<char> hazir;       // under odaKilit
  double bas = 0, onceki = 0, sure = 0, gecen = 0, enUzun = 0, bekledi = 0;
  int kare = 0;
  bool basladi = false;
};
static std::shared_ptr<OdaAkis> akis;
static double akisSabir = 10000; // ms: so long the view waits for a colour that is not drawn yet
static bool denemeOrtuk = false; // check build: as if a taskbar or a panel lay over the edge, while the room is in front
static int denemeHiz = 1; // check build: so many times faster
static bool akisVar() { return akis != nullptr; }
static bool akisYolda() { return akis && akis->basladi; }
static void akisSil() { akis.reset(); }
static AkisDikis dikisCiz(int a, int b, float sc) {
  AkisDikis d;
  float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f;
  std::vector<const Bag*> l;
  for (const Bag& bg : baglar) {
    const Uc &u = uclar[bg.a], &v = uclar[bg.b];
    if (!((u.renk == a && v.renk == b) || (u.renk == b && v.renk == a))) continue;
    l.push_back(&bg);
    x0 = std::min({x0, u.x, v.x});
    x1 = std::max({x1, u.x, v.x});
    y0 = std::min({y0, u.y, v.y});
    y1 = std::max({y1, u.y, v.y});
  }
  if (l.empty()) return d;
  d.w = (int)ceilf((x1 - x0) * sc) + 2;
  d.h = (int)ceilf((y1 - y0) * sc) + 2;
  d.p.assign((size_t)d.w * d.h, 0);
  d.qx = (float)(x0 - GX);
  d.qy = (float)(y0 - GY);
  Gdiplus::Bitmap bm(d.w, d.h, d.w * 4, PixelFormat32bppPARGB, (BYTE*)d.p.data());
  Gdiplus::Graphics g(&bm);
  Gdiplus::Pen k(Gdiplus::Color(0), 1.f);
  for (const Bag* bg : l) {
    const Uc &u = uclar[bg->a], &v = uclar[bg->b];
    k.SetColor(Gdiplus::Color((BYTE)(bg->alfa * 255), (BYTE)((R4[a][0] + R4[b][0]) / 2), (BYTE)((R4[a][1] + R4[b][1]) / 2), (BYTE)((R4[a][2] + R4[b][2]) / 2)));
    g.DrawLine(&k, (u.x - x0) * sc, (u.y - y0) * sc, (v.x - x0) * sc, (v.y - y0) * sc);
  }
  return d;
}
static float aciFarki(float a, float b) { // from a to b, the short way
  float f = b - a;
  while (f > 3.14159265f) f -= 6.2831853f;
  while (f < -3.14159265f) f += 6.2831853f;
  return f;
}
static std::vector<int> akisZinciri(int a, int b) { // tips on the way from one colour to its neighbour, each close to the one before
  float ax, ay, bx, by;
  odaOrta(a, ax, ay);
  odaOrta(b, bx, by);
  const float aa = atan2f(ay, ax), fark = aciFarki(aa, atan2f(by, bx));
  std::vector<std::pair<int, float>> l;
  std::vector<int> ilk;
  for (int r : {a, b})
    for (int i : renkUclari[r]) {
      const float t = aciFarki(aa, atan2f((float)(uclar[i].y - GY), (float)(uclar[i].x - GX))) / fark;
      if (t < -0.15f || t > 1.15f) continue;
      if (fabsf(t) < 0.12f) ilk.push_back((int)l.size());
      l.push_back({i, t});
    }
  std::vector<int> z;
  if (ilk.empty()) return z;
  auto simdi = l[ilk[(size_t)(olay.sayi() * ilk.size()) % ilk.size()]];
  z.push_back(simdi.first);
  for (int n = 0; n < 40 && simdi.second < 0.97f; n++) {
    float en = -1;
    std::pair<int, float> git{-1, 0.f};
    for (const auto& o : l) {
      if (o.second <= simdi.second + 0.004f) continue;
      const float d = hypotf(uclar[o.first].x - uclar[simdi.first].x, uclar[o.first].y - uclar[simdi.first].y);
      if (d > 230 || d <= 30) continue;
      const float q = (float)(o.second - simdi.second) * rast(0.4f, 1.4f);
      if (q > en) {
        en = q;
        git = o;
      }
    }
    if (git.first < 0) break;
    simdi = git;
    z.push_back(simdi.first);
  }
  return z;
}
static void akisKam(int a, int b, float e, float& x, float& y, float& s) { // where the middle of the screen is (units from the JJ) and the scale: round the ring, a little further away in the middle
  float ax, ay, bx, by;
  odaOrta(a, ax, ay);
  odaOrta(b, bx, by);
  const float r0 = hypotf(ax, ay), r1 = hypotf(bx, by), a0 = atan2f(ay, ax), an = a0 + aciFarki(a0, atan2f(by, bx)) * e, r = r0 + (r1 - r0) * e;
  x = cosf(an) * r;
  y = sinf(an) * r;
  s = oS1 * (1 - 0.40f * sinf(3.14159265f * e));
}
// one frame; e: 0 the room that is left .. 1 the next one
static void akisKare(OdaAkis& A, float e) {
  if (!sahnePx) return;
  GdiFlush();
  const int adet = (int)A.yol.size() - 1;
  const float q = yumusak(e) * adet;
  const int i = std::min(adet - 1, (int)q);
  const float f = q - i, orta = sinf(3.14159265f * e);
  const OdaCizim &a = A.cizim[i], &b = A.cizim[i + 1];
  const size_t n = (size_t)sahneW * sahneH;
  bool bVar, aVar;
  {
    std::lock_guard<std::mutex> kl(odaKilit);
    aVar = A.hazir[i];
    bVar = A.hazir[i + 1];
  }
  if (!aVar) return; // akisSaat does not let it come so far
  const int gb = bVar ? (int)(yumusak(f) * 256) : 0, koyu = (int)(0.42f * orta * 256);
  satirlarda(sahneH, [&](int y0, int y1) {
    const uint32_t *p = a.ekran.data(), *r = bVar ? b.ekran.data() : p;
    for (size_t k = (size_t)y0 * sahneW, son = std::min(n, (size_t)y1 * sahneW); k < son; k++) { // two channels at a time; never above 255, so that nothing runs over
      const uint32_t u = p[k], v = r[k];
      uint32_t rb = (((u & 0xFF00FF) * (256 - gb) + (v & 0xFF00FF) * gb) >> 8) & 0xFF00FF, gr = (((u & 0xFF00) * (256 - gb) + (v & 0xFF00) * gb) >> 8) & 0xFF00;
      rb = ((rb * (256 - koyu) + 0x0C001Au * koyu) >> 8) & 0xFF00FF;
      gr = ((gr * (256 - koyu) + 0x0600u * koyu) >> 8) & 0xFF00;
      sahnePx[k] = 0xFF000000u | rb | gr;
    }
  });
  float x, y, s;
  akisKam(A.yol[i], A.yol[i + 1], f, x, y, s);
  const float jx = penW / 2.f - x * s, jy = penH / 2.f - y * s;
  auto kat = [&](const OdaCizim& c, float alfa) {
    if (c.katlar.empty()) return;
    float k = s / c.olcek;
    size_t m = 0;
    while (m + 1 < c.katlar.size() && k < 0.62f) {
      k *= 2;
      m++;
    }
    odaYapistir(c.katlar[m].p.data(), c.katlar[m].w, c.katlar[m].h, jx + c.qx * s, jy + c.qy * s, k, alfa);
  };
  const float al = 1 - yumusak((f - 0.72f) / 0.28f), bl = bVar ? yumusak(f / 0.28f) : 0;
  kat(a, al);
  if (bVar) {
    const AkisDikis& d = A.dikis[i];
    if (!d.p.empty()) odaYapistir(d.p.data(), d.w, d.h, jx + d.qx * s, jy + d.qy * s, s / oS1, std::min(al, bl));
    kat(b, bl);
  }
  Gdiplus::Bitmap bm(sahneW, sahneH, sahneW * 4, PixelFormat32bppPARGB, (BYTE*)sahnePx);
  Gdiplus::Graphics g(&bm);
  g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
  for (const AkisIsik& z : A.isik) {
    if (z.ayak != i || z.uc.size() < 2) continue;
    const float t = std::clamp(f + z.once, 0.f, 0.999f) * (z.uc.size() - 1);
    const Uc &u = uclar[z.uc[(size_t)t]], &v = uclar[z.uc[(size_t)t + 1]];
    const float k = t - (int)t, px = jx + (float)(u.x + (v.x - u.x) * k - GX) * s, py = jy + (float)(u.y + (v.y - u.y) * k - GY) * s, r = z.r * penS, alfa = std::min(1.f, 3 * orta);
    const float* c = R4[f < 0.5f ? A.yol[i] : A.yol[i + 1]];
    for (int h = 3; h >= 1; h--) {
      Gdiplus::SolidBrush fr(h == 1 ? Gdiplus::Color((BYTE)(235 * alfa), 255, 255, 255)
                                    : Gdiplus::Color((BYTE)(40 * alfa), (BYTE)(c[0] + (255 - c[0]) * 0.5f), (BYTE)(c[1] + (255 - c[1]) * 0.5f), (BYTE)(c[2] + (255 - c[2]) * 0.5f)));
      const float rr = r * (h == 1 ? 1.f : h * 1.7f);
      g.FillEllipse(&fr, px - rr, py - rr, 2 * rr, 2 * rr);
    }
  }
}
static void akisVaris() { // the next colour takes the place of the one that a room is entered with
  const std::shared_ptr<OdaAkis> A = std::exchange(akis, nullptr);
  std::lock_guard<std::mutex> k(odaKilit);
  OdaCizim& c = A->cizim.back();
  if (!(odaKatVar = A->hazir.back() != 0)) {
    odaNesil++;
    odaEkran.swap(A->cizim[0].ekran); // left before the next one was drawn: the view goes back over the ground of the last room
    return;
  }
  odaCizimAl(c);
  odaEkran.swap(c.ekran);
}
static void sahneGecirgen(bool evet) { // during the way nothing below the stage gets a click that was meant for a room
  if (!sahne) return;
  const LONG_PTR s = GetWindowLongPtrW(sahne, GWL_EXSTYLE);
  SetWindowLongPtrW(sahne, GWL_EXSTYLE, evet ? s | WS_EX_TRANSPARENT : s & ~(LONG_PTR)WS_EX_TRANSPARENT);
}
static void akisBasla() { // the fields are gone: the window of the next room is made, and stays unseen until the view has arrived
  if (!denemeKay) SetForegroundWindow(sahne); // the keys stay with us; the stage does nothing with them
  if (ozPencere) DestroyWindow(ozPencere);
  odaSonuyor = false;
  ozRenk = akis->yol.back();
  odaHedefKur(ozRenk);
  odaPencereKur();
  sahneGecirgen(false);
  odaKareSayisi = 0;
  odaAciliyor = true;
  odaBas = akis->bas = akis->onceki = simdiMs();
  akis->basladi = true;
}
static void akisSaat() {
  const std::shared_ptr<OdaAkis> A = akis;
  const double simdi = simdiMs(), dt = std::min(100.0, simdi - A->onceki);
  A->onceki = simdi;
  const int adet = (int)A->yol.size() - 1;
  double e = std::min(1.0, (A->gecen + dt) / A->sure);
  const float q = yumusak((float)e) * adet;
  const int i = std::min(adet - 1, (int)q);
  bool var;
  {
    std::lock_guard<std::mutex> k(odaKilit);
    var = A->hazir[i + 1] != 0;
  }
  if (A->bekledi > akisSabir) {
    gunluk("oda akisi: renk %d cizilemedi", A->yol[i + 1]);
    return odaKapat();
  }
  if (!var && q - i > 0.10f) A->bekledi += dt; // the next colour is not drawn yet: the view waits where only this one is seen
  else A->gecen += dt;
  e = std::min(1.0, A->gecen / A->sure);
  if (e >= 1) {
    gunluk("oda akisi: %d -> %d, %.0f ms, %d kare, en uzun %.0f ms, bekledi %.0f ms", A->yol[0], A->yol.back(), simdi - A->bas, A->kare, A->enUzun, A->bekledi);
    akisVaris();
    sahneGecirgen(true);
    odaVar();
    return;
  }
  akisKare(*A, (float)e);
  sahneSun();
  A->kare++;
  odaKareSayisi++;
  A->enUzun = std::max(A->enUzun, simdiMs() - simdi);
}
static void akisKes() { // the room is closed while the view is still on its way: it leaves from the next one
  if (!akis) return;
  akisVaris();
  sahneGecirgen(true);
}

// ---- when it may be left for another one
static ULONGLONG sonTus = 0; // when a key was last pressed in a room
static bool denemeBasili = false; // check build: a mouse button is held
static POINT denemeFare{-1, -1};  // check build: the mouse in the room
static bool soruMu(HWND h) {
  wchar_t s[16] = L"";
  if (!GetClassNameW(h, s, 16)) return false;
  for (const wchar_t* k : {L"JJOnay", L"JJUcret", L"JJSoru", L"JJKasa", L"JJKapanis", L"JJKapi", L"#32770"})
    if (!wcscmp(s, k)) return true;
  return false;
}
static bool odaSoruVar() { // a window that waits for an answer, wherever it stands
  if (sorVar()) return true;
  bool var = false;
  EnumThreadWindows(
      GetCurrentThreadId(),
      [](HWND h, LPARAM l) -> BOOL {
        if (IsWindowVisible(h) && soruMu(h)) *(bool*)l = true;
        return TRUE;
      },
      (LPARAM)&var);
  return var;
}
static bool gecOlur(bool onde) { // onde: only if the room itself has the keys, and nothing else is being followed
  if (!sahne || !ozPencere || !odaHazir || !odaYaziBitti || odaSonuyor || akis || beklenen > 0 || odaIste || !IsWindowEnabled(ozPencere) || odaSoruVar()) return false;
  GUITHREADINFO i{};
  i.cbSize = sizeof i;
  if (GetGUIThreadInfo(GetCurrentThreadId(), &i) && (i.flags & (GUI_INMENUMODE | GUI_POPUPMENUMODE | GUI_SYSTEMMENUMODE))) return false; // the menu of a field
  if (!onde) return true;
  return !secimSuruyor && (denemeKay ? !denemeArkada : GetForegroundWindow() == ozPencere);
}
static bool baskaEkran() { // the room was made for a screen that is not there any more, or has another size by now
  MONITORINFO mi;
  if (!odaEkrani(mi)) return false; // of the room, not of the picture: that one can be put on another screen meanwhile
  const RECT &r = mi.rcMonitor, o{penX, penY, penX + penW, penY + penH};
  return !EqualRect(&r, &o);
}
static bool odaGec(int renk, bool anaHesap = false) { // anaHesap: to the boxes of the first account; the text that waits keeps its own
  if (renk < 0 || renk > 3 || renk == ozRenk || !gecOlur(false)) return false;
  odaBuyut();
  const bool yeni = baskaEkran();
  if (!yeni) odaGorulmeyen(); // as in ozellikAc
  taslakAl();
  if (anaHesap) {
    if (ozHesap) SetWindowTextW(ozHesap, L"0");
    seciliHesap = 0;
  }
  if (yeni) {
    ozellikAc(renk);
    return true;
  }
  akis = std::make_shared<OdaAkis>();
  OdaAkis& A = *akis;
  A.yol = {ozRenk};
  if ((ozRenk + 2) % 4 == renk) A.yol.push_back((ozRenk + 1) % 4);
  A.yol.push_back(renk);
  const int n = (int)A.yol.size();
  A.sure = (n > 2 ? AKIS_IKI : AKIS_BIR) / denemeHiz;
  A.cizim.resize(n);
  A.dikis.resize(n - 1);
  A.hazir.assign(n, 0);
  for (int k = 0; k + 1 < n; k++)
    for (int j = 0; j < 9; j++) A.isik.push_back({k, akisZinciri(A.yol[k], A.yol[k + 1]), rast(-0.1f, 0.14f), rast(2.6f, 4.6f)});
  int nesil;
  {
    std::lock_guard<std::mutex> k(odaKilit);
    A.cizim[0].katlar.swap(odaKatlar);
    A.cizim[0].ekran.swap(odaEkran);
    A.cizim[0].qx = odaQx;
    A.cizim[0].qy = odaQy;
    A.cizim[0].olcek = odaKatOlcek;
    A.hazir[0] = 1;
    std::vector<uint32_t>().swap(odaDiger);
    std::vector<uint32_t>().swap(odaSecili);
    odaKatVar = false;
    nesil = ++odaNesil;
  }
  // one after the other: GDI+ does not draw two of them any faster, and the one that is needed first would be late
  isci("oda akisi", [h = std::weak_ptr<OdaAkis>(akis), yol = A.yol, n, s = sabit, w = PW, y = PH, o = oS1, rx = ox, ry = oy, nesil, bulanik = odaBulanik, pw = penW, ph = penH] {
    for (int k = 1; k < n; k++) {
      const int a = yol[k - 1], b = yol[k];
      const double t0 = simdiMs();
      OdaCizim c = odaHazirla(b, k == n - 1 ? s : std::vector<uint32_t>(), w, y, o);
      c.ekran = odaBoya(b, *bulanik, pw, ph);
      c.rx = rx;
      c.ry = ry;
      AkisDikis d = dikisCiz(a, b, o);
      gunluk("oda akisi: renk %d cizildi, %.0f ms", b, simdiMs() - t0);
      std::lock_guard<std::mutex> kl(odaKilit);
      const std::shared_ptr<OdaAkis> A = h.lock();
      if (!A || nesil != odaNesil) return;
      A->cizim[k] = std::move(c);
      A->dikis[k - 1] = std::move(d);
      A->hazir[k] = 1;
    }
  });
  gunluk("oda akisi: %d -> %d", ozRenk, renk);
  odaNo++;
  odaUstte(true); // before the panels are let go, as in odaKapat
  odaPanelBirak();
  odaSondur();
  return true;
}

static void kartYerles();
static void odaYeniEkran() { // the screen has another size: the open room is laid out anew where it stands. Its windows stay, and with them what was typed, the password, the open conversation, and the work that is waited for
  const double t0 = simdiMs();
  const int kw = bulanikEn(penW), kh = bulanikEn(penH);
  const KonusmaYeri okunan = konusmaYeriAl();
  const bool acik = odaAcikSatir >= 0 && !konusmaAcik();
  auto ustHarf = [] { return SendMessageW(ozCikti, EM_LINEINDEX, SendMessageW(ozCikti, EM_GETFIRSTVISIBLELINE, 0, 0), 0); };
  if (acik)
    if (const LRESULT u = ustHarf(); odaOkunan < 0 || u != odaOkunanUst) odaOkunan = u; // else nobody has moved it since the last time: taken from the line again and again it would creep upwards
  odaEkranBul(true);
  odaSahneOlc(false);
  odaBulanik = std::make_shared<const std::vector<float>>(bulanikUydur(*odaBulanik, kw, kh, bulanikEn(penW), bulanikEn(penH)));
  odaEkran = odaBoya(ozRenk, *odaBulanik, penW, penH);
  sahnePx = nullptr;
  DeleteDC(sahneDC);
  DeleteObject(sahneBmp);
  sahneBmp = odaYuzey(sahneDC, sahneW, sahneH, &sahnePx);
  DeleteDC(odaDC);
  DeleteObject(odaBmp);
  odaBmp = odaYuzey(odaDC, penW, penH, &odaPx);
  SetWindowPos(ozPencere, nullptr, penX + denemeKay, penY, penW, penH, SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOREDRAW);
  const HFONT y0 = odaYazi, c0 = odaCiktiYazi;
  odaYaziKur();
  for (HWND c = GetWindow(ozPencere, GW_CHILD); c; c = GetWindow(c, GW_HWNDNEXT))
    if (const HFONT f = (HFONT)SendMessageW(c, WM_GETFONT, 0, 0); f == y0 || f == c0) SendMessageW(c, WM_SETFONT, (WPARAM)(f == y0 ? odaYazi : odaCiktiYazi), FALSE);
  DeleteObject(y0);
  DeleteObject(c0);
  KillTimer(ozPencere, 2);
  kenarSifir();
  odaIpucu.clear();
  odaIpucuYeri = RECT{0, 0, 0, 0};
  odaIpucuUc = -1;
  odaIsikEski.clear();
  odaKalip();
  odaYerlesim();
  odaCizgiKoy();
  MoveWindow(ozCikti, odaCiktiYeri.left, odaListeUst(), odaCiktiYeri.right - odaCiktiYeri.left, odaCiktiYeri.bottom - odaListeUst(), FALSE);
  odaZeminKur();
  if (konusmaAcik()) konusmaYerles(okunan);
  if (acik) {
    odaAcikYerles();
    SendMessageW(ozCikti, EM_LINESCROLL, 0, SendMessageW(ozCikti, EM_LINEFROMCHAR, odaOkunan, 0) - SendMessageW(ozCikti, EM_GETFIRSTVISIBLELINE, 0, 0));
    odaOkunanUst = ustHarf();
  }
  kartYerles();
  odaYenile();
  const double son = simdiMs();
  odaYeniAra = odaYeniAra > 0 && son - odaYeniSon < 5000 ? std::min(odaYeniAra * 2, 2000.) : 250;
  odaYeniSon = son;
  odaYerBak = son + 3000;
  if (oS1 > odaKatOlcek * 1.02f) odaKeskinKur(); // until it is there the web is drawn from the smaller one
  gunluk("oda yeni ekrana kuruldu: %dx%d, %.0f ms", penW, penH, simdiMs() - t0);
}
static void odaEkranSaat() { // with each frame of the open room, also while work is waited for
  if (odaKucuk()) return; // it has no place on a screen: looked at when it is back
  if (baskaEkran()) { // the first change is followed at once. If Windows says something else each time, the room does not lay itself out without end: it waits longer and longer, and still comes to the last answer
    if (simdiMs() - odaYeniSon >= odaYeniAra) odaYeniEkran();
    return;
  }
  if (odaKeskinGeldi.exchange(false)) {
    odaZeminKur();
    odaYenile();
  }
  RECT r;
  if (simdiMs() < odaYerBak && GetWindowRect(ozPencere, &r) && (r.left != penX + denemeKay || r.top != penY || r.right - r.left != penW || r.bottom - r.top != penH)) // Windows has cut or moved it by itself
    SetWindowPos(ozPencere, nullptr, penX + denemeKay, penY, penW, penH, SWP_NOZORDER | SWP_NOACTIVATE);
}

// ---- the edges
static float kenarYakin[4] = {0, 0, 0, 0};
static int kenarTut = -1;       // the edge at which the mouse waits
static double kenarBas = 0;     // since when
static float kenarDolu = 0;     // how much of the time is over
static bool kenarUzak = false;  // the mouse has been away from the edges since the room was opened, and since something held it back: one that only lies there leads nowhere
static RECT kenarYeri(int yon) {
  const int u = ow(120);
  switch (yon) {
  case SOL: return RECT{0, u, ow(150), penH - u};
  case SAG: return RECT{penW - ow(150), u, penW, penH - u};
  case UST: return RECT{penW / 2 - ow(400), 0, penW / 2 + ow(400), ow(90)};
  default: return RECT{penW / 2 - ow(400), penH - ow(38), penW / 2 + ow(400), penH};
  }
}
static std::wstring kenarAdi(int renk) { // the name of the room, without that of its colour
  const std::wstring b = OZELLIK[renk].baslik;
  const size_t ay = b.find(L" \u00B7 ");
  std::wstring a = ay == std::wstring::npos ? b : b.substr(ay + 3);
  return a.empty() ? a : buyukHarf(a.substr(0, 1)) + a.substr(1);
}
static RECT kenarYaziYeri(int yon) {
  const RECT r = kenarYeri(yon);
  const int satir = (int)ceilf(oyazi(17) * 1.33f);
  switch (yon) {
  case SOL: return RECT{ow(12), penH / 2 - 2 * satir, ow(148), penH / 2 + 2 * satir};
  case SAG: return RECT{penW - ow(148), penH / 2 - 2 * satir, penW - ow(12), penH / 2 + 2 * satir};
  case UST: return RECT{r.left, ow(12), r.right, ow(12) + satir + 1};
  default: return RECT{r.left, penH - ow(8) - satir - 1, r.right, penH - ow(8)};
  }
}
static bool kenarYaziSigar(int yon);
static std::vector<RECT> kenarYazilari() { // where the names stand
  std::vector<RECT> y;
  for (int k = 0; k < 4; k++)
    if (KOMSU[ozRenk][k] >= 0 && kenarYaziSigar(k)) y.push_back(kenarYaziYeri(k));
  return y;
}
static bool kenarYaziSigar(int yon) { return yon != ALT || kenarYaziYeri(yon).top >= penH - ow(64) + (int)ceilf(oyazi(14) * 1.33f); } // on a small screen the line about the network needs that place
// the light of one edge. yakin: how near the mouse is · dolu: how much of the waiting is over · ustune: over the quiet one, which stands in the image of the window
static void kenarCiz(Gdiplus::Graphics& g, int yon, float yakin, float dolu, bool ustune) {
  const int renk = KOMSU[ozRenk][yon];
  if (renk < 0) return;
  const RECT r = kenarYeri(yon);
  const float x0 = (float)r.left, y0 = (float)r.top, w = (float)(r.right - r.left), h = (float)(r.bottom - r.top);
  const bool yanda = yon == SOL || yon == SAG;
  auto ton = [&](float a, float ak) {
    const float* c = R4[renk];
    return Gdiplus::Color((BYTE)(std::clamp(a, 0.f, 1.f) * 255), (BYTE)(c[0] + (255 - c[0]) * ak), (BYTE)(c[1] + (255 - c[1]) * ak), (BYTE)(c[2] + (255 - c[2]) * ak));
  };
  const Gdiplus::GraphicsState d = g.Save();
  g.SetClip(Gdiplus::RectF(x0, y0, w, h), Gdiplus::CombineModeIntersect);
  {
    const Gdiplus::RectF e = yanda ? Gdiplus::RectF((yon == SOL ? 0.f : (float)penW) - w, y0, 2 * w, h) : Gdiplus::RectF(x0, (yon == UST ? 0.f : (float)penH) - h, w, 2 * h);
    Gdiplus::GraphicsPath yol;
    yol.AddEllipse(e);
    Gdiplus::PathGradientBrush b(&yol);
    b.SetCenterColor(ton(ustune ? 0.22f * yakin : 0.32f, 0.12f));
    const Gdiplus::Color dis = ton(0, 0.12f);
    int bir = 1;
    b.SetSurroundColors(&dis, &bir);
    g.FillPath(&b, &yol);
  }
  {
    const float tam = yanda ? h : w, boy = ow(120) + (tam - ow(120)) * dolu, kalin = (float)std::max(2, ow(3)) + ow(4) * dolu, orta = yanda ? y0 + h / 2 : x0 + w / 2;
    Gdiplus::SolidBrush f(ton(ustune ? yakin : 0.75f, 0.62f));
    if (yanda) g.FillRectangle(&f, yon == SOL ? 0.f : penW - kalin, orta - boy / 2, kalin, boy);
    else g.FillRectangle(&f, orta - boy / 2, yon == UST ? 0.f : penH - kalin, boy, kalin);
  }
  if (kenarYaziSigar(yon)) {
    const RECT t = kenarYaziYeri(yon);
    Gdiplus::FontFamily aile(L"Segoe UI");
    Gdiplus::Font f(&aile, (float)oyazi(17), Gdiplus::FontStyleRegular, Gdiplus::UnitPixel);
    Gdiplus::StringFormat sf;
    sf.SetAlignment(yon == SOL ? Gdiplus::StringAlignmentNear : yon == SAG ? Gdiplus::StringAlignmentFar : Gdiplus::StringAlignmentCenter);
    sf.SetLineAlignment(Gdiplus::StringAlignmentCenter);
    Gdiplus::SolidBrush y(Gdiplus::Color((BYTE)(ustune ? 255 * yakin : 235), 255, 255, 255));
    g.DrawString(kenarAdi(renk).c_str(), -1, &f, Gdiplus::RectF((float)t.left, (float)t.top, (float)(t.right - t.left), (float)(t.bottom - t.top)), &sf, &y);
  }
  g.Restore(d);
}
static void kenarSabit(Gdiplus::Graphics& g) { // the quiet lights, as part of the room
  for (int y = 0; y < 4; y++) kenarCiz(g, y, 0, 0, false);
}
static void kenarGoster(HDC dc, int yon) { // an edge as it is now
  const RECT r = kenarYeri(yon);
  HDC ara = CreateCompatibleDC(dc);
  HBITMAP bm = CreateCompatibleBitmap(dc, r.right - r.left, r.bottom - r.top);
  const HGDIOBJ eski = SelectObject(ara, bm);
  BitBlt(ara, 0, 0, r.right - r.left, r.bottom - r.top, odaDC, r.left, r.top, SRCCOPY);
  if (kenarYakin[yon] > 0) {
    Gdiplus::Graphics g(ara);
    g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    g.SetTextRenderingHint(Gdiplus::TextRenderingHintAntiAliasGridFit);
    g.TranslateTransform((float)-r.left, (float)-r.top);
    kenarCiz(g, yon, kenarYakin[yon], kenarTut == yon ? kenarDolu : 0, true);
  }
  BitBlt(dc, r.left, r.top, r.right - r.left, r.bottom - r.top, ara, 0, 0, SRCCOPY);
  SelectObject(ara, eski);
  DeleteObject(bm);
  DeleteDC(ara);
}
static void kenarSifir() { // a room is made
  for (float& y : kenarYakin) y = 0;
  kenarTut = -1;
  kenarDolu = 0;
  kenarUzak = false;
}
static void kenarSaat() { // with each frame of the open room
  POINT f = denemeFare;
  bool basili = denemeBasili, bizde = !denemeArkada && !denemeOrtuk && IsWindowEnabled(ozPencere); // check build: as Windows says it, which names neither a covered window nor a disabled one
  if (!denemeKay) {
    GetCursorPos(&f);
    const HWND h = WindowFromPoint(f);
    bizde = h && (h == ozPencere || IsChild(ozPencere, h)); // not a taskbar that has come up at the edge, nor a panel
    f.x -= penX;
    f.y -= penY;
    for (int t : {VK_LBUTTON, VK_RBUTTON, VK_MBUTTON}) basili |= (GetAsyncKeyState(t) & 0x8000) != 0;
  }
  bizde &= f.x >= 0 && f.y >= 0 && f.x < penW && f.y < penH;
  const int uz[4] = {(int)f.x, penW - 1 - (int)f.x, (int)f.y, penH - 1 - (int)f.y}, dar = ow(22), kose = ow(120);
  int tut = -1;
  bool degisti[4]{};
  for (int y = 0; y < 4; y++) {
    if (KOMSU[ozRenk][y] < 0) continue;
    const float yakin = bizde ? 1 - std::clamp((uz[y] - ow(20)) / (float)ow(200), 0.f, 1.f) : 0;
    degisti[y] = yakin > 0 || kenarYakin[y] > 0;
    kenarYakin[y] = yakin;
    const bool yanda = y == SOL || y == SAG;
    const int boyunca = yanda ? f.y : f.x, tam = yanda ? penH : penW;
    if (bizde && uz[y] < dar && boyunca >= kose && boyunca < tam - kose) tut = y;
  }
  const double simdi = simdiMs();
  if (!bizde || basili || (sonTus && GetTickCount64() - sonTus < KENAR_TUS) || !gecOlur(true)) kenarUzak = false; // held back, wherever the mouse is: when that is over, one that only lies there leads nowhere
  else if (uz[0] >= dar && uz[1] >= dar && uz[2] >= dar && uz[3] >= dar) kenarUzak = true;
  if (!kenarUzak) tut = -1;
  if (tut != kenarTut) kenarBas = simdi;
  kenarTut = tut;
  kenarDolu = tut < 0 ? 0 : (float)std::min(1.0, (simdi - kenarBas) / KENAR_BEKLE);
  if (std::any_of(std::begin(degisti), std::end(degisti), [](bool b) { return b; })) {
    HDC dc = GetDC(ozPencere);
    for (int y = 0; y < 4; y++)
      if (degisti[y]) kenarGoster(dc, y);
    ReleaseDC(ozPencere, dc);
  }
  if (tut >= 0 && kenarDolu >= 1) {
    kenarTut = -1;
    odaGec(KOMSU[ozRenk][tut]);
  }
}
static int kenarda(POINT p) { // the edge whose light lies at that place; -1: none
  for (int y = 0; y < 4; y++) {
    RECT r = kenarYeri(y);
    if (y == SOL) r.right = ow(120);
    if (y == SAG) r.left = penW - ow(120);
    if (KOMSU[ozRenk][y] >= 0 && PtInRect(&r, p)) return y;
  }
  return -1;
}
static bool kenarTikla(POINT p) {
  const int y = kenarda(p);
  if (y < 0) return false;
  if (gecOlur(true)) odaGec(KOMSU[ozRenk][y]);
  return true;
}
static bool masaGit(); // desk_strip.h
static bool odaTusu(const MSG& m) { // Alt+arrow in a room, and F2 for what the swap desk says there. True: it is not for the field
  if (!ozPencere || (m.hwnd != ozPencere && !IsChild(ozPencere, m.hwnd))) return false;
  if (m.message == WM_KEYDOWN || m.message == WM_SYSKEYDOWN) {
    sonTus = GetTickCount64();
    if (!(m.lParam & (1 << 30))) odaTusBekle = false;
  }
  if (odaTusBekle && (m.lParam & (1 << 30)) && (m.message == WM_KEYDOWN || m.message == WM_SYSKEYDOWN || m.message == WM_CHAR || m.message == WM_SYSCHAR)) return true; // held since before the room was there
  if (m.message == WM_KEYDOWN && m.wParam == VK_F2 && !(m.lParam & (1 << 30)) && masaGit()) return true;
  if (m.message != WM_SYSKEYDOWN || !(m.lParam & (1 << 29)) || !(m.lParam & (1 << 24))) return false; // Alt and the digits of the number pad write a letter: only the arrow keys themselves have bit 24
  const int y = m.wParam == VK_LEFT ? SOL : m.wParam == VK_RIGHT ? SAG : m.wParam == VK_UP ? UST : m.wParam == VK_DOWN ? ALT : -1;
  if (y < 0) return false;
  if (!(m.lParam & (1 << 30)) && KOMSU[ozRenk][y] >= 0 && gecOlur(true)) odaGec(KOMSU[ozRenk][y]);
  return true;
}
