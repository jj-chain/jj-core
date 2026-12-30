// ---------------------------------------------------------------- the swap desk speaks inside an open room
// The strip above the title, at the upper left, the same in all four rooms: a card for seven seconds, then one line that stays until the desk is opened or the reason is gone. Three things
// can stand there: money in danger, a question, plain news; the more urgent one first. A click or F2 opens the desk. No amount, no name and no coin: the sentences are those of the notice.
// What has stood there in full for two seconds, with the room in front and nobody having locked the computer, was seen: Windows does not say it again. In every other case it does.
// The line needs no memory of its own for the questions: whether one is still asked, and until when, is asked of the desk (takasSoru)
struct MasaSoz {
  bool var = false, kart = false, goruldu = false; // kart: it has not been a card yet · goruldu: it was seen as one
  std::wstring yazi, masa;                         // masa: the wallet that a warning is about
  long long son = 0;                               // the hour that the warning says
  int onem = 0;
};
static MasaSoz masaSoz[3]; // 0 a warning, 1 a question, 2 plain news
static const int MASA_KUTU[3] = {HB_UYARI, HB_SORU, HB_TAKAS};
static int masaNe = -1;       // which of them is a card now
static double masaT = 0, masaGor = 0; // how long it has been shown · of that in full and in front
static const double MASA_GOR = 2000;

