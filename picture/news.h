// ---------------------------------------------------------------- notices of Windows
// Every notice of the program goes through haberVer: a message or mail, work that has ended behind another program, the swap desk, the first start. Windows is given one at a time,
// the next when that one is over; and a click is taken for the one that was given last. Not tried on Windows yet: whether an older one that is still to be seen in its list can be clicked. None says who wrote, an amount or a name: whoever stands beside the computer reads it too. Only the one about an open swap says an hour.
struct Haber {
  int oda = -1;  // the room that a click opens; -1: the window of the icon
  int kutu = 0;  // what it is about: HB_MESAJ, HB_MAIL, HB_SONUC, HB_SORU, HB_TAKAS; 0: it is not taken back
  std::wstring ust, yazi;
  bool bekledi = false; // it could not be given at once: before it is given, it is looked where it belongs now
};
static std::vector<Haber> haberSira; // these wait
static Haber haberBu;                // Windows has this one
static bool haberVar = false, haberVerildi = false, haberGoruldu = false; // haberBu can still be clicked · it is not over yet · Windows has shown it
static ULONGLONG haberAn = 0, kutuDendi[2] = {0, 0}; // when it was given to Windows · when that a message (0) or a mail (1) has come was last said
static int haberDurur = 0;      // the window or the menu of the icon is open: none is given
static bool haberSimge = false; // the icon was taken away for a notice that stayed (haberKaldir): put back until Windows takes it
static int haberCekilen = 0;    // of these rooms (a bit for each) the notice about a result was taken back for that: the row has said it
static int kutuBorc = 0;                             // 1 a message, 2 a mail came within that time: said when it has passed, if it is not read by then
static const ULONGLONG KUTU_ARA = 600000;            // the same is not said again before the box was read or this time has passed: anybody can write to an address
static NOTIFYICONDATAW haberSon{}; // what Windows was given last
static std::mutex haberKilit;
static std::vector<Haber> haberGelen; // from other threads
static bool denemeHaberOnde = false;                       // check build: its rooms are never really in front
static bool takasMi(const Haber& h) { return h.kutu & (HB_SORU | HB_TAKAS); }
static int haberRengi(const Haber& h) { return h.oda >= 0 && h.oda < 4 ? h.oda : takasMi(h) ? 0 : 4; } // the desk belongs to the amber room · 4: about no room, the mark in its own colours
static HICON haberSimgesi(int renk) { // the mark of JJ in the colour of the room the notice is about: one arm in the colour itself, the other one lighter. nullptr: Windows takes the icon beside the clock
  static HICON hazir[5] = {};
  if (hazir[renk]) return hazir[renk];
  const int g = GetSystemMetrics(SM_CXICON), y = GetSystemMetrics(SM_CYICON); // the only size that Windows takes as a large one
  const HICON oz = (HICON)LoadImageW(ornek, MAKEINTRESOURCEW(1), IMAGE_ICON, g, y, 0);
  if (!oz || renk == 4) return hazir[renk] = oz;
  ICONINFO bilgi{};
  if (GetIconInfo(oz, &bilgi)) {
    BITMAPINFO b{};
    b.bmiHeader.biSize = sizeof b.bmiHeader;
    b.bmiHeader.biWidth = g;
    b.bmiHeader.biHeight = -y;
    b.bmiHeader.biPlanes = 1;
    b.bmiHeader.biBitCount = 32;
    std::vector<uint32_t> px((size_t)g * y);
    const HDC dc = GetDC(nullptr);
    if (bilgi.hbmColor && GetDIBits(dc, bilgi.hbmColor, 0, y, px.data(), &b, DIB_RGB_COLORS) == y) {
      for (uint32_t& p : px) {
        const float beyaz = (p >> 16 & 255) > (p & 255) ? 0.45f : 0; // the red arm of the mark, the blue one
        uint32_t r = p & 0xFF000000;
        for (int k = 0; k < 3; k++) r |= (uint32_t)lroundf(R4[renk][k] + (255 - R4[renk][k]) * beyaz) << (16 - 8 * k);
        p = r;
      }
      if (SetDIBits(dc, bilgi.hbmColor, 0, y, px.data(), &b, DIB_RGB_COLORS) == y) hazir[renk] = CreateIconIndirect(&bilgi);
    }
    ReleaseDC(nullptr, dc);
    if (bilgi.hbmColor) DeleteObject(bilgi.hbmColor);
    if (bilgi.hbmMask) DeleteObject(bilgi.hbmMask);
  }
  DestroyIcon(oz);
  return hazir[renk];
}
static void haberDoldur(NOTIFYICONDATAW& t, const std::wstring& ust, const std::wstring& y, int renk) {
  t = tepsi;
  t.uFlags = NIF_INFO;
  wcsncpy_s(t.szInfoTitle, ust.c_str(), _TRUNCATE);
  wcsncpy_s(t.szInfo, y.c_str(), _TRUNCATE); // empty: the notice is taken back
  t.dwInfoFlags = NIIF_USER;
  if (renk >= 0 && (t.hBalloonIcon = haberSimgesi(renk)) != nullptr) t.dwInfoFlags |= NIIF_LARGE_ICON;
}
static bool haberGonder(const std::wstring& ust, const std::wstring& y, int renk = -1) {
  haberDoldur(haberSon, ust, y, renk);
  if (!tepsiVar) return false; // haberBak puts it there
  static bool once = true;
  const bool oldu = tepsiGonder(NIM_MODIFY, &haberSon);
  if (!oldu && once) kayit(D("bildirim verilemedi (hata %lu)"), GetLastError()); // tried again every five seconds, said once
  once = oldu;
  return oldu;
}
static bool odaOnde();
static void kutuKart(int& ne);
static bool haberGec = false; // the one that was given last is to go, and Windows does not have it on the screen yet (haberCekBak)
static ULONGLONG haberGorulduAn = 0; // when Windows said that it shows it
static int haberBakis = 0;           // 1: looked for on the screen, for it was taken back · 2: it stood there all the same, and the icon was put there anew
static ULONGLONG haberCekAn = 0;     // since when
static void haberIleri() { // the next one, if none is on the screen
  if (haberDurur || haberVerildi || (haberGec && haberGoruldu)) return; // one that is about to go: a second at most
  while (!haberSira.empty() && haberSira[0].bekledi && (haberSira[0].kutu & (HB_MESAJ | HB_MAIL)) && odaOnde()) { // a room is in front by now: a message or a mail is said there, as if it had just come. Its own room needs nothing more
    int ne = haberSira[0].kutu;
    haberSira.erase(haberSira.begin());
    kutuKart(ne);
  }
  if (haberSira.empty() || !haberGonder(haberSira[0].ust, haberSira[0].yazi, haberRengi(haberSira[0]))) return; // not taken (the taskbar is gone): it waits for haberBak or tepsiKoy
  haberBu = haberSira[0];
  haberSira.erase(haberSira.begin());
  haberAn = GetTickCount64();
  haberGoruldu = haberGec = false; // it takes the place of the one that was to go
  haberBakis = 0;                  // what stands there from now on is this one
  haberVar = haberVerildi = true;
}
static void haberYeniden() { // the icon was put there again: what stood on the screen is gone with the old one. One of the swap desk is given again, for the desk says it only once
  if (haberVerildi && haberVar && takasMi(haberBu)) {
    haberSira.insert(haberSira.begin(), haberBu);
    haberVar = false;
  }
  haberVerildi = haberGec = false;
  haberIleri();
}
static void haberBak(ULONGLONG simdi) { // Windows does not always say that a notice is over, and in its quiet time it does not show one: that must not hold up the others
  if (haberVerildi && simdi - haberAn >= (!haberGoruldu ? 20000u : !haberSira.empty() && takasMi(haberSira[0]) ? 30000u : 300000u)) haberVerildi = false;
  int ne = 0;
  for (int n = 0; n < 2; n++)
    if (kutuBorc & (1 << n) && simdi - kutuDendi[n] >= KUTU_ARA) ne |= 1 << n;
  if (ne) kutuHaber(ne);
  if (!tepsiVar && (haberSimge || !haberSira.empty()) && calisiyor) tepsiKoy();
  haberIleri();
}
static bool haberDuruyor(int kutu, int oda) { // one of these waits, or was given and can still be clicked
  auto bu = [&](const Haber& h) { return (h.kutu & kutu) && h.oda == oda; };
  return (haberVar && bu(haberBu)) || std::any_of(haberSira.begin(), haberSira.end(), bu) || (kutu & HB_SONUC && oda >= 0 && haberCekilen & 1 << oda);
}
// Windows shows a notice for as long as nobody moves the mouse, and it lies over the lowest rows of the icon's window and menu. So ours goes when one of them opens, and none comes until it is closed.
// Nothing is lost: the row of a room says what is new there, and a result itself waits on. Not haberGeri: nothing was read. When nothing of ours is out, Windows is told nothing
static void haberBosalt() {
  haberGec = false;
  haberBakis = 1; // whatever it was taken back for: one that stays lies over everything that opens later, and over the next program
  haberCekAn = GetTickCount64();
  const bool oldu = haberGonder(L"", L"");
  kayit("bildirim geri alindi: %d ms sonra, Windows gostermisti %d, kabul %d", (int)(GetTickCount64() - haberAn), (int)haberGoruldu, (int)oldu);
}
static bool bildirimVar(), haberEkranda(), bildirimMi(HWND);
static bool ispatBekle() { // THROWAWAY: the trial puts this file there to have the program wait until the notice has lost the keyboard
  wchar_t y[MAX_PATH];
  const DWORD n = GetTempPathW(MAX_PATH, y);
  return n && GetFileAttributesW((std::wstring(y) + L"jj-proof-wait").c_str()) != INVALID_FILE_ATTRIBUTES;
}
static void haberKaldir(ULONGLONG simdi);
// One that was taken back before it was on the screen stayed for good on Windows 10, and Server 2025 says that it shows one up to 0.2 s before it does. So it goes when it is really there, or a second
// after Windows has said so; and one that Windows shows only after the menu was closed goes then
static void haberCekBak(ULONGLONG simdi) {
  if (haberGec && haberGoruldu && (simdi - haberGorulduAn >= 1000 || haberEkranda()) && !(ispatBekle() && bildirimMi(GetForegroundWindow()))) haberBosalt();
}
static void haberGitsin() {
  static UINT_PTR saat = 0;
  haberGec = true;
  haberCekBak(GetTickCount64());
  if ((haberBakis || haberGoruldu) && !saat) saat = SetTimer(nullptr, 0, 20, [](HWND, UINT, UINT_PTR no, DWORD) { // it goes on in the loop of a menu too
    haberCekBak(GetTickCount64());
    haberKaldir(GetTickCount64());
    if (haberBakis || (haberGec && haberGoruldu)) return;
    KillTimer(nullptr, no);
    saat = 0;
    haberIleri();
  });
}
static void haberCek(bool resimde) { // resimde: the menu on the picture. Whoever opens the icon's own window or menu has found what the notice of the first start is about
  haberDurur++;
  auto ilk = [](const Haber& h) { return !h.kutu && h.oda < 0; };
  if (!resimde) haberSira.erase(std::remove_if(haberSira.begin(), haberSira.end(), ilk), haberSira.end());
  if (!haberVar) return; // one that was taken back a moment ago is looked for all the same (haberBakis)
  const Haber h = haberBu;
  if (takasMi(h) && haberGoruldu && !haberVerildi && !bildirimVar()) return; // it was seen and has left the screen: it stays in the list of Windows, where a click still leads to the desk
  if (takasMi(h) || (resimde && haberVerildi && ilk(h))) haberSira.insert(haberSira.begin(), h); // said only once: given again after that, if it still holds (haberGeri)
  if (h.kutu & HB_SONUC) haberCekilen |= 1 << h.oda;
  haberVar = haberVerildi = false;
  haberGitsin();
}
static void haberSal() { haberDurur--; } // the next one comes with haberBak: what was just chosen may take it back
static void haberKapan() { // the program closes: its last words stand in a box, and no notice comes up beside it
  haberDurur++;
  haberSira.clear();
}
static void haberKoy(const Haber& h) {
  auto ayni = [&](const Haber& o) { return o.kutu == h.kutu && o.oda == h.oda && o.ust == h.ust && o.yazi == h.yazi; };
  if (takasMi(h) && ((haberVerildi && haberVar && ayni(haberBu)) || std::any_of(haberSira.begin(), haberSira.end(), ayni))) return; // two swaps ask: one sentence, not the same one twice in a row
  haberSira.insert(takasMi(h) ? std::find_if_not(haberSira.begin(), haberSira.end(), takasMi) : haberSira.end(), h); // money that waits for its user comes before a message of a stranger
  haberIleri();
  for (Haber& s : haberSira) s.bekledi = true;
  static UINT_PTR saat = 0; // a timer of its own: nobody else has to know about it
  if (!saat) saat = SetTimer(nullptr, 0, 5000, [](HWND, UINT, UINT_PTR, DWORD) { haberBak(GetTickCount64()); });
}
static void haberVer(int oda, const wchar_t* ust, const std::wstring& y, int kutu) { // from any thread
  Haber h;
  h.oda = oda;
  h.kutu = kutu;
  h.ust = ust;
  h.yazi = y;
  if (GetCurrentThreadId() == anaIs) return haberKoy(h);
  std::lock_guard<std::mutex> k(haberKilit);
  haberGelen.push_back(h);
  PostMessageW(ana, WM_APP + 14, 0, 0);
}
static void haberGeldi() { // WM_APP + 14
  std::vector<Haber> l;
  {
    std::lock_guard<std::mutex> k(haberKilit);
    l.swap(haberGelen);
  }
  for (const Haber& h : l) haberKoy(h);
}
// The texts: the title is JJ, and below it stands one short sentence that says what has happened. No second one, and nothing about what to do or to click
static const wchar_t* kutuYazi(int ne) { return ne == 3 ? D(L"Yeni mesaj ve mail var.") : ne == 1 ? D(L"Yeni mesaj var.") : D(L"Yeni mail var."); }
static void ilkAcilisHaberi() { // once, at the very first start. An icon that Windows does not take yet does not matter: the notice waits for it (haberBak)
  if (!ilkAcilis) return;
  ilkAcilis = false;
  ayarYaz(); // first: what cannot be written down would be said at every start
  if (GetFileAttributesW(ayarYolu().c_str()) == INVALID_FILE_ATTRIBUTES) return;
  gunluk("ilk haber");
  haberVer(-1, L"JJ", D(L"Ayarlar saatin yanındaki simgede."));
}
static void takasAc();
static HWND takasPencere = nullptr; // the window of the swap desk
static DWORD denemeBiz = 0; // check build: as if this program were another one
static bool soruOnde(HWND h) { // the window that has the keys keeps them when a room arrives: a question of this program, or its swap desk, where the question before closing can stand and a password is typed
  DWORD kim = 0;
  if (!h || !GetWindowThreadProcessId(h, &kim) || kim != (denemeBiz ? denemeBiz : GetCurrentProcessId())) return false; // the class of a dialog is the same in every program
  return h == takasPencere || soruMu(h);
}
static bool takasOnde();
static bool haberGeri(int kutu, int oda) { // true: there was one. It was read, or belongs to another wallet: its notice goes. oda: only a notice for this room; -1: any
  for (int n = 0; n < 2; n++)
    if (kutu & (1 << n)) kutuDendi[n] = 0;
  kutuBorc &= ~kutu;
  if (kutu & HB_SONUC) haberCekilen &= oda < 0 ? 0 : ~(1 << oda);
  bool vardi = false;
  auto bitti = [&](Haber& h) {
    if (!(h.kutu & kutu) || (oda >= 0 && h.oda != oda)) return false;
    vardi = true;
    h.kutu &= ~kutu;
    if (h.kutu & 3) { // a message and a mail, one of them read: the other is left
      h.oda = h.kutu;
      h.yazi = kutuYazi(h.kutu);
    }
    return !h.kutu;
  };
  haberSira.erase(std::remove_if(haberSira.begin(), haberSira.end(), bitti), haberSira.end());
  if (haberVar && bitti(haberBu)) {
    haberVar = haberVerildi = false;
    haberGitsin();
  }
  if (kutu & (HB_SORU | HB_TAKAS)) { // and what another thread has just said
    std::lock_guard<std::mutex> k(haberKilit);
    haberGelen.erase(std::remove_if(haberGelen.begin(), haberGelen.end(), [&](const Haber& h) { return takasMi(h) && !(h.kutu & ~kutu); }), haberGelen.end());
  }
  haberIleri();
  return vardi;
}
static bool kutuOnde(int n) {
  if (!ozPencere || ozRenk != n + 1) return false;
  if (denemeKay) return denemeHaberOnde;
  const HWND on = GetForegroundWindow();
  return on && GetAncestor(on, GA_ROOTOWNER) == GetAncestor(ozPencere, GA_ROOTOWNER);
}
static void kutuHaber(int ne) { // thread of the windows (WM_APP + 12)
  const ULONGLONG simdi = GetTickCount64();
  if (!haberAcik) ne = 0;
  for (int n = 0; n < 2; n++) {
    const int bit = 1 << n;
    if (!(ne & bit)) continue;
    const bool erken = kutuDendi[n] && simdi - kutuDendi[n] < KUTU_ARA, soyle = yeniKutu[n] && !kutuOnde(n);
    kutuBorc = soyle && erken ? kutuBorc | bit : kutuBorc & ~bit;
    if (!soyle || erken || std::any_of(haberSira.begin(), haberSira.end(), [&](const Haber& h) { return h.kutu & bit; })) ne &= ~bit; // or one that says it still waits
  }
  if (!(ne & 3)) return;
  for (int n = 0; n < 2; n++)
    if (ne & (1 << n)) kutuDendi[n] = simdi;
  kutuKart(ne); // in the room that is in front
  if (!(ne & 3)) return;
  gunluk("haber: %d", ne & 3);
  haberVer(ne & 1 ? 1 : 2, L"JJ", kutuYazi(ne & 3), ne & 3);
}
// A piece of work has ended and nobody looks at its room: that there is something to see, and where; not what it was, nor how it ended
static std::wstring isHaberYazi(int renk) { return yerKoy(D(L"Cüzdandan haber var: {1} odası."), OZELLIK[renk].baslik); }
static void isHaberVer(int renk) {
  gunluk("is haberi: %d", renk);
  haberGeri(HB_SONUC, renk); // one for each room
  haberVer(renk, L"JJ", isHaberYazi(renk), HB_SONUC);
}
static void isHaberi(int renk) {
  if (odaAciliyor) { // a room is just being entered: it says it (WM_APP + 2)
    odaHaberBekler = true;
    return;
  }
  isHaberVer(renk);
}
static bool odaYazili() { // a text or a password that is lost with the room
  for (HWND a : {ozAlan[0], ozAlan[1], ozAlan[2], ozParola})
    if (a && GetWindowTextLengthW(a)) return true;
  return false;
}
static bool odaDolu() { // something would be lost if another room took its place
  if (!ozPencere || odaSonuyor) return false;
  if (beklenen > 0 || !IsWindowEnabled(ozPencere) || (odaGorulmedi && !odaDurumYazi.empty())) return true; // work, a question, a result nobody has seen
  return odaYazili();
}
static HWND odaUstu() { // the window that takes the keys: the question that stands open over the room, or the room
  HWND on = ozPencere;
  if (!IsWindowEnabled(ozPencere))
    EnumThreadWindows(GetCurrentThreadId(), [](HWND h, LPARAM l) -> BOOL {
      if (GetWindow(h, GW_OWNER) != ozPencere || !IsWindowVisible(h) || !IsWindowEnabled(h)) return TRUE;
      *(HWND*)l = h;
      return FALSE;
    }, (LPARAM)&on);
  return on;
}
static int denemeOne = 0; // check build: how often the room was to come to the front
static void odaOne() {
  denemeOne += denemeKay != 0;
  if (!denemeKay && IsWindowVisible(ozPencere)) SetForegroundWindow(odaUstu());
}
static void odaGecOne() { // chosen outside of the room, maybe while another program was in front
  if (!denemeKay && sahne) SetForegroundWindow(akisVar() ? ozPencere : sahne); // opened anew (odaGec): it comes to the front by itself when it is there
}
static void odaSec(int renk) { // a room was chosen from the icon or in the picture. The one that is open only comes forward; from it the view goes over to the other one
  if (ozPencere && !odaSonuyor && (ozRenk == renk || (odaYazili() && odaSecilen != renk && odaHazir && odaYaziBitti && !gecOlur(false)))) { // from room to room the text waits; only where that way is closed is it lost
    if (ozRenk != renk) {
      odaSecilen = renk;
      odaYenile();
    }
    return odaOne();
  }
  if (odaGec(renk)) return odaGecOne();
  ozellikAc(renk);
}
static void haberAc(const Haber& h) {
  const bool masa = h.oda < 0; // the swap desk
  if (beklenen > 0 && (masa ? !takasOnde() : !ozPencere || odaSonuyor)) { // no room and no desk opens while a job is waited for (menuYap): this one after it. What is open says it itself, below
    static std::vector<Haber> sonra; // the last click on a room counts, and the desk beside it
    static UINT_PTR saat = 0;
    sonra.erase(std::remove_if(sonra.begin(), sonra.end(), [&](const Haber& s) { return (s.oda < 0) == masa; }), sonra.end());
    sonra.push_back(h);
    if (!saat)
      saat = SetTimer(nullptr, 0, 200, [](HWND, UINT, UINT_PTR no, DWORD) {
        if (beklenen > 0) return;
        KillTimer(nullptr, no);
        saat = 0;
        std::vector<Haber> l;
        l.swap(sonra);
        for (const Haber& s : l) haberAc(s);
      });
    return;
  }
  if (masa) {
    if (!denemeKay) SetForegroundWindow(ana); // while the click counts
    takasAc();
    return;
  }
  const bool burasi = ozPencere && !odaSonuyor && ozRenk == h.oda, baskaHesap = burasi && (h.kutu & 3) && hesapNo(); // the boxes of the first account are the ones that are counted
  if (ozPencere && !burasi && gecOlur(false) && !(odaGorulmedi && !odaDurumYazi.empty())) { // what is written here waits
    odaKutuIste = h.kutu & 3 ? h.oda : -1;
    if (odaGec(h.oda, h.kutu & 3)) odaGecOne();
    return;
  }
  if (odaDolu() || (burasi && !baskaHesap)) { // what is written there stays
    if (!burasi) odaBaska |= 1 << h.oda;
    else if ((h.kutu & 3) && !baskaHesap && !odaDolu()) odaKutuBasa();
    if ((h.kutu & 3) && hesapNo()) odaAnaKutu = true;
    if (!burasi || baskaHesap) odaYenile();
    return odaOne();
  }
  if (h.kutu & 3) {
    if (ozHesap) SetWindowTextW(ozHesap, L"0");
    seciliHesap = 0;
    odaKutuIste = h.oda;
  }
  if (!denemeKay) SetForegroundWindow(ana); // now, while the click counts: after the passage Windows may refuse it
  ozellikAc(h.oda);
  if (!denemeKay && sahne) SetForegroundWindow(sahne);
}
static bool haberTiklandi(UINT ne) { // true: a room or the swap desk was opened or brought to the front. Any other notice opens the window of the icon
  if (ne == NIN_BALLOONSHOW || ne == NIN_BALLOONHIDE || ne == NIN_BALLOONTIMEOUT) kayit("bildirim: Windows dedi %d, %d ms sonra", (int)(ne - NIN_BALLOONSHOW), (int)(GetTickCount64() - haberAn)); // 0 shown, 1 gone, 2 its time was over
  if (ne == NIN_BALLOONSHOW) {
    haberGoruldu = true;
    haberGorulduAn = GetTickCount64();
    if (haberGec) haberGitsin(); // it comes up only now
  }
  if ((ne == NIN_BALLOONTIMEOUT || ne == NIN_BALLOONHIDE) && haberGoruldu) { // one that was not shown yet is not over: this is said about the one before it
    haberVerildi = false;
    haberIleri();
  }
  if (ne != NIN_BALLOONUSERCLICK) return false;
  const Sayan secim(secimSuruyor);
  const Haber h = haberVar ? haberBu : Haber{};
  haberVar = haberVerildi = false;
  if (h.oda >= 0 || takasMi(h)) haberAc(h);
  haberIleri();
  return h.oda >= 0 || takasMi(h);
}
