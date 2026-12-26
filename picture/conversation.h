// ---------------------------------------------------------------- the room of messages: people on the left, and in the same place the conversation of the one who was clicked; the form beside it is the answer
// An item counts as read when its conversation is opened. The texts are kept as long as the room is open, no longer.
static MesajOkuma mesajlar;
static std::vector<MesajKisi> mesajKisi; // one for each row of the list
static bool mesajVar = false;            // the box was read in this room
static KasaYeri mesajYeri;               // whose box
static int mesajEnCok = 0;               // the longest text, as the wallet program said it last
struct Balon {
  int i, ust, en, boy;                   // i: into the reading; the place from the top of the whole conversation
};
static std::vector<Balon> konusma;
static int konusmaBoy = 0, konusmaKay = 0, konusmaUst = 0, konusmaAlt = 0; // height of the whole · how far it is moved up from its newest end · the place where it is seen
static bool konusmaAcik() { return odaAcikSatir >= 0 && odaAcikSatir < (int)odaSatirlar.size() && odaSatirlar[odaAcikSatir].tur == 1 && odaAcikSatir < (int)mesajKisi.size(); }
static void mesajSil() {
  for (Mesaj& m : mesajlar.l) sil(m.metin);
  mesajlar = MesajOkuma();
  mesajKisi.clear();
  konusma.clear();
  mesajVar = false;
}
static std::wstring mesajAni(long long ms, bool uzun) { // today only the time
  const time_t z = (time_t)(ms / 1000), b = _time64(nullptr);
  tm t{}, s{};
  if (ms <= 0 || localtime_s(&t, &z) || localtime_s(&s, &b)) return L"?";
  wchar_t y[32];
  if (t.tm_yday == s.tm_yday && t.tm_year == s.tm_year) swprintf(y, 32, L"%02d:%02d", t.tm_hour, t.tm_min);
  else if (uzun || t.tm_year != s.tm_year) swprintf(y, 32, L"%04d-%02d-%02d %02d:%02d", t.tm_year + 1900, t.tm_mon + 1, t.tm_mday, t.tm_hour, t.tm_min);
  else swprintf(y, 32, L"%02d-%02d %02d:%02d", t.tm_mon + 1, t.tm_mday, t.tm_hour, t.tm_min);
  return y;
}
static std::wstring mesajKim(const MesajKisi& k) {
  if (k.kisi.empty()) return D(L"İmzası geçersiz");
  return !k.ad.empty() ? k.ad : genis(k.jj.substr(0, 10)) + L"\u2026" + genis(k.jj.substr(56));
}
static void mesajSatirlari() { // the rows of the people
  odaListeSil();
  odaAcikSatir = -1;
  mesajKisi = mesajKisileri(mesajlar.l, _time64(nullptr) * 1000);
  for (const MesajKisi& k : mesajKisi) {
    const Mesaj& son = mesajlar.l[k.l.back()];
    OdaSatir r{mesajKim(k), L"", mesajAni(son.zaman, false), 0.f, false};
    r.tur = 1;
    r.uyari = k.kisi.empty();
    r.adres = genis(k.jj);
    r.metin = (son.giden ? std::wstring(D(L"Sen: ")) : std::wstring()) + son.metin.substr(0, 240);
    if (!mesajYeri.hesap) // the counter knows the box of the first account only
      for (size_t i : k.l) r.yeni += !mesajlar.l[i].giden && !kutuOkunduMu(mesajlar.l[i].zarf);
    if (r.yeni) r.sag = yerKoy(D(L"{1} yeni"), std::to_wstring(r.yeni)) + L"   \u00B7   " + r.sag;
    odaSatirlar.push_back(r);
  }
}
static void konusmaOlc() { // the places of the texts, for the present width
  konusma.clear();
  konusmaBoy = 0;
  if (!konusmaAcik() || !odaDC) return;
  Gdiplus::Graphics g(odaDC);
  g.SetTextRenderingHint(Gdiplus::TextRenderingHintAntiAliasGridFit); // as it is drawn
  Gdiplus::FontFamily aile(L"Segoe UI");
  Gdiplus::Font f(&aile, (float)oyazi(16), Gdiplus::FontStyleRegular, Gdiplus::UnitPixel);
  const int gen = odaCiktiYeri.right - odaCiktiYeri.left, enCok = gen * 4 / 5, enAz = ow(24) + oyazi(13) * 14, alti = (int)ceilf(oyazi(13) * 1.33f) + ow(12);
  int y = alti + ow(12); // the first line says how far back it goes
  for (size_t i : mesajKisi[odaAcikSatir].l) {
    Gdiplus::RectF o;
    g.MeasureString(mesajlar.l[i].metin.c_str(), -1, &f, Gdiplus::RectF(0, 0, (float)(enCok - ow(28)), 1e6f), nullptr, &o);
    const int boy = (int)ceilf(o.Height) + ow(18) + alti;
    konusma.push_back({(int)i, y, std::clamp((int)ceilf(o.Width) + ow(28) + 1, std::min(enAz, enCok), enCok), boy});
    y += boy + ow(12);
  }
  konusmaBoy = y;
}
static int konusmaEnCok() { return std::max(0, konusmaBoy - (konusmaAlt - konusmaUst)); }
static RECT balonYeri(const Balon& b) {
  const int y = b.ust + (konusmaEnCok() ? konusmaAlt - konusmaBoy + konusmaKay : konusmaUst); // a short one begins at the top
  const bool giden = mesajlar.l[b.i].giden;
  return RECT{giden ? odaCiktiYeri.right - b.en : odaCiktiYeri.left, y, giden ? odaCiktiYeri.right : odaCiktiYeri.left + b.en, y + b.boy};
}
static void konusmaCiz(Gdiplus::Graphics& g) { // in the image of the room, where the list stands otherwise
  const MesajKisi& k = mesajKisi[odaAcikSatir];
  const int sol = odaCiktiYeri.left, alt = odaCiktiYeri.bottom;
  const float gen = (float)(odaCiktiYeri.right - sol);
  Gdiplus::FontFamily aile(L"Segoe UI"), hafif(L"Segoe UI Light");
  const Gdiplus::FontStyle R = Gdiplus::FontStyleRegular;
  Gdiplus::Font fAd(&hafif, (float)ow(27), R, Gdiplus::UnitPixel), fMetin(&aile, (float)oyazi(16), R, Gdiplus::UnitPixel), fKucuk(&aile, (float)oyazi(13), R, Gdiplus::UnitPixel),
      fNot(&aile, (float)oyazi(14), R, Gdiplus::UnitPixel);
  Gdiplus::SolidBrush beyaz(Gdiplus::Color(255, 255, 255, 255)), soluk(Gdiplus::Color(224, 255, 255, 255)), vurgu(odaAcikTon(1));
  Gdiplus::Pen cizgi(Gdiplus::Color(90, 255, 255, 255), 1.f);
  Gdiplus::StringFormat tek, saga, orta;
  tek.SetFormatFlags(Gdiplus::StringFormatFlagsNoWrap);
  tek.SetTrimming(Gdiplus::StringTrimmingEllipsisCharacter);
  saga.SetAlignment(Gdiplus::StringAlignmentFar);
  saga.SetFormatFlags(Gdiplus::StringFormatFlagsNoWrap);
  orta.SetAlignment(Gdiplus::StringAlignmentCenter);
  orta.SetFormatFlags(Gdiplus::StringFormatFlagsNoWrap);
  float y = (float)odaCiktiYeri.top;
  g.DrawString(mesajKim(k).c_str(), -1, &fAd, Gdiplus::RectF((float)(sol - ow(5)), y, gen, (float)ow(44)), &tek, &beyaz);
  y += ow(44);
  const float satir = ceilf(oyazi(13) * 1.33f) + 1;
  if (k.kisi.empty()) {
    g.DrawString(D(L"İmza tutmuyor: bu mesajları kimin yazdığı bilinmiyor."), -1, &fKucuk, Gdiplus::RectF((float)sol, y, gen, satir), &tek, &beyaz);
  } else g.DrawString(genis(k.jj).c_str(), -1, &fKucuk, Gdiplus::RectF((float)sol, y, gen, satir), &tek, &soluk); // all of it: a name can be anybody's
  y += satir + ow(8);
  g.DrawLine(&cizgi, (float)sol, y, (float)odaCiktiYeri.right, y);
  konusmaUst = (int)y + 1;
  konusmaAlt = alt - ow(44);
  konusmaKay = std::clamp(konusmaKay, 0, konusmaEnCok());
  g.SetClip(Gdiplus::RectF((float)sol - ow(6), (float)konusmaUst, gen + 2 * ow(6), (float)(konusmaAlt - konusmaUst)));
  if (!konusma.empty()) {
    const int bas = balonYeri(konusma[0]).top - konusma[0].ust;
    g.DrawString(mesajlar.dahaVar ? D(L"Son 7 günün en yeni mesajları") : D(L"Son 7 günün mesajları"), -1, &fKucuk, Gdiplus::RectF((float)sol, (float)(bas + ow(12)), gen, satir), &orta, &soluk);
  }
  for (const Balon& b : konusma) {
    const RECT r = balonYeri(b);
    if (r.bottom < konusmaUst || r.top > konusmaAlt) continue;
    const Mesaj& m = mesajlar.l[b.i];
    const Gdiplus::RectF kutu((float)r.left, (float)r.top, (float)(r.right - r.left - 1), (float)(r.bottom - r.top - 1));
    if (m.giden) { // the own ones stand on their own side, in the colour of the room
      Gdiplus::GraphicsPath yol;
      yuvarlak(yol, kutu, (float)ow(10));
      Gdiplus::SolidBrush f(odaRenk(ozRenk, 0.42f));
      g.FillPath(&f, &yol);
    } else girdiKutusu(g, kutu, (float)ow(10));
    const float ic = kutu.Width - ow(28);
    g.DrawString(m.metin.c_str(), -1, &fMetin, Gdiplus::RectF(kutu.X + ow(14), kutu.Y + ow(9), ic + 2, kutu.Height - ow(9) - satir - ow(4)), nullptr, &beyaz);
    const std::wstring an = mesajAni(m.zaman, true) + (m.kopyasiz ? std::wstring(L"   \u00B7   ") + D(L"kopyası yok") : L"");
    g.DrawString(an.c_str(), -1, &fKucuk, Gdiplus::RectF(kutu.X + ow(14), kutu.GetBottom() - satir - ow(5), ic, satir), &saga, &soluk);
  }
  g.ResetClip();
  odaGeriYeri = RECT{sol, alt - ow(32), sol + ow(170), alt};
  g.DrawString(D(L"\u2039  Listeye dön"), -1, &fNot, Gdiplus::PointF((float)sol, (float)(alt - ow(26))), &vurgu);
  if (!k.kisi.empty()) {
    odaCevapYeri = RECT{sol + ow(186), alt - ow(32), sol + ow(330), alt};
    g.DrawString(D(L"Cevap yaz  \u203A"), -1, &fNot, Gdiplus::PointF((float)(sol + ow(190)), (float)(alt - ow(26))), &vurgu);
  }
  if (konusmaEnCok()) g.DrawString(konusmaKay < konusmaEnCok() ? D(L"Daha eskisi için tekerlekle kaydır") : D(L"En eskisi bu"), -1, &fKucuk, Gdiplus::RectF((float)sol, (float)(alt - ow(26)), gen, satir), &saga, &soluk);
}
static int konusmaBul(POINT p) { // the text under the mouse, or -1
  if (!konusmaAcik() || p.y < konusmaUst || p.y >= konusmaAlt) return -1;
  for (const Balon& b : konusma) {
    const RECT r = balonYeri(b);
    if (PtInRect(&r, p)) return b.i;
  }
  return -1;
}
static void konusmaTikla(POINT p) { // a text goes to the clipboard as it is shown
  const int i = konusmaBul(p);
  if (i < 0) return;
  panoyaKoy(ozPencere, mesajlar.l[i].metin);
  odaDurum(D(L"Mesaj kopyalandı."));
}
static void konusmaTeker(int delta) {
  const int once = konusmaKay;
  konusmaKay = std::clamp(konusmaKay + delta * ow(96) / 120, 0, konusmaEnCok());
  if (konusmaKay != once) odaYenile();
}
static void konusmaOkundu() {
  if (mesajYeri.hesap || !konusmaAcik()) return;
  std::vector<std::pair<std::string, long long>> z;
  for (size_t i : mesajKisi[odaAcikSatir].l)
    if (!mesajlar.l[i].giden) z.push_back({mesajlar.l[i].zarf, mesajlar.l[i].zaman});
  kutuZarf(z, true);
}
static void konusmaGoster(int i) { // the row i is opened, at its newest end
  odaAcikSatir = i;
  konusmaKay = 0;
  konusmaOlc();
  konusmaOkundu();
  if (ozCikti) {
    SetWindowTextW(ozCikti, L"");
    ShowWindow(ozCikti, SW_HIDE);
  }
}
static void konusmaAc(int i) { // clicked. The form beside it becomes the answer, unless something stands in it
  konusmaGoster(i);
  if (!mesajKisi[i].kisi.empty() && ozAlan[1] && !GetWindowTextLengthW(ozAlan[1])) odaCevapYaz();
  odaYenile();
}
static void konusmaKapat() {
  if (konusmaAcik() && ozAlan[1] && !GetWindowTextLengthW(ozAlan[1]) && alanHam(ozAlan[0]) == odaSatirlar[odaAcikSatir].adres) { // no answer was begun: the form is free for somebody else
    SetWindowTextW(ozAlan[0], L"");
    odaDurumYazi.clear();
  }
  mesajSatirlari();
  if (ozCikti) MoveWindow(ozCikti, odaCiktiYeri.left, odaCiktiYeri.top, odaCiktiYeri.right - odaCiktiYeri.left, odaCiktiYeri.bottom - odaCiktiYeri.top, FALSE);
  odaYenile();
}
static void mesajYenidenAc(const std::string& kim) { // the rows were made again: the conversation that was open is open again
  for (size_t i = 0; i < mesajKisi.size(); i++)
    if (!kim.empty() && mesajKisi[i].kisi == kim) return konusmaGoster((int)i);
}
static std::string mesajAcikKim() { return konusmaAcik() ? mesajKisi[odaAcikSatir].kisi : std::string(); }
static void mesajListeKur(const std::string& c, const KasaYeri& yer) { // the answer to a reading
  MesajOkuma o;
  std::string kod;
  std::wstring yazi;
  const bool bos = kasaYok(), oldu = !bos && mesajOku(c, o, kod);
  if (bos) yazi = D(L"Henüz cüzdanın yok.");
  else if (!oldu) {
    size_t i = 0;
    const bool bizim = mesajSatiri(c, i).empty(); // a sentence and no answer of the program: it is written already (turkceCikti)
    yazi = bizim ? genisMetin(c) : L"HATA: " + (kod.empty() ? std::wstring(D(L"Mesajların tamamı okunamadı; yeniden dene.")) : mesajNeden(kod));
    while (!yazi.empty() && (yazi.back() == L'\n' || yazi.back() == L'\r')) yazi.pop_back();
    if (yazi.empty()) yazi = std::wstring(L"HATA: ") + D(L"Mesajların tamamı okunamadı; yeniden dene.");
    if (!kod.empty()) kayit("cuzdan: msg-read olmadi: %s", mesajKelime(kod) ? kod.c_str() : "?");
    if (mesajVar && mesajYeri == yer) { // what was read before stays there
      odaDurumYazi += (odaDurumYazi.empty() ? L"" : L"\n") + yazi;
      return;
    }
  }
  ++odaListeNo;
  odaListeYer = yer;
  odaListeTur = "msg-read";
  odaListeBas = 0;
  const std::string kim = oldu && mesajYeri == yer ? mesajAcikKim() : "";
  mesajSil();
  odaListeSil();
  odaAcikSatir = -1;
  if (oldu) {
    mesajlar = std::move(o);
    mesajVar = true;
    mesajYeri = yer;
    if (mesajlar.enCok) mesajEnCok = mesajlar.enCok;
    if (!yer.hesap) {
      std::vector<std::pair<std::string, long long>> gelen, atlanan;
      for (const Mesaj& m : mesajlar.l)
        if (!m.giden) gelen.push_back({m.zarf, m.zaman});
        else if (m.kisi == mesajlar.adres) atlanan.push_back({m.zarf, m.zaman}); // to ourselves: it lies in our own box, and we have written it
      for (const std::string& a : mesajlar.atlanan) atlanan.push_back({a, 0});
      kutuZarf(gelen, false);  // it stands here: no news any more, but not read either
      kutuZarf(atlanan, true); // nobody has to open it
    }
    mesajSatirlari();
    if (mesajKisi.empty()) yazi = D(L"Son 7 günde mesaj yok.");
    for (const std::wstring& s : {mesajlar.dahaVar ? std::wstring(D(L"Çok mesaj var; yalnız en yenileri okundu.")) : std::wstring(), mesajlar.gidenEksik ? std::wstring(D(L"Gönderdiklerin okunamadı; burada yalnız gelenler var.")) : std::wstring(), kutuSozu(mesajlar.kutu)})
      if (!s.empty()) odaDurumYazi += (odaDurumYazi.empty() ? L"" : L"\n") + s;
  }
  if (ozCikti) {
    MoveWindow(ozCikti, odaCiktiYeri.left, odaCiktiYeri.top, odaCiktiYeri.right - odaCiktiYeri.left, odaCiktiYeri.bottom - odaCiktiYeri.top, FALSE);
    SetWindowTextW(ozCikti, gorunen(yazi).c_str());
    ShowWindow(ozCikti, yazi.empty() ? SW_HIDE : SW_SHOWNA);
  }
  mesajYenidenAc(kim);
}
static void mesajEkle(const std::string& jj, const std::string& metin, const KasaYeri& yer) { // the own message, at once. A later reading brings its copy, and takes the place of all of this
  const MesajGitti g = sonGiden;
  if (!mesajVar || !(mesajYeri == yer) || !tamAdres(g.alici) || !jj1Dogru(jj)) return;
  Mesaj m;
  m.id = g.id.empty() ? "?" + std::to_string(g.zaman) : g.id;
  m.kisi = g.alici;
  m.jj = jj;
  m.metin = genisMetin(metin, 200000);
  m.zaman = g.zaman;
  m.giden = true;
  m.kopyasiz = !g.kopya && g.kopyaBelli;
  for (const Mesaj& x : mesajlar.l)
    if (x.id == m.id) return;
  const std::string kim = mesajAcikKim();
  mesajlar.l.push_back(std::move(m));
  mesajSatirlari();
  if (ozCikti) {
    SetWindowTextW(ozCikti, L"");
    ShowWindow(ozCikti, SW_HIDE);
  }
  mesajYenidenAc(kim);
}
static std::wstring mesajUzunSozu() { // while it is typed: a guide, the wallet program decides
  const long long n = mesajEnCok > 0 && ozAlan[1] ? (long long)alanOku(ozAlan[1]).size() : 0;
  return n > mesajEnCok ? mesajUzun(n, mesajEnCok) : L"";
}
#ifdef JJ_DENETIM
static std::string mesajDurumu() { // for the log of the check build: numbers and our own sentences, never a text of somebody
  int yeni = 0;
  for (const OdaSatir& r : odaSatirlar) yeni += r.yeni;
  wchar_t kutu[300] = L"";
  if (ozCikti && IsWindowVisible(ozCikti)) GetWindowTextW(ozCikti, kutu, 300);
  std::string s = "mesaj odasi: " + std::to_string(mesajlar.l.size()) + " mesaj, " + std::to_string(mesajKisi.size()) + " kisi, " + std::to_string(yeni) + " yeni, acik " + (konusmaAcik() ? std::to_string(konusma.size()) : "-") + "; kutu: " + dar(kutu) + "; durum: " + dar(odaDurumYazi);
  for (char& c : s)
    if (c == '\r' || c == '\n') c = ' ';
  return s;
}
#endif