static std::wstring masaYazi(int n) { // empty: there is no longer a reason
  const long long simdi = _time64(nullptr) * 1000;
  MasaSoz& s = masaSoz[n];
  if (!s.var) return L"";
  if (n == 0) return s.son && simdi >= s.son ? takasHemen() : s.yazi;
  if (n == 2) return s.yazi;
  long long son = 0;
  bool var = false;
  for (const TakasSart& q : takasSoru)
    if (q.son <= 0) var = true;
    else if (q.son > simdi) var = true, son = son ? std::min(son, q.son) : q.son;
  return !var ? L"" : son ? yerKoy(D(L"Bir takas kararını bekliyor, en geç {1}."), takasSaat(son)) : takasSoruHaberi();
}
static void masaKoy(const Haber& h) { // what is said of the desk, before it is looked where Windows can show it (haberKoy)
  const int n = h.kutu & HB_UYARI ? 0 : h.kutu & HB_SORU ? 1 : 2;
  MasaSoz& s = masaSoz[n];
  if (n == 0) {
    Haber eski;
    eski.masa = s.masa, eski.son = s.son, eski.onem = s.onem;
    if (h.yazi.empty()) { // no more than this is at stake in that wallet now
      if (s.var && s.masa == h.masa && uyariOnem(eski) > h.onem) s = MasaSoz{};
      return;
    }
    if (s.var && !uyariGecer(h, eski)) return;
  }
  if (n == 2 && !haberAcik) return; // with the notices off only what waits is shown
  s = MasaSoz{};
  s.var = s.kart = true;
  s.yazi = h.yazi, s.masa = h.masa, s.son = h.son, s.onem = h.onem;
  if (masaNe == n) masaNe = -1;
}
static void masaGeri(int kutu) { // the desk was opened, or it belongs to another wallet
  for (int n = 0; n < 3; n++)
    if (kutu & MASA_KUTU[n]) {
      masaSoz[n] = MasaSoz{};
      if (masaNe == n) masaNe = -1;
    }
}
static bool masaBorc(int n) { // Windows has not shown it yet, or shows it just now
  auto bu = [&](const Haber& h) { return h.kutu & MASA_KUTU[n] && (n == 1 || h.yazi == masaSoz[n].yazi); };
  return (haberVar && haberVerildi && bu(haberBu)) || std::any_of(haberSira.begin(), haberSira.end(), bu) || std::any_of(haberBorc.begin(), haberBorc.end(), bu);
}
static void takasSoruGor(const std::string& no);
static void masaGoruldu(int n) {
  masaSoz[n].goruldu = true;
  gunluk("masa seridi goruldu: %d", n);
  if (n == 1) {
    for (const TakasSart& q : takasSoru) takasSoruGor(takasSoruNo(q));
    return;
  }
  haberAyikla([&](Haber& h) { return h.kutu & MASA_KUTU[n] && h.yazi == masaSoz[n].yazi; });
  haberIleri();
}
static int masaEni() { // from the light in the corner to the light beside the name of the room above
  const int ust = KOMSU[ozRenk][UST];
  return penW / 2 - (ust < 0 ? ow(12) : kartAdEni(ust) / 2 + ow(62)) - ow(70);
}
struct MasaOlcu {
  int w, h, yazi, alt, tus; // yazi, alt: size of the letters · tus: width of the key
  float metinEn, metinBoy;
  bool sar, iki; // the sentence may take a second line · the name of the desk stands below it
  bool sigar;
};
static const wchar_t* masaAlti() { return D(L"Takas masası"); }
static MasaOlcu masaOlc(const std::wstring& y, bool kart) {
  HDC dc = CreateCompatibleDC(nullptr);
  MasaOlcu o{};
  {
    Gdiplus::Graphics g(dc);
    Gdiplus::FontFamily aile(L"Segoe UI");
    Gdiplus::RectF r;
    const int cok = masaEni(), boy = ow(94);
    Gdiplus::Font ft(&aile, (float)odaTusYazi(), Gdiplus::FontStyleRegular, Gdiplus::UnitPixel);
    g.MeasureString(L"F2", -1, &ft, Gdiplus::PointF(0, 0), &r);
    o.tus = (int)ceilf(r.Width) + ow(8);
    const int bos = 2 * ow(16) + ow(12) + o.tus;
    o.alt = oyazi(15);
    o.sar = o.iki = kart;
    for (o.yazi = oyazi(kart ? 20.f : 16.f);;) { // where it would not fit otherwise: smaller letters, but never below the smallest of the room; then the card goes without the name of the desk, and the line takes a second one
      Gdiplus::Font f(&aile, (float)o.yazi, Gdiplus::FontStyleRegular, Gdiplus::UnitPixel);
      Gdiplus::StringFormat s;
      if (!o.sar) s.SetFormatFlags(Gdiplus::StringFormatFlagsNoWrap);
      g.MeasureString(y.c_str(), -1, &f, Gdiplus::RectF(0, 0, o.sar ? (float)(cok - bos) : 10000.f, 10000.f), &s, &r);
      o.metinEn = ceilf(r.Width) + 1;
      o.metinBoy = ceilf(r.Height);
      o.w = (int)o.metinEn + bos;
      o.h = (int)o.metinBoy + (o.iki ? (int)ceilf(o.alt * 1.33f) : 0) + 2 * ow(kart ? 6.f : 5.f);
      o.sigar = o.w <= cok && o.h <= boy;
      if (o.sigar) break;
      if (o.yazi > oyazi(0)) o.yazi--;
      else if (o.iki) o.iki = false;
      else if (!o.sar) o.sar = true;
      else break;
    }
    o.w = std::min(o.w, cok);
  }
  DeleteDC(dc);
  return o;
}
static RECT masaYer(int w, int h) { return RECT{ow(70), std::max(0, std::min(ow(12), ow(96) - h)), ow(70) + w, std::max(0, std::min(ow(12), ow(96) - h)) + h}; }
static bool masaCiz(const std::wstring& y, bool kart) {
  const std::wstring ne = (kart ? L"k" : L"s") + y;
  if (ne == masaCizilen && kartPen[KART_MASA]) return true;
  const MasaOlcu o = masaOlc(y, kart);
  uint32_t* px = nullptr;
  if (!kartPenKur(KART_MASA, o.w, o.h, &px)) return false;
  SetWindowTextW(kartPen[KART_MASA], (y + L" " + masaAlti() + L". F2").c_str());
  Gdiplus::Bitmap bm(o.w, o.h, o.w * 4, PixelFormat32bppPARGB, (BYTE*)px);
  Gdiplus::Graphics g(&bm);
  g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
  g.SetTextRenderingHint(Gdiplus::TextRenderingHintAntiAlias);
  Gdiplus::GraphicsPath yol, tus;
  yuvarlak(yol, Gdiplus::RectF(1, 1, o.w - 3.f, o.h - 3.f), std::min((float)ow(16), o.h / 2.f - 2));
  Gdiplus::SolidBrush z(kartZemin(0)), beyaz(Gdiplus::Color(255, 255, 255, 255));
  Gdiplus::Pen kn(kartTon(0, 0.55f), std::max(1.f, penS)), ince(Gdiplus::Color(110, 255, 255, 255), 1.f);
  g.FillPath(&z, &yol);
  g.DrawPath(&kn, &yol);
  Gdiplus::FontFamily aile(L"Segoe UI");
  Gdiplus::Font f(&aile, (float)o.yazi, Gdiplus::FontStyleRegular, Gdiplus::UnitPixel), fa(&aile, (float)o.alt, Gdiplus::FontStyleRegular, Gdiplus::UnitPixel),
      ft(&aile, (float)odaTusYazi(), Gdiplus::FontStyleRegular, Gdiplus::UnitPixel);
  Gdiplus::StringFormat s, orta;
  if (!o.sar) s.SetFormatFlags(Gdiplus::StringFormatFlagsNoWrap);
  s.SetTrimming(Gdiplus::StringTrimmingEllipsisCharacter);
  orta.SetAlignment(Gdiplus::StringAlignmentCenter);
  orta.SetLineAlignment(Gdiplus::StringAlignmentCenter);
  orta.SetFormatFlags(Gdiplus::StringFormatFlagsNoWrap);
  const float x = (float)ow(16), ust = (float)ow(kart ? 6.f : 5.f), en = (float)(o.w - 2 * ow(16) - ow(12) - o.tus);
  g.DrawString(y.c_str(), -1, &f, Gdiplus::RectF(x, ust, en + 1, o.metinBoy + 1), &s, &beyaz);
  if (o.iki) g.DrawString(masaAlti(), -1, &fa, Gdiplus::PointF(x, ust + o.metinBoy), &beyaz);
  const float tb = std::min((float)o.h - 6, odaTusYazi() * 1.33f + ow(4));
  const Gdiplus::RectF t((float)(o.w - ow(16) - o.tus), (o.h - tb) / 2, (float)o.tus, tb);
  yuvarlak(tus, t, std::min((float)ow(6), tb / 2 - 1));
  g.DrawPath(&ince, &tus);
  g.DrawString(L"F2", -1, &ft, t, &orta, &beyaz);
  masaCizilen = ne;
  return true;
}
static void masaGizle() { // a question of the program is open, or the room is being left. A card that was not seen comes again
  kartGizle(KART_MASA);
  if (masaNe >= 0 && masaSoz[masaNe].goruldu) masaSoz[masaNe].kart = false;
  masaNe = -1;
}
static bool masaKarti() { return masaNe >= 0; } // while it stands there no card of a room comes
static RECT masaSaat(double gecen, bool onde, const RECT& kart) { // with the clock of the cards. kart: where one of a room stands now, or nothing. Returns where the strip is taken
  for (int n = 0; n < 3; n++)
    if (masaSoz[n].var && masaYazi(n).empty()) masaGeri(MASA_KUTU[n]);
  if (masaNe >= 0) {
    if (onde) {
      if (masaT >= KART_GELIS && masaT < KART_SURE) masaGor += gecen;
      masaT += gecen;
      if (masaGor >= MASA_GOR && !masaSoz[masaNe].goruldu) {
        if (ekranTut() & TUT_YOK) masaGor = 0; // nobody is there
        else masaGoruldu(masaNe);
      }
    }
    if (masaT >= KART_SURE + KART_GIDIS) {
      masaSoz[masaNe].kart = false;
      masaNe = -1;
    }
  }
  if (masaNe < 0 && onde && !kart.right)
    for (int n = 0; n < 3 && masaNe < 0; n++) {
      MasaSoz& s = masaSoz[n];
      if (!s.var || !s.kart) continue;
      if (masaBorc(n)) masaNe = n, masaT = masaGor = 0;
      else s.kart = false; // Windows has said it meanwhile
    }
  int ne = masaNe;
  for (int n = 0; n < 3 && ne < 0; n++)
    if (masaSoz[n].var && (!masaSoz[n].kart || !onde)) ne = n;
  const bool kartMi_ = masaNe >= 0;
  RECT yok{}, kes;
  if (ne < 0 || !masaCiz(masaYazi(ne), kartMi_)) {
    kartGizle(KART_MASA);
    return yok;
  }
  const RECT r = masaYer(kartBoy[KART_MASA].cx, kartBoy[KART_MASA].cy);
  if (IntersectRect(&kes, &r, &kart) || !kartAcik(r)) {
    kartGizle(KART_MASA);
    return yok;
  }
  const float a = !kartMi_ ? 1 : masaT < KART_SURE ? yumusak((float)(masaT / KART_GELIS)) : 1 - yumusak((float)((masaT - KART_SURE) / KART_GIDIS));
  static float son = -1;
  if (!IsWindowVisible(kartPen[KART_MASA]) || a != son || a < 1) kartGoster(KART_MASA, r.left, r.top, a);
  son = a;
  if (kartMi_) SetTimer(kartPen[KART_MASA], 1, 15, nullptr);
  else KillTimer(kartPen[KART_MASA], 1);
  return r;
}
static bool masaGit() { // a click on it, or F2. While a job runs the desk opens after it (haberAc)
  if (!ozPencere || !odaHazir || !IsWindowEnabled(ozPencere) || !kartPen[KART_MASA] || !IsWindowVisible(kartPen[KART_MASA])) return false;
  haberAc(Haber{-1, HB_SORU});
  return true;
}

