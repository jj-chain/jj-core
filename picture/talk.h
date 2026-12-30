// ---------------------------------------------------------------- the messages that stay open (session.h), as the room uses them
// A password that is given in the room of messages goes to the short run of the wallet program, as everywhere. It reads with every key that the account ever had; the session has two. So one whole
// reading comes first, always, and then the session is opened with the same password. A message is sent before all that, and what became of it is said at once: its reading goes on behind it.
// While the session is open nothing is asked for. What it answers is put together as the short run would have said it (messages.h), so that everything behind it is the same: what is certain, what
// is not, what the closing window asks, a room that was left meanwhile.
static const wchar_t* oturumNeden(int neden) { // why it ended; empty: the user wanted it
  switch (neden) {
  case MO_ISTEK: return L"";
  case MO_AYRILDI: return D(L"Bilgisayardan ayrıldın.");
  case MO_YER: return D(L"Başka bir ağa, cüzdana ya da hesaba geçildi.");
  case MO_BOS: return D(L"Bir süredir kullanılmadı.");
  case MO_SURE: return D(L"Açık kalma süresi doldu.");
  case MO_SAAT: return D(L"Bilgisayarın saati değişti.");
  case MO_AG: return D(L"Düğüm başka bir JJ ağında.");
  case MO_SUSTU: return D(L"Cüzdan programı cevap vermedi.");
  case MO_COKTU: return D(L"Cüzdan programı beklenmedik biçimde kapandı.");
  }
  return L"";
}
static std::string oturumEskiKime; // what stands in the form for a recipient whose program does not know the key of the session: this one is written to with the password
static bool oturumVar(const KasaYeri& yer) {
  return moAcik(yer) && (oturumEskiKime.empty() || !ozPencere || ozRenk != 1 || odaSekme || kucukYaz(alanOku(ozAlan[0])) != oturumEskiKime);
}
static bool oturumda() { // the form that is shown needs no password
  if (ozRenk != 1 || !ozPencere) return false;
  parolaYeriYazi(); // the place of an empty field follows the picture's choice
  return oturumVar(parolaYer);
}
static std::wstring oturumYazi() { // beside the title of the list; another account in the form ends it (moSaat)
  return moHazir ? yerKoy(D(L"Açık, en geç {1}"), saatDakika(moBiter)) : std::wstring();
}
struct OturumIs { // the job of a button that waits for its answer
  int no = 0;
  std::string cevap, kime;
  long long zaman = 0; // the message has gone, and this time was signed
  DWORD kod = 0;
  bool borc = false; // what was owed when it began: it brings the same
  HANDLE bitti = nullptr;
};
static OturumIs* oturumBekleyen = nullptr; // on the stack of the one who waits; the thread of the windows does one job at a time
static bool oturumYeniye = false;          // a notice leads to the newest message that was not read
// The room OWES a reading when the messages were opened, when it is entered while they are, when something new is in the box, and when one that it began by itself has failed or was thrown away. What is
// owed begins as soon as it can (every two seconds it is looked at), a few times; then the room says why. That it reads is said only while a reading runs.
static bool oturumBorc = false;
static int oturumDeneme = 0;               // so many have failed, one after the other
static ULONGLONG oturumSonra = 0;          // not before this
static const int OTURUM_DENEME = 4;
static const ULONGLONG OTURUM_ARA = 15000;
#ifdef JJ_DENETIM
static bool denemeSaatsiz = false; // check build: no clock runs that would end a silent session (self_test.h)
#endif
static bool oturumOkuyor() {
  return std::any_of(moIsler.begin(), moIsler.end(), [](const MoIs& i) { return i.tur == MO_OKU; });
}
static bool oturumOkunacak() { return oturumBorc; }
static int oturumBosDakika() { return (int)(moBosluk / 60000); }
static bool oturumBurasi() { // what comes from the session belongs into the room that is open. A silent node changes nothing in that
  return ozRenk == 1 && ozPencere && moHazir && moVar() && moYeri.hesap == hesapNo() && !baskaYer(moYeri);
}
static void oturumBorcBak(ULONGLONG simdi) {
  if (!oturumBorc || simdi < oturumSonra || ozRenk != 1 || !ozPencere || !odaHazir || odaSonuyor || oturumOkuyor() || !moAcik(simdikiKasa())) return; // one at a time: what is owed waits for the one that runs
  if (moOku(false, simdi)) oturumBorc = false;
  odaBosBak(); // it reads now
}
static void oturumBorcSil() {
  oturumBorc = false;
  oturumDeneme = 0;
  oturumSonra = 0;
}
static void oturumArkaBirak();
static std::string oturumOkunan(MoHaber& h) { // a reading, as `msg-read` would have written it
  std::string s = "{\"mesajlar\":[";
  size_t boy = 200 + h.atlanan.size() * 90;
  for (const std::string& m : h.mesaj) boy += m.size() + 1;
  s.reserve(boy); // one copy
  for (std::string& m : h.mesaj) {
    if (&m != &h.mesaj[0]) s += ",";
    s += m;
    sil(m);
  }
  s += "],\"gosterilmeyen\":[";
  for (const std::string& a : h.atlanan) s += (&a != &h.atlanan[0] ? "," : "") + jsonMetin(a);
  return s + "],\"son\":true,\"oturum\":true,\"eskiAnahtar\":" + (moEskiAnahtar ? "true" : "false") + ",\"gidenEksik\":" + (h.gidenEksik ? "true" : "false") + ",\"dahaVar\":" + (h.dahaVar ? "true" : "false") + ",\"kutu\":" + jsonMetin(moKutu) + ",\"adres\":" + jsonMetin(moAdres) +
         ",\"enCok\":" + std::to_string(moEnCok) + "}\n";
}
static void oturumBitti(const MoHaber& h) { // the one way in which it leaves the room: nothing that was read stays. The texts that were not sent do, each with its person
  for (OdaIs& s : odaIsler[1]) // the texts of what has gone; those that did not go are still in the form
    if (!s.surer && s.soz.empty()) sil(s.alan[1]);
  oturumYeniye = false;
  oturumBorcSil();
  oturumArkaBirak();
  oturumEskiKime.clear();
  mesajTamSil();
  if (ozRenk != 1 || !ozPencere) return;
  if (h.neden == MO_ACILMADI) { // what was read with the password stays, as it would without a session
    const std::wstring soz = mesajNeden(h.kod.empty() ? "surec" : h.kod) + L" " + D(L"Mesajlar açık tutulamıyor; her seferinde parola gerekir.");
    odaDurumYazi += (odaDurumYazi.empty() ? L"" : L"\n") + soz;
    satirKat(odaBaskaSoz, soz); // it belongs to no form
    if (odaDC && !odaSonuyor) odaYenile();
    return;
  }
  if (mesajVar) {
    const std::wstring n = oturumNeden(h.neden);
    mesajBosNeden = n + (n.empty() ? L"" : L" ") + D(L"Mesajlar kapandı, burada artık görünmüyor. Yeniden okumak için kasa parolanı yaz.");
    const std::wstring form = odaForm;
    mesajSil();
    odaListeBas = 0;
    odaAcikSatir = -1;
    odaBosYazi.clear();
    mesajSatirlari();
    mesajBosGoster();
    mesajYenidenAc(form);
  }
  if (!odaDC || odaSonuyor) return;
  odaYerlesim(); // the field for the password is there again
  odaBosBak();
  odaYenile();
}
static void oturumYeniAc() { // after a notice: the conversation in which the newest one that was not read stands
  if (!oturumYeniye) return;
  oturumYeniye = false;
  int en = -1;
  long long an = 0;
  for (size_t i = 0; i < odaSatirlar.size() && i < mesajKisi.size(); i++)
    for (size_t m : mesajKisi[i].l)
      if (odaSatirlar[i].yeni && !odaSatirlar[i].uyari && !mesajlar.l[m].giden && !kutuOkunduMu(mesajlar.l[m].zarf) && (en < 0 || mesajlar.l[m].zaman > an)) en = (int)i, an = mesajlar.l[m].zaman;
  if (en >= 0) konusmaAc(en);
}
#ifdef JJ_DENETIM
static bool denemeOturum = false; // check build: a trial takes what happens itself
#endif
static void oturumDagit() { // what has happened goes to whoever waits for it, and to the room
#ifdef JJ_DENETIM
  if (denemeOturum) return;
#endif
  for (MoHaber h; moAl(h);) {
    OturumIs* const b = oturumBekleyen && oturumBekleyen->no == h.no && h.no ? oturumBekleyen : nullptr;
    auto ver = [&](std::string c, DWORD kod) {
      b->cevap = std::move(c);
      b->kod = kod;
      oturumBekleyen = nullptr;
      SetEvent(b->bitti);
    };
    auto neden = [&] { // the word for it, and why the session has ended if it has
      mesajBittiNeden.clear();
      for (const MoHaber& s : moHaberler)
        if (s.olan == MO_KAPANDI) {
          mesajBittiNeden = oturumNeden(s.neden);
          break;
        }
      return h.kod;
    };
    switch (h.olan) {
    case MO_ACIK:
      mesajBittiNeden.clear();
      if (ozRenk == 1 && ozPencere && odaDC && !odaSonuyor) {
        if (oturumda()) SetWindowTextW(ozParola, L""); // its field goes: half of one that was being typed would be taken for the whole
        if (!mesajVar) { // that they were closed is true no longer
          mesajBosTemiz();
          mesajBosGoster();
        }
        odaYerlesim();
        odaYenile();
      }
      oturumYenile(false); // what came while they were being opened
      break;
    case MO_OKUNDU: {
      std::string c = oturumOkunan(h);
      if (b) {
        oturumDeneme = 0;
        b->borc = false;
        kayit("mesajlar yeniden okundu");
        ver(std::move(c), 0);
      } else {
        Silen cSil(c);
        if (!oturumBurasi() || !odaHazir || odaSonuyor) {
          oturumBorc = true; // thrown away: once more, if the room is there
          break;
        }
        oturumDeneme = 0;
        mesajListeKur(c, moYeri);
        oturumYeniAc();
        odaYenile();
      }
      break;
    }
    case MO_OKUNAMADI: // one that nobody has asked for: what stands there stays
      if (b) ver("{\"hata\":" + jsonMetin(neden()) + "}\n", 1);
      else if (h.kod != "bitti" && oturumBurasi() && ozCikti) {
        if (++oturumDeneme < OTURUM_DENEME) {
          oturumBorc = true;
          oturumSonra = GetTickCount64() + OTURUM_ARA;
        } else oturumYeniye = false; // a later one leads nobody away
        const std::wstring son = oturumDeneme >= OTURUM_DENEME ? std::wstring(L" ") + D(L"Yeniden denemek için \"Mesajları oku\"ya bas.") : std::wstring(); // nothing is tried any more
        if (!mesajVar) mesajBosNeden = L"HATA: " + mesajNeden(h.kod) + son;
        else if (!son.empty()) mesajOkunmadi = std::wstring(D(L"Yeni mesajlar okunamadı.")) + L" " + mesajNeden(h.kod) + son;
        else break;
        mesajBosGoster();
        if (odaDC && !odaSonuyor) odaYenile();
      }
      break;
    case MO_GITTI:
      if (b) b->zaman = h.zaman; // the word about the copy follows
      break;
    case MO_KOPYA:
      if (b)
        ver("{\"tamam\":true,\"alici\":" + jsonMetin(b->kime) + ",\"zaman\":" + std::to_string(b->zaman) + ",\"kopya\":" + (h.kopyaBelli ? h.id.empty() ? "false" : "true" : h.id.empty() ? "null" : "false") + ",\"id\":" + jsonMetin(h.id) + ",\"kutu\":" + jsonMetin(moKutu) + "}\n", 0);
      break;
    case MO_GITMEDI:
    case MO_BILINMEZ:
      if (b) ver("{\"tamam\":false,\"hata\":" + jsonMetin(h.olan == MO_GITMEDI ? neden() : "bilinmiyor") + ",\"enCok\":" + std::to_string(moEnCok) + "}\n", 1);
      break;
    case MO_KAPANDI:
      mesajBittiNeden = oturumNeden(h.neden);
      oturumBitti(h);
      break;
    }
  }
}
static void oturumKapat() { // "Şimdi kapat"
  moKapat(MO_ISTEK);
  oturumDagit();
}
// ---- with the password: the short run, and then the session
static std::string oturumParola; // of a message that has gone, until its reading is there
static KasaYeri oturumParolaYeri;
struct OturumArka { // the reading behind it. What it holds is wiped with it, whoever lets it go last: the room or the thread
  std::string girdi, cevap;
  DWORD kod = 1;
  std::atomic<bool> birakildi{false};
  ~OturumArka() {
    sil(girdi);
    sil(cevap);
  }
};
static std::shared_ptr<OturumArka> oturumArka;
static void oturumArkaBirak() { // nobody wants it any more: its program is ended, and with it goes every copy of the password
  sil(oturumParola);
  if (!oturumArka) return;
  oturumArka->birakildi = true;
  oturumArka.reset();
}
static void oturumOdadanCik() { // the user leaves the room, or it goes: at this moment, not when it has faded out. What reads with the password for it is ended, in front or behind
  if (ozRenk != 1) return;
  okumaBirakildi = true;
  oturumArkaBirak();
}
static bool oturumAc(const std::string& c, DWORD kod, const std::string& parola, const KasaYeri& yer) { // c: what the reading with the password has brought. false: it is none, and nothing is opened
  MesajOkuma o;
  std::string neden;
  if (kod || !mesajOku(c, o, neden)) return false;
  mesajTamSil();
  mesajTam = std::move(o);
  mesajTamYeri = yer;
  mesajTamVar = true;
  if (!moAc(parola, yer)) {
    MoHaber h;
    h.neden = MO_ACILMADI;
    oturumBitti(h);
  }
  return true;
}
static int oturumOnce(bool okuma) { // the short run begins
  if (okuma) {
    oturumKapat(); // of another account, or one that is of no use any more: its texts go before the new ones come
    oturumArkaBirak();
    oturumSira++;
  }
  return oturumSira;
}
static bool oturumArdindan(bool okuma, int sira, const std::string& c, DWORD kod, const std::string& parola, const KasaYeri& yer) { // it has ended. false: what it has read is not shown any more
  if (sira != oturumSira) {
    if (okuma) mesajBittiNeden = oturumNeden(MO_AYRILDI);
    return !okuma;
  }
  if (okuma) {
    oturumAc(c, kod, parola, yer);
    return true;
  }
  size_t i = 0;
  if (kod || moVar() || jsonAlan(mesajSatiri(c, i), 0, "tamam") != "true") return true;
  oturumArkaBirak();
  oturumArka = std::make_shared<OturumArka>();
  oturumArka->girdi = cuzdanGirdi({"msg-read"}, parola, ",\"as\":\"lines\"", yer);
  oturumParola = parola;
  oturumParolaYeri = yer;
  isci("mesaj okuma", [is = oturumArka, no = ++oturumSira, h = ana ? ana : moPencere] {
    isVazgec = &is->birakildi;
    is->cevap = cuzdanUcretli(std::move(is->girdi), is->kod, 0, [](const std::wstring&) { return false; });
    isVazgec = nullptr;
    PostMessageW(h, WM_APP + 17, (WPARAM)no, 0);
  });
  return true;
}
static void oturumTam(int no) { // WM_APP + 17
  if (no != oturumSira || !oturumArka) return; // another one was begun, or the user has left the computer
  const std::shared_ptr<OturumArka> is = std::move(oturumArka);
  std::string parola;
  parola.swap(oturumParola);
  Silen parolaSil(parola), cevapSil(is->cevap);
  const KasaYeri yer = oturumParolaYeri;
  if (moVar() || yer.hesap != hesapNo() || baskaYer(yer)) return;
  if (!oturumAc(is->cevap, is->kod, parola, yer)) return kayit("mesajlar gonderildikten sonra okunamadi, kod %lu", is->kod);
  if (ozRenk != 1 || !ozPencere || !odaHazir || odaSonuyor || !(simdikiKasa() == yer)) return;
  mesajListeKur(is->cevap, yer);
  odaYenile();
}
static void oturumAyrildi() { // Windows is locked, the session was left, or it sleeps
  oturumSira++;
  okumaBirakildi = true;
  oturumArkaBirak();
  moKapat(MO_AYRILDI);
  oturumDagit();
  mesajBittiNeden = oturumNeden(MO_AYRILDI);
  if (!mesajVar) return;
  MoHaber h; // nothing was open, and something stands there all the same
  h.neden = MO_AYRILDI;
  oturumBitti(h);
}
static void oturumCuzdanGitti() { // another wallet stands in the file
  oturumArkaBirak();
  moKapat(MO_YER);
  oturumDagit();
}
static void oturumYerBak(ULONGLONG simdi) { // another account, wallet or network
  if (oturumArka && (oturumParolaYeri.hesap != hesapNo() || baskaYer(oturumParolaYeri))) oturumArkaBirak();
  moSaat(simdi);
}
// msg-read and msg-send of the room without a password (cuzdanKomutu), with the answer that the short run would have written. The keys and the mouse are dropped meanwhile, as with every job; what ends the session is
// heard at once
static std::string oturumIsi(const std::vector<std::string>& kalan, DWORD& kod, const KasaYeri& yer) {
  kod = 1;
  const bool okuma = kalan[0] == "msg-read";
  auto olmadi = [&](const char* neden) { return std::string(okuma ? "{\"hata\":\"" : "{\"tamam\":false,\"hata\":\"") + neden + "\",\"enCok\":" + std::to_string(moEnCok) + "}\n"; };
  if (moAcik(yer))
    if (const std::string a = kasaAdresi(yer); kasasiYok(yer) || (!a.empty() && a != moAdres)) oturumCuzdanGitti(); // the file was changed by somebody else
  if (!moAcik(yer)) return olmadi("bitti");
  OturumIs b;
  if (!okuma) b.kime = tamAdresi(kalan[1]);
  if (okuma) b.borc = std::exchange(oturumBorc, false);
  b.no = okuma ? moOku(true, GetTickCount64()) : moGonder(b.kime, kalan[2], GetTickCount64());
  if (!b.no) {
    oturumBorc |= b.borc;
    oturumDagit();
    return olmadi(okuma ? "bitti" : b.kime.empty() ? "adres" : moVar() ? "uzun" : "bitti"); // it was not taken
  }
  const ParaYolda yolda(okuma ? 0 : 4); // the closing window asks
  b.bitti = CreateEventW(nullptr, TRUE, FALSE, nullptr);
  if (!b.bitti) { // it is not waited for: whether it goes is not known
    kod = 1;
    return "";
  }
  oturumBekleyen = &b;
  oturumDagit();
  arkada([&] {
#ifdef JJ_DENETIM
    if (denemeSaatsiz) return void(WaitForSingleObject(b.bitti, 10000));
#endif
    WaitForSingleObject(b.bitti, INFINITE); // session.h ends whatever is silent for too long
  });
#ifdef JJ_DENETIM
  if (WaitForSingleObject(b.bitti, 0) != WAIT_OBJECT_0) { // the trial fails by its name, and does not hang
    moKapat(MO_SUSTU);
    oturumDagit();
  }
#endif
  CloseHandle(b.bitti);
  if (moVar()) oturumBorc |= b.borc; // it brought nothing
  if (okuma && !b.kod && !moVar()) { // it has ended between the last line and here: nothing of it comes back into the room
    sil(b.cevap);
    return olmadi("bitti");
  }
  kod = b.kod;
  if (size_t i = 0; !okuma && kod && jsonCoz(jsonAlan(mesajSatiri(b.cevap, i), 0, "hata")) == "eski-cuzdan" && ozRenk == 1 && ozPencere) {
    oturumEskiKime = kucukYaz(alanOku(ozAlan[0]));
    odaYerlesim(); // the field for the password is there
  }
  return std::move(b.cevap);
}
static void oturumBurada() { // the user types or clicks in the room
  if (!moHazir || !odaHazir) return;
  if (odaAcikForm != (OZELLIK[1].parola[odaSekme] && oturumda())) { // another recipient
    odaYerlesim();
    odaYenile();
  }
  if (oturumda()) moBurada(GetTickCount64());
}
static void oturumDokundu(HWND alan) { // the same. Whoever has begun something here is not led away from it. alan: the field that has changed; nullptr: a click
  if (!alan || (!formKuruluyor && (alan == ozAlan[0] || alan == ozAlan[1]))) oturumYeniye = false;
  oturumBurada();
}
static void oturumYenile(bool yeniye) { // the messages or the room were opened: read again without being asked. yeniye: a notice leads there
  if (ozRenk != 1 || !ozPencere || !moVar()) return;
  if (yeniye) oturumYeniye = true;
  oturumBorcSil();
  oturumBorc = true;
  oturumBorcBak(GetTickCount64());
}
static void oturumHaber() { // something new is in the box. It does not say that the ones before it can be read again: what has failed stays counted
  if (ozRenk != 1 || !ozPencere || !moVar()) return;
  oturumBorc = true;
  oturumSonra = 0;
  oturumBorcBak(GetTickCount64());
}
static void oturumOdada() { // the room is there; one that has read already, before that, does not need it twice
  if (!mesajVar) oturumYenile(false);
}
static void oturumOnde() { // the conversation that is open got something while the user was in another program: read when he is back
  if (!konusmaAcik() || mesajYeri.hesap || !odaOnde()) return;
  for (size_t i : mesajKisi[odaAcikSatir].l)
    if (!mesajlar.l[i].giden && !kutuOkunduMu(mesajlar.l[i].zarf)) return konusmaOkundu();
}
static void panoSaat() { // however the messages were closed: neither open nor on the screen. As long as the clipboard cannot be had, while the computer is locked for one, it is tried again
  if (panoOda ? !ozPencere || panoOda != odaNo : !moVar() && !mesajVar && !mesajTamVar) panoBirak();
}
static void oturumSaat(ULONGLONG simdi) { // every two seconds
  oturumYerBak(simdi);
  oturumDagit();
  oturumBorcBak(simdi);
  oturumOnde();
  panoSaat();
}
static bool oturumSurer() { return oturumArka || (moVar() && !moHazir); }
#ifdef JJ_DENETIM
static void oturumDenemesi() { // for a trial that opens only a room: takes the lines and looks at the clock as the window of the picture does
  WNDCLASSW s{};
  s.hInstance = ornek;
  s.lpszClassName = L"JJOturumDenemesi";
  s.lpfnWndProc = [](HWND h, UINT m, WPARAM w, LPARAM l) -> LRESULT {
    if (m == WM_APP + 17) return oturumTam((int)w), 0;
    if (m != WM_APP + 16 && m != WM_TIMER) return DefWindowProcW(h, m, w, l);
    if (m == WM_TIMER) return oturumSaat(GetTickCount64()), 0;
    moGeldi((int)w, l);
    oturumDagit();
    return 0;
  };
  RegisterClassW(&s);
  moPencere = CreateWindowExW(0, s.lpszClassName, L"", 0, 0, 0, 0, 0, HWND_MESSAGE, nullptr, ornek, nullptr);
  SetTimer(moPencere, 1, 2000, nullptr);
}
#endif
