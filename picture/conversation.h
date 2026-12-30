// ---------------------------------------------------------------- the room of messages: people on the left, and in the same place the conversation of the one who was clicked; the form beside it is the answer
// An item counts as read when its conversation is opened. What was read is kept as long as the room is open, no longer.
// A text belongs to the conversation it was written in: see formGec.
static MesajOkuma mesajlar;
static std::vector<MesajKisi> mesajKisi; // one for each row of the list
static bool mesajVar = false;            // the box was read in this room
static KasaYeri mesajYeri;               // whose box
static int mesajEnCok = 0;               // the longest text, as the wallet program said it last
struct Balon {
  int i, ust, en, boy;                   // i: into the reading; the place from the top of the whole conversation
};
static std::vector<Balon> konusma;
static size_t konusmaKalan = 0; // the oldest ones, which were not measured yet: that takes time, and strangers decide how much there is
static int konusmaBoy = 0, konusmaKay = 0, konusmaUst = 0, konusmaAlt = 0; // height of the whole · how far it is moved up from its newest end · the place where it is seen
static bool konusmaAcik() { return odaAcikSatir >= 0 && odaAcikSatir < (int)odaSatirlar.size() && odaSatirlar[odaAcikSatir].tur == 1 && odaAcikSatir < (int)mesajKisi.size(); }
static MesajOkuma mesajTam; // the reading that was made with the password, as long as the messages stay open: the process that stays open cannot read all of it again
static KasaYeri mesajTamYeri;
static bool mesajTamVar = false;
static std::wstring mesajOkunmadi; // why the newest ones are not here, although others are: said above the list until a reading succeeds
static bool konusmaYeni = false; // whoever reads an older part has something new below it
static void mesajTamSil() {
  for (Mesaj& m : mesajTam.l) sil(m.metin);
  mesajTam = MesajOkuma();
  mesajTamYeri = KasaYeri();
  mesajTamVar = false;
}
static void mesajSil() {
  for (Mesaj& m : mesajlar.l) sil(m.metin);
  {
    std::lock_guard<std::mutex> k(kutuKilit);
    kutuOdada.clear();
  }
  mesajlar = MesajOkuma();
  mesajKisi.clear();
  konusma.clear();
  konusmaKalan = 0;
  mesajVar = false;
  mesajOkunmadi.clear();
}
static void mesajTamBuyut() { // while the messages stay open the list only grows, also over another room or a notice: what stands on the screen is kept with what the password has read
  for (Mesaj& m : mesajTam.l) sil(m.metin);
  mesajTam.l = mesajlar.l;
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
// ---- the forms: one for each person, and that of the list
static bool formKalir = false; // the room goes, and what is written there waits
static bool formYazili(int hesap) { // -1: of any account
  return std::any_of(formlar.begin(), formlar.end(), [&](const auto& f) { return (hesap < 0 || f.first.first == hesap) && (!f.second.kime.empty() || !f.second.metin.empty()); });
}
static std::array<int, 3> formIsi(const std::pair<const FormAd, FormYazi>& f) { // isAlanlari, of one that waits
  const std::wstring& kim = f.first.second;
  std::array<std::wstring, 3> a{kim.empty() ? f.second.kime : f.second.metin.empty() ? std::wstring() : kim, f.second.metin, L""}; // as the fields hold it
  const std::array<int, 3> y = isAlanlari(1, a, 0, f.first.first);
  for (std::wstring& s : a) sil(s);
  return y;
}
static void formBosalt(FormYazi& f) {
  for (std::wstring* s : {&f.kime, &f.metin, &f.ad, &f.soz}) sil(*s);
  f.bag = KimeBag{};
}
static void formSil() { // the room goes
  if (std::exchange(formKalir, false)) {
    for (auto& f : formlar) { // what became of a text is said with it (isSozu)
      f.second.soz.clear();
      f.second.bag = KimeBag{};
    }
    return;
  }
  for (auto& f : formlar) formBosalt(f.second);
  formlar.clear();
  odaForm.clear();
  odaFormAd.clear();
  std::vector<OdaIs> kalan;
  for (OdaIs& s : odaIsler[1])
    if (s.surer) kalan.push_back(std::move(s));
    else
      for (std::wstring& a : s.alan) sil(a);
  odaIsler[1].swap(kalan);
}
static void formVerilen() { // what was given to a job, and is done, does not wait
  for (auto f = formlar.begin(); f != formlar.end();) {
    if (!f->second.metin.empty() && formIsi(*f)[1] == IS_BITTI) formBosalt(f->second);
    if (f->second.kime.empty() && f->second.metin.empty() && f->second.soz.empty()) f = formlar.erase(f);
    else ++f;
  }
}
static bool konusmaAdresi() { // nothing stands in the form but the address of its conversation: nobody has written it
  return ozRenk == 1 && !odaForm.empty() && ozAlan[1] && !GetWindowTextLengthW(ozAlan[1]);
}
static std::wstring odaninSozu() { // what can stand below the button and belongs to the room, or is said for a moment: it stays with no form
  std::wstring y = odaSusSon + L"\n" + odaHesapSoz + L"\n" + odaBaskaSoz + L"\n" + D(L"Mesaj kopyalandı; mesajlar kapanınca panodan silinir.") + L"\n" + D(L"Kopyalandı; bu odadan çıkınca panodan silinir.") + L"\n" + D(L"Kopyalanamadı; yeniden dene.") + L"\n" + kutuSozu("yok") + L"\n" + kutuSozu("eski");
  for (int r = 0; r < 4; r++) y += L"\n" + isHaberYazi(r);
  return y;
}
static void formGec(const std::wstring& yeni, const std::wstring& ad) { // the only way in which another form comes to stand in the fields, that of the account in the box: recipient, text and what the last press was answered with change together
  if (!ozAlan[0] || !ozAlan[1]) return;
  const FormAd eski{formHesap, odaForm}, bu{hesapNo(), yeni};
  if (bu != eski) {
    const std::wstring duran = odaSekme ? std::wstring() : odaDurumYazi;
    FormYazi e{odaForm.empty() ? alanHam(ozAlan[0]) : std::wstring(), alanHam(ozAlan[1]), odaFormAd, L""}, f;
    satirKat(e.soz, duran, odaninSozu());
    if (odaForm.empty()) e.bag = std::exchange(kimeBag, KimeBag{});
    if (!e.kime.empty() || !e.metin.empty() || !e.soz.empty()) formlar[eski] = std::move(e);
    formBosalt(e); // a short text is still there
    if (const auto s = formlar.find(bu); s != formlar.end()) {
      f = std::move(s->second);
      formlar.erase(s);
    }
    formHesap = bu.first;
    odaForm = bu.second;
    odaFormAd = f.ad;
    if (yeni.empty()) kimeBag = f.bag;
    formKuruluyor = true;
    SetWindowTextW(ozAlan[0], yeni.empty() ? f.kime.c_str() : yeni == FORM_YOK ? L"" : yeni.c_str());
    alanKoy(ozAlan[1], f.metin.c_str()); // Windows forgets with it what undo could bring back
    SendMessageW(ozAlan[1], EM_SETSEL, 0x7FFFFFFF, 0x7FFFFFFF); // to go on writing
    formKuruluyor = false;
    for (int i = 0; i < 2; i++) {
      std::wstring a = alanHam(ozAlan[i]);
      isAlan(1, i, a, -1);
      sil(a);
    }
    if (!odaSekme) { // of the form, and below it what is true of the room now
      odaDurumYazi = f.soz;
      odaIsSozu();
      odaDuranSoz(duran);
      if (hesapOnce >= 0) odaSatirEkle(odaHesapSoz);
      odaKalanSoz();
    }
    formBosalt(f);
  }
  if (!ad.empty()) odaFormAd = ad;
  SendMessageW(ozAlan[0], EM_SETREADONLY, !alanYazilir(0), 0);
  SendMessageW(ozAlan[1], EM_SETREADONLY, !alanYazilir(1), 0);
  odaEksikBak();
}
static std::wstring formAnahtar(int i) { return odaSatirlar[i].adres.empty() ? FORM_YOK : odaSatirlar[i].adres; }
static void mesajSatirlari() { // the rows of the people. Whoever has a text that was not sent has one too, whatever was read
  formVerilen();
  odaListeSil();
  odaAcikSatir = -1;
  mesajKisi = mesajKisileri(mesajlar.l, _time64(nullptr) * 1000);
  std::map<std::wstring, std::pair<const std::wstring*, const std::wstring*>> taslak; // address: text, name. No copies: they would stay in the memory
  for (const auto& f : formlar)
    if (f.first.first == formHesap && !f.first.second.empty() && !f.second.metin.empty()) taslak[f.first.second] = {&f.second.metin, &f.second.ad};
  std::wstring burada = odaForm.empty() ? std::wstring() : alanHam(ozAlan[1]);
  Silen buradaSil(burada);
  if (!burada.empty()) taslak[odaForm] = {&burada, &odaFormAd};
  for (const auto& t : taslak)
    if (t.first != FORM_YOK && std::none_of(mesajKisi.begin(), mesajKisi.end(), [&](const MesajKisi& k) { return genis(k.jj) == t.first; }))
      mesajKisi.insert(mesajKisi.begin(), {dar(t.first), dar(t.first), *t.second.second, {}, 0}); // of whom nothing was read
  for (const MesajKisi& k : mesajKisi) {
    const Mesaj* son = k.l.empty() ? nullptr : &mesajlar.l[k.l.back()];
    OdaSatir r{mesajKim(k), L"", son ? mesajAni(son->zaman, false) : std::wstring(), 0.f, false};
    r.tur = 1;
    r.uyari = k.kisi.empty();
    r.adres = genis(k.jj);
    r.giden = son && son->giden;
    if (son) r.metin = son->metin.substr(0, 240);
    if (const auto t = taslak.find(r.adres); t != taslak.end() && !k.jj.empty()) {
      r.taslak = true;
      r.giden = false;
      sil(r.metin);
      r.metin.assign(*t->second.first, 0, 240);
    }
    if (!mesajYeri.hesap) // the counter knows the box of the first account only
      for (size_t i : k.l) r.yeni += !mesajlar.l[i].giden && !kutuOkunduMu(mesajlar.l[i].zarf);
    if (r.yeni) r.sag = yerKoy(D(L"{1} yeni"), std::to_wstring(r.yeni)) + L"   \u00B7   " + r.sag;
    odaSatirlar.push_back(std::move(r));
  }
}
static void konusmaOlc(int kadar) { // the places of the texts, for the present width: from the newest one up, until so much of the conversation has its place
  if (!konusmaAcik() || !odaDC || !konusmaKalan || konusmaBoy >= kadar) return;
  Gdiplus::Graphics g(odaDC);
  g.SetTextRenderingHint(Gdiplus::TextRenderingHintAntiAliasGridFit); // as it is drawn
  Gdiplus::FontFamily aile(L"Segoe UI");
  Gdiplus::Font f(&aile, (float)oyazi(16), Gdiplus::FontStyleRegular, Gdiplus::UnitPixel);
  const int gen = odaCiktiYeri.right - odaCiktiYeri.left, enCok = gen * 4 / 5, enAz = ow(24) + oyazi(13) * 14, alti = (int)ceilf(oyazi(13) * 1.33f) + ow(12);
  std::vector<Balon> l;
  for (int var = konusmaBoy; konusmaKalan && var < kadar; var += l.back().boy + ow(12)) {
    const size_t i = mesajKisi[odaAcikSatir].l[--konusmaKalan];
    Gdiplus::RectF o;
    g.MeasureString(mesajlar.l[i].metin.c_str(), -1, &f, Gdiplus::RectF(0, 0, (float)(enCok - ow(28)), 1e6f), nullptr, &o);
    const int boy = (int)ceilf(o.Height) + ow(18) + alti;
    l.push_back({(int)i, 0, std::clamp((int)ceilf(o.Width) + ow(28) + 1, std::min(enAz, enCok), enCok), boy});
  }
  konusma.insert(konusma.begin(), l.rbegin(), l.rend());
  int y = alti + ow(12); // the first line says how far back it goes
  for (Balon& b : konusma) {
    b.ust = y;
    y += b.boy + ow(12);
  }
  konusmaBoy = y;
}
static int konusmaEkran() { return 2 * (odaCiktiYeri.bottom - odaCiktiYeri.top); } // more than what is seen at once
static int konusmaEnCok() { return std::max(0, konusmaBoy - (konusmaAlt - konusmaUst)); }
static RECT balonYeri(const Balon& b) {
  const int y = b.ust + (konusmaEnCok() ? konusmaAlt - konusmaBoy + konusmaKay : konusmaUst); // a short one begins at the top
  const bool giden = mesajlar.l[b.i].giden;
  return RECT{giden ? odaCiktiYeri.right - b.en : odaCiktiYeri.left, y, giden ? odaCiktiYeri.right : odaCiktiYeri.left + b.en, y + b.boy};
}
static std::wstring mesajBosNeden; // why nothing that was read stands here: the messages were closed, or a reading that nobody asked for has failed. Until one succeeds
static void oturumYerBak(ULONGLONG simdi);
static void mesajBosTemiz() { mesajBosNeden.clear(); }
static std::wstring baskaHesapSozu() { // a text that was written with another account is not seen here
  std::wstring y;
  for (const auto& f : formlar)
    if (f.first.first != formHesap && !f.second.metin.empty() && y.find(hesapSoz(f.first.first)) == std::wstring::npos) y += (y.empty() ? L"" : L", ") + hesapSoz(f.first.first);
  return y.empty() ? y : yerKoy(D(L"Göndermediğin bir yazı bekliyor: {1}."), y);
}
static const wchar_t* mesajYokSozu();
static const wchar_t* konusmaBosSozu() { // in a conversation of which nothing was read. Why that is stands above it already, and that something comes only if it does
  return mesajVar ? mesajYokSozu() : mesajBosNeden.empty() || (oturumda() && (oturumOkuyor() || oturumOkunacak())) ? odaBosSoz() : L"";
}
static std::wstring mesajUyari() { // what the reading left out, whether answers can arrive, and what waits elsewhere: true now, and said anew each time. Above the list, or above the open conversation
  std::wstring y = baskaHesapSozu();
  if (!mesajVar && !odaSatirlar.empty() && !mesajBosNeden.empty()) y = mesajBosNeden + (y.empty() ? L"" : L"\n") + y; // the rows of what was not sent stand in its place
  if (mesajVar)
    for (const std::wstring& s : {mesajOkunmadi, mesajlar.l.empty() && !odaSatirlar.empty() && !konusmaAcik() ? std::wstring(mesajYokSozu()) : std::wstring(), // else it stands in place of the rows, or of the texts
                                  mesajlar.dahaVar && !mesajlar.l.empty() ? std::wstring(D(L"Her şey okunamadı; daha fazla mesaj olabilir.")) : std::wstring(),
                                  mesajlar.gidenEksik ? std::wstring(D(L"Gönderdiklerinin bir kısmı ya da tamamı okunamadı.")) : std::wstring(), kutuSozu(mesajlar.kutu)})
      if (!s.empty()) y += (y.empty() ? L"" : L"\n") + s;
  return y;
}
static const wchar_t* mesajYokSozu() { // no text was read. That something may have come is said by dahaVar alone
  return mesajlar.dahaVar ? D(L"Hiçbir mesaj okunamadı; gelmiş olanlar olabilir.") : mesajlar.gidenEksik ? D(L"Son 7 günde gelen mesaj yok.") : D(L"Son 7 günde mesaj yok.");
}
static float mesajUyariCiz(Gdiplus::Graphics& g, float y, bool ciz) { // returns the height that it takes
  const std::wstring u = gorunen(mesajUyari());
  if (u.empty()) return 0;
  Gdiplus::FontFamily aile(L"Segoe UI");
  Gdiplus::Font f(&aile, (float)oyazi(13), Gdiplus::FontStyleRegular, Gdiplus::UnitPixel);
  Gdiplus::SolidBrush beyaz(Gdiplus::Color(255, 255, 255, 255));
  const float gen = (float)(odaCiktiYeri.right - odaCiktiYeri.left);
  Gdiplus::RectF o;
  g.MeasureString(u.c_str(), -1, &f, Gdiplus::RectF(0, 0, gen, 1e4f), nullptr, &o);
  if (ciz) g.DrawString(u.c_str(), -1, &f, Gdiplus::RectF((float)odaCiktiYeri.left, y, gen, o.Height + 1), nullptr, &beyaz);
  return ceilf(o.Height);
}
static int odaListeUst() { // where the rows begin, or the sentence in their place
  if (ozRenk != 1 || !odaDC || konusmaAcik()) return odaCiktiYeri.top;
  Gdiplus::Graphics g(odaDC);
  g.SetTextRenderingHint(Gdiplus::TextRenderingHintAntiAliasGridFit); // as it is drawn
  const int b = (int)mesajUyariCiz(g, 0, false);
  return odaCiktiYeri.top + (b ? b + ow(12) : 0);
}
static const wchar_t* konusmaBasi() { return mesajlar.dahaVar ? D(L"Son 7 gün; hepsi okunamadı, daha fazlası olabilir") : D(L"Son 7 günün mesajları"); }
static const wchar_t* konusmaSonu() { // beside the way back
  if (!konusmaEnCok()) return L"";
  if (konusmaKay < konusmaEnCok()) return D(L"Daha eskisi için tekerlekle kaydır");
  return mesajlar.dahaVar || mesajlar.gidenEksik ? L"" : D(L"En eskisi bu"); // else nobody knows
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
  y += satir;
  y += mesajUyariCiz(g, y, true) + ow(8);
  g.DrawLine(&cizgi, (float)sol, y, (float)odaCiktiYeri.right, y);
  konusmaUst = (int)y + 1;
  konusmaAlt = alt - ow(44);
  konusmaKay = std::clamp(konusmaKay, 0, konusmaEnCok());
  g.SetClip(Gdiplus::RectF((float)sol - ow(6), (float)konusmaUst, gen + 2 * ow(6), (float)(konusmaAlt - konusmaUst)));
  if (!konusma.empty() && !konusmaKalan) {
    const int bas = balonYeri(konusma[0]).top - konusma[0].ust;
    g.DrawString(konusmaBasi(), -1, &fKucuk, Gdiplus::RectF((float)sol, (float)(bas + ow(12)), gen, satir), &orta, &soluk);
  }
  if (k.l.empty()) g.DrawString(konusmaBosSozu(), -1, &fNot, Gdiplus::RectF((float)sol, (float)(konusmaUst + ow(12)), gen, (float)(konusmaAlt - konusmaUst - ow(12))), nullptr, &soluk);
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
    const std::wstring an = mesajAni(m.zaman, true) + (m.kopyasiz ? std::wstring(L"   \u00B7   ") + D(L"kopyası yok") : m.kopyaBelirsiz ? std::wstring(L"   \u00B7   ") + D(L"kopyası var mı bilinmiyor") : L"");
    g.DrawString(an.c_str(), -1, &fKucuk, Gdiplus::RectF(kutu.X + ow(14), kutu.GetBottom() - satir - ow(5), ic, satir), &saga, &soluk);
  }
  g.ResetClip();
  const wchar_t* son = konusmaSonu();
  const bool dahaEski = konusmaKay < konusmaEnCok();
  if (konusmaYeni && konusmaKay) odaAyakCiz(g, fNot, fKucuk, vurgu, soluk, !k.kisi.empty(), D(L"Aşağıda yeni mesaj var"), D(L"Yeni mesaj var"));
  else odaAyakCiz(g, fNot, fKucuk, vurgu, soluk, !k.kisi.empty(), son, dahaEski ? D(L"Daha eskisi için kaydır") : son, dahaEski ? D(L"devamı var") : L"");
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
  panoOda = 0;
  odaDurum(panoyaKoy(mesajlar.l[i].metin, true) ? D(L"Mesaj kopyalandı; mesajlar kapanınca panodan silinir.") : D(L"Kopyalanamadı; yeniden dene."));
}
static void konusmaOkundu() { // what has stood on the screen is read. The newest end has to be seen for that: whoever reads an older part has not seen what came below it
  if (mesajYeri.hesap || !konusmaAcik() || konusmaKay) return;
  std::vector<std::pair<std::string, long long>> z;
  for (size_t i : mesajKisi[odaAcikSatir].l)
    if (!mesajlar.l[i].giden) z.push_back({mesajlar.l[i].zarf, mesajlar.l[i].zaman});
  if (odaOnde()) kutuZarf(z, true); // else the notice about it stays, and it is read when the user is back (oturumOnde)
}
static void konusmaTeker(int delta) {
  const int once = konusmaKay;
  const int yeni = konusmaKay + delta * ow(96) / 120;
  konusmaOlc(yeni + konusmaEkran());
  konusmaKay = std::clamp(yeni, 0, konusmaEnCok());
  if (konusmaKay == once) return;
  if (!konusmaKay) {
    konusmaYeni = false;
    konusmaOkundu();
  }
  odaYenile();
}
struct KonusmaYeri { // where the reader of an older part of a conversation stands: at which message, and how far from the upper edge. Empty: at the newest end
  std::string id;
  int ust = 0, boy = 0;           // boy: the height of that message then
  bool yeni = false;              // something new was below it already
  std::set<std::string> gelenler; // what was there
};
static void konusmaYerineDon(const KonusmaYeri& y);
static void konusmaGoster(int i, const KonusmaYeri& yer = {}) { // the row i is opened, at its newest end, or where its reader stood
  odaAcikSatir = i;
  konusmaKay = konusmaBoy = 0;
  konusma.clear();
  konusmaKalan = konusmaAcik() ? mesajKisi[i].l.size() : 0;
  konusmaOlc(konusmaEkran());
  konusmaYeni = false;
  konusmaYerineDon(yer);
  konusmaOkundu();
  if (ozCikti) {
    alanIzsiz(ozCikti);
    ShowWindow(ozCikti, SW_HIDE);
  }
  formGec(formAnahtar(i), mesajKisi[i].ad);
}
static void konusmaAc(int i) { // clicked
  if (odaSekme) odaSekmeSec(0);
  konusmaGoster(i);
  if (!denemeKay && alanYazilir(1)) SetFocus(ozAlan[1]);
  odaYenile();
}
static void mesajKutuGoster(const std::wstring& yazi) { // where the list stands: a sentence, or the rows
  if (!ozCikti) return;
  const int ust = odaListeUst();
  MoveWindow(ozCikti, odaCiktiYeri.left, ust, odaCiktiYeri.right - odaCiktiYeri.left, odaCiktiYeri.bottom - ust, FALSE);
  alanKoy(ozCikti, gorunen(yazi).c_str());
  ShowWindow(ozCikti, yazi.empty() ? SW_HIDE : SW_SHOWNA);
}
static void mesajBosGoster() {
  mesajKutuGoster(!odaSatirlar.empty() ? L"" : mesajVar ? mesajYokSozu() : mesajBosNeden.empty() ? odaBosSoz() : mesajBosNeden.c_str());
  if (odaSatirlar.empty() && !mesajVar && mesajBosNeden.empty()) odaBosYaz(); // it follows the network (odaBosBak)
}
static void konusmaKapat() {
  formGec(L"", L"");
  mesajSatirlari();
  mesajBosGoster();
  odaYenile();
}
static void mesajYenidenAc(const std::wstring& form, const KonusmaYeri& yer = {}) { // the rows were made again: the conversation of this form is open again, or the form is that of the list
  for (int i = 0; i < (int)odaSatirlar.size() && !form.empty(); i++)
    if (formAnahtar(i) == form) return konusmaGoster(i, yer);
  formGec(L"", L"");
}
static void formDon(bool kutu) { // the room is made, and its fields stand as they were left
  if (ozRenk != 1) return;
  if (kutu) formGec(L"", L"");
  formGec(odaForm, std::wstring(odaFormAd)); // that of the account in the box
  const std::wstring form = odaForm;
  mesajSatirlari();
  mesajBosGoster();
  mesajYenidenAc(form);
}
static void formHesapGec() { // another account stands in the box: what was written with the one before waits, and what was read with it goes: a conversation never stands beside a form that would write from another account
  if (ozRenk != 1 || formKalir || !ozAlan[1] || hesapNo() == formHesap) return;
  satirCikar(odaDurumYazi, odaHesapSoz);
  odaHesapSoz.clear();
  mesajBosTemiz(); // of the box of that one
  const std::wstring form = odaForm;
  formGec(form, std::wstring(odaFormAd));
  if (mesajVar && mesajYeri.hesap != formHesap) {
    mesajSil();
    odaListeBas = 0;
  }
  mesajSatirlari();
  mesajBosGoster();
  mesajYenidenAc(form);
  oturumYerBak(GetTickCount64()); // what is open for the one before ends now: chosen again, it would stand there open and with nothing in it
  odaYenile();
}
static KonusmaYeri konusmaYeriAl() {
  KonusmaYeri y;
  if (!konusmaAcik() || konusmaKay <= 0) return y;
  for (const Balon& b : konusma)
    if (const RECT r = balonYeri(b); r.bottom > konusmaUst) {
      y.id = mesajlar.l[b.i].id;
      y.ust = (int)r.top - konusmaUst;
      y.boy = b.boy;
      break;
    }
  y.yeni = konusmaYeni;
  for (size_t i : mesajKisi[odaAcikSatir].l)
    if (!mesajlar.l[i].giden) y.gelenler.insert(mesajlar.l[i].id);
  return y;
}
static void konusmaYerineDon(const KonusmaYeri& y) { // the same conversation was made again, with a new message in it
  if (y.id.empty() || !konusmaAcik()) return;
  size_t bakilan = 0; // from the newest one
  for (;;) {
    for (; bakilan < konusma.size(); bakilan++) {
      const Balon b = konusma[konusma.size() - 1 - bakilan];
      if (mesajlar.l[b.i].id != y.id) continue;
      const int ust = b.ust - konusmaBoy; // measured from the newest end it does not change
      const int kac = y.ust < 0 && y.boy != b.boy ? MulDiv(y.ust, b.boy, y.boy) : y.ust; // another width: as far inside it as before
      konusmaKay = std::max(0, konusmaUst + kac - konusmaAlt - ust);
      konusmaOlc(konusmaKay + konusmaEkran());
      konusmaKay = std::min(konusmaKay, konusmaEnCok());
      konusmaYeni = konusmaKay && y.yeni;
      const std::vector<size_t>& l = mesajKisi[odaAcikSatir].l;
      for (size_t i = l.size(); konusmaKay && i-- && mesajlar.l[l[i]].id != y.id;) konusmaYeni |= !mesajlar.l[l[i]].giden && !y.gelenler.count(mesajlar.l[l[i]].id);
      return;
    }
    if (!konusmaKalan) return;
    konusmaOlc(konusmaBoy + konusmaEkran());
  }
}
static void konusmaYerles(const KonusmaYeri& y) { // the open conversation has another width: measured anew, and the reader stays where he was
  konusma.clear();
  konusmaBoy = konusmaKay = 0;
  konusmaKalan = mesajKisi[odaAcikSatir].l.size();
  konusmaOlc(konusmaEkran());
  odaStatikCiz(); // the place where it is seen
  if (y.id.empty()) return; // at the newest end
  konusmaYerineDon(y);
  if (!konusmaKay) konusmaOkundu(); // a taller screen shows the newest end too
}
static std::string mesajAcikKim() { return konusmaAcik() ? mesajKisi[odaAcikSatir].kisi : std::string(); }
static void mesajListeKur(const std::string& c, const KasaYeri& yer) { // the answer to a reading
  if (yer.hesap != hesapNo()) return mesajBosGoster(); // another account was chosen while it was read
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
  const bool yine = oldu && mesajVar && mesajYeri == yer; // the same box once more: whoever looks at something older stays there
  const std::wstring bas = yine && odaListeBas > 0 && odaListeBas < (int)odaSatirlar.size() ? odaSatirlar[odaListeBas].adres : std::wstring();
  const KonusmaYeri duran = yine ? konusmaYeriAl() : KonusmaYeri();
  const std::wstring acikti = konusmaAcik() ? odaForm : std::wstring();
  odaListeBas = 0;
  std::set<long long> giden;
  for (const Mesaj& m : o.l)
    if (m.giden) giden.insert(m.zaman);
  auto kopyaGeldi = [&](const Mesaj& m) { return m.id[0] == '?' && giden.count(m.zaman); }; // one that we sent, whose number was not known when it went: it stands there once
  if (oldu && o.oturum && mesajTamVar && mesajTamYeri == yer) {
    std::set<std::string> var;
    for (const Mesaj& m : o.l) var.insert(m.id);
    for (const Mesaj& m : mesajTam.l)
      if (!var.count(m.id) && !kopyaGeldi(m)) o.l.push_back(m);
    o.dahaVar = mesajTam.dahaVar || (o.dahaVar && !o.eskiAnahtar); // what it cannot open stands here already
  }
  const std::wstring form = (oldu && mesajYeri == yer && konusmaAcik()) || (ozAlan[1] && GetWindowTextLengthW(ozAlan[1])) ? odaForm : std::wstring(); // with a text in it the form stays, whatever was read
  if (oldu && mesajVar && mesajYeri == yer) { // an empty name can be one that the node did not say in time: the one that is known stays
    std::map<std::string, std::wstring> ad;
    for (const Mesaj& m : mesajlar.l)
      if (m.imza && !m.ad.empty()) ad[m.kisi] = m.ad;
    for (Mesaj& m : o.l)
      if (m.imza && m.ad.empty() && ad.count(m.kisi)) m.ad = ad[m.kisi];
    std::set<std::string> var;
    for (const Mesaj& m : o.l) var.insert(m.id);
    for (const Mesaj& m : mesajlar.l) // one that we sent from here and of which there is no copy, or perhaps none: no reading brings it, and that it went is still true
      if ((m.kopyasiz || m.kopyaBelirsiz || o.oturum) && !var.count(m.id) && !kopyaGeldi(m)) o.l.push_back(m); // and what stays open takes nothing away: its reading can have been cut short
  }
  mesajSil();
  odaListeSil();
  odaAcikSatir = -1;
  if (oldu) {
    mesajlar = std::move(o);
    mesajVar = true;
    mesajBosNeden.clear();
    mesajYeri = yer;
    if (mesajlar.oturum && mesajTamVar && mesajTamYeri == yer) mesajTamBuyut();
    if (mesajlar.enCok) mesajEnCok = mesajlar.enCok;
    if (!yer.hesap) {
      std::vector<std::pair<std::string, long long>> gelen, atlanan;
      for (const Mesaj& m : mesajlar.l)
        if (!m.giden) gelen.push_back({m.zarf, m.zaman});
        else if (m.kisi == mesajlar.adres) atlanan.push_back({m.zarf, m.zaman}); // to ourselves: it lies in our own box, and we have written it
      std::set<uint64_t> duran;
      for (const auto& g : gelen) duran.insert(kutuIz(g.first));
      for (const std::string& a : mesajlar.atlanan)
        if (!duran.count(kutuIz(a))) atlanan.push_back({a, 0}); // anybody can choose such a key, also one with the mark of a message that stands here
      if (odaOnde()) kutuZarf(gelen, false); // it stands here: no news any more, but not read either
      kutuZarf(atlanan, true); // nobody has to open it
    }
    if (mesajlar.l.empty()) yazi = mesajYokSozu();
  }
  mesajSatirlari();
  if (!odaSatirlar.empty()) { // texts that were not sent keep their rows
    if (!oldu && !yazi.empty() && odaDurumYazi.find(yazi) == std::wstring::npos) odaDurumYazi += (odaDurumYazi.empty() ? L"" : L"\n") + yazi;
    yazi.clear();
  }
  for (int i = 0; i < (int)odaSatirlar.size() && !bas.empty(); i++)
    if (odaSatirlar[i].adres == bas) odaListeBas = i;
  mesajKutuGoster(yazi);
  mesajYenidenAc(form, form == acikti ? duran : KonusmaYeri());
}
static void mesajEkle(const std::string& jj, const std::string& metin, const KasaYeri& yer) { // the own message, at once. A later reading brings its copy, and takes the place of all of this
  const MesajGitti g = sonGiden;
  if (!mesajVar || !(mesajYeri == yer)) return;
  if (!g.kutu.empty() && g.kutu != "bilinmiyor") mesajlar.kutu = g.kutu; // it was announced with it, or could not be
  if (!tamAdres(g.alici) || !jj1Dogru(jj)) return;
  Mesaj m;
  m.id = g.id.empty() ? "?" + std::to_string(g.zaman) : g.id;
  m.kisi = g.alici;
  m.jj = jj;
  m.metin = genisMetin(metin, 200000);
  m.zaman = g.zaman;
  m.giden = true;
  m.kopyasiz = !g.kopya && g.kopyaBelli;
  m.kopyaBelirsiz = !g.kopya && !g.kopyaBelli;
  for (const Mesaj& x : mesajlar.l)
    if (x.id == m.id) return;
  mesajlar.l.push_back(std::move(m));
  if (mesajTamVar && mesajTamYeri == yer) mesajTamBuyut();
  if (odaForm.empty() && ozAlan[0] && ozAlan[1] && !GetWindowTextLengthW(ozAlan[1])) SetWindowTextW(ozAlan[0], L""); // the list's form has done its work: from here on it is a conversation
  odaDurumYazi.clear(); // that it is being sent
  mesajSatirlari();
  mesajKutuGoster(L"");
  mesajYenidenAc(genis(jj));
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
  std::string s = "mesaj odasi: " + std::to_string(mesajlar.l.size()) + " mesaj, " + std::to_string(mesajKisi.size()) + " kisi, " + std::to_string(yeni) + " yeni, acik " + (konusmaAcik() ? std::to_string(mesajKisi[odaAcikSatir].l.size()) : "-") + "; kutu: " + dar(kutu) + "; durum: " + dar(odaAltYazi()) + (odaAltYazi().empty() || mesajUyari().empty() ? "" : " ") + dar(mesajUyari());
  for (char& c : s)
    if (c == '\r' || c == '\n') c = ' ';
  return s;
}
#endif