// ---- a question that comes while the desk is out of sight, or goes out of sight before it was seen
struct TakasSoruHal {
  double gor = 0; // so long it has stood on the desk, with the desk in front
  bool goruldu = false, dendi = false;
};
static std::map<std::string, TakasSoruHal> takasSoruHal; // by takasSoruNo
static void takasSoruGor(const std::string& no) { // seen: no notice says it
  takasSoruHal[no].goruldu = true;
  haberSoruGoruldu(no);
}
static void takasGeldik() { // the desk was opened or came to the front: what was said about it is over, and what is not seen now is said when it goes
  haberGeri(HB_SORU | HB_TAKAS | HB_UYARI);
  for (auto& h : takasSoruHal) h.second.dendi = false;
  if (takasPencere && !takasSoru.empty()) SetTimer(takasPencere, TAKAS_SORU_SAAT, 500, nullptr); // it is left again soon, perhaps
}
static void takasSoruBak(double gecen) { // gecen: 0 when a question has just come; else twice a second while one is neither seen nor said
  static int disarida = 0;
  const bool onde = takasOnde();
  disarida = onde ? 0 : gecen > 0 ? disarida + 1 : 2; // for a moment nothing at all can be in front, while Windows goes from one window to the next
  bool bekler = false;
  for (const TakasSart& q : takasSoru) {
    const std::string no = takasSoruNo(q);
    TakasSoruHal& h = takasSoruHal[no];
    if (h.goruldu || h.dendi) continue;
    if (onde && (takasG == TG_TAKASLAR || (takasG == TG_ONAY && takasSart.takas == q.takas && takasSart.adim == q.adim))) {
      h.gor = ekranTut() & TUT_YOK ? 0 : h.gor + gecen;
      if (h.gor >= MASA_GOR) {
        takasSoruGor(no);
        continue;
      }
    } else if (!onde && disarida >= 2) {
      h.dendi = true;
      takasHaber("soru", takasSoruHaberi(), HB_SORU, no);
      continue;
    }
    bekler = true;
  }
  if (!takasPencere) return;
  if (bekler) SetTimer(takasPencere, TAKAS_SORU_SAAT, 500, nullptr);
  else KillTimer(takasPencere, TAKAS_SORU_SAAT);
}
static void takasSoruYeni(const std::vector<TakasSart>& eski) { // the desk has said what it asks now. eski: what it asked before
  auto var = [](const std::vector<TakasSart>& l, const std::string& no) { return std::any_of(l.begin(), l.end(), [&](const TakasSart& e) { return takasSoruNo(e) == no; }); };
  for (const TakasSart& e : eski)
    if (!var(takasSoru, takasSoruNo(e))) haberSoruGoruldu(takasSoruNo(e)); // answered, or no longer asked. The others stay as they are
  for (const TakasSart& q : takasSoru)
    if (!var(eski, takasSoruNo(q))) {
      kayit("takas: karar bekliyor (%s)", q.adim.c_str());
      takasSoruHal.erase(takasSoruNo(q));
    }
  for (auto h = takasSoruHal.begin(); h != takasSoruHal.end();) h = var(takasSoru, h->first) ? std::next(h) : takasSoruHal.erase(h);
  takasSoruBak(0);
}
