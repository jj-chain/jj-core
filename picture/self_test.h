// ---------------------------------------------------------------- the picture tries its own rules (check build only: --ag-klasor <a folder of its own> --kendini-dene <file>)
// What a node, a site or the sender of a letter wrote must not become anything else here. What a hostile node can do from outside is in attacks.py.
// from room to room (edges.h): each way by each of its three methods, what holds it back, and the text that waits
static void akisDene(const std::function<void(const char*, bool)>& bak) {
  denemeKay = 30000;
  if (sabit.empty()) {
    varsayilanYer();
    boyutHesapla();
    sabitCiz();
  }
  bool dolu = true, tutar = true; // the stage covers everything the whole time, and lets no click through
  auto don = [&](const std::function<bool()>& oldu, int ms) {
    MSG m;
    for (const ULONGLONG son = GetTickCount64() + ms; !oldu() && GetTickCount64() < son; Sleep(2))
      while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) {
        DispatchMessageW(&m);
        if (!akisYolda()) continue;
        GdiFlush();
        for (int i = 1; i < 8 && sahnePx; i++) dolu &= sahnePx[(size_t)(sahneH * i / 8) * sahneW + sahneW * i / 8] >> 24 == 255;
        dolu &= IsWindowVisible(sahne) && !IsWindowVisible(ozPencere);
        tutar &= !(GetWindowLongPtrW(sahne, GWL_EXSTYLE) & WS_EX_TRANSPARENT);
      }
    return oldu();
  };
  auto vardi = [] { return !akisVar() && odaHazir && odaYaziBitti; };
  auto dur = [&](int ms) { don([] { return false; }, ms); };
  auto orta = [] { denemeFare = POINT{penW / 2, penH / 2}; };
  auto kenar = [](int y, int uz) {
    denemeFare = y == SOL ? POINT{uz, penH / 2} : y == SAG ? POINT{penW - 1 - uz, penH / 2} : y == UST ? POINT{penW / 2, uz} : POINT{penW / 2, penH - 1 - uz};
  };
  auto tus = [](HWND h, int y) {
    MSG m{};
    m.hwnd = h;
    m.message = WM_SYSKEYDOWN;
    m.wParam = y == SOL ? VK_LEFT : y == SAG ? VK_RIGHT : y == UST ? VK_UP : VK_DOWN;
    m.lParam = 1 << 29 | 1 << 24;
    return odaTusu(m);
  };
  auto isigi = [](int y) { // a click on the light of that edge
    const int d = ow(30);
    const POINT p = y == SOL ? POINT{d, penH / 2} : y == SAG ? POINT{penW - d, penH / 2} : y == UST ? POINT{penW / 2, d} : POINT{penW / 2, penH - 4};
    SendMessageW(ozPencere, WM_LBUTTONDOWN, 0, MAKELPARAM(p.x, p.y));
  };
  auto gir = [&](int r) {
    ozellikAc(r);
    const bool k = don(vardi, 20000);
    orta();
    sonTus = 0;
    return k && don([] { return kenarUzak; }, 5000);
  };
  bool oldu = true;
  for (int r = 0; r < 4; r++)
    for (int k = 0; k < 4; k++) {
      const int n = KOMSU[r][k];
      if (n < 0) continue;
      float x0, y0, x1, y1;
      odaOrta(r, x0, y0);
      odaOrta(n, x1, y1);
      const float dx = x1 - x0, dy = y1 - y0;
      oldu &= k == SOL ? dx < -fabsf(dy) : k == SAG ? dx > fabsf(dy) : k == UST ? dy < -fabsf(dx) : dy > fabsf(dx);
      oldu &= KOMSU[n][k ^ 1] == r;
    }
  bak("each edge leads to the colour that lies on that side of the picture, and back again", oldu);
  oldu = gir(0);
  const std::vector<uint32_t> ilk = odaDuran;
  ULONGLONG enKisa = ~0ULL; // so long the mouse lay at an edge until it led on
  static const char* const YOL[] = {"by the edge", "by a click on its light", "by Alt+arrow"};
  for (int nasil = 0; nasil < 3; nasil++) {
    denemeHiz = nasil ? 6 : 1;
    for (int tur = 0; tur < 2; tur++) { // round the ring, and back again
      const HWND s = sahne;
      for (int k = 0; k < 4 && oldu; k++) {
        const int git = (ozRenk + (tur ? 3 : 1)) % 4;
        int y = 0;
        while (y < 4 && KOMSU[ozRenk][y] != git) y++;
        if (y == 4) {
          oldu = false;
          break;
        }
        const ULONGLONG t0 = GetTickCount64();
        if (!nasil) kenar(y, 0);
        else if (nasil == 1) isigi(y);
        else oldu &= tus(ozAna, y);
        oldu &= don([] { return akisVar(); }, 5000);
        if (!nasil) enKisa = std::min(enKisa, GetTickCount64() - t0);
        orta();
        oldu &= don(vardi, 20000) && ozRenk == git && sahne == s;
        sonTus = 0;
        oldu &= don([] { return kenarUzak; }, 5000);
      }
    }
    bak((std::string("from room to room, all eight ways ") + YOL[nasil]).c_str(), oldu);
  }
  bak(("the edge leads on after half a second: " + std::to_string(enKisa)).c_str(), enKisa >= 420 && enKisa < 900);
  bak("the desktop is not seen on the way", dolu);
  bak("and gets no click, but does again behind a room", tutar && (GetWindowLongPtrW(sahne, GWL_EXSTYLE) & WS_EX_TRANSPARENT));
  bak("back in the first room it looks as at first", ilk.size() > 0 && odaDuran == ilk);
  odaGec(2);
  oldu = akisVar() && akis->yol == std::vector<int>({0, 1, 2});
  bak("to the opposite one over the one between", oldu && don(vardi, 20000) && ozRenk == 2);
  const std::vector<uint32_t> gecen = odaDuran;
  oldu = gir(2);
  bak("a room is the same whichever way one comes", oldu && gecen == odaDuran);

  // ---- what holds it back. In the mails: messages above, names on the right... each at an edge that leads somewhere
  int y = 0;
  while (KOMSU[2][y] < 0) y++;
  auto durur = [&](int ms) { // the mouse lies there, and the room stays
    orta();
    dur(80);
    kenar(y, 0);
    dur(ms);
    const bool k = !akisVar() && ozRenk == 2;
    return k;
  };
  float once = 0;
  for (int k = 0; k < 3; k++) { // a computer that stops for a third of a second at this moment proves nothing: again
    if (akisVar() || ozRenk != 2) {
      don(vardi, 20000);
      gir(2);
    }
    orta();
    dur(80);
    kenar(y, 0);
    don([] { return kenarDolu > 0.3f || akisVar(); }, 5000);
    once = kenarDolu;
    orta();
    dur(700);
    if (!akisVar() && ozRenk == 2) break;
  }
  bak("drawn back before the time is over: it stays", once > 0.3f && once < 1 && !akisVar() && ozRenk == 2 && !kenarDolu);
  { // a key in a field, as the message loop sees it
    MSG m{};
    m.hwnd = ozAlan[0];
    m.message = WM_KEYDOWN;
    m.wParam = 'A';
    orta();
    dur(80);
    const ULONGLONG t = GetTickCount64();
    oldu = !odaTusu(m);
    dur(1200);
    kenar(y, 0); // there 1.2 s after the key: with one second instead of two it would lead on at 1.7
    don([t] { return akisVar() || GetTickCount64() - t > 1900; }, 5000);
    bak("not within two seconds of a key", oldu && !akisVar() && ozRenk == 2 && !kenarDolu);
    dur(1000);
    bak("nor after them, as long as the mouse only lies there", !akisVar() && ozRenk == 2 && !kenarDolu);
    orta();
    don([] { return kenarUzak; }, 5000);
    kenar(y, 0);
    bak("away and back: it leads on", don([] { return akisVar(); }, 5000));
    orta();
    don(vardi, 20000);
    bak("back in the mails", gir(2));
  }
  denemeBasili = true;
  bak("not with a mouse button held", durur(800) && !kenarDolu);
  denemeBasili = false;
  denemeArkada = true;
  bak("not behind another program", durur(800));
  denemeArkada = false;
  dur(800);
  bak("nor when that one is gone, as long as the mouse only lies there", !akisVar() && ozRenk == 2 && !kenarDolu);
  denemeOrtuk = true; // the room is in front, and only its edge is covered
  oldu = durur(800) && gecOlur(true);
  denemeOrtuk = false;
  dur(800);
  bak("nor under a taskbar at the edge, nor when it goes, as long as the mouse only lies there", oldu && !akisVar() && ozRenk == 2 && !kenarDolu);
  denemeArkada = true;
  bak("nor by Alt+arrow or a click there", (tus(ozAna, y), !akisVar()) && (isigi(y), !akisVar()));
  denemeArkada = false;
  sonTus = 0; // of the key just now: it would hold what follows
  beklenen++;
  bak("not while the wallet works", durur(800) && (tus(ozAna, y), !akisVar()) && (isigi(y), !akisVar()) && !odaGec(3));
  beklenen--;
  sonTus = 0;
  dur(800);
  bak("nor when it is done, as long as the mouse only lies there", !akisVar() && ozRenk == 2 && !kenarDolu);
  odaIste++;
  bak("not while a job of the room is on its way", durur(800) && !odaGec(3));
  odaIste--;
  secimSuruyor++;
  bak("not while a row of the menu is followed", durur(800));
  secimSuruyor--;
  EnableWindow(ozPencere, FALSE);
  bak("not while a question stands over the room", durur(800) && (isigi(y), !akisVar()) && !odaGec(3));
  sonTus = 0;
  EnableWindow(ozPencere, TRUE);
  dur(800);
  bak("nor when it was answered, as long as the mouse only lies there", !akisVar() && ozRenk == 2 && !kenarDolu);
  for (const wchar_t* ad : {L"JJOnay", L"JJUcret", L"JJSoru", L"JJKasa", L"JJKapanis", L"JJKapi", L"#32770"}) { // windows of that name, but not those of the program: they belong to another module
    WNDCLASSW c{};
    c.hInstance = GetModuleHandleW(L"kernel32.dll");
    c.lpfnWndProc = DefWindowProcW;
    c.lpszClassName = ad;
    if (*ad != L'#') RegisterClassW(&c);
    const HWND h = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, ad, L"", WS_POPUP, denemeKay, 0, 16, 16, nullptr, nullptr, *ad != L'#' ? c.hInstance : ornek, nullptr);
    ShowWindow(h, SW_SHOWNOACTIVATE);
    bak(("nor behind a window " + dar(ad)).c_str(), h && !gecOlur(false) && !odaGec(3));
    if (h) DestroyWindow(h);
    if (*ad != L'#') UnregisterClassW(ad, c.hInstance);
  }
  bak("and all of them gone, it goes on", gecOlur(false));
  if (kosucu()) { // a menu cannot be opened beside the screen: only where nobody sits
    static bool menude, acildi;
    menude = acildi = false;
    const UINT_PTR s = SetTimer(nullptr, 0, 100, [](HWND, UINT, UINT_PTR no, DWORD) {
      menude = !gecOlur(false);
      KillTimer(nullptr, no);
      EndMenu();
      acildi = true;
    });
    HMENU menu = CreatePopupMenu();
    AppendMenuW(menu, MF_STRING, 1, L"x");
    TrackPopupMenu(menu, TPM_RETURNCMD | TPM_NONOTIFY, 0, 0, 0, ozPencere, nullptr);
    DestroyMenu(menu);
    KillTimer(nullptr, s);
    bak("nor while the menu of a field stands open", acildi && menude && gecOlur(false));
  }
  {
    Onay o;
    o.komut = "send";
    o.birim = 100000000;
    onayPenceresi(0, o);
    bak("nor while the last check is open", onayPencere && durur(800) && !odaGec(3));
    if (onayPencere) DestroyWindow(onayPencere);
  }
  { // a mouse that lies there when the room opens, from room to room and from the desktop
    const int r = KOMSU[2][y];
    int y2 = 0;
    while (KOMSU[r][y2] < 0) y2++;
    orta();
    don([] { return kenarUzak; }, 5000);
    oldu = odaGec(r);
    kenar(y2, 0);
    oldu &= don(vardi, 20000);
    dur(800);
    oldu &= !akisVar() && ozRenk == r;
    orta();
    don([] { return kenarUzak; }, 5000);
    ozellikAc(2);
    kenar(y, 0);
    oldu &= don(vardi, 20000);
    dur(800);
    bak("a mouse that lies there when the room opens leads nowhere", oldu && !akisVar() && ozRenk == 2);
  }
  bak("until it has been away", (orta(), don([] { return kenarUzak; }, 5000), kenar(y, 0), don([] { return akisVar(); }, 5000)));
  orta();
  don(vardi, 20000);
  bak("keys of another window are not ours", !tus(GetDesktopWindow(), SOL) && !akisVar());
  {
    MSG m{};
    m.hwnd = ozAna;
    m.message = WM_SYSKEYDOWN;
    m.lParam = 1 << 29;
    oldu = true;
    for (WPARAM w : {VK_LEFT, VK_RIGHT, VK_UP, VK_DOWN}) {
      m.wParam = w;
      oldu &= !odaTusu(m) && !akisVar();
    }
    bak("Alt and the digits of the number pad write a letter", oldu);
    // a key that is held down while the view is on its way
    odaGec(1);
    don(vardi, 20000);
    m.hwnd = ozAlan[0];
    m.message = WM_KEYDOWN;
    m.wParam = VK_RETURN;
    m.lParam = 1 | 1 << 30;
    oldu = odaTusu(m) && odaTusu(m);
    m.lParam = 1;
    oldu &= !odaTusu(m);
    m.lParam = 1 | 1 << 30;
    bak("a key held since before the room was there does nothing in it, until it is pressed again", oldu && !odaTusu(m));
    { // the same while the room reads its list: then the keys come another way (beklerkenIletisi)
      const std::wstring once = alanHam(ozAlan[1]);
      SetWindowTextW(ozAlan[1], L"yazi");
      SendMessageW(ozAlan[1], EM_SETSEL, 4, 4);
      odaTusBekle = odaOkuyor = true;
      m.hwnd = ozAlan[1];
      m.message = WM_CHAR;
      m.wParam = VK_BACK;
      oldu = beklerkenIletisi(m) && alanOku(ozAlan[1]) == "yazi";
      m.message = WM_KEYDOWN;
      m.wParam = VK_ESCAPE;
      oldu &= beklerkenIletisi(m) && ozPencere && !odaSonuyor;
      bak("nor while the room reads its list", oldu);
      sonTus = 0;
      m.wParam = VK_SHIFT;
      m.lParam = 1;
      beklerkenIletisi(m);
      oldu = sonTus && !odaTusBekle;
      m.message = WM_CHAR;
      m.wParam = VK_BACK;
      beklerkenIletisi(m);
      bak("pressed again it writes there, and the edge waits for it", oldu && alanOku(ozAlan[1]) == "yaz");
      odaOkuyor = false;
      SetWindowTextW(ozAlan[1], L"yazi"); // and while a question of another window stands there
      SendMessageW(ozAlan[1], EM_SETSEL, 4, 4);
      odaTusBekle = true;
      PostMessageW(ozAlan[1], WM_CHAR, VK_BACK, 1 | 1 << 30);
      SetTimer(nullptr, 0, 300, [](HWND, UINT, UINT_PTR no, DWORD) {
        KillTimer(nullptr, no);
        if (sorPencere) PostMessageW(sorPencere, WM_CLOSE, 0, 0);
      });
      sorSor(nullptr, L"x", L"x", nullptr);
      bak("nor beside a question", alanOku(ozAlan[1]) == "yazi");
      odaTusBekle = false;
      SetWindowTextW(ozAlan[1], once.c_str());
    }
    sonTus = 0;
    gir(2);
  }

  // ---- the text waits in its room
  bak("the messages", gir(1));
  SetWindowTextW(ozHesap, L"3");
  SetWindowTextW(ozAlan[0], L"ayse");
  SetWindowTextW(ozAlan[1], L"bir\r\niki uc taslak-7f3");
  SetWindowTextW(ozParola, L"parola-7f3");
  SendMessageW(ozAlan[1], EM_SETSEL, 6, 8);
  odaOdakTut = ozAlan[1];
  SetFocus(nullptr);
  odaGec(2);
  bak("the password goes at once", akisVar() && !GetWindowTextLengthW(ozParola));
  don(vardi, 20000);
  bak("the other room is empty", ozRenk == 2 && !odaYazili() && taslakOdak < 0);
  bak("but the text waits, and its room is known", yaziBekler() && yaziYeri() == OZELLIK[1].baslik);
  SetWindowTextW(ozAlan[2], L"mektup-7f3");
  { // the program is closed
    ana = CreateWindowExW(0, L"STATIC", L"", 0, 0, 0, 0, 0, HWND_MESSAGE, nullptr, ornek, nullptr);
    const HWND a = ana;
    kapat();
    bak("closing: asked first, with the rooms where something waits", IsWindow(a) && kapanPencere && kapanIs == 4 && kapanAd == std::wstring(OZELLIK[1].baslik) + L", " + OZELLIK[2].baslik);
    if (kapanPencere) SendMessageW(kapanPencere, WM_COMMAND, KP_VAZGEC, 0);
    bak("closing: given up, all is as it was", IsWindow(a) && !kapanPencere && !kapanEvet && odaTaslak[1].var && alanOku(ozAlan[2]) == "mektup-7f3");
    AgSecenek b{};
    b.kapi = agKapi + 1;
    b.acik = true;
    agGec(b); // up to the question, and not into another program
    bak("another network: asked too, the program begins anew there", IsWindow(a) && kapanPencere && kapanIs == 4 && kapanGec);
    if (kapanPencere) SendMessageW(kapanPencere, WM_COMMAND, KP_VAZGEC, 0);
    kapanEvet = 4; // as while the desk asks its own question after that yes
    kapanYazi = yaziHepsi();
    oldu = !isDurdurur(nullptr);
    SetWindowTextW(ozAlan[2], L"mektup-7f3 daha");
    bak("a yes for what was written is none for what is written after it", oldu && isDurdurur(nullptr) && kapanPencere && kapanIs == 4);
    if (kapanPencere) SendMessageW(kapanPencere, WM_COMMAND, KP_VAZGEC, 0);
    kapanEvet = 0;
    SetWindowTextW(ozAlan[2], L"mektup-7f3");
    kapat();
    if (kapanPencere) SendMessageW(kapanPencere, WM_COMMAND, KP_BIRAK, 0);
    bak("closing: answered with yes", !IsWindow(a) && !kapanPencere);
    if (IsWindow(a)) DestroyWindow(a);
    ana = nullptr;
  }
  SetWindowTextW(ozHesap, L"0"); // another one by now
  yeniKutu[0]++; // with something unread the received ones would open: the text comes first
  denemeOdak = nullptr;
  const std::wstring hepsi = yaziHepsi();
  odaGec(1);
  don([] { return akisYolda(); }, 5000);
  bak("on the way no field gets the keys", akisYolda() && ozPencere && alanOku(ozAlan[0]) == "ayse" && !denemeOdak);
  don(vardi, 20000);
  yeniKutu[0]--;
  bak("in the tab it was written in, and its field gets the keys", odaSekme == 0 && denemeOdak == ozAlan[1]);
  bak("what waits is the same, whichever room is open", !hepsi.empty() && yaziHepsi() == hepsi);
  bak("under the account it was written for", alanOku(ozHesap) == "3" && hesapNo() == 3);
  bak("and it says so", don([] { return odaDurumYazi.find(yerKoy(D(L"Bu yazı {1} ile yazılmıştı; oda o hesaba geçti."), hesapSoz(3))) != std::wstring::npos; }, 5000));
  odaSekmeSec(1);
  odaSekmeSec(0);
  bak("also after a look into another tab", odaDurumYazi.find(odaHesapSoz) != std::wstring::npos && !odaHesapSoz.empty());
  odaSusSon = L"the node does not answer";
  odaDurum(odaSusSon);
  odaSustu = true;
  bak("and after the sentence that the node does not answer, too", don([] { return !odaSustu; }, 5000) && odaDurumYazi.find(odaHesapSoz) != std::wstring::npos);
  {
    DWORD b = 0, s = 0;
    if (ozAlan[1]) SendMessageW(ozAlan[1], EM_GETSEL, (WPARAM)&b, (LPARAM)&s);
    bak("back again: the text stands there, with the cursor where it was", ozRenk == 1 && alanOku(ozAlan[0]) == "ayse" && alanOku(ozAlan[1]) == "bir\r\niki uc taslak-7f3" && taslakOdak == 1 && b == 6 && s == 8);
    bak("without the password", !GetWindowTextLengthW(ozParola));
    bak("and does not wait a second time", !odaTaslak[1].var && odaTaslak[2].var);
  }
  parolaYer.belli = true; // and the node falls silent: the place of the password stays, but not the account that was only that of this text
  oldu = agSessiz() && parolaYer.hesap == 3;
  odaGec(0); // a room without a text
  don(vardi, 20000);
  bak("the place of the password has the account of the room, also beside a silent node", oldu && !parolaYer.hesap);
  parolaYer = simdikiKasa();
  bak("the other rooms keep the account that was chosen there", alanOku(ozHesap) == "0" && !hesapNo() && odaTaslak[1].hesap == 3);
  odaGec(1);
  don(vardi, 20000);
  oldu = hesapNo() == 3;
  SetWindowTextW(ozHesap, L"2"); // the user chooses another one there
  odaGec(0);
  don(vardi, 20000);
  bak("unless another one is chosen there: that stays", oldu && hesapNo() == 2);
  SetWindowTextW(ozHesap, L"0");
  odaGec(1);
  don(vardi, 20000);
  SetWindowTextW(ozHesap, L"0");
  beklenen++;
  menuYap(20 + 3, POINT{});
  bak("a row of the menu opens nothing while work is waited for, and chooses nothing", ozRenk == 1 && odaSecilen < 0 && !akisVar() && alanOku(ozAlan[0]) == "ayse");
  beklenen--;
  odaIste++;
  menuYap(20 + 3, POINT{});
  bak("where that way is closed the second choice stands as before", ozRenk == 1 && odaSecilen == 3 && alanOku(ozAlan[0]) == "ayse");
  odaIste--;
  odaSecimSil();
  menuYap(20 + 3, POINT{});
  bak("a row of the menu goes from room to room", akisVar() && akis->yol.back() == 3);
  don(vardi, 20000);
  // left on the way: what waited in the next room has not been seen yet, and waits on
  odaGec(2);
  don([] { return akisYolda(); }, 5000);
  oldu = ozPencere && ozRenk == 2 && alanOku(ozAlan[2]) == "mektup-7f3" && !odaTaslak[2].var;
  dur(50);
  { // with Escape, which goes to the stage; and while a job is waited for
    MSG m{};
    m.hwnd = sahne;
    m.message = WM_KEYDOWN;
    m.wParam = VK_ESCAPE;
    beklerkenIletisi(m);
  }
  bak("closed on the way: the text goes on waiting", oldu && !akisVar() && !ozPencere && odaTaslak[2].var && odaTaslak[1].var);
  bak("and the view goes out", don([] { return !sahne; }, 5000));
  haberAc(Haber{2, HB_MAIL}); // with no room open
  oldu = don(vardi, 20000);
  bak("a notice leads to the received ones, also where a text waits", oldu && ozRenk == 2 && odaSekme == 1 && alanOku(ozAlan[2]) == "mektup-7f3");
  haberAc(Haber{1, HB_MESAJ}); // and from another room
  bak("from room to room too", don(vardi, 20000) && ozRenk == 1 && odaSekme == 1 && alanOku(ozAlan[0]) == "ayse" && odaTaslak[2].var);
  odaSekmeSec(0);
  odaGec(0); // both wait
  don(vardi, 20000);
  haberAc(Haber{1, HB_MESAJ}); // and before the fields are gone another room is chosen
  odaSec(3);
  bak("a notice, and at once another room: that one opens as always", don(vardi, 20000) && ozRenk == 3 && odaSekme == 0 && odaKutuIste < 0);
  odaGec(0);
  don(vardi, 20000);
  for (int k = 0; k < 2; k++) { // left while its fields are still appearing: by Escape, by another room from the icon
    ozellikAc(2);
    if (k) don([] { return ozPencere && odaAciliyor; }, 5000);
    else don([] { return odaHazir && !odaYaziBitti; }, 20000);
    oldu = ozPencere && !odaYaziBitti && alanOku(ozAlan[2]) == "mektup-7f3" && !odaTaslak[2].var;
    if (k) menuYap(20 + 0, POINT{});
    else odaKapat();
    bak(k ? "another room chosen while it is being entered: chosen once, and the text waits on" : "Escape while the fields appear: the text waits on", oldu && odaTaslak[2].var && odaTaslak[2].alan[2] == L"mektup-7f3" && (!k || ozRenk == 0));
    don([&] { return k ? vardi() : !sahne; }, 20000);
  }
  oldu = gir(2);
  bak("entered from the desktop it stands there too", oldu && alanOku(ozAlan[2]) == "mektup-7f3" && !odaTaslak[2].var);
  odaGec(1);
  akisSabir = 500;
  {
    std::lock_guard<std::mutex> k(odaKilit);
    odaNesil++; // as if the next colour could not be drawn
  }
  bak("the next colour never comes: the view goes out, and does not wait for ever", don([] { return !sahne; }, 8000) && !akis && odaTaslak[1].var && odaTaslak[2].var);
  akisSabir = 10000;
  bak("the mails", gir(2));
  { // the screen is another one than the room was made for
    const int w0 = penW;
    penW -= 100;
    oldu = odaGec(3);
    bak("another screen by now: the room is made anew for it, and the text waits", oldu && !akisVar() && ozRenk == 3 && penW == w0 && odaTaslak[2].var && don(vardi, 20000));
    bak("the mails again", gir(2));
  }
  { // the question before closing opens on the way: what is typed is the answer to it
    ana = CreateWindowExW(0, L"STATIC", L"", 0, 0, 0, 0, 0, HWND_MESSAGE, nullptr, ornek, nullptr);
    const HWND a = ana;
    denemeOdak = nullptr;
    odaGec(1);
    oldu = don([] { return akisYolda(); }, 5000);
    kapat();
    oldu &= kapanPencere != nullptr;
    denemeOnde = kapanPencere;
    oldu &= don(vardi, 20000);
    denemeOnde = nullptr;
    bak("a room that arrives does not take the keys from a question", oldu && IsWindow(a) && kapanPencere && !denemeOdak && odaOdakTut && IsChild(ozPencere, odaOdakTut));
    if (kapanPencere) SendMessageW(kapanPencere, WM_COMMAND, KP_VAZGEC, 0);
    if (IsWindow(a)) DestroyWindow(a);
    ana = nullptr;
    gir(2);
  }
  { // which window keeps the keys when a room arrives
    const HWND a = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, L"#32770", L"", WS_POPUP, denemeKay, 0, 16, 16, nullptr, nullptr, ornek, nullptr);
    const HWND b = CreateWindowExW(0, L"STATIC", L"", 0, 0, 0, 0, 0, HWND_MESSAGE, nullptr, ornek, nullptr);
    oldu = a && soruOnde(a);
    denemeBiz = GetCurrentProcessId() + 1;
    bak("a dialog of this program keeps the keys, that of another one does not", oldu && !soruOnde(a));
    denemeBiz = 0;
    const HWND masa = takasPencere;
    oldu = b && !soruOnde(b);
    takasPencere = b;
    bak("the swap desk keeps them too, another window does not", oldu && soruOnde(b) && !soruOnde(nullptr));
    takasPencere = masa;
    // and who gets them when a question is over
    auto sor = [](HWND sahip) {
      SetTimer(nullptr, 0, 200, [](HWND, UINT, UINT_PTR no, DWORD) {
        KillTimer(nullptr, no);
        if (sorPencere) PostMessageW(sorPencere, WM_CLOSE, 0, 0);
      });
      const int once = denemeOne;
      sorSor(sahip, L"x", L"x", L"x");
      return denemeOne - once;
    };
    ShowWindow(a, SW_SHOWNOACTIVATE);
    const bool gorunur = sor(a) == 0;
    bak("a question is over: the keys go to the room, if nobody is seen who asked it", gorunur && sor(b) == 1 && sor(nullptr) == 1);
    if (a) DestroyWindow(a);
    if (b) DestroyWindow(b);
  }
  { // what became of it stands beside the text
    SetWindowTextW(ozAlan[0], L"ayse");
    isVer(2, "mail-send", 0, {alanHam(ozAlan[0]), alanHam(ozAlan[1]), alanHam(ozAlan[2])});
    odaBitti(odaNo, "mail-send", "HATA: belki gitti", 1, simdikiKasa());
    oldu = odaDurumYazi == L"HATA: belki gitti";
    odaSekmeSec(1); // a look into another tab
    oldu &= odaDurumYazi.empty();
    odaSekmeSec(0);
    bak("the sentence stands in its tab again", oldu && odaDurumYazi == L"HATA: belki gitti");
    odaDurum(L"baska soz");
    odaGec(1);
    oldu &= don(vardi, 20000) && odaTaslak[2].var;
    odaGec(2);
    oldu &= don(vardi, 20000) && don([] { return !odaDurumYazi.empty(); }, 3000);
    bak("a mail that was not sent, or perhaps was: the sentence comes back with the text", oldu && odaDurumYazi == L"HATA: belki gitti" && alanOku(ozAlan[2]) == "mektup-7f3" && !haberVar);
    odaListeKur("mail-read", "", simdikiKasa());
    odaDurumYazi = L"uyari"; // as the list of names warns of one that expires
    odaSonucSoz.clear();
    odaKalanGoster();
    bak("what the list warns of stays below it", odaDurumYazi == L"HATA: belki gitti\nuyari");
    SetWindowTextW(ozAlan[0], L"baskasi");
    odaSekmeSec(1);
    odaSekmeSec(0);
    bak("another recipient: it is a new text, and nothing is said about it", odaDurumYazi.empty() && yaziBekler());
    // a payment that ends while this room is open: its sentence is not one about this text
    odaKalanVer(0, L"HATA: odeme");
    oldu = odaDurumYazi.rfind(L"HATA: odeme", 0) == 0;
    odaGec(1);
    don(vardi, 20000);
    odaGec(2);
    don(vardi, 20000);
    dur(500);
    bak("the result of another room does not come back with the text of this one", oldu && alanOku(ozAlan[2]) == "mektup-7f3" && odaDurumYazi.find(L"odeme") == std::wstring::npos);
    // news from another room below a result that nobody has seen
    odaDurumYazi = odaSonucSoz = L"bitti";
    odaKalanSatiri(3);
    odaGorulmedi = true;
    oldu = odaDurumYazi != L"bitti";
    odaGorulmeyen();
    odaGorulmeyen(); // while it fades to the next one
    bak("the line about another room is no part of a result that is kept", oldu && odaKalan.size() == 1 && odaKalan[0].yazi == L"bitti");
    odaGorulmedi = false;
    odaKalan.clear();
    KimeBag b;
    b.yazilan = "ayse";
    b.yer = simdikiKasa();
    b.soz = L"adres\nkarsilastir";
    kimeBag = b;
    odaDurum(b.soz);
    oldu = kimeBagTutar("ayse", b.yer);
    odaKalanSatiri(3);
    oldu &= kimeBagTutar("ayse", b.yer);
    odaDurum(b.soz + L"x");
    bak("an address that was agreed to stays agreed to when news comes below it", oldu && !kimeBagTutar("ayse", b.yer));
    kimeBag = KimeBag{};
    SetWindowTextW(ozAlan[0], L"");
  }
  for (OdaTaslak& t : odaTaslak) t = OdaTaslak{};
  SetWindowTextW(ozAlan[2], L"");
  SetWindowTextW(ozHesap, L"5");
  haberAc(Haber{1, HB_MESAJ});
  bak("a notice leads to the boxes of the first account, whichever one was chosen", don(vardi, 20000) && ozRenk == 1 && odaSekme == 1 && alanOku(ozHesap) == "0" && !hesapNo());
  bak("and back in the mails", gir(2));
  bak("nothing written: nothing is asked", !yaziBekler() && !isDurdurur(nullptr));
  { // and nothing holds up another network: but the program that would be started then would write its results over these
    ana = CreateWindowExW(0, L"STATIC", L"", 0, 0, 0, 0, 0, HWND_MESSAGE, nullptr, ornek, nullptr);
    const HWND a = ana;
    const std::wstring kapi = agAyar(L"kapi");
    AgSecenek b{};
    b.kapi = agKapi + 1;
    b.acik = true;
    agGec(b);
    bak("this trial starts no other program", IsWindow(a) && !kapanPencere && agAyar(L"kapi") == kapi);
    if (IsWindow(a)) DestroyWindow(a);
    ana = nullptr;
  }
  SetWindowTextW(ozAlan[0], L"ayse");
  oldu = yaziBekler();
  auto verildi = [](int r, const char* k, std::array<std::wstring, 3> a, bool biten) { // given to a job, that has ended well
    isVer(r, k, strcmp(k, "#sayfa") ? 0 : 1, a);
    if (biten) isBit(r, k, 0, L"");
  };
  verildi(2, "mail-send", {L"ayse"}, true);
  bak("what was sent does not wait", oldu && !yaziBekler());
  SetWindowTextW(ozAlan[0], L"aysen");
  SetWindowTextW(ozAlan[0], L"ayse");
  bak("changed after that, it does, also when it is the same again", yaziBekler() && yaziYeri() == OZELLIK[2].baslik && odaIsler[2].empty());
  verildi(2, "mail-send", {L"ayse"}, true);
  SetWindowTextW(ozAlan[2], L"ikinci"); // a second mail to the same one
  oldu = yaziBekler();
  odaGec(1);
  oldu &= don(vardi, 20000) && yaziBekler();
  odaGec(2);
  bak("a second text to the same recipient waits as a whole", oldu && don(vardi, 20000) && alanOku(ozAlan[0]) == "ayse" && alanOku(ozAlan[2]) == "ikinci");
  SetWindowTextW(ozAlan[2], L"");
  verildi(2, "mail-send", {L"ayse"}, true);
  odaGec(1);
  oldu = don(vardi, 20000) && !odaTaslak[2].var && !yaziBekler();
  odaGec(2);
  bak("what was sent does not come back into its field", oldu && don(vardi, 20000) && alanOku(ozAlan[0]).empty());
  { // a mail as it is sent: all of its fields go to the job, and its text leaves them (gidenSil)
    const wchar_t* const yazi[] = {L"ayse", L"konu", L"metin"};
    for (int i = 0; i < 3; i++) SetWindowTextW(ozAlan[i], yazi[i]);
    oldu = yaziBekler();
    isVer(2, "mail-send", 0, {yazi[0], yazi[1], yazi[2]});
    gidenSil({"mail-send", "ayse", "konu", "metin"});
    odaBitti(odaNo, "mail-send", "gitti", 0, simdikiKasa());
    oldu &= alanOku(ozAlan[0]) == "ayse" && alanOku(ozAlan[1]).empty() && alanOku(ozAlan[2]).empty() && !yaziBekler();
    odaGec(1);
    oldu &= don(vardi, 20000) && !odaTaslak[2].var && !yaziBekler();
    odaGec(2);
    bak("a mail that was sent: nothing of it waits, not even its recipient", oldu && don(vardi, 20000) && alanOku(ozAlan[0]).empty());
    odaKalan.clear();
  }
  { // a payment of which nobody knows whether it went. The list on the left follows the tabs of this room, and is read at each change
    gir(0);
    SetWindowTextW(ozAlan[0], L"ayse");
    SetWindowTextW(ozAlan[1], L"50");
    isVer(0, "send", 0, {L"ayse", L"50"});
    odaBitti(odaNo, "send", "HATA: belki gitti", 1, simdikiKasa());
    odaKalan.push_back({3, L"x"});
    odaSekmeSec(2);
    bak("that something waits in another room is still said after a look into another tab", odaDurumYazi == isHaberYazi(3));
    oldu = odaListeTur == "history" && odaDurumYazi.find(L"belki gitti") == std::wstring::npos;
    odaSekmeSec(0);
    bak("a look at the payments, as the sentence says, and back: it stands there, with the list read again", oldu && odaListeTur == "balance" && odaDurumYazi.rfind(L"HATA: belki gitti", 0) == 0 && alanOku(ozAlan[1]) == "50");
    kasaPenceresiAc();
    kasaBittiGoster(L"tamam");
    DestroyWindow(kasaPencere);
    bak("and after a new wallet was made", odaDurumYazi.rfind(L"HATA: belki gitti", 0) == 0);
    bak("and what waits in another room is said there too", odaDurumYazi.find(isHaberYazi(3)) != std::wstring::npos);
    odaKalan.clear();
    odaSusSon = L"the node does not answer"; // a press meanwhile, and then the node answers again
    odaDurum(odaSusSon);
    odaSustu = true;
    bak("and after the sentence that the node does not answer", don([] { return !odaSustu; }, 5000) && odaDurumYazi.rfind(L"HATA: belki gitti", 0) == 0);
    odaDurum(odaSusSon);
    odaKalanSatiri(3);
    odaSustu = true;
    bak("also when news came below it, which stays", don([] { return !odaSustu; }, 5000) && odaDurumYazi == L"HATA: belki gitti\n" + isHaberYazi(3));
    SetWindowTextW(ozAlan[0], L"");
    SetWindowTextW(ozAlan[1], L"");
    odaIsler[0].clear();
  }
  { // the tabs of the names share their fields
    gir(3);
    auto yaz = [](std::array<const wchar_t*, 3> a) {
      for (int i = 0; i < 3; i++) SetWindowTextW(ozAlan[i], a[i]);
    };
    auto git = [&] { // to the mails and back
      odaGec(2);
      bool k = don(vardi, 20000);
      odaGec(3);
      return k && don(vardi, 20000);
    };
    auto durur3 = [](const char* a, const char* b, const char* c) { return alanOku(ozAlan[0]) == a && alanOku(ozAlan[1]) == b && alanOku(ozAlan[2]) == c; };
    auto biter = [](const char* k, int sekme, std::array<std::wstring, 3> a) {
      isVer(3, k, sekme, a);
      isBit(3, k, 0, L"");
    };
    odaSekmeSec(1);
    yaz({L"", L"baslik", L"yazi"});
    biter("#sayfa", 1, {L"", L"baslik", L"yazi"});
    odaSekmeSec(4); // the new owner stands in the field in which the title was
    SetWindowTextW(ozAlan[0], L"abcde");
    SetWindowTextW(ozAlan[1], L"yeni");
    oldu = yaziBekler();
    biter("name-transfer", 4, {L"abcde", L"yeni"});
    oldu &= !yaziBekler();
    bak("a page, and after it a name that was handed over: nothing waits, and nothing comes back", oldu && git() && !odaTaslak[3].var && durur3("", "", ""));
    odaIsler[3].clear();
    odaSekmeSec(1);
    yaz({L"", L"baslik", L"yazi"}); // not published
    odaSekmeSec(0);
    SetWindowTextW(ozAlan[0], L"abcde");
    biter("name-register", 0, {L"abcde"});
    bak("a name that was bought goes, and the page that was not published waits", yaziBekler() && git() && durur3("", "baslik", "yazi"));
    odaIsler[3].clear();
    yaz({L"abcde", L"", L""});
    biter("name-register", 0, {L"abcde"});
    odaSekmeSec(4);
    SetWindowTextW(ozAlan[1], L"yeni"); // it is to be handed over: the name belongs to that
    bak("a name that was bought stays where another text needs it", yaziBekler() && git() && odaSekme == 4 && durur3("abcde", "yeni", ""));
    odaIsler[3].clear();
    odaSekmeSec(1);
    yaz({L"", L"baslik", L"yazi"});
    biter("#sayfa", 1, {L"", L"baslik", L"yazi"});
    SetWindowTextW(ozAlan[1], L"baska"); // the same page once more, with another title
    bak("the title of a page that was published is changed: all of it is a new text", yaziBekler() && git() && durur3("", "baska", "yazi"));
    odaIsler[3].clear();
    yaz({L"", L"baslik", L"yazi"});
    biter("#sayfa", 1, {L"", L"baslik", L"yazi"});
    odaSekmeSec(4);
    SetWindowTextW(ozAlan[1], L"yeni"); // its title made room for an owner
    odaSekmeSec(1);
    SetWindowTextW(ozAlan[1], L"baska"); // and is written anew for the page
    odaSekmeSec(0);
    bak("also when another tab had used that field meanwhile, whichever tab is open at the end", yaziBekler() && git() && durur3("", "baska", "yazi"));
    yaz({L"", L"", L""});
    odaIsler[3].clear();
    odaTaslak[3] = OdaTaslak{};
  }
  gir(2);
  SetWindowTextW(ozAlan[0], L"ayse");
  verildi(2, "mail-send", {L"ayse"}, true); // sent from a room that was closed after that
  if (sahne) DestroyWindow(sahne);
  oldu = gir(2);
  SetWindowTextW(ozAlan[0], L"ayse");
  bak("the same text, written in a new room, is a new one", oldu && yaziBekler());
  SetWindowTextW(ozAlan[0], L"");
  { // the purchase of a name: the room is left meanwhile
    auto bitti = [](const char* c, DWORD k) {
      std::lock_guard<std::mutex> kl(isimKilit);
      isimSonuc = c;
      isimKod = k;
      isimBiten = OdaYine{};
    };
    const std::wstring haber = yerKoy(D(L"Cüzdandan haber var: {1} odası."), OZELLIK[3].baslik);
    for (int k = 0; k < 2; k++) { // bought; not bought
      gir(3);
      SetWindowTextW(ozAlan[0], L"abcde");
      verildi(3, "name-register", {L"abcde"}, false);
      SetWindowTextW(ozAlan[1], L"baslik"); // a page is published meanwhile
      SetWindowTextW(ozAlan[2], L"yazi");
      verildi(3, "#sayfa", {L"", L"baslik", L"yazi"}, true);
      isimSuruyor = true;
      odaGec(2);
      oldu = don(vardi, 20000) && odaTaslak[3].var && odaTaslak[3].alan == std::array<std::wstring, 3>{L"abcde"} && !yaziBekler();
      odaDurum(L"baska soz");
      bitti(k ? "HATA: olmadi" : "alindi", k);
      isimSuruyor = false;
      isimBitti();
      bak(k ? "a name that was not bought, while another room is open: that room says so" : "a name that was bought, while another room is open: that room says so", oldu && odaDurumYazi == L"baska soz\n" + haber && yaziBekler() == (k == 1) && odaTaslak[3].var == (k == 1));
      odaGec(3);
      don(vardi, 20000);
      don([] { return !odaDurumYazi.empty(); }, 5000);
      bak("and it stands in the room of the names", odaDurumYazi.rfind(k ? L"HATA: olmadi" : L"alindi", 0) == 0 && alanOku(ozAlan[0]) == (k ? "abcde" : "") && alanOku(ozAlan[1]).empty());
    }
    // it ends while the room is being entered, and with no room open
    odaGec(2);
    don([] { return akisYolda(); }, 5000);
    bitti("HATA: yolda", 1);
    isimBitti();
    oldu = isimVar();
    don(vardi, 20000);
    bak("one that ends on the way is said on arrival", oldu && don([&] { return odaDurumYazi.find(haber) != std::wstring::npos; }, 5000) && !isimVar());
    odaKalan.clear();
    if (sahne) DestroyWindow(sahne);
    odaTaslak[3].var = true;
    odaTaslak[3].alan[0] = L"abcde";
    verildi(3, "name-register", {L"abcde"}, false);
    oldu = !yaziBekler();
    haberVar = haberVerildi = false;
    haberSira.clear();
    bitti("HATA: olmadi", 1);
    isimBitti();
    bak("with no room open: a notice, and the name waits again", oldu && haberDuruyor(HB_SONUC, 3) && odaKalan.size() == 1 && yaziBekler());
    haberVar = haberVerildi = false;
    haberSira.clear();
    odaKalan.clear();
    odaTaslak[3] = OdaTaslak{};
    gir(2);
  }
  if (sahne) DestroyWindow(sahne);
  bak("all of it goes with the stage", !odaBulanik && !akis);
  denemeHiz = 1;
  denemeFare = POINT{-1, -1};

  // ---- the names at the edges, on small and large screens
  const int w0 = penW, h0 = penH, r0 = ozRenk;
  const float s0 = penS;
  std::string olmaz;
  Gdiplus::Bitmap b(8, 8);
  Gdiplus::Graphics g(&b);
  Gdiplus::FontFamily aile(L"Segoe UI");
  for (const auto& e : {std::array<int, 3>{1920, 1080, 96}, {1920, 1080, 144}, {2560, 1440, 144}, {3840, 2160, 192}, {1366, 768, 96}, {1366, 768, 120}, {1366, 768, 144}, {1024, 768, 96}, {1080, 1920, 96}}) {
    penW = e[0];
    penH = e[1];
    denemeDpi = e[2];
    penS = std::clamp(std::min(penW / 1920.f, penH / 1080.f), 0.5f, 2.4f);
    Gdiplus::Font f(&aile, (float)oyazi(17), Gdiplus::FontStyleRegular, Gdiplus::UnitPixel);
    for (ozRenk = 0; ozRenk < 4; ozRenk++)
      for (int k = 0; k < 4; k++) {
        if (KOMSU[ozRenk][k] < 0) continue;
        if (!kenarYaziSigar(k)) { // only on a small screen with a large scale is there no place for the name
          if (k != ALT || e[0] * 9 == e[1] * 16 && e[1] >= 1080 && !(e[1] == 1080 && e[2] > 96)) olmaz += " none:" + std::to_string(e[0]) + "@" + std::to_string(e[2]);
          continue;
        }
        const RECT r = kenarYaziYeri(k), y = kenarYeri(k);
        const std::wstring ad = kenarAdi(KOMSU[ozRenk][k]);
        Gdiplus::RectF o;
        g.MeasureString(ad.c_str(), -1, &f, Gdiplus::RectF(0, 0, (float)(r.right - r.left), 5000), &o);
        bool iyi = o.Height <= r.bottom - r.top + oyazi(17) / 5; // the measure holds a small margin that the letters do not need
        for (size_t a = 0; a < ad.size(); a = std::min(ad.size(), ad.find(L' ', a)) + 1) { // no word is broken
          g.MeasureString(ad.substr(a, ad.find(L' ', a) - a).c_str(), -1, &f, Gdiplus::PointF(0, 0), &o);
          iyi &= o.Width <= r.right - r.left + 1;
        }
        iyi &= r.left >= y.left && r.right <= y.right && r.top >= y.top && r.bottom <= y.bottom; // or its end is cut off
        iyi &= k == SOL ? r.right <= ow(154) : k == SAG ? r.left >= penW - ow(154) : k == UST ? r.bottom <= ow(54) : r.top >= penH - ow(64) + ow(14); // nothing else stands there
        if (!iyi) olmaz += " " + std::to_string(e[0]) + "@" + std::to_string(e[2]) + ":" + std::to_string(ozRenk) + "/" + std::to_string(k);
      }
  }
  penW = w0;
  penH = h0;
  penS = s0;
  ozRenk = r0;
  denemeDpi = 0;
  bak(("the names at the edges stand there to their end" + olmaz).c_str(), olmaz.empty());
}
static int kendiniDene(const std::wstring& yol) {
  if (agKlasor.empty()) return 4; // it writes and deletes settings
  if (GetEnvironmentVariableW(L"JJ_SELF_TRIAL", nullptr, 0)) return 5; // started by a trial that has lost its guard (agGec)
  SetEnvironmentVariableW(L"JJ_SELF_TRIAL", L"1");
  FILE* f = _wfopen(yol.c_str(), L"wb");
  if (!f) return 2;
  int kotu = 0;
  denemeKendi = true;
  const ULONGLONG basladi = GetTickCount64();
  auto bak = [&](const char* ne, bool iyi) {
    fprintf(f, "%s: %s\n", iyi ? "ok" : "BAD", ne);
    fflush(f);
    kotu += !iyi;
  };
  akisDene(bak);
  // the JSON reader takes what can be read in one way only
  for (const char* s : {"{\"a\":1,\"a\":2}", "{\"\\u0061\":1}", "{\"x\":{\"b\":1,\"c\":[],\"b\":2}}", "[1,]", "{\"a\":1}x", "[\"\\ud800\"]", "[\"\\udc00\\ud800\"]", "\"\xC0\xAF\"", "\"\xED\xA0\x80\"",
                        "\"a\nb\"", "[01]", "[+1]", "{a:1}", "{\"a\" 1}", "[1 2]", "", " ", "\"\\x\"", "nul", "{\"a\":1,}"})
    bak(s, !jsonDogru(s));
  for (const char* s : {"{\"a\":1,\"b\":{\"a\":2}}", " [1, -0.5e+3, true, null, \"\\ud83d\\ude00 \\u00e7\"] ", "{}", "[]", "\"\xC3\xA7\"", "0"}) bak(s, jsonDogru(s));
  bak("64 levels", jsonDogru(std::string(60, '[') + std::string(60, ']')) && !jsonDogru(std::string(200000, '[') + std::string(200000, ']')) && !jsonDogru(std::string(200000, '[')));
  bak("numbers", jsonAdet("99999999999999999999") == 0 && jsonAdet("5000000000") == 2000000000 && jsonAdet("-5") == 0 && jsonAdet("\"7\"") == 0 && jsonAdet("") == 0);
  for (const char* x : {"1.5", "1e5", "1e999", "1E2", "01", "-0", "+1", "", "-", " 1", "1 ", "\"1\"", "9999999999999999999"}) bak("no whole number", !tamMi(x) && jsonTam(x) == 0);
  bak("a whole number", jsonTam("0") == 0 && tamMi("0") && jsonTam("-12") == -12 && jsonTam("999999999999999999") == 999999999999999999LL);
  // a command line: whatever stands in an argument, the program that is started reads back this argument and no other
  const std::vector<std::wstring> arg{L"C:\\a b\\jjnet.exe", L"node", L"--data", L"C:\\x\" --check-entry 0 --data \"C:\\y", L"C:\\z\\", L"C:\\q\\\"", L"", L" ", L"a\tb", L"\\\\\"\\\\", L"%PATH%", L"a&b"};
  int kac = 0;
  if (LPWSTR* v = CommandLineToArgvW(Komut(arg).satir().c_str(), &kac)) {
    bool ayni = kac == (int)arg.size();
    for (int i = 0; ayni && i < kac; i++) ayni = arg[i] == v[i];
    bak("a command line gives back its arguments", ayni);
    LocalFree(v);
  } else bak("a command line gives back its arguments", false);
  bak("no command from an argument with an end in it", Komut({L"a", std::wstring(L"b\0c", 3)}).satir().empty());
  for (const wchar_t* y : {L"C:\\x\" --asked 1 --data \"C:\\y", L"C:\\x\ny", L"C:\\x\\..\\y", L"C:\\x.", L"C:\\x ", L"C:/x", L"C:\\x\\.\\y", L"C:\\x:y", L"C:\\x*", L"\\\\pc\\x", L"C:x", L"C:\\", L""}) bak("no folder on a disk of this computer", !yerelKlasor(y));
  bak("a folder on a disk of this computer", yerelKlasor(L"C:\\a b\\it's & more"));
  // the job of a site: only the fields that are shown, whatever stands in them; every kind that is not known is refused
  auto istek = [](const std::string& is) { return "{\"no\":\"n1\",\"site\":\"defter.jj\",\"is\":" + is + "}"; };
  auto isi = [&](const std::string& is) {
    KapiIstek k;
    std::string red;
    return kapiCoz(istek(is), k, red) ? kapiIsi(k) : "refused " + std::to_string(!red.empty());
  };
  bak("job: text to sign", isi("{\"metin\":\"a\\\"b\\u000a\",\"is\":\"imzala\"}") == "{\"is\":\"imzala\",\"metin\":\"a\\\"b\\n\"}");
  bak("job: a field that is not shown", isi("{\"is\":\"ode\",\"kime\":\"x.jj\",\"miktar\":\"1\",\"ucret\":\"9\"}") == "{\"is\":\"ode\",\"kime\":\"x.jj\",\"miktar\":\"1\"}");
  bak("job: two fields of one name", isi("{\"is\":\"imzala\",\"metin\":\"Login\",\"metin\":\"I owe you\"}") == "refused 0");
  bak("job: escaped name", isi("{\"is\":\"kimlik\",\"\\u0069s\":\"ode\"}") == "refused 0");
  bak("job: unknown kind", isi("{\"is\":\"kelimeler\"}") == "refused 1" && isi("{}") == "refused 1" && isi("[]") == "refused 1");
  bak("job: amount as a number", isi("{\"is\":\"ode\",\"kime\":\"x.jj\",\"miktar\":1}") == "refused 1");
  // what cannot be shown exactly is not asked about: marks that are not seen, a line break in a line, too long
  auto mail = [&](const std::string& konu, const std::string& metin) { return isi("{\"is\":\"mail-gonder\",\"kime\":\"x.jj\",\"konu\":\"" + konu + "\",\"metin\":\"" + metin + "\"}"); };
  bak("job: a mail as it is", mail("a", "b\\nc \xC3\xA7 \xF0\x9F\x98\x80") == "{\"is\":\"mail-gonder\",\"kime\":\"\",\"konu\":\"a\",\"metin\":\"b\\nc \xC3\xA7 \xF0\x9F\x98\x80\"}");
  for (const char* x : {"a\\nb", "a\\tb", "a\\u202eb", "a\\ufe0fb", "a\\u0007b"}) bak("job: a subject that is not shown as it is", mail(x, "c") == "refused 1");
  for (const char* x : {"a\\rb", "a\\r\\nb", "a\\tb", "a\\u200bb", "a\\ud834\\udd73b", "a\\udb40\\udc41b", "a\\u0000b", "a\\ud82f\\udca0b", "a\\ud834\\udd59b",
                        // spaces that are not the common one; letters of the other direction beside ours, or beside digits: their order on the screen is not the order of the text
                        "a\\u00a0b", "a\\u2003b", "a\\u202fb", "a\\u3000b", "a\\ue000b", "pay \\u05e9\\u05dc", "\\u05e9\\u05dc 100", "\\u0661\\u0660", "\\u0633 (\\u0633)"}) bak("job: a text that is not shown as it is", mail("a", x) == "refused 1");
  for (const char* x : {"\\u05e9\\u05dc\\u05d5\\u05dd, \\u05e2\\u05d5\\u05dc\\u05dd!", "\\u65e5\\u672c\\u8a9e 12,5 - \\u00e7a va?"}) bak("job: a text in one direction", mail("a", x).rfind("refused", 0) != 0);
  bak("job: a text that is too long", mail("a", std::string(30001, 'x')) == "refused 1" && mail(std::string(401, 'x'), "c") == "refused 1");
  for (const char* x : {"1,5", "1.", ".5", "1e3", "-1", " 1", "1 000", "1.123456789", "12345678901", "0x1"})
    bak("job: an amount", isi(std::string("{\"is\":\"ode\",\"kime\":\"x.jj\",\"miktar\":\"") + x + "\"}") == "refused 1");
  bak("job: a recipient", isi("{\"is\":\"ode\",\"kime\":\"x.jj  (JJ)\",\"miktar\":\"1\"}") == "refused 1");
  for (const char* x : {"", "defter.jj\\nmetin: x", "Defter.jj", "defter jj", "d\\u0435fter.jj", "a/b"}) {
    KapiIstek k;
    std::string red;
    bak("job: the name of a site", !kapiCoz(std::string("{\"no\":\"n1\",\"site\":\"") + x + "\",\"is\":{\"is\":\"imzala\",\"metin\":\"a\"}}", k, red) && !red.empty());
  }
  bak("job: a site as long as an address", siteMi(std::string(62, 'a')) && !siteMi(std::string(63, 'a')) && kapiSiteAdi(std::string(62, 'a')).size() == 62);
  { // one request, one answer; and nothing opens the window of a request that is not there
    KapiIstek k;
    k.kapi = 1;
    k.no = "n1";
    bak("not answered yet", !kapiYanitlandi(k));
    kapiBirak(k, "", "x");
    KapiIstek b = k;
    b.kapi = 2;
    bak("answered once, at this node", kapiYanitlandi(k) && !kapiYanitlandi(b));
    std::string mesaj;
    bool yeniden = true;
    for (int i = 0; i < 4; i++) { // the window showed one network and one account: with any other chosen by now nothing is done
      KapiIstek d;
      d.no = "d" + std::to_string(i);
      d.site = "defter.jj";
      d.tur = "imzala";
      d.metin = "a";
      d.yer = simdikiKasa();
      if (i == 0) d.yer.hesap++;
      else if (i == 1) d.yer.ag = "b-test-1";
      else if (i == 2) d.yer.yol += L"x";
      else d.yer.belli = !d.yer.belli;
      mesaj.clear();
      bak("another wallet than the one that was shown", !kapiYap(d, "x", mesaj, yeniden) && !yeniden && mesaj == D("Sen onaylarken ağ ya da hesap değişti. Hiçbir şey yapılmadı."));
    }
    bak("an answered request is not done", !kapiYap(k, "", mesaj, yeniden) && !yeniden && !mesaj.empty());
    kapiPenceresiAc();
    bak("no request, no window", !kapiPencere);
  }
  // foreign text
  for (int c : {0x202E, 0x2066, 0x200B, 0x00AD, 0x200C, 0x200D, 0x180E, 0x3164, 0xFEFF, 0xFE00, 0xFE0F, 0x07}) bak("a mark that is not seen", yabanci(std::wstring(L"a") + (wchar_t)c + L"b") == L"a\x25AF" L"b");
  bak("letters of the tag block", yabanci(L"a\xDB40\xDC41" L"b") == L"a\x25AF\x25AF" L"b");
  bak("marks of music that are not drawn", yabanci(L"a\xD834\xDD73" L"b\xD834\xDD7A") == L"a\x25AF\x25AF" L"b\x25AF\x25AF" && yabanci(L"\xD834\xDD1E") == L"\xD834\xDD1E");
  bak("one line on the screen", genis("a\nb\r\nc\td") == L"a b  c d" && genisMetin("a\nb") == L"a\nb");
  bak("an end on the screen", genis(std::string(5000, 'x')).size() == 1000 && genis(std::string(50, 'x'), 40).back() == L'\u2026' && genis("\xC3\xA7\xC3\xA7", 2) == L"\xE7\xE7");
  bak("a menu", menuYazi(L"a&b\tc") == L"a&&b c");
  // the words of our programs: an error is a line that begins so; in the log only what is certainly ours
  bak("an error line", hataSatiri("x ERROR: a\nERROR: b\r\nc") == "b" && hataSatiri("alice.jj ERROR: a").empty());
  bak("a line of ours in the output of the wallet", turkceCikti("send", "HATA: Gönderildi\r\n", 0).empty() && turkceCikti("send", "HATA: x\r\n", 998) == "HATA: x\r\n");
  bak("the log", kendiSozu("ERROR: cannot find alice.jj") == "cannot find (20)" && kendiSozu("node said: \"x\"") == "node (14)" && kendiSozu("a b") == "a b(3)");
  {
    std::string sec;
    const std::string iyi = "ERROR: the node asks for a network fee of 0.05 JJ, more than usual; add --fee 0.05 to accept it\r\n";
    bak("the fee question", ucretIstegi(iyi, sec) && sec == "0.05");
    bak("the fee question inside a line", !ucretIstegi("note: x " + iyi, sec));
    bak("one fee shown, another accepted", !ucretIstegi("ERROR: the node asks for a network fee of 0.05 JJ, x add --fee 5 y\r\n", sec) && !ucretIstegi("ERROR: the node asks for a network fee of 0.05 (JJ) JJ, x add --fee 0.05 y\r\n", sec));
  }
  { // the last check shows both warnings to their end
    Onay o;
    o.ucret = L"Ağ ücreti";
    for (int i = 0; i < 12; i++) o.uyari += L"DİKKAT: ağ ücreti alışılandan çok yüksek. ";
    onayBu = o;
    bak("warnings in full", onayKutu(o.uyari) >= yaziBoyu(o.uyari, L"Segoe UI", 16, 612) && onayEk() > 20);
    onayBu = Onay{};
  }
  bak("one line", tekSatir("a\r\nb\tc") == "a  b c");
  bak("a carriage return alone", satirlar(L"a\rb\nc\r\nd") == L"a\x25AF" L"b\r\nc\r\nd");
  {
    std::vector<std::string> y;
    bak("pattern", kalipTut("send 5 to x", "send * to *", y) && y.size() == 2 && y[0] == "5" && y[1] == "x" && !kalipTut("ab", "abc*", y) && !kalipTut("ab", "*abc", y) && !kalipTut("a", "a*a", y));
    std::string uzun(300000, 'a');
    const ULONGLONG t = GetTickCount64();
    const bool tuttu = kalipTut(uzun.c_str(), "*a*a*a*a*a*b", y);
    bak("a long line against many stars", !tuttu && GetTickCount64() - t < 1000);
    // the reason a node gives stands behind our words, never in their place
    // why a file with the 24 words is refused: each reason has its own sentence, which stands whole below the fields. As wallet_cli.rs says them
    {
      const char* const neden[] = {
          "line 7 of the file holds something that is neither a word of the list nor a number from 1 to 24. Take out titles, remarks and other signs (one may be invisible: type the line again), and look for a misspelled word",
          "the file holds fewer than 24 words. All 24 words of the wallet must be in it",
          "the file holds more than 24 words. Leave only the 24 words of one wallet in it; a title made of words of the list counts too",
          "some words in the file have a number before them and others do not. Write its number before each word (1 is the first word the wallet showed)",
          "the number 7 stands before two different words in the file. Leave only the 24 words of one wallet in it",
          "no word in the file has the number 7. Each of the numbers 1 to 24 needs its word",
          "no word stands behind the number 7 in the file. Each number stands before its word, and no other number is in the file",
          "several words stand on several lines, so the order of the words in the file is not plain. Write one word on each line, in the order in which the wallet showed them, or write its number before each word (1 is the first word the wallet showed)",
          "the 24 words in the file do not belong together: one word is wrong, two are swapped, or the order is another one. If they were copied from columns, the wallet's order may run down the columns or along the rows. Do not guess: look at the sheet the wallet showed",
          "the file is not plain text in UTF-8. A document of a word processor is not a text file: save the words as plain text",
      };
      Panel kucuk;
      kucuk.s = 0.98f; // 1280x800 at 150 %: the text is 18 high, its line 24
      bak("the name of a field stands above it on a small screen with a large scale too", etiketUst(kucuk, 300, 24) + 24 <= pw(kucuk, 322) && etiketUst(kucuk, 300, 16) == pw(kucuk, 300));
      std::set<std::string> ayri{hataTurkce("a sentence that is not known here")};
      std::string olmaz;
      HDC dc = GetDC(nullptr);
      {
        Gdiplus::Graphics g(dc);
        g.SetPageUnit(Gdiplus::UnitPixel);
        Gdiplus::FontFamily aile(L"Segoe UI");
        int n = 0;
        for (const char* s : neden) {
          n++;
          const std::string o = turkceCikti("restore", std::string("ERROR: ") + s + "\r\n", 1);
          for (const auto& e : {std::array<int, 3>{1920, 1080, 96}, {1920, 1080, 144}, {1920, 1080, 192}, {2560, 1440, 144}, {1366, 768, 96}, {1366, 768, 120}, {1366, 768, 144}, {1280, 800, 144}, {1280, 720, 96}}) {
            MONITORINFO mi{};
            mi.rcMonitor = RECT{0, 0, e[0], e[1]};
            mi.rcWork = RECT{0, 0, e[0], e[1] - 48 * e[2] / 96}; // without the taskbar
            denemeDpi = e[2];
            const float k = panelOlcek(mi, 720, 688);
            denemeDpi = 0;
            Gdiplus::Font f(&aile, (float)std::max((int)lroundf(15 * k), 12 * e[2] / 96), Gdiplus::FontStyleRegular, Gdiplus::UnitPixel); // pyazi
            Gdiplus::RectF y;
            g.MeasureString((D(L"Cüzdan kurulamadı. ") + gorunen(genis(o))).c_str(), -1, &f, Gdiplus::RectF(0, 0, 608 * k, 5000), &y);
            if (y.Height > KASA_SOZ * k) olmaz += " " + std::to_string(n) + ":" + std::to_string(e[0]) + "x" + std::to_string(e[1]) + "@" + std::to_string(e[2]) + "=" + std::to_string((int)(y.Height / k));
          }
          if (!ayri.insert(hataTurkce(s)).second || (strstr(s, " 7 ") || strstr(s, " 7.")) != (o.find('7') != std::string::npos) || o.find('{') != std::string::npos) olmaz += " " + std::to_string(n);
        }
      }
      ReleaseDC(nullptr, dc);
      bak(("a refused file with the 24 words: ten reasons, ten sentences" + olmaz).c_str(), olmaz.empty() && ayri.size() == 11);
      const std::string iyi = turkceCikti("restore", "Keystore ready: C:\\x\r\nYour JJ address (account 0): jj1x\r\nCompare it with your address if you know it: other words, or another order, make another wallet.\r\n", 0);
      bak("a restored wallet: the line about comparing comes after the address", iyi.find("jj1x\r\n" + std::string(D("Adresini biliyorsan bununla karşılaştır: başka kelimeler ya da başka bir sıra, başka bir cüzdan kurar."))) != std::string::npos);
    }
    bak("a node's sentence", hataTurkce("node rejected the message: \"wrong password\"") != hataTurkce("wrong password"));
    {
      const std::string dosya = hataTurkce("node rejected the file img/a.png: \"size\""), tek = hataTurkce("node rejected the file: \"size\"");
      bak("a file of a site is refused: which one, and why", dosya.find("img/a.png") != std::string::npos && dosya.find(D("dosya boş ya da çok büyük")) != std::string::npos && tek.find(D("dosya boş ya da çok büyük")) != std::string::npos);
      const std::string bir = turkceCikti("site-publish", "Your site is live (1 file, 3 KB). Address: http://a.jj/", 0), sayfa = turkceCikti("site-publish", "Your page is live. Address: http://a.jj/", 0);
      bak("a site of one file, and a page", bir.find(ingilizce ? "(1 file, 3 KB)" : "(1 dosya, 3 KB)") != std::string::npos && sayfa.rfind(ingilizce ? "Your page is online." : "Sayfan yayında.", 0) == 0 && bir.find("http://a.jj/") != std::string::npos);
    }
    bak("a node's words as a file name", !ilkDegerOlur("* is not bound to JJ*", "{1} bagli degil", "node rejected the message: \"all is well"));
  }
  bak("a line that is too short", bastanKes(L"ab", 5).empty() && bastanKes(L"abc", 2) == L"c");
  // folders
  for (const wchar_t* k : {L"\\\\host\\share\\node", L"\\\\?\\C:\\node", L"C:\\", L"C:\\a\\", L"\\\\.\\C:\\", L"//host/share", L"C:node", L"node", L"", L"C:\\a\\\\b", L"1:\\x"}) bak("a folder that is not here", !yerelKlasor(k));
  {
    wchar_t w[MAX_PATH] = L"";
    GetSystemWindowsDirectoryW(w, MAX_PATH);
    bak("a folder that is here", yerelKlasor(w) && !baglanti(w));
  }
  bak("a port", kapiNo("7951") == 7951 && kapiNo("65535") == 65535);
  for (const char* x : {"7951x", "", " 7951", "65536", "7951 ", "-1", "0x1F", "99999999999"}) bak("no port", kapiNo(x) == 0);
  { // the terms of a swap: both times are in them, or they are not shown
    const std::string kim = "jj1qqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqlnm62e", jj = "{\"units\":1,\"places\":8,\"coin\":\"JJ\"}", nim = "{\"units\":1,\"places\":5,\"coin\":\"NIM-test\"}";
    auto sart = [&](const std::string& ek) {
      TakasSart t;
      return sartOku("{\"step\":\"lock-jj\",\"terms\":\"" + std::string(64, 'a') + "\",\"with\":\"" + kim + "\",\"getAt\":\"a\",\"paysFrom\":\"b\",\"until\":5,\"fee\":" + jj + ",\"otherFeeEach\":null,\"give\":" + jj + ",\"get\":" + nim + ek + "}", t);
    };
    bak("a swap with both times", sart(",\"lockedForMs\":1,\"otherLockedForMs\":1"));
    bak("a swap without the time of the other side", !sart(",\"lockedForMs\":1"));
  }
  { // whatever holds a password is wiped on every way out
    std::string p = "secret-secret-secret-secret-secret";
    const char* yer = p.data();
    try {
      Silen s(p);
      throw 1;
    } catch (int) {
    }
    bool bos = p.empty();
    for (int i = 0; i < 30; i++) bos = bos && !yer[i];
    bak("a password after an error", bos);
  }
  { // a short one stands in the object itself, and a longer one was there before
    std::string p = "a word";
    std::wstring w = L"a word";
    p = "abc";
    { Silen pSil(p), p2Sil(p); }
    { Silen wSil(w); }
    const char* a = (const char*)&p;
    bool bos = p.empty() && w.empty();
    for (const std::string& kalan : {std::string(a, sizeof p), std::string((const char*)&w, sizeof w)}) bos = bos && kalan.find("wor") == std::string::npos && kalan.find("abc") == std::string::npos && kalan.find("rd") == std::string::npos && kalan.find('w') == std::string::npos;
    bak("a short password", bos);
  }
  // the network: no name is the real chain only with its first block
  {
    std::string ad;
    bool isaret = false;
    const bool dogru[] = {false, false, true};
    for (int a = -1; a <= 1; a++) {
      {
        std::lock_guard<std::mutex> k(agKilit);
        agAgi.clear();
        agAgiVar = agDenemeIsaret = true; // a mark that such a chain cannot have
      }
      agAsil = a;
      bak("a chain without a name", agAdiBu(ad, isaret) == dogru[a + 1] && cuzdanKasasi().empty() != dogru[a + 1]);
    }
    bak("a chain without a name is no test network, whatever its node says", simdikiKasa().belli && !simdikiKasa().deneme && !agDenemeMi() && agYazi(simdikiKasa()) == D(L"Ağ: ilk JJ ağı. Deneme ağı değil."));
    agAsil = -1;
    {
      std::lock_guard<std::mutex> k(agKilit);
      agAgi = "a-net";
    }
    bak("a network with a name is one if its node says so", simdikiKasa().deneme && agDenemeMi());
    {
      std::lock_guard<std::mutex> k(agKilit);
      agAgi = "../x";
    }
    bak("a name that is a path", cuzdanKasasi().empty());
    std::lock_guard<std::mutex> k(agKilit);
    agAgi.clear();
    agAgiVar = agDenemeIsaret = false;
  }
  // a key goes only to the node whose folder gave it
  {
    std::lock_guard<std::mutex> l(agListeKilit);
    agListe.clear();
  }
  bak("no folder, no key", kapiAnahtari(agKapi).empty());
  // our programs get an environment of their own, and it is the only place with this word
  {
    SetEnvironmentVariableW(L"JJ_INPUT", L"terminal");
    const std::vector<wchar_t> a = cevreYap(true), b = cevreYap(false);
    auto say = [](const std::vector<wchar_t>& c, const wchar_t* ne) {
      int n = 0;
      for (const wchar_t* p = c.data(); *p; p += wcslen(p) + 1) n += !wcsncmp(p, ne, wcslen(ne));
      return n;
    };
    bak("environment", say(a, L"JJ_INPUT=json") == 1 && say(a, L"JJ_INPUT=") == 1 && say(b, L"JJ_INPUT=") == 0);
    SetEnvironmentVariableW(L"JJ_INPUT", nullptr);
  }
  // what is put into a sentence is not searched for the place again: a file can be called {1}
  bak("a name with the mark of a place in it", yerKoy(L"a {1} b {1}", L"x{1}y") == L"a x{1}y b x{1}y" && yerKoy(L"{1}", L"") == L"");
  // money on its way is counted, and not while the user is only asked about the fee
  {
    const ParaYolda a(1);
    {
      const ParaYolda b(1), c(2);
      bak("two payments and a name that is handed over", paraYolda[1] == 2 && paraYolda[2] == 1);
    }
    bak("the first payment is still on its way when the second is done", surenIs() == 2 && paraYolda[1] == 1 && !paraYolda[2]);
    const ParaYolda d(4);
    bak("a message is no money, but closing asks about it", surenIs() == 2 && birakilan() == 10);
  }
  {
    const std::wstring once = denemeCuzdan, program = yol + L".cmd";
    if (FILE* p = _wfopen(program.c_str(), L"wb")) {
      fputs("@ping -n 2 127.0.0.1 >nul\r\n@echo ERROR: the node asks for a network fee of 0.05 JJ, to accept it add --fee 0.05\r\n@exit /b 1\r\n", p);
      fclose(p);
    }
    denemeCuzdan = program;
    std::atomic<bool> bitti{false}, yolda{false};
    std::thread bakan([&] {
      for (; !bitti; Sleep(5)) yolda = yolda || paraGidiyor();
    });
    int soruldu = 0, sorarken = 0;
    DWORD kod = 0;
    cuzdanUcretli("{\"kalan\":[\"send\"],\"sec\":{\"a\":\"b\"}}", kod, 1, [&](const std::wstring&) {
      soruldu++;
      sorarken = surenIs();
      return false;
    });
    bitti = true;
    bakan.join();
    bak("money is on its way while the wallet works, not while the fee is asked about", yolda && soruldu == 1 && sorarken == 0 && surenIs() == 0);
    denemeCuzdan = once;
    DeleteFileW(program.c_str());
  }
  { // a new message or mail: when it is said, and what a click opens
    denemeKay = 30000;
    if (sabit.empty()) {
      varsayilanYer();
      boyutHesapla();
      sabitCiz();
    }
    auto say = [](int m, int l) {
      yeniKutu[0] = m;
      yeniKutu[1] = l;
    };
    auto ileti = [](UINT m, WPARAM w, LPARAM l) {
      const bool once = std::exchange(denemeArkada, denemeArkada || m == WM_APP + 12); // in front the room itself says it (notices.h)
      anaIslem(nullptr, m, w, l);
      denemeArkada = once;
    };
    auto kapa = [] {
      if (sahne) DestroyWindow(sahne);
      if (ozPencere) DestroyWindow(ozPencere);
      if (tepsiPencere) DestroyWindow(tepsiPencere);
    };
    auto tikla = [&] { ileti(WM_APP + 7, 0, NIN_BALLOONUSERCLICK); };
    auto temiz = [] { // nothing is said, nothing waits
      haberSira.clear();
      haberVar = haberVerildi = false;
      haberBakis = 0;
      kutuDendi[0] = kutuDendi[1] = 0;
      kutuBorc = 0;
    };
    auto hedef = [] { return haberVar ? haberBu.oda : -1; };
    MSG m;
    auto gir = [&m](int r) {
      ozellikAc(r);
      for (const ULONGLONG son = GetTickCount64() + 20000; !(odaHazir && odaYaziBitti) && GetTickCount64() < son; Sleep(2))
        while (GetTickCount64() < son && PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) DispatchMessageW(&m);
      for (const ULONGLONG son = GetTickCount64() + 200; GetTickCount64() < son; Sleep(2)) // its list
        while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) DispatchMessageW(&m);
      return odaHazir && odaYaziBitti;
    };
    { // which envelopes are news
      auto koy = [](int n, std::initializer_list<uint64_t> l) {
        kutuVar[n].clear();
        for (uint64_t x : l) kutuVar[n][x] = 1;
      };
      koy(0, {1, 2});
      koy(1, {9});
      bak("news: not the first count", kutuArtan(true) == 0 && kutuArtan(false) == 0);
      koy(0, {1, 2, 3});
      bak("news: a message", kutuArtan(false) == 1 && kutuArtan(false) == 0);
      koy(1, {9, 8});
      bak("news: a mail", kutuArtan(false) == 2);
      koy(0, {});
      const bool bos = kutuArtan(false) == 0;
      koy(0, {1, 2, 3});
      bak("news: gone from the node and back again is no news", bos && kutuArtan(false) == 0);
      const HWND a0 = ana;
      ana = CreateWindowExW(0, L"STATIC", L"", 0, 0, 0, 0, 0, HWND_MESSAGE, nullptr, ornek, nullptr);
      kutuOkundu(0);
      MSG o{};
      bak("news: the box was read, and its notice is told to go", ana && PeekMessageW(&o, ana, WM_APP + 12, WM_APP + 12, PM_REMOVE) && o.wParam == 0 && o.lParam == 1);
      if (ana) DestroyWindow(ana);
      ana = a0;
      koy(0, {1, 2, 3, 4});
      const bool sus = kutuSuskun() && kutuArtan(false) == 0 && !kutuSuskun();
      koy(0, {1, 2, 3, 4, 5});
      bak("news: not what came while the box was read, but what comes after it", sus && kutuArtan(false) == 1);
      bak("news: the date of the computer was put right", tarihAtladi(400, 60000) && tarihAtladi(-3, 60000) && !tarihAtladi(1, 60000) && !tarihAtladi(3, 3 * 86400000ull) && !tarihAtladi(0, 1000));
      koy(0, {1, 2, 3, 4, 5, 6});
      const bool eskiyeni = kutuArtan(false, 2) == 0;
      kutuVar[0][7] = 2;
      bak("news: not what is older than the box on this computer", eskiyeni && kutuArtan(false, 2) == 1);
      for (int n = 0; n < 2; n++) {
        kutuVar[n].clear();
        kutuBilinen[n].clear();
        kutuSus[n] = false;
      }
    }
    say(3, 2);
    temiz();
    tepsiKoy();
    bak("the icon beside the clock is there", tepsiVar);
    const NOTIFYICONDATAW simge = tepsi;
    tepsi.cbSize = sizeof tepsi;
    tepsi.hWnd = GetDesktopWindow();
    tepsi.uID = 7;
    ileti(WM_APP + 12, 1, 0);
    bak("news of a message: a click opens the messages", hedef() == 1);
    bak("the notice belongs to the icon", haberSon.cbSize == sizeof tepsi && haberSon.hWnd == GetDesktopWindow() && haberSon.uID == 7);
    tepsi = simge;
    bak("the notice itself", haberSon.uFlags == NIF_INFO && haberSon.dwInfoFlags == NIIF_USER && haberSon.szInfoTitle == std::wstring(L"JJ") && haberSon.szInfo == std::wstring(kutuYazi(1)));
    {
      auto acik = [](bool kayip, long long donus) {
        TakasAcik t;
        t.kayip = kayip;
        t.donus = donus;
        return t;
      };
      const long long saat = 3600000, simdi = 500000 * saat;
      const std::wstring saatli = takasAcikHaberi(acik(true, simdi + 9 * saat), simdi), hemen = takasAcikHaberi(acik(true, 0), simdi);
      const HWND ana0 = ana;
      ana = nullptr;
      const std::wstring klasor0 = agKlasor;
      const int x0 = merkezX, y0 = merkezY;
      const float ol0 = ol, hedef0 = hedefOl;
      const bool denetim0 = denetim;
      denetim = false;
      auto basla = [&] { // as a start of the program: is it said
        temiz();
        ilkAcilis = false;
        ayarOku();
        ilkAcilisHaberi();
        return haberVar + (int)haberSira.size();
      };
      agKlasor = klasor0 + L"\\yok\\yok";
      const int yazilmaz = basla() + basla();
      agKlasor.clear();
      bak("without a folder of its own a trial knows no settings, and not those of the user", !klasor0.empty() && ayarYolu().empty() && basla() == 0);
      agKlasor = klasor0;
      DeleteFileW(ayarYolu().c_str());
      denemeHaberYok = true;
      tepsiKoy();
      const int bekler = basla();
      denemeHaberYok = false;
      haberBak(GetTickCount64());
      const bool verildi = haberVar && haberBu.oda == -1;
      const std::wstring ilkSoz = haberSon.szInfo;
      const int ikinci = basla();
      DeleteFileW(ayarYolu().c_str());
      bak("the first start says it once, also when the icon is taken later; and never what could not be written down", yazilmaz == 0 && bekler == 1 && verildi && ikinci == 0);
      denetim = denetim0;
      merkezX = x0;
      merkezY = y0;
      ol = ol0;
      hedefOl = hedef0;
      ana = ana0;
      std::vector<std::wstring> l{kutuYazi(1), kutuYazi(2), kutuYazi(3), isHaberYazi(0), isHaberYazi(1), isHaberYazi(2), isHaberYazi(3), D(L"Bir takas bitti."), D(L"Takas masası kapandı."), takasSoruHaberi(), takasAcikHaberi(acik(false, 0), simdi), hemen, saatli, ilkSoz};
      for (std::wstring y : l) {
        const std::wstring tam = y;
        for (wchar_t& c : y) c = (wchar_t)towlower(c);
        bool iyi = y.size() > 5 && y.size() < 90 && y.back() == L'.' && y.find(L"{1}") == std::wstring::npos;
        for (const wchar_t* k : {L". ", L";", L"!", L"tıkla", L" aç.", L"click", L"open the"}) iyi = iyi && y.find(k) == std::wstring::npos;
        iyi = iyi && (tam == saatli) == (y.find_first_of(L"0123456789") != std::wstring::npos); // no amount; only an hour
        bak(("one short sentence, and nothing to do: " + dar(tam)).c_str(), iyi);
      }
      bak("the first start: where the settings are", ilkSoz == (ingilizce ? L"The settings are in the icon beside the clock." : L"Ayarlar saatin yanındaki simgede."));
      { // an open swap while the desk is closed: which sentence, for which swap, and how often
        bak("money that has to be fetched now is said so, and so is an hour that has passed", hemen == D(L"Takas masası hemen açılmazsa paranı kaybedebilirsin.") && takasAcikHaberi(acik(true, simdi - saat), simdi) == hemen && saatli != hemen && takasAcikHaberi(acik(false, 0), simdi) != hemen);
        std::map<std::string, TakasDendi> d;
        std::vector<TakasAcik> l{acik(false, 0), acik(true, simdi + 9 * saat), acik(true, 0)};
        l[0].id = "a", l[1].id = "b", l[2].id = "c";
        std::string s;
        for (int dk = 0; dk <= 72 * 60; dk += 5)
          if (const int i = takasUyar(l, simdi + dk * 60000LL, dk * 60000LL, d); i >= 0) s += (s.empty() ? "" : " ") + l[i].id + std::to_string(dk);
        bak(("each swap is said on its own, the most urgent first, and again while money can be lost now: " + s).c_str(),
            s == "c0 b5 a10 c30 c60 c90 c120 c150 b365 b540 b570 b600 b630 b660 b690 c2130 c3570"); // c: every half hour for three hours; b: in its last three hours, then from its hour on for three more; then both once a day
        d.clear();
        l.assign(1, acik(true, simdi + 9 * saat));
        s.clear();
        for (int dk : {0, 5, 10, 365, 540}) { // at 5 the date is past the hour
          if (const int i = takasUyar(l, simdi + dk * 60000LL + (dk == 5 ? 9 * saat + 1 : 0), dk * 60000LL, d); i >= 0) s += " " + std::to_string(dk);
        }
        bak(("a date that lay ahead for a while silences no later warning:" + s).c_str(), s == " 0 5 10 365 540");
        d.clear();
        std::wstring ilk, sonra; // the date is days ahead at the first look
        if (takasUyar(l, simdi + 100 * saat, 0, d) == 0) ilk = takasAcikHaberi(l[0], simdi + 100 * saat);
        if (takasUyar(l, simdi, 300000, d) == 0) sonra = takasAcikHaberi(l[0], simdi);
        bak("a date that is days ahead at the first look: money is named, and then the hour", ilk == hemen && sonra == saatli);
        l[0] = acik(false, 0);
        l[0].id = "a";
        d.clear();
        takasUyar(l, simdi, 0, d);
        l[0].kayip = true;
        l[0].donus = simdi + 9 * saat;
        bak("money comes to be at stake later: said then", takasUyar(l, simdi, 300000, d) == 0 && takasUyar(l, simdi, 600000, d) < 0);
        l.assign(1, acik(false, 0));
        l[0].id = "a";
        d.clear();
        takasUyar(l, simdi, 0, d);
        const bool sus = takasUyar(l, simdi, 0, d) < 0 && d.size() == 1;
        l[0].id = "e";
        bak("one that is over is forgotten, and a new one is said", sus && takasUyar(l, simdi, 0, d) == 0 && d.size() == 1);
      }
      { // the taskbar is that of whoever uses this computer
        wchar_t ci[64]{};
        const DWORD n = GetEnvironmentVariableW(L"CI", ci, 64);
        auto kosar = [](const wchar_t* v) {
          SetEnvironmentVariableW(L"CI", v);
          return kosucu();
        };
        const bool ayirt = kosar(L"true") && !kosar(L"false") && !kosar(L"") && !kosar(L"true, and so on") && !kosar(nullptr);
        const int kay0 = denemeKay, once = gercekSimge;
        denemeKay = 0;
        denetim = false;
        NOTIFYICONDATAW yok{}; // one that is not there: should this go to Windows after all, nothing is seen
        yok.cbSize = sizeof yok;
        yok.hWnd = GetDesktopWindow();
        yok.uID = 4321;
        tepsiGonder(NIM_MODIFY, &yok);
        denemeKay = kay0;
        denetim = denetim0;
        SetEnvironmentVariableW(L"CI", n && n < 64 ? ci : nullptr);
        bak("nothing about the icon goes to Windows on a computer that is no runner", ayirt && gercekSimge == once);
      }
      temiz();
      ileti(WM_APP + 12, 1, 0);
    }
    ileti(WM_APP + 12, 1, 0);
    haberBak(GetTickCount64());
    bak("the same is not said again", haberSira.empty());
    kutuDendi[0] -= KUTU_ARA;
    haberBak(GetTickCount64());
    const bool borc = haberSira.size() == 1;
    haberSira.clear();
    kutuDendi[0] -= KUTU_ARA;
    haberBak(GetTickCount64());
    bak("but when ten minutes have passed, once", borc && haberSira.empty());
    ileti(WM_APP + 12, 1, 0);
    bak("and what comes later at once", haberSira.size() == 1);
    kutuDendi[0] -= KUTU_ARA;
    ileti(WM_APP + 12, 1, 0);
    bak("not twice in the queue", haberSira.size() == 1);
    haberSira.clear();
    kutuDendi[0] = GetTickCount64();
    ileti(WM_APP + 12, 1, 0);
    ileti(WM_APP + 12, 0, 1);
    haberBak(GetTickCount64() + KUTU_ARA);
    bak("read within that time: nothing more is said", !haberVar && haberSira.empty());
    haberSira.clear();
    kutuDendi[0] = GetTickCount64();
    ileti(WM_APP + 12, 1, 1);
    bak("or when it was read", hedef() == 1);
    // one after the other: a click belongs to the one that is on the screen
    ileti(WM_APP + 7, 0, NIN_BALLOONSHOW);
    ileti(WM_APP + 12, 2, 0);
    haberVer(-1, L"swap", L"x");
    bak("a second notice waits", hedef() == 1 && haberSira.size() == 2);
    ileti(WM_APP + 7, 0, NIN_BALLOONTIMEOUT);
    bak("the next one, when that is over", hedef() == 2 && haberSon.szInfo == std::wstring(kutuYazi(2)));
    ileti(WM_APP + 7, 0, NIN_BALLOONHIDE);
    bak("a late word about the one before it does not end it", hedef() == 2 && haberSira.size() == 1);
    haberBak(haberAn + 19000);
    const bool durdu = hedef() == 2;
    haberBak(haberAn + 21000);
    bak("not shown by Windows: it does not hold up the next", durdu && hedef() == -1 && haberVar && haberSira.empty());
    tikla();
    bak("a click on another notice opens the window of the icon", !ozPencere && tepsiPencere);
    kapa();
    temiz();
    ileti(WM_APP + 12, 1, 0);
    beklenen++;
    tikla();
    for (const ULONGLONG son = GetTickCount64() + 600; GetTickCount64() < son; Sleep(2))
      while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) DispatchMessageW(&m);
    const bool bekledi = !ozPencere && !sahne;
    beklenen--;
    for (const ULONGLONG son = GetTickCount64() + 15000; !ozPencere && GetTickCount64() < son; Sleep(2))
      while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) DispatchMessageW(&m);
    bak("a click while a job is waited for and no room is open: its room opens after that", bekledi && ozPencere && ozRenk == 1);
    kapa();
    temiz();
    auto don = [&](int ms, const std::function<bool()>& yeter) {
      for (const ULONGLONG son = GetTickCount64() + ms; !yeter() && GetTickCount64() < son; Sleep(2))
        while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) DispatchMessageW(&m);
    };
    haberVer(-1, L"desk", L"x", HB_TAKAS);
    beklenen++;
    tikla();
    don(600, [] { return false; });
    const bool masaYok = !takasPencere;
    beklenen--;
    for (const ULONGLONG son = GetTickCount64() + 5000; !takasPencere && GetTickCount64() < son; Sleep(2))
      while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) DispatchMessageW(&m);
    bak("the same with a notice of the swap desk", masaYok && takasPencere && !ozPencere);
    ShowWindow(takasPencere, SW_HIDE); // "Gizle, masa açık kalsın": a question comes only to a desk that is hidden
    temiz();
    haberVer(-1, L"question", L"x", HB_SORU);
    beklenen++;
    tikla();
    don(600, [] { return false; });
    const bool gizli = takasPencere && !IsWindowVisible(takasPencere);
    beklenen--;
    don(5000, [] { return IsWindowVisible(takasPencere) != 0; });
    bak("the same with a desk that is hidden", gizli && IsWindowVisible(takasPencere));
    temiz();
    haberVer(-1, L"question", L"x", HB_SORU);
    takasG = TG_ILANLAR;
    takasSoru.push_back(TakasSart{});
    beklenen++;
    tikla();
    bak("a desk that can be seen shows its question at once", takasG == TG_TAKASLAR);
    beklenen--;
    takasSoru.clear();
    if (takasPencere) DestroyWindow(takasPencere);
    takasKapat();
    temiz();
    haberVer(-1, L"desk", L"x", HB_TAKAS);
    ileti(WM_APP + 12, 1, 0);
    beklenen++;
    tikla();
    tikla();
    const bool ikisi = !takasPencere && !ozPencere;
    beklenen--;
    don(15000, [] { return takasPencere && ozPencere; });
    bak("two clicks while a job is waited for: the desk and the room both open after it", ikisi && takasPencere && ozPencere && ozRenk == 1);
    kapa();
    if (takasPencere) DestroyWindow(takasPencere);
    takasKapat();
    for (const bool once : {true, false}) { // a click while others wait, in both orders
      temiz();
      ileti(WM_APP + 12, once ? 1 : 2, 0);
      ileti(WM_APP + 12, once ? 2 : 1, 0);
      haberVer(-1, L"x", L"y");
      tikla();
      const bool bir = ozPencere && ozRenk == (once ? 1 : 2) && hedef() == (once ? 2 : 1) && haberSira.size() == 1;
      tikla();
      bak("a click while another notice waits: each opens its own room", bir && ozPencere && ozRenk == (once ? 2 : 1) && haberVar && hedef() == -1 && haberSira.empty());
      kapa();
    }
    temiz();
    // the swap desk: before the others, and gone when the desk is opened or the question is
    ileti(WM_APP + 12, 1, 0);
    ileti(WM_APP + 7, 0, NIN_BALLOONSHOW);
    ileti(WM_APP + 12, 2, 0);
    haberVer(-1, L"desk", L"x", HB_TAKAS);
    haberVer(-1, L"question", L"x", HB_SORU);
    bak("the swap desk comes before the other notices, in its own order", haberSira.size() == 3 && haberSira[0].kutu == HB_TAKAS && haberSira[1].kutu == HB_SORU && haberSira[2].kutu == HB_MAIL);
    haberBak(haberAn + 29000);
    const bool dur30 = haberBu.kutu == HB_MESAJ;
    haberBak(haberAn + 31000);
    bak("and is not held up for long by one whose end Windows does not say", dur30 && haberBu.kutu == HB_TAKAS);
    ileti(WM_APP + 7, 0, NIN_BALLOONSHOW);
    haberSira.erase(haberSira.begin());
    haberBak(haberAn + 299000);
    const bool dur300 = haberBu.kutu == HB_TAKAS;
    haberBak(haberAn + 301000);
    bak("the others wait five minutes for that", dur300 && haberBu.kutu == HB_MAIL);
    temiz();
    haberVer(-1, L"question", L"x", HB_SORU);
    haberVer(-1, L"desk", L"x", HB_TAKAS);
    takasSoru.assign(1, TakasSart{});
    const bool hazir0 = takasHazir;
    takasHazir = true; // a desk that has long been unlocked
    takasGeldi("{\"type\":\"state\",\"questions\":[],\"swaps\":[],\"ended\":[],\"offers\":[]}");
    takasHazir = hazir0;
    bak("the question is gone: its notice goes, the other stays", haberVar && haberBu.kutu == HB_TAKAS && haberSira.empty());
    haberVer(-1, L"question", L"x", HB_SORU);
    tikla();
    bak("a click on a notice of the swap desk opens it, and its notices go", takasPencere && !tepsiPencere && !haberVar && haberSira.empty());
    bak("a window of a trial has no button in the taskbar", takasPencere && (GetWindowLongPtrW(takasPencere, GWL_EXSTYLE) & (WS_EX_TOOLWINDOW | WS_EX_APPWINDOW)) == WS_EX_TOOLWINDOW);
    if (takasPencere) DestroyWindow(takasPencere);
    takasKapat();
    takasHazir = false;
    haberVer(-1, L"desk", L"x", HB_TAKAS);
    std::thread([] { haberVer(-1, L"desk", L"y", HB_TAKAS); }).join();
    takasGeldi("{\"type\":\"state\",\"questions\":[],\"swaps\":[],\"ended\":[],\"offers\":[]}");
    haberGeldi();
    bak("the desk is unlocked: what was said about a closed one goes, also what is still on its way", !haberVar && haberSira.empty());
    takasKapat();
    { // real questions
      auto soru = [](const char* takas) {
        const std::string jj = "{\"units\":1,\"places\":8,\"coin\":\"JJ\"}", nim = "{\"units\":1,\"places\":5,\"coin\":\"NIM-test\"}";
        return "{\"step\":\"lock-jj\",\"swap\":\"" + std::string(takas) + "\",\"terms\":\"" + std::string(64, 'a') + "\",\"with\":\"jj1qqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqlnm62e\",\"getAt\":\"a\",\"paysFrom\":\"b\",\"until\":5,\"fee\":" + jj +
               ",\"otherFeeEach\":null,\"give\":" + jj + ",\"get\":" + nim + ",\"lockedForMs\":1,\"otherLockedForMs\":1}";
      };
      auto hal = [](const std::string& sorular) { takasGeldi("{\"type\":\"state\",\"questions\":[" + sorular + "],\"swaps\":[],\"ended\":[],\"offers\":[]}"); };
      auto kac = [] { return (int)(haberVar && haberBu.kutu == HB_SORU) + (int)std::count_if(haberSira.begin(), haberSira.end(), [](const Haber& h) { return h.kutu == HB_SORU; }); };
      temiz();
      hal(soru("s1"));
      bak("a swap asks: its notice is one of a question", takasSoru.size() == 1 && kac() == 1 && haberVar);
      hal(soru("s1"));
      bak("asked still: said once", kac() == 1);
      hal("");
      bak("no longer asked: it goes", kac() == 0 && !haberVar);
      hal(soru("s1") + "," + soru("s2"));
      const bool iki = kac() == 1;
      hal(soru("s2"));
      bak("two swaps ask: one notice, not the same twice in a row; one of them is gone: it is left", iki && kac() == 1 && haberSira.empty());
      hal(soru("s2") + "," + soru("s3"));
      temiz();
      hal(soru("s3"));
      bak("its notice was clicked before: it is not said again", kac() == 0);
      hal("");
      hal(soru("s4"));
      const bool var4 = kac() == 1;
      takasBitti("");
      bak("the desk ends by itself: no question is left, and that is said", var4 && kac() == 0 && haberVar && haberBu.kutu == HB_TAKAS);
      takasKapat();
    }
    // the taskbar is gone for a while
    temiz();
    denemeHaberYok = true;
    haberVer(3, L"a", L"x");
    haberVer(-1, L"b", L"x");
    bak("Windows takes no notice: they wait", !haberVar && haberSira.size() == 2);
    denemeHaberYok = false;
    for (const ULONGLONG son = GetTickCount64() + 15000; !haberVar && GetTickCount64() < son; Sleep(20))
      while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) DispatchMessageW(&m);
    bak("and are tried again by themselves", hedef() == 3 && haberSira.size() == 1);
    tepsiKoy();
    const bool gorulmedi = haberVar && hedef() == 3 && haberSira.size() == 1; // nobody has seen it: the same one again
    haberTiklandi(NIN_BALLOONSHOW);
    tepsiKoy();
    bak("the icon was put there again: the next one at once, but not before the one that was out has been seen", gorulmedi && haberVar && hedef() == -1 && haberSira.empty());
    temiz();
    haberVer(-1, L"desk", L"x", HB_TAKAS);
    haberVer(3, L"a", L"x");
    *haberSon.szInfoTitle = 0;
    tepsiKoy();
    bak("and one of the swap desk is given again", haberVerildi && haberBu.kutu == HB_TAKAS && haberSon.szInfoTitle == std::wstring(L"desk") && haberSira.size() == 1);
    temiz();
    denemeHaberYok = true;
    tepsiKoy();
    haberVer(3, L"a", L"x");
    haberBak(GetTickCount64());
    const bool bekler = !tepsiVar && !haberVar && haberSira.size() == 1;
    denemeHaberYok = false;
    haberBak(GetTickCount64());
    bak("the icon could not be put there: tried again, and what waited is given", bekler && tepsiVar && hedef() == 3 && haberSira.empty());
    temiz();
    // taken back
    ileti(WM_APP + 12, 3, 0);
    bak("a message and a mail", hedef() == 1 && haberSon.szInfo == std::wstring(kutuYazi(3)));
    ileti(WM_APP + 12, 0, 1);
    bak("the message was read: the click goes to the mail", hedef() == 2);
    temiz();
    haberVer(-1, L"x", L"y");
    ileti(WM_APP + 12, 3, 0);
    ileti(WM_APP + 12, 0, 1);
    haberVerildi = false;
    haberIleri();
    bak("one that waits says what is left", hedef() == 2 && haberSon.szInfo == std::wstring(kutuYazi(2)));
    ileti(WM_APP + 12, 0, 2);
    bak("both were read, or another wallet: the notice is taken back", !haberVar && haberSon.uFlags == NIF_INFO && !*haberSon.szInfo && !*haberSon.szInfoTitle);
    ileti(WM_APP + 12, 3, 0);
    const bool once14 = haberVar;
    tepsiPenceresiAc(POINT{0, 0}, false);
    auto bas14 = [&] { SendMessageW(tepsiPencere, WM_COMMAND, KT_BAS + 14, 0); };
    if (tepsiPencere) bas14();
    bak("switched off in the window of the icon: it stays open, and the notice goes", once14 && tepsiPencere && !haberAcik && !haberVar);
    ileti(WM_APP + 12, 3, 0);
    bak("switched off: nothing", !haberVar && haberSira.empty() && !kutuBorc);
    if (tepsiPencere) bas14();
    bak("and on again", haberAcik);
    haberAcik = true;
    if (tepsiPencere) DestroyWindow(tepsiPencere);
    { // 1366x768 at 150 %: 352 units of a button at 0.94, letters of 18 px
      Gdiplus::Bitmap b(8, 8);
      Gdiplus::Graphics g(&b);
      Gdiplus::FontFamily aile(L"Segoe UI");
      Gdiplus::Font f(&aile, 18, Gdiplus::FontStyleRegular, Gdiplus::UnitPixel);
      bool sigar = true;
      for (const TepsiSatir& s : tepsiSatirlari())
        if (s.tur == 5 || s.tur == 6) {
          Gdiplus::RectF o;
          g.MeasureString(s.yazi.c_str(), -1, &f, Gdiplus::PointF(0, 0), &o);
          sigar &= o.Width < 276 * 0.94f;
        }
      bak("the names of the switches fit on a small screen", sigar);
    }
    {
      const std::string once = std::exchange(izleAdres, "jj1x"); // so that every row is there: that one, the desk, the log of the node, and the setup of a wallet or not
      const bool masa = takasAcikMasa.exchange(true);
      const std::wstring dugum = yol + L".node";
      CreateDirectoryW(dugum.c_str(), nullptr);
      if (FILE* p = _wfopen((dugum + L"\\dugum.txt").c_str(), L"wb")) fclose(p);
      std::vector<AgSecenek> liste{AgSecenek{agKapi, Ham(dugum), "", false, false, -1}};
      {
        std::lock_guard<std::mutex> l(agListeKilit);
        agListe.swap(liste);
      }
      std::vector<int> pencere, menu;
      std::map<int, std::wstring> yazi;
      bool ayni = true;
      for (const TepsiSatir& s : tepsiSatirlari()) {
        pencere.push_back(s.is);
        yazi[s.is] = s.yazi.substr(0, s.yazi.find(L'\t'));
      }
      const HMENU m2 = menuKur();
      for (int i = 0; i < GetMenuItemCount(m2); i++)
        if (const int is = (int)GetMenuItemID(m2, i); is > 0) {
          wchar_t t[200] = L"";
          GetMenuStringW(m2, i, t, 200, MF_BYPOSITION);
          menu.push_back(is);
          if (is < 20 && is != 13) ayni &= !wcsncmp(t, yazi[is].c_str(), yazi[is].size()) && !yazi[is].empty(); // the rooms and the language are named in another way there
        }
      DestroyMenu(m2);
      izleAdres = once;
      takasAcikMasa = masa;
      {
        std::lock_guard<std::mutex> l(agListeKilit);
        agListe.swap(liste);
      }
      DeleteFileW((dugum + L"\\dugum.txt").c_str());
      RemoveDirectoryW(dugum.c_str());
      auto tek = [](std::vector<int> l, std::initializer_list<int> olmali) {
        std::sort(l.begin(), l.end());
        return std::adjacent_find(l.begin(), l.end()) == l.end() && std::all_of(olmali.begin(), olmali.end(), [&](int i) { return std::binary_search(l.begin(), l.end(), i); });
      };
      bak("no two rows of the icon do each other's work", tek(pencere, {2, 3, 4, 5, 7, 8, 9, 10, 11, 12, 13, 14, 15, 20, 21, 22, 23, 24}));
      bak("nor of the menu, and a row does the same in both", ayni && tek(menu, {2, 3, 4, 5, 7, 8, 9, 10, 11, 12, 13, 14, 15, 20, 21, 22, 23}));
    }
    bak("the row that switches it off", [] {
      for (const TepsiSatir& s : tepsiSatirlari())
        if (s.is == 14) return s.yazi == D(L"Yeni mesaj ve maili bildir") && s.tur == 6;
      return false;
    }());
    std::thread([] { haberVer(3, L"x", L"y"); }).join();
    bak("from another thread it waits for this one", !haberVar && haberGelen.size() == 1);
    ileti(WM_APP + 14, 0, 0);
    bak("and is said then", hedef() == 3);
    temiz();
    // the click
    seciliHesap = 4;
    ileti(WM_APP + 12, 1, 0);
    tikla();
    bak("the room of the messages is open, with the first account", ozPencere && ozRenk == 1 && !tepsiPencere && !haberVar && alanOku(ozHesap) == "0" && !hesapNo());
    HWND oda = ozPencere;
    denemeHaberOnde = true;
    ileti(WM_APP + 12, 1, 1);
    bak("that room is in front: nothing is said", !haberVar);
    ileti(WM_APP + 12, 3, 0);
    bak("but the mail is", hedef() == 2);
    denemeHaberOnde = false;
    temiz();
    bak("the room of the messages", gir(1));
    oda = ozPencere;
    SetWindowTextW(ozAlan[1], L"taslak");
    ileti(WM_APP + 12, 1, 0);
    tikla();
    bak("its room is open behind another program: it stays, with what is written there", ozPencere == oda && alanOku(ozAlan[1]) == "taslak" && odaBaskaYazi().empty());
    { // the room is open and empty, with a list that was read before
      SetWindowTextW(ozAlan[1], L"");
      odaSekmeSec(0);
      odaListeSil();
      odaSatirlar.push_back(OdaSatir{});
      SetWindowTextW(ozCikti, L"");
      temiz();
      ileti(WM_APP + 12, 1, 0);
      tikla();
      bak("open and empty: the received ones, without the list from before", ozPencere == oda && odaSekme == 1 && odaSatirlar.empty() && alanOku(ozCikti) == dar(odaBosSoz()));
      SetWindowTextW(ozHesap, L"3");
      temiz();
      ileti(WM_APP + 12, 1, 0);
      tikla();
      bak("open and empty with another account: opened again with the first one", ozPencere && ozPencere != oda && ozRenk == 1 && alanOku(ozHesap) == "0" && !hesapNo());
      gir(1);
      oda = ozPencere;
      odaSekmeSec(0);
      SetWindowTextW(ozAlan[1], L"taslak");
    }
    SetWindowTextW(ozHesap, L"3");
    temiz();
    ileti(WM_APP + 12, 1, 0);
    tikla();
    bak("with another account it says where the new one is", ozPencere == oda && alanOku(ozAlan[1]) == "taslak" && alanOku(ozHesap) == "3" && odaBaskaYazi() == D(L"Yeni gelen, ana hesabının kutusunda (hesap 0).") && odaBaskaYeri.right);
    SetWindowTextW(ozHesap, L"0");
    bak("until that one is chosen", odaBaskaYazi().empty() && !odaBaskaYeri.right);
    SetWindowTextW(ozHesap, L"3");
    temiz();
    ileti(WM_APP + 12, 2, 0);
    odaIste++; // the way from room to room is closed
    tikla();
    odaIste--;
    bak("another room is kept, with another account: the room and the account are said", ozPencere == oda && odaBaskaYazi() == yerKoy(D(L"Yeni bir şey var: {1} odası."), OZELLIK[2].baslik) + L"\n" + D(L"Yeni gelen, ana hesabının kutusunda (hesap 0)."));
    SetWindowTextW(ozHesap, L"0");
    odaBaska = 0;
    auto kalir = [&] {
      temiz();
      ileti(WM_APP + 12, 2, 0);
      tikla();
      const bool k = ozPencere == oda && IsWindow(oda) && odaBaskaYazi() == yerKoy(D(L"Yeni bir şey var: {1} odası."), OZELLIK[2].baslik) && odaBaskaYeri.right;
      odaBaska = 0;
      return k;
    };
    denemeHiz = 6;
    auto varsin = [&] { // on the way to another room
      for (const ULONGLONG son = GetTickCount64() + 20000; (akisVar() || !odaHazir || !odaYaziBitti) && GetTickCount64() < son; Sleep(2))
        while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) DispatchMessageW(&m);
      return ozPencere && odaHazir && odaYaziBitti;
    };
    { // the notice of another room: the view goes there, and the text waits
      temiz();
      SetWindowTextW(ozHesap, L"4");
      ileti(WM_APP + 12, 2, 0);
      tikla();
      const bool yolda = akisVar();
      bak("another room with a text in it: its notice leads there, to the first account, and the text waits", yolda && varsin() && ozRenk == 2 && alanOku(ozHesap) == "0" && odaTaslak[1].var && odaBaskaYazi().empty());
      odaGec(1);
      bak("and stands there again", varsin() && ozRenk == 1 && alanOku(ozAlan[1]) == "taslak" && !odaTaslak[1].var && alanOku(ozHesap) == "4");
      SetWindowTextW(ozHesap, L"0");
      oda = ozPencere;
    }
    odaIste++; // from here on that way is closed
    bak("the way is closed, and a text is there: it stays, and says where the news is", kalir() && alanOku(ozAlan[1]) == "taslak");
    odaBaska = 1;
    haberAc(Haber{3, HB_SONUC});
    bak("two notices: both rooms are named", odaBaska == 9 && odaBaskaYazi().find(OZELLIK[0].baslik) != std::wstring::npos && odaBaskaYazi().find(OZELLIK[3].baslik) != std::wstring::npos);
    odaBaska = 0;
    // the rows of the icon
    auto satir = [&](int r) { menuYap(20 + r, POINT{}); };
    satir(1);
    bak("the row of the room that is open: it stays as it is", ozPencere == oda && alanOku(ozAlan[1]) == "taslak" && odaBaskaYazi().empty());
    satir(2);
    bak("the row of another room: the text is not lost without a word", ozPencere == oda && alanOku(ozAlan[1]) == "taslak" && odaBaskaYazi() == yerKoy(D(L"Buradan çıkarsan yazdıkların silinir. Yine de {1} odasına geçmek için onu bir daha seç."), OZELLIK[2].baslik));
    satir(3);
    bak("yet another one: asked again", ozPencere == oda && odaSecilen == 3);
    SetWindowTextW(ozAlan[1], L"taslak 2");
    SendMessageW(ozPencere, WM_COMMAND, MAKEWPARAM(O_ALAN + 1, EN_CHANGE), (LPARAM)ozAlan[1]); // a field of several lines says it only when it is typed in
    satir(3);
    bak("written on meanwhile: asked again", ozPencere == oda && odaSecilen == 3);
    satir(3);
    bak("chosen twice: it opens", ozPencere && ozRenk == 3 && odaSecilen < 0 && !yaziBekler());
    odaIste--;
    varsin();
    satir(0);
    bak("nothing written: it opens at once", varsin() && ozRenk == 0);
    const HWND ayni = ozPencere;
    satir(0);
    bak("its own row again, with nothing written: the same window stays", ozPencere == ayni && !odaSonuyor && !odaKapaniyor);
    bak("back in the messages", gir(1));
    oda = ozPencere;
    { // the question over the room
      const HWND soru = CreateWindowExW(WS_EX_TOOLWINDOW, L"STATIC", L"", WS_POPUP, denemeKay, 0, 10, 10, ozPencere, nullptr, ornek, nullptr);
      ShowWindow(soru, SW_SHOWNA);
      const bool acikken = odaUstu() == ozPencere;
      EnableWindow(ozPencere, FALSE);
      bak("a question over the room takes the keys, not the room below it", soru && acikken && odaUstu() == soru);
      EnableWindow(ozPencere, TRUE);
      DestroyWindow(soru);
    }
    SetWindowTextW(ozAlan[1], L"");
    SetWindowTextW(ozParola, L"abc");
    odaIste++;
    bak("or a password", kalir());
    odaIste--;
    SetWindowTextW(ozParola, L"");
    beklenen++;
    bak("or a job", kalir());
    beklenen--;
    EnableWindow(ozPencere, FALSE);
    bak("or a question", kalir());
    EnableWindow(ozPencere, TRUE);
    denemeArkada = true;
    odaBitti(odaNo, "msg-send", "x", 1, simdikiKasa());
    bak("or a result that nobody has seen", kalir() && odaDurumYazi == L"x");
    ileti(WM_APP + 3, 0, 0); // any other way into a room
    bak("another way into another room: the result waits", ozPencere && ozRenk == 0 && odaKalan.size() == 1 && odaKalan[0].oda == 1 && odaKalan[0].yazi == L"x");
    denemeArkada = false;
    odaKalan.clear();
    bak("an empty room", gir(1));
    temiz();
    ileti(WM_APP + 12, 2, 0);
    tikla();
    bak("is replaced", varsin() && ozRenk == 2);
    denemeHiz = 1;
    say(0, 1);
    temiz();
    ileti(WM_APP + 12, 1, 0);
    bak("read meanwhile: nothing is said", !haberVar);
    kapa();
    say(0, 0);
    // work that ends while nobody looks at its room
    ozellikAc(0);
    odaBitti(odaNo - 1, "send", "v", 1, simdikiKasa());
    bak("work ends while a room is being entered: no notice yet", !haberVar && odaKalan.size() == 1);
    for (const ULONGLONG son = GetTickCount64() + 20000; !(odaHazir && odaYaziBitti && odaKalan.empty()) && GetTickCount64() < son; Sleep(2))
      while (GetTickCount64() < son && PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) DispatchMessageW(&m);
    bak("that room says it when it is there", !haberVar && odaKalan.empty() && odaDurumYazi.rfind(L"v", 0) == 0);
    kapa();
    temiz();
    ozellikAc(3);
    odaBitti(odaNo - 1, "send", "v2", 1, simdikiKasa());
    kapa();
    bak("the room is left before it could say it: a notice, for the room of that work", hedef() == 0 && odaKalan.size() == 1 && odaKalan[0].oda == 0 && !odaKalan[0].buraya);
    odaKalan.clear();
    temiz();
    bak("the wallet again", gir(0));
    odaBitti(odaNo, "msg-send", "x", 1, simdikiKasa());
    bak("work ends in the room in front: no notice", odaHazir && !haberVar);
    denemeArkada = true;
    odaBitti(odaNo, "history", "x", 0, simdikiKasa());
    bak("a list that was read behind: no notice", !haberVar);
    odaBitti(odaNo, "send", "HATA: 5 JJ ayse", 1, simdikiKasa());
    bak("work ends behind another program: a notice, for that room", hedef() == 0);
    bak("which says no more than where", haberSon.szInfoTitle == std::wstring(L"JJ") && haberSon.szInfo == isHaberYazi(0));
    SendMessageW(ozPencere, WM_ACTIVATE, WA_ACTIVE, 0);
    bak("and is taken back when the room is looked at", !haberVar);
    odaBitti(odaNo - 1, "mail-send", "y", 1, simdikiKasa());
    bak("work of a room that was left: the room that is open says it, above what nobody has seen", hedef() == 0 && odaDurumYazi == L"y\nHATA: 5 JJ ayse\nx");
    odaBitti(odaNo, "history", "x", 0, simdikiKasa());
    bak("a list that was read does not wipe a result that came meanwhile", odaDurumYazi.rfind(L"y\nHATA: 5 JJ ayse\nx", 0) == 0);
    odaDurumYazi += L"\na warning of the list";
    odaBitti(odaNo, "send", "z", 1, simdikiKasa());
    bak("nor does a warning below it", odaDurumYazi == L"z\ny\nHATA: 5 JJ ayse\nx\na warning of the list");
    odaDurumSil();
    bak("which stays with it", odaDurumYazi.rfind(L"z\ny", 0) == 0);
    odaDurum(L"...");
    odaBitti(odaNo, "send", "son", 1, simdikiKasa());
    bak("a button was pressed since: only the new result", odaDurumYazi == L"son");
    temiz();
    denemeArkada = false;
    kapa();
    odaBitti(odaNo - 1, "mail-send", "z", 1, simdikiKasa());
    bak("no room is open: the room of that work is named", hedef() == 2 && odaKalan.size() == 1);
    bak("another room", gir(1));
    bak("does not use it up, and says where it is", odaKalan.size() == 1 && odaDurumYazi == yerKoy(D(L"Cüzdandan haber var: {1} odası."), OZELLIK[2].baslik));
    tikla();
    for (const ULONGLONG son = GetTickCount64() + 20000; !odaKalan.empty() && GetTickCount64() < son; Sleep(2))
      while (GetTickCount64() < son && PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) DispatchMessageW(&m);
    bak("a click opens it, and there it stands", ozPencere && ozRenk == 2 && odaDurumYazi == L"z");
    // a notice lies over the lowest rows of the icon's window: it goes when that one opens
    {
      kapa();
      temiz();
      odaKalan.clear();
      odaDurumYazi.clear();
      haberCekilen = 0;
      auto satir = [](int is) { // what stands on the right of a row of the window
        wchar_t y[120] = L"";
        GetWindowTextW(GetDlgItem(tepsiPencere, KT_BAS + is), y, 120);
        const wchar_t* const t = wcschr(y, L'\t');
        return std::wstring(t ? t + 1 : L"");
      };
      auto menude = [](int is) {
        wchar_t y[200] = L"";
        const HMENU m2 = menuKur();
        GetMenuStringW(m2, is, y, 200, MF_BYCOMMAND);
        DestroyMenu(m2);
        const wchar_t* const t = wcsstr(y, L" \u00B7 ");
        return std::wstring(t ? t + 3 : L"");
      };
      auto ac = [] { tepsiPenceresiAc(POINT{0, 0}, false); };
      auto kapat_ = [] {
        if (tepsiPencere) DestroyWindow(tepsiPencere);
      };
      auto menuDene = [&](const char* ne, auto is) { // a real menu needs the main window, which is not there yet; and it opens only where nobody sits
        if (!kosucu()) return (void)fprintf(f, "ok: not tried, no menu is opened where somebody sits: %s\n", ne);
        const HWND ana0 = ana;
        ana = CreateWindowExW(WS_EX_TOOLWINDOW, L"STATIC", L"", WS_POPUP, 30000, 0, 9, 9, nullptr, nullptr, ornek, nullptr);
        bak(ne, is());
        DestroyWindow(ana);
        ana = ana0;
      };
      auto goster = [&] { ileti(WM_APP + 7, 0, NIN_BALLOONSHOW); };
      auto geriAlindi = [] { return haberSon.uFlags == NIF_INFO && !*haberSon.szInfo && !*haberSon.szInfoTitle; };
      const std::wstring var = D(L"haber var");
      const int kutu0 = yeniKutu[0].exchange(0), kutu1 = yeniKutu[1].exchange(0);
      wcscpy_s(haberSon.szInfo, L"-");
      ac();
      bak("the window of the icon opens and no notice of ours is out: Windows is told nothing", tepsiPencere && haberSon.szInfo == std::wstring(L"-") && satir(20).empty() && satir(22).empty() && menude(22).empty());
      kapat_();
      odaBitti(odaNo - 1, "mail-send", "z", 1, simdikiKasa());
      const bool vardi = hedef() == 2 && !geriAlindi();
      goster();
      ac();
      bak("a notice is out when it opens: it is taken back", vardi && !haberVar && haberSira.empty() && geriAlindi());
      bak("and the row of its room says that there is news, in the menu too", satir(22) == var && menude(22) == var && satir(20).empty() && satir(21).empty() && satir(23).empty());
      haberVer(-1, L"x", L"y");
      haberBak(GetTickCount64() + 60000);
      bak("one that comes while it is open waits", !haberVar && haberSira.size() == 1);
      kapat_();
      const bool hemen = haberVar || haberSira.size() != 1; // what was just chosen may take it back
      haberBak(GetTickCount64());
      bak("until it is closed, and not at once. The one that was taken back does not come again", !hemen && haberVar && hedef() == -1 && haberSira.empty() && haberDuruyor(HB_SONUC, 2));
      temiz();
      bak("its room says it nevertheless", gir(2) && odaKalan.empty() && odaDurumYazi.rfind(L"z", 0) == 0 && !odaHaberi(2) && !haberDuruyor(HB_SONUC, 2));
      kapa();
      odaBitti(odaNo - 1, "mail-send", "z", 1, simdikiKasa());
      ac();
      kapat_();
      bak("and so it is when the program closes", odaKalanAl() == L"z" && !odaHaberi(2));
      temiz();
      yeniKutu[0] = 3;
      ileti(WM_APP + 12, 1, 0);
      const bool mesaj = hedef() == 1;
      goster();
      const ULONGLONG dendi = kutuDendi[0];
      ac();
      bak("one about a message goes too: its row has the count", mesaj && !haberVar && geriAlindi() && satir(21) == L"3" + std::wstring(D(L" yeni")) && menude(21) == satir(21));
      bak("it was not read by that", dendi && kutuDendi[0] == dendi);
      kapat_();
      yeniKutu[0] = kutu0;
      yeniKutu[1] = kutu1;
      temiz();
      haberVer(-1, L"question", L"x", HB_SORU);
      ac();
      const bool soru = !haberVar && haberSira.size() == 1;
      kapat_();
      haberBak(GetTickCount64());
      bak("a question of the swap desk is given again when it is closed", soru && haberVar && haberBu.kutu == HB_SORU && haberSira.empty());
      ac();
      haberGeri(HB_SORU);
      kapat_();
      haberBak(GetTickCount64());
      bak("but not if it was answered meanwhile", !haberVar && haberSira.empty() && !haberDurur);
      temiz();
      haberVer(-1, L"question", L"x", HB_SORU);
      haberBak(haberAn + 21000); // a program fills the screen: Windows never shows it
      const bool gorulmedi = haberVar && !haberVerildi;
      ac();
      const bool durur = !haberVar && haberSira.size() == 1;
      kapat_();
      haberBak(GetTickCount64());
      bak("a question that was never shown is given again too", gorulmedi && durur && haberVar && haberVerildi && haberBu.kutu == HB_SORU);
      goster();
      ileti(WM_APP + 7, 0, NIN_BALLOONTIMEOUT);
      wcscpy_s(haberSon.szInfo, L"-");
      ac();
      const bool tiklanir = haberVar && !haberVerildi && haberSira.empty() && !geriAlindi();
      kapat_();
      haberBak(GetTickCount64());
      bak("one that was seen and has left the screen can still be clicked, and is not said again", tiklanir && haberVar && !haberVerildi && !geriAlindi() && haberGeri(HB_SORU));
      temiz();
      haberVer(-1, L"question", L"x", HB_SORU);
      goster();
      ileti(WM_APP + 7, 0, NIN_BALLOONTIMEOUT);
      denemeVar = true; // Windows has said so, and it is there all the same
      ac();
      denemeVar = false;
      const bool cekildi2 = !haberVar && geriAlindi() && haberSira.size() == 1;
      kapat_();
      haberBak(GetTickCount64());
      bak("but if one stands there it is taken back and given again", cekildi2 && haberVar && haberBu.kutu == HB_SORU);
      // where the settings are, said once in the life of a wallet
      temiz();
      haberVer(-1, L"JJ", L"first");
      goster();
      acikBasla(nullptr, true);
      const bool ilkDurur = !haberVar && geriAlindi() && haberSira.size() == 1;
      acikBitti(nullptr);
      haberBak(GetTickCount64());
      const bool ilkYine = haberVar && haberBu.yazi == L"first";
      ac();
      const bool ilkGitti = !haberVar && haberSira.empty();
      kapat_();
      haberVer(-1, L"JJ", L"first");
      acikBasla(nullptr, true);
      acikBitti(nullptr);
      const bool ilkSirada = haberSira.size() == 1;
      acikBasla(nullptr);
      acikBitti(nullptr);
      bak("the notice of the first start comes again after the menu on the picture, and not once the icon was found", ilkDurur && ilkYine && ilkGitti && ilkSirada && haberSira.empty() && !haberVar);
      // a message that came while it was open is said where it belongs when it is closed
      {
        auto gelir = [&] {
          temiz();
          kartSil(15, true);
          yeniKutu[0] = 1;
          ac();
          ileti(WM_APP + 12, 1, 0);
          const bool bekler = !haberVar && haberSira.size() == 1 && kartSira.empty();
          kapat_();
          haberBak(GetTickCount64());
          return bekler;
        };
        const bool g3 = gir(3), b3 = gelir();
        bak("a message that waited, and another room is in front: a card there, and no notice", g3 && b3 && !haberVar && haberSira.empty() && kartSira.size() == 1 && kartSira[0].renk == 1);
        denemeArkada = true;
        const bool b4 = gelir();
        denemeArkada = false;
        bak("another program is in front: the notice", b4 && haberVar && haberBu.kutu == HB_MESAJ && kartSira.empty());
        kapa();
        const bool g1 = gir(1), b1 = gelir();
        bak("its own room is in front: nothing more", g1 && b1 && !haberVar && haberSira.empty() && kartSira.empty());
        kapa();
        const bool b0 = gelir();
        bak("no room is there: the notice", b0 && haberVar && haberBu.kutu == HB_MESAJ);
        // the row, for what is not in a room that was left
        gir(3);
        temiz();
        haberVer(3, L"JJ", L"x", HB_SONUC);
        ac();
        const bool sonuc3 = !haberVar && haberSira.empty();
        kapat_();
        denemeArkada = true;
        odaDurumYazi = L"z";
        odaGorulmedi = true;
        ac();
        const bool arkada = satir(23) == var && menude(23) == var && satir(20).empty();
        kapat_();
        odaGorulmedi = false;
        odaDurumYazi.clear();
        denemeArkada = false;
        kapa();
        {
          std::lock_guard<std::mutex> k(isimKilit);
          isimSonuc = "HATA: x";
        }
        ac();
        const bool isim = satir(23) == var && menude(23) == var && satir(20).empty();
        kapat_();
        {
          std::lock_guard<std::mutex> k(isimKilit);
          isimSonuc.clear();
        }
        ac();
        bak("the row says news of a room behind another program, and of a name that was bought", sonuc3 && arkada && isim && satir(23).empty());
        kapat_();
        kartSil(15, true);
        yeniKutu[0] = kutu0;
        temiz();
      }
      // Windows says yes, and the notice stays all the same
      {
        auto kondu = [](ULONGLONG ms) { // the icon was put there anew so long after that
          wcscpy_s(tepsi.szTip, L"x");
          haberKaldir(haberCekAn + ms);
          return !wcscmp(tepsi.szTip, L"JJ");
        };
        denemeVar = true;
        haberVer(3, L"x", L"y");
        goster();
        const bool vardi2 = haberVar;
        ac();
        const bool once = kondu(200), bir = kondu(320), iki = kondu(200) || kondu(320) || kondu(640) || kondu(2000);
        bak("it still stands there: it goes with its icon, once", vardi2 && !once && bir && !iki && !haberVar);
        kapat_();
        denemeVar = false;
        haberVer(3, L"x", L"y");
        goster();
        ac();
        const bool yok = kondu(320) || kondu(600);
        denemeVar = true; // it came up only after it was taken back
        const bool gec2 = kondu(700);
        kapat_();
        denemeVar = false;
        haberVer(3, L"x", L"y");
        goster();
        ac();
        const bool hic = kondu(320) || kondu(3100);
        denemeVar = true; // that is another one
        bak("the icon stays if the notice has gone, but not if it comes up late", !yok && gec2 && !hic && !kondu(3200) && !kondu(400));
        kapat_();
        haberVer(3, L"x", L"y");
        goster();
        ac();
        kapat_();
        haberVer(3, L"x", L"y");
        bak("and when it is closed again: that would take the next one", haberVar && !kondu(1020) && (goster(), !kondu(1020)) && !haberBakis);
        temiz();
        ac();
        bak("and when none of ours was out as it opened", !kondu(400) && !kondu(2000));
        kapat_();
        haberVer(3, L"x", L"y");
        goster();
        ac();
        for (const ULONGLONG son = GetTickCount64() + 5000; haberBakis == 1 && GetTickCount64() < son; Sleep(2))
          while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) DispatchMessageW(&m);
        bak("its own timer looks", haberBakis == 2 && tepsiPencere && tepsiVar);
        kapat_();
        temiz();
        // it was read while nothing was open, and it stays
        auto okundu2 = [&] {
          haberVer(3, L"x", L"y", HB_SONUC);
          goster();
          haberGeri(HB_SONUC, 3);
        };
        okundu2();
        const bool erken3 = kondu(400), gider = kondu(1020);
        ac();
        const bool birKez = !kondu(1400) && !kondu(2000);
        kapat_();
        bak("one that was read and stands there all the same: it goes with its icon although nothing opens, once", !erken3 && gider && birKez);
        temiz();
        okundu2();
        for (const ULONGLONG son = GetTickCount64() + 5000; haberBakis == 1 && GetTickCount64() < son; Sleep(2))
          while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) DispatchMessageW(&m);
        bak("a timer looks for that one too", haberBakis == 2 && tepsiVar); // nobody opens anything
        auto biter = [&] {
          const UINT_PTR no = haberSaat;
          for (const ULONGLONG son = GetTickCount64() + 5000; haberSaat && GetTickCount64() < son; Sleep(2))
            while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) DispatchMessageW(&m);
          return no && !haberSaat && !haberBakis && !KillTimer(nullptr, no); // Windows does not know it any more
        };
        wcscpy_s(tepsi.szTip, L"x");
        bak("and ends: the icon is not put there a second time", biter() && !wcscmp(tepsi.szTip, L"x") && tepsiVar);
        denemeVar = false;
        okundu2();
        const bool basladi2 = haberSaat && haberBakis == 1;
        haberCekAn -= 3500; // it was held up for so long
        bak("it ends as well when nothing stands there", basladi2 && biter());
        denemeVar = true;
        temiz();
        okundu2();
        const bool ilkBakis = kondu(3500);
        temiz();
        bak("the first look comes late: it looks all the same", ilkBakis);
        temiz();
        okundu2();
        ac();
        const bool cabuk = kondu(320);
        kapat_();
        temiz();
        haberVer(3, L"x", L"y", HB_SONUC);
        goster();
        ac();
        kapat_(); // before anybody looked
        const bool kapali = !kondu(400) && kondu(1020);
        bak("the window opens or closes before anybody has looked: looked for all the same", cabuk && kapali);
        temiz();
        okundu2();
        haberVer(2, L"x", L"next");
        const bool dokunmaz = haberVar && !kondu(1020) && !kondu(2000);
        goster();
        bak("another one was given since, and comes up: what stands there is that one", dokunmaz && haberVar && !haberBakis && !geriAlindi() && !kondu(2000));
        temiz();
        okundu2();
        haberVer(2, L"x", L"next");
        ac();
        const bool acikken = kondu(2000);
        kapat_();
        temiz();
        okundu2();
        haberVer(2, L"x", L"next");
        haberBak(haberAn + 20000);
        const bool simgeyle = kondu(20000) && haberVar && haberVerildi && haberBu.yazi == L"next" && haberSon.szInfo == std::wstring(L"next");
        temiz();
        okundu2();
        haberVer(-1, L"x", L"asked", HB_SORU);
        haberBak(haberAn + 20000);
        const bool soru = kondu(20000) && haberVar && haberVerildi && haberBu.kutu == HB_SORU && haberSon.szInfo == std::wstring(L"asked") && haberSira.empty();
        goster();
        bak("another one was given and does not come up: the one before it is still looked for, and the icon takes the new one along", acikken && simgeyle && soru && haberVar && !haberBakis);
        temiz();
        haberVer(2, L"x", L"next");
        haberBak(haberAn + 20000);
        const bool bekler = haberVar && !haberVerildi;
        wcscpy_s(haberSon.szInfo, L"-");
        tepsiKoy(); // the taskbar is there anew
        const bool yineVer = haberVerildi && haberSon.szInfo == std::wstring(L"next");
        goster();
        wcscpy_s(haberSon.szInfo, L"-");
        tepsiKoy();
        bak("one that nobody has seen is given to a new icon again, one that was seen is not", bekler && yineVer && haberSon.szInfo == std::wstring(L"-"));
        temiz();
        {
          const RECT ekran{0, 0, 1024, 768}, sol{-1920, -200, 0, 880};
          auto at = [](long x, long y) { return RECT{x, y, x + 396, y + 150}; };
          bak("so much of a notice has to lie on its screen", gorunurMu(at(628, 570), ekran) && !gorunurMu(at(1024, 570), ekran) && !gorunurMu(at(628, 768), ekran) && !gorunurMu(at(1024 - 49, 570), ekran) && gorunurMu(at(1024 - 50, 570), ekran) &&
                                                                !gorunurMu(at(628, 768 - 49), ekran) && gorunurMu(at(628, 768 - 50), ekran) && gorunurMu(at(-396, -200), sol) && gorunurMu(at(-50, 0), sol) && !gorunurMu(at(-49, 0), sol) && !gorunurMu(at(10, 0), sol));
        }
        // it left the screen long ago, and is read now
        for (const UINT son : {NIN_BALLOONTIMEOUT, NIN_BALLOONHIDE})
          for (const bool acildi : {false, true}) {
            denemeVar = false;
            haberVer(3, L"x", L"y", HB_SONUC);
            goster();
            ileti(WM_APP + 7, 0, son);
            if (acildi) ac();
            else haberGeri(HB_SONUC, 3);
            denemeVar = true; // of another program
            bak(acildi ? "the window opens when it had left the screen: the same" : "read when it had left the screen: taken out of the list, and the icon stays whatever comes up then", geriAlindi() && !haberVar && !haberBakis && !kondu(1020));
            kapat_();
            temiz();
          }
        // two that Windows holds back: the first comes up and is taken for the second, which comes up when it was read
        denemeVar = false;
        haberVer(3, L"x", L"first", HB_SONUC);
        haberGeri(HB_SONUC, 3);
        haberVer(3, L"x", L"second", HB_SONUC);
        goster();
        haberGeri(HB_SONUC, 3);
        const bool sessiz = !kondu(1020) && !kondu(3100);
        wcscpy_s(haberSon.szInfo, L"-");
        denemeVar = true;
        goster();
        bak("two that were held back: the second is taken back too when it comes up", sessiz && geriAlindi() && kondu(1020));
        temiz();
        // it is read before Windows has shown it, and comes up much later
        for (const bool acildi : {false, true}) {
          denemeVar = false;
          haberVer(3, L"x", L"y", HB_SONUC);
          if (acildi) {
            ac();
            kapat_();
          } else haberGeri(HB_SONUC, 3);
          const bool hicbiri = geriAlindi() && !kondu(1020) && !kondu(3100) && !haberBakis;
          wcscpy_s(haberSon.szInfo, L"-");
          denemeVar = true;
          goster();
          const bool yine2 = geriAlindi() && kondu(1020);
          wcscpy_s(haberSon.szInfo, L"-");
          goster();
          bak(acildi ? "closed before Windows had shown it, and it comes up late: taken back again and looked for, each time" : "read before Windows had shown it, and it comes up late: taken back again and looked for, each time", hicbiri && yine2 && geriAlindi() && haberBakis == 1);
          temiz();
        }
        // Windows has not shown it yet
        haberVer(3, L"x", L"y");
        ac();
        const bool erken = !haberVar && !geriAlindi() && !kondu(400);
        goster();
        const bool simdi2 = geriAlindi() && kondu(320);
        wcscpy_s(haberSon.szInfo, L"-");
        goster(); // another one that was held back
        bak("it is not on the screen yet: taken back when Windows has shown it, each time, and looked for from then on", erken && simdi2 && geriAlindi());
        kapat_();
        haberVer(3, L"x", L"y");
        ac();
        const bool erken2 = !geriAlindi();
        kapat_();
        const bool kapandi2 = geriAlindi() && !haberVar;
        haberVer(3, L"x", L"y");
        goster();
        bak("closed before that: taken back with the closing, and the next one stays", erken2 && kapandi2 && haberVar && !geriAlindi() && !kondu(1020));
        temiz();
        haberVer(3, L"x", L"y");
        goster();
        ac();
        denemeVar = denemeHaberYok = true;
        kondu(320);
        const bool simgesiz = !tepsiVar && haberSira.empty();
        kapat_();
        denemeVar = denemeHaberYok = false;
        haberBak(GetTickCount64());
        bak("the icon that Windows did not take back then is put there with the next look", simgesiz && tepsiVar);
        temiz();
        denemeVar = haberSimge = false;
      }
      menuDene("the menu of the icon takes it back as well", [&] {
        haberVer(3, L"x", L"y");
        goster();
        static bool cekildi;
        cekildi = false;
        const UINT_PTR s = SetTimer(nullptr, 0, 100, [](HWND, UINT, UINT_PTR no, DWORD) {
          cekildi = !haberVar && haberDurur == 1;
          KillTimer(nullptr, no);
          EndMenu();
        });
        menuAc(true);
        KillTimer(nullptr, s);
        return cekildi && !haberDurur;
      });
      // it is open, and the keyboard is with a notice of Windows: nothing that is pressed comes to us
      {
        static AcikGirdi g;
        g = AcikGirdi{};
        const HWND onlar = (HWND)16, oteki = (HWND)32;
        const HWND acikti = (HWND)48;
        denemeAcik = &g;
        auto kapandi = [&] { // the wish to close it goes the way it always goes
          MSG k;
          bool y = false;
          for (const HWND h = tepsiPencere; h && PeekMessageW(&k, h, WM_CLOSE, WM_CLOSE, PM_REMOVE);) {
            y = true;
            DispatchMessageW(&k);
            if (!tepsiPencere) break;
          }
          return y && !tepsiPencere;
        };
        auto bizim = [&] { g = AcikGirdi{}; g.onde = acikti; };
        auto onlarin = [&] { g = AcikGirdi{}; g.onde = onlar; g.bizde = false; g.bildirim = true; };
        auto yeniden = [&](bool sonra) { // sonra: the time of a double click is over
          kapat_();
          ac();
          if (sonra) tepsiAcildi = GetTickCount() - 60000;
        };
        bizim();
        yeniden(true);
        const bool saat = acikSaat != 0;
        g.esc = true;
        const bool e1 = acikBak();
        g.esc = false;
        acikBak();
        g.fare = true;
        bak("the keyboard is with us: Esc and the mouse are left to Windows", saat && !e1 && !acikBak() && tepsiPencere);
        onlarin();
        yeniden(true);
        const bool e2 = acikBak();
        g.esc = true;
        bak("it is with a notice of Windows: Esc closes the window of the icon", !e2 && acikBak() && kapandi() && !acikSaat && !haberDurur);
        yeniden(true); // Esc is still down
        const bool e3 = acikBak() || acikBak();
        g.esc = false;
        const bool e4 = acikBak();
        g.esc = true;
        bak("Esc that is held since before it opened does not, the next press does", !e3 && !e4 && acikBak() && kapandi());
        g.esc = false;
        yeniden(true);
        g.fare = g.icinde = true;
        const bool e5 = acikBak();
        g.fare = false;
        acikBak();
        g.fare = true;
        g.icinde = false;
        bak("a press of the mouse in it leaves it open, one outside closes it", !e5 && acikBak() && kapandi());
        yeniden(true); // the button is still down
        const bool e7 = acikBak() || acikBak();
        g.fare = false;
        const bool e8 = acikBak();
        g.fare = true;
        bak("nor does a button of the mouse that is held since before", !e7 && !e8 && acikBak() && kapandi());
        g.fare = false;
        const int cift0 = std::exchange(denemeCift, 5000); // a slow computer takes long to open it
        yeniden(false);
        g.fare = true;
        const bool e6 = acikBak();
        denemeCift = cift0;
        g.fare = false;
        acikBak();
        tepsiAcildi = GetTickCount() - 60000;
        g.fare = true;
        bak("the second half of the double click that opened it does not", !e6 && acikBak() && kapandi());
        onlarin();
        denemeIstendi = 0;
        yeniden(true);
        for (int k = 0; k < 5; k++) acikBak();
        const int bir = denemeIstendi;
        g.onde = nullptr;
        for (int k = 0; k < 15; k++) acikBak();
        const int kisa = denemeIstendi;
        for (int k = 0; k < 10; k++) acikBak();
        const int iki = denemeIstendi;
        g.onde = onlar; // for a moment
        acikBak();
        acikBak();
        g.onde = nullptr; // on the way to another program that is busy
        for (int k = 0; k < 10; k++) acikBak();
        g.onde = oteki;
        g.bildirim = false;
        for (int k = 0; k < 5; k++) acikBak();
        bak("the keyboard is asked for once each time a notice or nobody has it, and never when the user went to another program", bir == 1 && kisa == 1 && iki == 2 && denemeIstendi == 2 && tepsiPencere);
        kapat_();
        onlarin();
        ac();
        acikBasla(nullptr);
        kapat_(); // it goes while the menu is open
        g.esc = true;
        const bool sirf = acikMenu == 1 && !acikPencere && haberDurur == 1 && acikSaat && acikBak();
        acikBitti(nullptr);
        bak("the window of the icon goes while a menu is open: the menu is watched on", sirf && !acikMenu && !haberDurur && !acikSaat);
        onlarin();
        g.fare = true; // held since before
        acikBasla(nullptr);
        const bool tutulan = acikBak() || acikBak();
        acikBitti(nullptr);
        bak("a menu is not ended by a button that is held since before", !tutulan);
        onlarin();
        denemeIstendi = 0;
        acikBasla(nullptr);
        const bool m1 = acikBak();
        g.fare = g.icinde = true;
        const bool m2 = acikBak();
        g.fare = g.icinde = false;
        acikBak();
        g.esc = true;
        const bool m3 = acikBak();
        g.esc = false;
        acikBak();
        g.fare = true;
        const bool m4 = acikBak();
        acikBitti(nullptr);
        bak("a menu: Esc or a press outside ends it, one in it does not, and the keyboard is not asked for", !m1 && !m2 && m3 && m4 && !denemeIstendi && !acikSaat && !haberDurur);
        for (const bool simge : {true, false})
          menuDene(simge ? "the timer goes on while the menu of the icon is open" : "and while the menu on the picture is", [&] {
            onlarin();
            static bool geckaldi;
            geckaldi = false;
            const UINT_PTR s1 = SetTimer(nullptr, 0, 300, [](HWND, UINT, UINT_PTR no, DWORD) {
              KillTimer(nullptr, no);
              g.esc = true;
            });
            const UINT_PTR s2 = SetTimer(nullptr, 0, 5000, [](HWND, UINT, UINT_PTR no, DWORD) {
              KillTimer(nullptr, no);
              geckaldi = true;
              EndMenu();
            });
            menuAc(simge);
            KillTimer(nullptr, s1);
            KillTimer(nullptr, s2);
            return g.esc && !geckaldi && !acikSaat && !haberDurur;
          });
        denemeAcik = nullptr;
        tepsiKapandi = 0;
        // the program closes: a box can stand there for a while, and the timer goes on
        temiz();
        ac();
        haberVer(3, L"x", L"y");
        kapat_();
        const bool bekler2 = haberSira.size() == 1;
        ileti(WM_DESTROY, 0, 0);
        while (PeekMessageW(&m, nullptr, WM_QUIT, WM_QUIT, PM_REMOVE)) {}
        tepsiKoy();
        haberVer(3, L"x", L"z");
        haberBak(GetTickCount64() + 60000);
        bak("no notice comes up once the program closes", bekler2 && !haberVar);
        haberDurur = 0;
        temiz();
      }
      odaKalan.clear();
      haberCekilen = 0;
    }
    // the user went to another program while the room was being entered
    kapa();
    temiz();
    odaKalan.push_back({1, L"w"});
    denemeArkada = true;
    bak("entered, but behind another program: a notice", gir(1) && hedef() == 1 && odaDurumYazi == L"w");
    denemeArkada = false;
    // a name that was bought
    auto isim = [&](int r, bool arkada) {
      kapa();
      temiz();
      const bool g = gir(r);
      denemeArkada = arkada;
      {
        std::lock_guard<std::mutex> kl(isimKilit);
        isimSonuc = "HATA: x";
        isimKod = 1;
      }
      SendMessageW(ozPencere, WM_APP + 5, 0, 0);
      denemeArkada = false;
      std::lock_guard<std::mutex> kl(isimKilit);
      isimSonuc.clear();
      return g ? hedef() : -2;
    };
    tepsiKoy();
    tepsiKoy();
    bak("the icon is put there anew while the old one still stands", tepsiVar);
    bak("a name was bought: a notice only if its room is behind another program", isim(3, true) == 3 && isim(3, false) == -1 && isim(0, false) == -1);
    bak("in another room that is behind another program: a notice, for the room of the names", isim(0, true) == 3 && !odaKalan.empty() && odaKalan.back().oda == 3);
    odaKalan.clear();
    { // which room is open when it ends
      auto geldi = [] {
        std::lock_guard<std::mutex> kl(isimKilit);
        isimSonuc = "HATA: x";
        isimKod = 1;
      };
      const std::wstring haber = yerKoy(D(L"Cüzdandan haber var: {1} odası."), OZELLIK[3].baslik);
      bak("the wallet, while a name is bought", gir(0));
      temiz();
      odaDurumYazi.clear();
      geldi();
      isimBitti();
      isimBitti();
      bak("the name is bought while another room is open: that one says so once, and no notice", !isimVar() && odaKalan.size() == 1 && odaKalan[0].oda == 3 && !haberVar && odaDurumYazi == haber);
      kapa();
      temiz();
      odaKalan.clear();
      ozellikAc(3);
      const bool yolda = odaAciliyor && ozPencere;
      geldi();
      isimBitti();
      if (ozPencere) SendMessageW(ozPencere, WM_APP + 5, 0, 0);
      bak("the violet room is being entered: it does not take it yet, and no notice", yolda && isimVar() && !haberVar);
      kapa();
      isimBitti(); // the room has asked for it when it went
      bak("left during the passage: it still waits, and a notice says so", !isimVar() && hedef() == 3 && haberSira.empty() && odaKalan.size() == 1);
      bak("the violet room opened again", gir(3));
      bak("it says it there, and the notice goes", odaKalan.empty() && odaDurumYazi == L"HATA: x" && !haberVar);
      kapa();
      temiz();
    }
    // the result of a name comes a moment after another one was shown there
    kapa();
    temiz();
    odaKalan.assign(1, {3, L"site"});
    {
      std::lock_guard<std::mutex> kl(isimKilit);
      isimSonuc = "HATA: isim";
      isimKod = 1;
    }
    bak("the violet room", gir(3));
    bak("both results stand there", odaDurumYazi == L"HATA: isim\nsite" && odaKalan.empty());
    { // it comes while the folder of a site is chosen
      int s = 0;
      while (s < 5 && !(OZELLIK[3].komut[s] && !strcmp(OZELLIK[3].komut[s], "#klasor"))) s++;
      odaSekmeSec(s);
      SetWindowTextW(ozParola, L"abc");
      odaDurum(L"");
      denemeKlasor = [&] {
        {
          std::lock_guard<std::mutex> kl(isimKilit);
          isimSonuc = "HATA: isim 2";
          isimKod = 1;
        }
        SendMessageW(ozPencere, WM_APP + 5, 0, 0);
        return std::wstring(L"C:\\yok");
      };
      const std::wstring p0 = denemeCuzdan;
      denemeCuzdan = L"C:\\Windows\\System32\\timeout.exe";
      const bool cevap = agCevapli.exchange(true); // a node that is silent would hold up the press
      ozCalistir(s);
      agCevapli = cevap;
      denemeCuzdan = p0;
      denemeKlasor = nullptr;
      const std::wstring site = odaDurumYazi;
      for (const ULONGLONG son = GetTickCount64() + 5000; odaDurumYazi == site && GetTickCount64() < son; Sleep(5))
        while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) DispatchMessageW(&m);
      bak("a name that ended while a folder was chosen: both results stand there", !site.empty() && site != L"HATA: isim 2" && odaDurumYazi == L"HATA: isim 2\n" + site);
    }
    { // it comes while a question stands open, and somebody is in another program: heard of once, and said when the question is over
      temiz();
      kapa();
      temiz();
      bak("the violet room, for a question", gir(3));
      {
        std::lock_guard<std::mutex> kl(isimKilit);
        isimSonuc = "HATA: isim 3";
        isimKod = 1;
      }
      EnableWindow(ozPencere, FALSE);
      denemeArkada = true;
      SendMessageW(ozPencere, WM_APP + 5, 0, 0);
      const bool ilkHaber = hedef() == 3;
      temiz();
      SendMessageW(ozPencere, WM_APP + 5, 0, 0);
      bak("a name that ended behind a question: one notice, and it waits", ilkHaber && hedef() == -1 && !isimSonuc.empty());
      denemeArkada = false;
      EnableWindow(ozPencere, TRUE);
      odaSonucYaz(L"vazgecildi"); // as a question that was cancelled does (ozCalistir)
      SendMessageW(ozPencere, WM_APP + 5, 0, 0);
      { // it ends during work, and whoever is in another program until then has heard of it
        temiz();
        {
          std::lock_guard<std::mutex> kl(isimKilit);
          isimSonuc = "HATA: isim 4";
          isimKod = 1;
        }
        denemeArkada = true;
        beklenen++;
        SendMessageW(ozPencere, WM_APP + 5, 0, 0);
        beklenen--;
        const bool ilkKez = hedef() == 3 && haberVerildi;
        const ULONGLONG an = haberAn;
        haberAn = 1;
        SendMessageW(ozPencere, WM_APP + 5, 0, 0);
        bak("a name that ended during work: one notice, not two", ilkKez && an && haberAn == 1 && hedef() == 3 && haberSira.empty() && isimSonuc.empty() && odaGorulmedi);
        denemeArkada = false;
        odaDurumYazi = odaSonucSoz = L"HATA: isim 3\nvazgecildi";
      }
      bak("and what the question ended with stays below it", odaDurumYazi == L"HATA: isim 3\nvazgecildi" && isimSonuc.empty() && !isimDendi);
    }
    { // which names are waited for
      auto kac = [](const char* liste, OdaYine y) {
        odaYine.clear();
        odaYineEkle(y);
        odaYineBak(liste);
        return odaYine.size();
      };
      const char* iki = "a.jj  (account 0)  12 days left\nba.jj  (account 1)\n";
      bak("a name is waited for until it is there itself", kac(iki, {"b", "", false, 5}) == 1 && kac(iki, {"a", "", false, 5}) == 0 && kac("You have no name yet", {"a", "", false, 5}) == 1);
      bak("one that was bought again until its line is another one", kac(iki, {"a", "a.jj  (account 0)  12 days left", false, 5}) == 1 && kac(iki, {"a", "a.jj  (account 0)  3 days left", false, 5}) == 0 &&
          kac(iki, {"a", "a.jj  (account 0)  13 days left", false, 5}) == 1 && kac(iki, {"ba", "ba.jj  (account 1)  3 days left", false, 5}) == 1);
      bak("one that was handed over until it is gone", kac(iki, {"a", "", true, 5}) == 1 && kac("ba.jj  (account 1)\n", {"a", "", true, 5}) == 0);
      odaYine.clear();
      if (ozPencere) KillTimer(ozPencere, LISTE_SAAT);
      kapa();
      temiz();
      odaYineEkle({"abcde", "", false, 5});
      bak("the violet room, while a name is waited for", gir(3));
      bak("whoever comes back into the room still sees it come", odaYine.size() == 1 && KillTimer(ozPencere, LISTE_SAAT));
      // the list is read by itself: a key that is pressed meanwhile arrives
      const std::wstring p0 = denemeCuzdan;
      const bool v0 = agVar;
      const int b0 = agBoy;
      denemeCuzdan = L"C:\\Windows\\System32\\timeout.exe";
      agVar = true;
      agBoy = odaYineBoy + 1;
      SetWindowTextW(ozAlan[0], L"");
      PostMessageW(ozAlan[0], WM_CHAR, L'q', 0);
      odaYineOku();
      const bool okunur = odaYineBoy == agBoy;
      for (const ULONGLONG son = GetTickCount64() + 10000; GetTickCount64() < son; Sleep(5)) {
        while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) {
          TranslateMessage(&m);
          DispatchMessageW(&m);
        }
        if (!odaYineOkunuyor) break;
      }
      const size_t satir = odaSatirlar.size();
      odaYineOku();
      bak("a key that is pressed while the list is read by itself arrives", okunur && alanOku(ozAlan[0]) == "q");
      bak("an answer that is none leaves the list, and counts", odaSatirlar.size() == satir && odaYine.size() == 1 && odaYine[0].kac == 4);
      SetWindowTextW(ozAlan[0], L"");
      { // the names could not be read at the entry: the same names as before take the place of that sentence
        const std::string liste = "abc.jj  (account 0)  12 days left\n";
        odaIsimListe = liste;
        odaIsimHata = true;
        odaListeSil();
        {
          std::lock_guard<std::mutex> k(odaYineKilit);
          odaYineCevap = {true, odaNo, odaListeNo, 0, liste, simdikiKasa()};
        }
        odaYineBoy = agBoy;
        odaYineOku();
        bak("the names are there again after they could not be read, also when they are the same", !odaSatirlar.empty() && !odaIsimHata);
      }
      { // the purchase ended in the background: the list is read there too, at once, and a key arrives
        SetWindowTextW(ozAlan[0], L"");
        PostMessageW(ozAlan[0], WM_CHAR, L'w', 0);
        odaYineBoy = agBoy;
        const int kac = odaYine[0].kac;
        odaSonuc("name-register", "x", 0, simdikiKasa(), true);
        for (const ULONGLONG son = GetTickCount64() + 10000; GetTickCount64() < son; Sleep(5)) {
          while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) {
            TranslateMessage(&m);
            DispatchMessageW(&m);
          }
          if (!odaYineOkunuyor) break;
        }
        const bool okur = odaYineCevap.var || odaYine[0].kac < kac;
        bak("a name was bought: its list is read at once, and a key that is pressed meanwhile arrives", okur && alanOku(ozAlan[0]) == "w");
        SetWindowTextW(ozAlan[0], L"");
      }
      denemeCuzdan = p0;
      agVar = v0;
      agBoy = b0;
      odaYine.clear();
      KillTimer(ozPencere, LISTE_SAAT);
    }
    // the room is left while its list is read again after the work, or it is not
    kapa();
    temiz();
    odaKalan.clear();
    const bool girdi = gir(0);
    bak("the wallet, to be left while it reads", girdi);
    if (girdi) {
      const std::wstring p0 = denemeCuzdan;
      denemeCuzdan = L"C:\\Windows\\System32\\timeout.exe";
      odaBitti(odaNo, "send", "kaldi", 0, simdikiKasa());
      bak("not left: the result stands in the room", ozPencere && (odaDurumYazi + L"\n").rfind(L"kaldi\n", 0) == 0 && odaKalan.empty());
      denemeBeklerken = [] {
        if (sahne) DestroyWindow(sahne);
        if (ozPencere) DestroyWindow(ozPencere);
        odaNo++;
      };
      odaBitti(odaNo, "send", "gitti", 0, simdikiKasa());
      denemeCuzdan = p0;
      bak("left while its list is read again: a notice", !ozPencere && hedef() == 0 && odaKalan.size() == 1 && odaKalan[0].oda == 0 && odaKalan[0].yazi == L"gitti");
    }
    kapa();
    temiz();
    odaKalan.clear();
    if (gir(0)) { // another room is opened meanwhile, over a result that nobody has seen
      denemeArkada = true;
      odaBitti(odaNo, "send", "ilk", 1, simdikiKasa());
      const std::wstring p0 = denemeCuzdan;
      denemeCuzdan = L"C:\\Windows\\System32\\timeout.exe";
      denemeBeklerken = [] { ozellikAc(1); };
      odaBitti(odaNo, "send", "gitti", 0, simdikiKasa());
      denemeCuzdan = p0;
      bak("another room is opened while the list is read again: both results wait, each once", ozRenk == 1 && odaKalan.size() == 1 && odaKalan[0].oda == 0 && odaKalan[0].yazi == L"gitti\nilk");
      denemeArkada = false;
    } else bak("the wallet, to be left for another room", false);
    kapa();
    temiz();
    odaKalan.clear();
    for (int r = 0; r < 4; r++) bak("the notice names a room and nothing else", isHaberYazi(r).find(OZELLIK[r].baslik) != std::wstring::npos && isHaberYazi(r).find(L"{1}") == std::wstring::npos);
  }
  // a job in the log: its word, and nothing that belongs to it
  bak("the job of a record", isAdi(Komut({L"C:\\a\\jjnet.exe"}), "{\"parola\":\"gizli\",\"kalan\":[\"msg-send\",\"jj1q\",\"metin\"]}") == "msg-send" && isAdi(Komut({L"x"}), "{\"parola\":\"a\",\"kalan\":[\"a b\"]}").empty());
  bak("the job of a command line", isAdi(Komut({L"C:\\a b\\jjnet.exe", L"stop", L"--data", L"C:\\x"}), "") == "stop");
  // the state of the network: every text has its whole place, whatever the scale of Windows and however long the line at the top
  {
    denemeKay = 30000;
    const bool vardi = agVar;
    std::vector<AgNot> notlar{{D(L"Tek başına."), D(L"JJ ağı bu bilgisayarda çalışmıyor. Başlat menüsündeki JJ ile aç."), L"netsh advfirewall firewall add rule name=JJ dir=in action=allow protocol=TCP localport=7801"},
                              {D(L"Bu bir gösteri."), D(L"Bu birkaç dakika sürebilir. Düğüm hazır olunca bakiyen ve isimlerin görünür."), L""}};
    std::string surum = "0.2.0";
    std::swap(agSurum, surum);
    std::swap(agNotlar, notlar);
    agVar = true;
    std::string olmaz;
    for (const char* s : {"0.2.0", "0.2.0 of-a-long-name 0.2.0 of-a-long-name 0.2.0 of-a-long-name 0.2.0 of-a-long-name 0.2.0 of-a-long-name 0.2.0 of-a-long-name"})
      for (int kez = 0; kez < 75; kez++) {
        const int dpi = 96 + kez % 25 * 4, boy = 40 + kez % 25 * 9 + kez / 25 * 4; // where a line breaks depends on the scale: many scales, many lengths
        agSurum = s;
        const std::wstring uc = D(L"JJ ağı bu bilgisayarda çalışmıyor. Başlat menüsündeki JJ ile aç.");
        agNotlar[0].uzun = (uc + L" " + uc + L" " + uc + L" " + uc + L" " + uc).substr(0, boy);
        agNotlar[1].uzun = (uc + L" " + uc + L" " + uc + L" " + uc + L" " + uc).substr(3, boy + 5);
        denemeDpi = dpi;
        durumAc(0);
        auto F = [&](float v) { return (float)pw(durumPan, v); };
        bool iyi = durumPencere && !durumYer.empty() && yaziBoyu(durumUst, L"Segoe UI", F(15), F(608)) <= F(durumUstYuk + 4) && 142 + durumUstYuk + 20 <= durumYer[0].kisa;
        for (size_t i = 0; i < durumYer.size(); i++)
          iyi = iyi && yaziBoyu(durumNot[i].kisa, L"Segoe UI", F(18), F(584)) <= F(durumYer[i].kisaYuk + 4) && yaziBoyu(durumNot[i].uzun, L"Segoe UI", F(15), F(583)) <= F(durumYer[i].uzunYuk + 4) &&
                (durumNot[i].komut.empty() || yaziBoyu(durumNot[i].komut, L"Consolas", F(14), F(560)) <= F(durumYer[i].komutYuk + 4));
        auto cizili = [&](float ust, float boy, float punto, float sol) {
          const int son = (int)F(ust + boy), en = (int)(F(punto) * 1.33f);
          for (int y = son - en * 3 / 4; y < son - en / 4; y++)
            for (int x = pw(durumPan, sol); x < pw(durumPan, 640); x++)
              if ((durumPan.px[(size_t)y * durumPan.g + x] & 255) > 190) return true;
          return false;
        };
        if (kez == 0 && iyi && s[5]) { // and they are drawn there: something light stands in the place of the last line of the first text and of a note
          const float satirUst = ceilf(yaziBoyu(durumUst, L"Segoe UI", F(15), F(608)) / durumPan.s);
          bak("the state of the network: the first text has more than one line, and the last one is drawn", satirUst > 30 && cizili(142, satirUst, 15, 56));
        }
        if (kez == 24 && iyi && !s[5] && durumYer.size() > 1) { // a long note
          const float satirNot = ceilf(yaziBoyu(durumNot[1].uzun, L"Segoe UI", F(15), F(583)) / durumPan.s);
          bak("the state of the network: so is the last line of a note", satirNot > 30 && cizili(durumYer[1].uzun, satirNot, 15, 81));
        }
        if (!iyi) olmaz += " " + std::to_string(dpi) + "/" + std::to_string(durumPan.s) + "/" + dar(durumUst);
        if (durumPencere) DestroyWindow(durumPencere);
      }
    denemeDpi = 0;
    agVar = vardi;
    std::swap(agSurum, surum);
    std::swap(agNotlar, notlar);
    bak(("the state of the network: every text is there to its end" + olmaz).c_str(), olmaz.empty());
  }
  // the question about a folder
  {
    denemeKay = 30000;
    const std::wstring ac = D(L"Düğümü aç"), oku = D(L"Devamını oku"), kisa = L"a\n\nb";
    std::wstring uzun;
    for (int i = 0; i < 120; i++) uzun += L"line " + std::to_wstring(i) + L"\n";
    uzun += L"the end";
    auto yazi = [](HWND h) {
      std::wstring y((size_t)GetWindowTextLengthW(h) + 1, 0);
      y.resize(GetWindowTextW(h, &y[0], (int)y.size()));
      return y;
    };
    auto sonu = [] { // the last line is drawn: something light stands in its place
      const float ust = 156 * sorPan.s + sorTam - sorKay, en = pyazi(sorPan, 16) * 1.33f;
      for (int y = (int)(ust - en); y < (int)ust; y++)
        for (int x = pw(sorPan, 76); x < pw(sorPan, 640); x++)
          if ((sorPan.px[(size_t)y * sorPan.g + x] & 255) > 220) return true;
      return false;
    };
    auto bas = [](int ne) { SendMessageW(sorPencere, WM_COMMAND, ne, 0); };
    auto sure = [] { SendMessageW(sorPencere, WM_TIMER, DUR_SAAT, 0); };
    bak("a folder: the question opens with its whole text", sorPenceresi(kisa, D(L"Bu düğüm açılsın mı?"), ac.c_str()) && sorYazi == kisa && sonu() && yazi(sorEvet) == ac && sorOkundu);
    bas(KS_EVET);
    bak("a folder: no yes in the first second, and Enter is the no", sorPencere && !sorCevap && !IsWindowEnabled(sorEvet) && LOWORD(SendMessageW(sorPencere, DM_GETDEFID, 0, 0)) == KS_HAYIR);
    sure();
    bas(KS_EVET);
    bak("a folder: the yes", !sorPencere && sorCevap);
    sorPenceresi(kisa, L"x", ac.c_str());
    sure();
    bas(IDCANCEL);
    bak("a folder: Esc is a no", !sorPencere && !sorCevap);
    sorPenceresi(uzun, L"x", ac.c_str());
    bak("a long text: the button reads on", !sorOkundu && yazi(sorEvet) == oku && sorYazi == uzun);
    sure();
    auto kutu = [] {
      std::vector<uint32_t> p;
      for (int y = pw(sorPan, 156); y < pw(sorPan, 156) + (int)sorKutu(); y++) p.insert(p.end(), sorPan.px + (size_t)y * sorPan.g + pw(sorPan, 76), sorPan.px + (size_t)y * sorPan.g + pw(sorPan, 640));
      return p;
    };
    const std::vector<uint32_t> bas0 = kutu();
    int kac = 0;
    while (sorPencere && !sorOkundu && kac < 200) bas(KS_EVET), kac++;
    bak("a long text: what was read is out of sight", sorPencere && kutu() != bas0);
    bak("a long text: the yes comes when its end was there, a second later", sorPencere && kac > 2 && kac < 200 && !sorCevap && yazi(sorEvet) == ac && !IsWindowEnabled(sorEvet) && sorSonda() && sonu());
    bas(KS_EVET);
    bak("a long text: the press that read on is not the yes", sorPencere && !sorCevap);
    sure();
    bas(KS_EVET);
    bak("a long text: the yes after it", !sorPencere && sorCevap);
    // the button that read to the end is off for a second: the keys go to the other one
    sorPenceresi(uzun, L"x", ac.c_str());
    sure();
    SetFocus(sorEvet);
    const bool odakta = GetFocus() == sorEvet;
    for (kac = 0; sorPencere && !sorOkundu && kac < 200; kac++) bas(KS_EVET);
    bak("a long text: after its end the keys go to a button that lives", odakta && sorOkundu && GetFocus() == GetDlgItem(sorPencere, KS_HAYIR));
    if (sorPencere) DestroyWindow(sorPencere);
    // a word that is long: no yes, but it can be read to its end with the button, the keys and a slow wheel
    sorPenceresi(uzun, L"x", nullptr);
    auto tus = [](WPARAM k) {
      MSG t{};
      t.hwnd = GetDlgItem(sorPencere, KS_HAYIR);
      t.message = WM_KEYDOWN;
      t.wParam = k;
      return sorTus(t);
    };
    const bool asagi = tus(VK_DOWN) && sorKay > 0, yukari = tus(VK_UP) && sorKay == 0, sayfa = tus(VK_NEXT) && sorKay > 100, tab = !tus(VK_TAB);
    bak("a long text: the arrow and page keys move it", asagi && yukari && sayfa && tab);
    tus(VK_PRIOR);
    for (int i = 0; i < 4; i++) SendMessageW(sorPencere, WM_MOUSEWHEEL, MAKEWPARAM(0, -10), 0);
    bak("a long text: small steps of the wheel add up", sorKay > 0 && sorKay < 2 * pyazi(sorPan, 16));
    bak("a long word: a button reads on", sorEvet && yazi(sorEvet) == oku);
    for (kac = 0; sorPencere && !sorOkundu && kac < 200; kac++) bas(KS_EVET);
    bas(KS_EVET);
    bak("a long word: at its end only the way out is left, and nothing was agreed to", sorPencere && sorOkundu && !(GetWindowLongW(sorEvet, GWL_STYLE) & WS_VISIBLE) && !sorCevap);
    // a question that meets another one was not asked, which is not a no; one that meets a word takes its place
    const std::wstring once = sorYazi;
    sorEvetYazi = ac.c_str();
    bak("a question over a question is not asked", sorAcik() && sorSor(nullptr, kisa, L"x", ac.c_str()) == Yanit::sorulmadi && sorPencere && sorYazi == once);
    sorEvetYazi = nullptr;
    const TIMERPROC evetle = [](HWND, UINT, UINT_PTR no, DWORD) {
      if (!sorPencere || !sorEvetYazi) return;
      KillTimer(nullptr, no);
      SendMessageW(sorPencere, WM_TIMER, DUR_SAAT, 0);
      SendMessageW(sorPencere, WM_COMMAND, KS_EVET, 0);
    };
    {
      const HWND ana0 = ana;
      ana = CreateWindowExW(WS_EX_TOOLWINDOW, L"STATIC", L"", WS_POPUP, 30000, 0, 9, 9, nullptr, nullptr, ornek, nullptr);
      const std::wstring ilk0 = ilkKlasor;
      ilkKlasor = L"C:\\yok-boyle-klasor";
      const HWND duran = sorPencere;
      const bool v0 = agVar;
      agVar = false;
      std::vector<AgSecenek> l0{{agKapi, Ham(ilkKlasor), "", false, false, -1}};
      std::swap(agListe, l0);
      const int n0 = denemeIzin;
      AgSecenek b{0, Ham(), "", false, false, -1};
      const bool sirada = kendiBul(b);
      kendiSor();
      bak("the folder of the start is not refused while something else is being read", sirada && denemeIzin == n0 && sorPencere == duran && sorSonra.empty());
      std::swap(agListe, l0);
      agVar = v0;
      sorSonra.clear();
      ilkKlasor = ilk0;
      DestroyWindow(ana);
      ana = ana0;
    }
    SetTimer(nullptr, 0, 60, evetle);
    bak("a question over a word is asked, and its yes comes back", !sorAcik() && sorSor(nullptr, kisa, L"x", ac.c_str()) == Yanit::evet && !sorPencere && sorYazi == kisa);
    {
      static Yanit ikinci;
      static std::wstring y0, e0;
      static TIMERPROC evetle0;
      y0 = kisa, e0 = ac, evetle0 = evetle, ikinci = Yanit::hayir;
      SetTimer(nullptr, 0, 60, [](HWND, UINT, UINT_PTR no, DWORD) {
        if (!sorPencere) return;
        KillTimer(nullptr, no);
        SendMessageW(sorPencere, WM_CLOSE, 0, 0); // a no, and before it comes back another one is asked
        SetTimer(nullptr, 0, 60, evetle0);
        ikinci = sorSor(nullptr, y0, L"x", e0.c_str());
      });
      const Yanit ilk = sorSor(nullptr, kisa, L"x", ac.c_str());
      bak("a question that was refused does not get the yes of the next one", ilk == Yanit::hayir && ikinci == Yanit::evet);
    }
    const HWND sahip = CreateWindowExW(0, L"STATIC", L"", WS_POPUP, 30000, 0, 9, 9, nullptr, nullptr, ornek, nullptr);
    static HWND kimin;
    static bool kapaliydi;
    kimin = sahip;
    SetTimer(nullptr, 0, 60, [](HWND, UINT, UINT_PTR no, DWORD) {
      if (!sorPencere) return;
      KillTimer(nullptr, no);
      kapaliydi = !IsWindowEnabled(kimin);
      PostMessageW(sorPencere, WM_CLOSE, 0, 0);
    });
    const bool cevap = sorSor(sahip, kisa, L"x", ac.c_str()) != Yanit::hayir;
    bak("a folder: closed is a no, and what lies below it works again", !cevap && kapaliydi && IsWindowEnabled(sahip) && !sorPencere);
    DestroyWindow(sahip);
  }
  { // no node is something else than no test network
    const KasaYeri e = takasYerim;
    takasYerim = KasaYeri{};
    const std::wstring yok = takasYok(takasYerim);
    takasYerim.belli = true;
    bak("the desk says why it is closed", yok == D(L"Düğüme ulaşılamadı. JJ ağı bu bilgisayarda çalışıyor mu?") && takasYok(takasYerim) == std::wstring(D(L"Takas şimdilik yalnız deneme ağlarında açık.")));
    takasYerim = e;
  }
  { // news of another room inside a room (notices.h)
    denemeKay = 30000;
    MSG m;
    auto kapa = [] {
      if (sahne) DestroyWindow(sahne);
      if (ozPencere) DestroyWindow(ozPencere);
    };
    auto gir = [&](int r) { // the room is entered and has fully appeared
      ozellikAc(r);
      for (const ULONGLONG son = GetTickCount64() + 20000; !(odaHazir && odaYaziBitti) && GetTickCount64() < son; Sleep(2))
        while (GetTickCount64() < son && PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) DispatchMessageW(&m);
      kartSaat();
    };
    auto gorunur = [](int i) { return kartPen[i] && IsWindowVisible(kartPen[i]); };
    auto haber = [&](int n) { // through the same door as kutuDongu
      yeniKutu[0] = yeniKutu[1] = 1;
      kutuDendi[0] = kutuDendi[1] = 0;
      anaIslem(nullptr, WM_APP + 12, n, 0);
      kartSaat();
    };
    auto tikla = [](int i) {
      SendMessageW(kartPen[i], WM_LBUTTONDOWN, 0, 0);
      SendMessageW(kartPen[i], WM_LBUTTONUP, 0, 0);
    };
    kartSira.clear();
    std::fill(kartIsik, kartIsik + 4, false);
    kartT = -1;
    gir(0);
    haberSira.clear();
    haberVar = haberVerildi = false;
    haber(1);
    bak("card: a message in the wallet, and no notice of Windows", gorunur(4) && !haberVar && kartSira.size() == 1 && kartSira[0].renk == 1 && kartSira[0].alt == kenarAdi(1));
    bak("card: it never takes the keyboard", kartPen[4] && (GetWindowLongW(kartPen[4], GWL_EXSTYLE) & WS_EX_NOACTIVATE) && SendMessageW(kartPen[4], WM_MOUSEACTIVATE, 0, 0) == MA_NOACTIVATE);
    { // its time
      bak("card: seven seconds", KART_SURE == 7000);
      auto gecer = [&] { // how much of its time went by in a moment
        const double once = kartT;
        Sleep(20);
        kartSaat();
        return kartT - once;
      };
      const POINT fare = denemeFare;
      const RECT r = kartYer(0, 1, kartBoy[4].cx, kartBoy[4].cy);
      const POINT ust{r.left + 5, r.top + 5}, dis{r.left - 5, r.top + 5};
      double g = gecer();
      bak("card: its time runs", g > 5 && g <= 100);
      kartT = KART_GELIS + 1;
      kartSaat();
      bak("card: and it is there in full", kartKoyu == 1);
      denemeFare = ust;
      bak("card: under a mouse that was moved over it its time stands still", gecer() == 0);
      denemeFare = dis;
      bak("card: beside it, it runs on", gecer() > 5);
      denemeFare = ust;
      kartTutulan = KART_TUT;
      bak("card: nor is it held for ever", gecer() > 5);
      kartTutulan = 0;
      kartDisi = false;
      denemeFare.x++;
      bak("card: a mouse that lay there before it came holds nothing", gecer() > 5);
      denemeFare = fare;
      kartT = 1000;
    }
    { // a click is a press and a release on the same card
      const HWND once = ozPencere;
      SendMessageW(kartPen[4], WM_LBUTTONUP, 0, 0);
      const bool yalniz = !akisVar() && ozPencere == once && kartSira.size() == 1;
      SendMessageW(kartPen[4], WM_LBUTTONDOWN, 0, 0);
      SendMessageW(kartPen[4], WM_LBUTTONUP, 0, MAKELPARAM(-5, 5));
      const bool yaninda = !akisVar() && kartSira.size() == 1;
      SendMessageW(kartPen[4], WM_LBUTTONDOWN, 0, 0);
      kartBasRenk = 2; // another card has taken its place meanwhile
      SendMessageW(kartPen[4], WM_LBUTTONUP, 0, 0);
      bak("card: let go over it, pressed elsewhere, or let go beside it: no click", yalniz && yaninda && !akisVar() && kartSira.size() == 1 && ozPencere == once);
    }
    { // while a job is waited for
      MSG t{};
      t.hwnd = kartPen[4];
      t.message = WM_LBUTTONDOWN;
      const Sayan is(beklenen);
      const HWND once = ozPencere;
      const bool bir = beklerkenIletisi(t);
      t.message = WM_LBUTTONUP;
      const bool iki = beklerkenIletisi(t);
      bak("card: a click while a job is waited for is answered: the room says where the news is", bir && iki && ozPencere == once && !akisVar() && odaBaska == 2 && odaBaskaYazi().find(OZELLIK[1].baslik) != std::wstring::npos && kartIsik[1]);
      odaBaska = 0;
    }
    haber(1);
    haber(2);
    bak("card: one at a time, the next one waits with its light", kartSira.size() == 2 && kartSira[0].renk == 1 && gorunur(2) && !gorunur(1));
    kartT = KART_SURE + KART_GIDIS;
    kartSaat();
    bak("card: after its time it is a light, and the next one comes", gorunur(1) && kartSira.size() == 1 && kartSira[0].renk == 2);
    kartSaat();
    bak("card: the next one is shown", gorunur(4));
    EnableWindow(ozPencere, FALSE);
    kartSaat();
    bak("card: nothing over a question", !gorunur(4) && !gorunur(1) && !kartGit(1));
    EnableWindow(ozPencere, TRUE);
    kartSaat();
    bak("card: it comes again after the question", gorunur(4) && gorunur(1) && kartSira[0].renk == 2);
    denemeArkada = true;
    kartT = 5000;
    Sleep(20);
    kartSaat();
    bak("card: behind another program its time stands still", kartT == 5000);
    haber(1);
    bak("card: behind another program Windows says it", haberVar && haberBu.oda == 1 && kartSira.size() == 1);
    haberVar = haberVerildi = false;
    denemeArkada = false;
    {
      const HWND ust = CreateWindowExW(WS_EX_NOACTIVATE, L"STATIC", L"", WS_POPUP, penX + denemeKay, penY, 50, 50, ozPencere, nullptr, ornek, nullptr);
      SetWindowPos(ust, HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW);
      kartGizle(4);
      kartSaat();
      bool altta = false;
      for (HWND h = ust; h; h = GetWindow(h, GW_HWNDNEXT)) altta |= h == kartPen[4];
      bool odaAlt = false;
      for (HWND h = kartPen[4]; h; h = GetWindow(h, GW_HWNDNEXT)) odaAlt |= h == ozPencere;
      bak("card: above the room, below every other window of the program", gorunur(4) && altta && odaAlt);
      DestroyWindow(ust);
    }
    SetWindowTextW(ozAlan[0], L"ayse.jj");
    const HWND once = ozPencere;
    denemeHiz = 6;
    auto varsin = [&] {
      for (const ULONGLONG son = GetTickCount64() + 20000; (akisVar() || !odaHazir || !odaYaziBitti) && GetTickCount64() < son; Sleep(2))
        while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) DispatchMessageW(&m);
      kartSaat();
      return ozPencere && odaHazir && odaYaziBitti;
    };
    SetWindowTextW(ozHesap, L"3");
    tikla(4);
    const bool yolda = akisVar();
    bak("card: a click leads there, to the received ones of the first account, and what is written waits", yolda && varsin() && ozRenk == 2 && odaSekme == 1 && !hesapNo() && odaTaslak[0].var && odaTaslak[0].alan[0] == L"ayse.jj" && odaTaslak[0].hesap == 3);
    odaGec(0);
    bak("card: and stands there again", varsin() && ozRenk == 0 && alanOku(ozAlan[0]) == "ayse.jj" && ozPencere != once);
    haber(2);
    odaIste++; // the way is closed
    const HWND duran = ozPencere;
    const bool kaldi = gorunur(4) && !kartGit(2);
    kartSaat();
    bak("card: where the way is closed the room stays with its text, says where the news is, and the light stays", kaldi && ozPencere == duran && alanOku(ozAlan[0]) == "ayse.jj" && odaBaska == 4 && kartIsik[2] && gorunur(2) && !gorunur(4));
    odaIste--;
    odaBaska = 0;
    SetWindowTextW(ozAlan[0], L"");
    SetWindowTextW(ozHesap, L"0");
    gir(2);
    bak("card: the light of the room that is visited is out, the other stays", !kartIsik[2] && !gorunur(2) && gorunur(1) && kartSira.empty() && !gorunur(4));
    kartIsik[0] = false;
    agKazildi = false;
    kazilanOku(57, "a");
    kazilanOku(90, "b"); // another node
    kazilanOku(0, "b");  // it was started anew
    kartSaat();
    bak("card: what a node had found before is no news", !kartIsik[0] && !agKazildi);
    kazilanOku(1, "b");
    kartSaat();
    bak("card: a mined block is only a light", gorunur(0) && !gorunur(4) && !agKazildi);
    tikla(1);
    bak("card: a click on a light goes there", varsin() && ozRenk == 1);
    denemeHiz = 1;
    gir(1);
    denemeHaberOnde = true;
    haber(1);
    denemeHaberOnde = false;
    bak("card: nothing about the room one is in", kartSira.empty() && !kartIsik[1] && !haberVar);
    bak("card: nor what comes from the blocks", kartVer(1) && kartSira.empty() && !kartIsik[1]);
    odaSonuyor = true; // it is just being left
    odaHazir = false;
    kartVer(1);
    kartSaat();
    odaSonuyor = false;
    odaHazir = true;
    bak("card: what comes while the room is being left keeps its light", kartIsik[1]);
    kartIsik[1] = false;
    { // from the blocks
      const std::string B = std::string(88, 'b'), C = std::string(88, 'c'), Y = std::string(88, 'd');
      auto tx = [](const std::string& tur, const std::string& gon, const std::string& ek, const std::string& imza) {
        return "{\"tur\":\"" + tur + "\",\"gon\":\"" + gon + "\"," + ek + ",\"imza\":\"" + imza + "\"}";
      };
      const std::string blok = "{\"txler\":[" + tx("para", Y, "\"al\":\"" + B + "\",\"miktar\":200000000", "1") + "," + tx("para", B, "\"al\":\"" + C + "\",\"miktar\":7", "2") + "," +
                               tx("para", B, "\"al\":\"" + Y + "\",\"miktar\":7", "3") + "," + tx("para", Y, "\"al\":\"" + Y + "\",\"miktar\":7", "4") + "," +
                               tx("isim", C, "\"isim\":\"defne\"", "5") + "," + tx("isim", C, "\"isim\":\"eski\"", "9") + "," + tx("isim", Y, "\"isim\":\"baska\"", "6") + "," + tx("devir", Y, "\"al\":\"" + B + "\",\"isim\":\"deniz\"", "7") + "," +
                               tx("para", Y, "\"al\":\"" + B + "\",\"miktar\":-5", "8") + "]}";
      std::map<std::string, bool> g;
      ZincirHaber h;
      const std::vector<std::string> benimdi{"eski"};
      blokHaberi(blok, {B, C}, &benimdi, g, h);
      bak("blocks: only what came from others, and no name that is extended", h.para == 200000000 && h.isim == std::vector<std::string>({"defne", "deniz"}));
      blokHaberi(blok, {B, C}, &benimdi, g, h);
      bak("blocks: nothing is said twice", h.para == 200000000 && h.isim.size() == 2);
      {
        std::map<std::string, bool> g2;
        ZincirHaber h2;
        blokHaberi("{\"txler\":[" + tx("isim", C, "\"isim\":\"defne\",\"tuz\":\"ab\"", "1") + "," + tx("isim", C, "\"isim\":\"eski\"", "2") + "," + tx("devir", Y, "\"al\":\"" + B + "\",\"isim\":\"deniz\"", "3") + "]}", {B, C}, nullptr, g2, h2);
        bak("blocks: our names are not known yet: only a purchase and a hand-over count", h2.isim == std::vector<std::string>({"defne", "deniz"}));
      }
      zincirGelen = ZincirHaber{h.para, {"defne"}};
      anaIslem(nullptr, WM_APP + 15, 0, 0);
      kartSaat();
      bak("blocks: JJ in amber, the name in violet", gorunur(4) && kartSira.size() == 2 && kartSira[0].renk == 0 && kartSira[0].ust == yerKoy(D(L"{1} geldi"), jjYaz(200000000)) && kartSira[1].renk == 3 &&
                                                          kartSira[1].ust == yerKoy(D(L"{1} artık senin"), L"defne.jj"));
    }
    { // what comes before the card is over is added to it
      zincirGelen = ZincirHaber{300000000, {"defne", "deniz"}};
      anaIslem(nullptr, WM_APP + 15, 0, 0);
      bak("card: the next amount and the next name are added", kartSira.size() == 2 && kartSira[0].ust == yerKoy(D(L"{1} geldi"), jjYaz(500000000)) && kartSira[1].ust == yerKoy(D(L"{1} isim artık senin"), L"2"));
      bak("card: less than is written gives no amount", kartYazi(0, 999999, {}) == D(L"JJ geldi") && kartYazi(0, 1000000, {}) == yerKoy(D(L"{1} geldi"), jjYaz(1000000)));
    }
    { // notices are off
      const auto sira = kartSira;
      const bool acik = haberAcik;
      kartSira.clear();
      kartIsik[3] = haberAcik = false;
      zincirGelen = ZincirHaber{0, {"defne"}};
      anaIslem(nullptr, WM_APP + 15, 0, 0);
      bak("card: with the notices off there is only the light", kartSira.empty() && kartIsik[3]);
      haberAcik = acik;
      kartSira = sira;
      const auto isik = std::vector<bool>(kartIsik, kartIsik + 4);
      menuYap(14, POINT{});
      bak("card: switched off, those that wait go and their lights stay", kartSira.empty() && !gorunur(4) && !haberAcik && std::equal(isik.begin(), isik.end(), kartIsik));
      menuYap(14, POINT{});
      haberAcik = acik;
      kartVer(0, 5);
      kartVer(2);
      kartIsik[3] = true;
      anaIslem(nullptr, WM_APP + 15, 1, 0);
      const bool zincir = kartSira.size() == 1 && kartSira[0].renk == 2 && !kartIsik[0] && !kartIsik[3] && kartIsik[2];
      yeniKutu[0] = yeniKutu[1] = 0;
      anaIslem(nullptr, WM_APP + 12, 0, 3);
      bak("card: another wallet: what was said about the old one goes", zincir && kartSira.empty() && !kartIsik[1] && !kartIsik[2]);
      kartSira = sira;
    }
    { // places: every room, every colour, several screens
      const int w0 = penW, h0 = penH;
      const float s0 = penS;
      bool liste = true, form = true, icinde = true, adlar = true, yer = true, sigar = true, isik = true, zit = true;
      auto kes = [](const RECT& a, const RECT& b) {
        RECT c;
        return IntersectRect(&c, &a, &b) != 0;
      };
      for (const auto& e : {std::pair<int, int>{1920, 1080}, {2560, 1440}, {3840, 2160}, {1366, 768}, {1280, 1024}, {1024, 768}, {3440, 1440}, {1080, 1920}}) {
        penW = e.first;
        penH = e.second;
        penS = std::clamp(std::min(penW / 1920.f, penH / 1080.f), 0.5f, 2.4f);
        const int sag = penW - ow(154);
        const RECT f{sag - ow(894), ow(300), sag, penH}, c{sag - ow(180), ow(54), sag, ow(98)}, ekran{0, 0, penW, penH};
        const Kart ornekler[] = {{0, yerKoy(D(L"{1} geldi"), jjYaz(123456700000000LL)), kenarAdi(0)},
                                 {1, D(L"Yeni mesaj"), kenarAdi(1)},
                                 {3, yerKoy(D(L"{1} artık senin"), L"defne-deniz.jj"), kenarAdi(3)}};
        for (const Kart& k : ornekler) {
          const KartOlcu o = kartOlc(k);
          sigar &= o.sigar;
          for (int oda = 0; oda < 4; oda++)
            for (int renk = 0; renk < 4; renk++) {
              if (oda == renk) continue;
              const RECT r = kartYer(oda, renk, o.w, o.h);
              RECT u;
              form &= !kes(r, f) && !kes(r, c);
              if (oda == 0 || oda == 1 || renk == (oda == 2 ? 3 : 2)) liste &= !kes(r, RECT{ow(154), ow(398), ow(754), penH - ow(112)}); // below there are only rooms from the two upper ones
              adlar &= !kes(r, RECT{ow(154), penH - ow(72), penW - ow(154), penH - ow(40)}); // the state of the network
              int dx, dy;
              kartYon(oda, renk, dx, dy);
              const int ox2 = r.left + r.right - penW, oy2 = r.top + r.bottom - penH;
              yer &= (dx || dy) && (dx < 0 ? KOMSU[oda][SOL] == renk || dy : dx > 0 ? KOMSU[oda][SAG] == renk || dy : KOMSU[oda][dy < 0 ? UST : ALT] == renk);
              yer &= (dx >= 0 || ox2 < 0) && (dx <= 0 || ox2 > 0) && (dy >= 0 || oy2 < 0) && (dy <= 0 || dx > 0 || oy2 > 0); // lower right it stands above the form
              icinde &= UnionRect(&u, &r, &ekran) && EqualRect(&u, &ekran);
              const POINT p = kartIsikYer(oda, renk);
              const int y = ow(24);
              const RECT q{p.x - y, p.y - y, p.x + y, p.y + y};
              isik &= !kes(q, f) && !kes(q, c) && PtInRect(&ekran, p);
              for (int yon = 0; yon < 4; yon++) { // nor on the name of a room at an edge
                if (const int k2 = KOMSU[oda][yon]; k2 >= 0) {
                  RECT ad = kenarYaziYeri(yon);
                  if (yon == UST || yon == ALT) ad = RECT{penW / 2 - kartAdEni(k2) / 2, ad.top, penW / 2 + kartAdEni(k2) / 2, ad.bottom};
                  isik &= !kes(q, ad);
                  adlar &= !kes(r, ad);
                }
              }
            }
        }
      }
      penW = w0;
      penH = h0;
      penS = s0;
      for (int r = 0; r < 4; r++) {
        const Gdiplus::Color z = kartZemin(r);
        zit &= 1.05f / (isiklilik(z.GetR(), z.GetG(), z.GetB()) + 0.05f) >= 4.5f;
      }
      bak("card: never over the form or the way out", form);
      bak("card: nor over the name of a room at an edge or the state of the network", adlar);
      bak("card: on the side of its room", yer);
      bak("card: nor over the list, but for one from below", liste);
      bak("card: on the screen", icinde);
      bak("card: its text stands there to its end", sigar);
      bak("card: the light neither", isik);
      bak("card: contrast", zit);
      int a, b, c, d;
      kartYon(0, 1, a, b);
      kartYon(0, 3, c, d);
      bak("card: from the side of its colour", a == -1 && b == 0 && c == 0 && d == -1);
    }
    kapa();
    kartSira.clear();
    std::fill(kartIsik, kartIsik + 4, false);
    gir(3);
    odaListeSil();
    kartVer(0, 100000000);
    kartSaat();
    bak("card: from below, where the list has no rows", gorunur(4) && kartSira.size() == 1);
    denemeArkada = true;
    const bool arkada = kartVer(0, 200000000), yeni = kartVer(1);
    denemeArkada = false;
    bak("card: what comes while another program is in front is added to the one that waits", !arkada && !yeni && kartSira.size() == 1 && kartSira[0].ust == yerKoy(D(L"{1} geldi"), jjYaz(300000000)));
    {
      const RECT r = kartYer(3, 0, kartBoy[4].cx, kartBoy[4].cy);
      odaSatirYeri.push_back({RECT{ow(154), r.top + 5, r.left + 5, r.top + 40}, 0});
      kartSaat();
      bak("card: a row of the list comes there: only the light", !gorunur(4) && kartSira.empty() && kartIsik[0]);
      kartVer(0, 100000000);
      kartSaat();
      kartSaat();
      bak("card: nor does one come over a row", !gorunur(4) && kartSira.empty() && gorunur(0));
      odaSatirYeri.clear();
    }
    kapa();
    std::fill(kartIsik, kartIsik + 4, false);
    gir(0);
    kartVer(2);
    kartSira[0].ust = std::wstring(60, L'm'); // so wide that it ends beside the name of the room above, where the light of that one is
    kartIsik[3] = kartIsik[1] = true;
    kartSaat();
    bak("card: a light never lies on a card, the others stay", gorunur(4) && !gorunur(3) && gorunur(1));
    kartSil(1 << 2, true);
    kartSaat();
    bak("card: that light comes when the card is gone", !gorunur(4) && gorunur(3));
    kapa();
    bak("card: gone with the room", !kartPen[4] && !kartPen[0] && !kartPen[1]);
    kartSira.clear();
    std::fill(kartIsik, kartIsik + 4, false);
    yeniKutu[0] = yeniKutu[1] = 0;
    agKazildi = false;
    haberVar = haberVerildi = false;
    kutuDendi[0] = kutuDendi[1] = 0;
    denemeKay = 0;
  }
  // the last check of a swap: Enter on the button that goes back does not lock
  {
    HANDLE oku = nullptr, yaz = nullptr;
    denemeKay = 30000;
    takasAc();
    bak("the window of the desk opens", takasPencere && CreatePipe(&oku, &yaz, nullptr, 4096));
    TakasSart s{};
    s.adim = "lock-jj";
    s.ozet = std::string(64, 'a');
    s.ver = {150000000, 8, "JJ"};
    s.al = {100000, 5, "NIM-test"};
    s.ucret = {100000, 8, "JJ"};
    takasYaz = yaz;
    auto enter = [&](int dugme) {
      takasBekler = 0;
      takasSartAc(s);
      SetWindowTextW(takasA[0], L"1.5"); // read in both languages; a comma is refused in English
      SendMessageW(takasPencere, WM_COMMAND, MAKEWPARAM(TK_A1, EN_CHANGE), (LPARAM)takasA[0]);
      MSG m{};
      m.hwnd = dugme ? GetDlgItem(takasPencere, dugme) : takasA[0];
      m.message = WM_KEYDOWN;
      m.wParam = VK_RETURN;
      const bool tutar = takasTutuyor() && m.hwnd;
      pencereIletisi(takasPencere, m);
      MSG k;
      while (PeekMessageW(&k, nullptr, 0, 0, PM_REMOVE)) DispatchMessageW(&k);
      DWORD n = 0;
      PeekNamedPipe(oku, nullptr, 0, nullptr, &n, nullptr);
      return tutar ? (int)n : -1;
    };
    const int geri = enter(TK_GERI);
    bak("Enter on the way back of the last check of a swap", geri == 0 && takasG == TG_TAKASLAR);
    bak("Enter in the field where the amount was typed", enter(0) > 0);
    takasBekler = 0;
    TakasAcik kilit{};
    kilit.kilitli = true;
    takasAcik.assign(1, kilit);
    bak("a locked swap: Windows is asked not to end", kapanmaz() != nullptr && takasDurdurur() && takasG == TG_KAPAT && takasCikis);
    takasKur(TG_TAKASLAR);
    bak("the wish to close goes with the question", !takasCikis);
    AgSecenek baska{};
    baska.kapi = 5;
    takasDurdurur(&baska);
    bak("a locked swap, another network: the question remembers which", takasCikis && takasCikisGec && takasCikisAg.kapi == 5);
    takasKur(TG_TAKASLAR);
    // the terms of an offer are being read, which can take a minute: the window can be hidden, and the question before closing can be answered
    auto acik = [&](int d) { return GetDlgItem(takasPencere, d) && IsWindowEnabled(GetDlgItem(takasPencere, d)); };
    auto iste = [&] {
      takasBekler = 0;
      takasIstendi = false;
      takasSecili = TakasIlan();
      takasSecili.jj = takasSecili.en = {150000000, 8, "JJ"};
      takasKur(TG_ISTEK);
      takasKomut(TK_ANA);
      return takasBekler > 0 && takasIstendi;
    };
    auto cevap = [&](int no) { takasGeldi("{\"type\":\"answer\",\"to\":" + std::to_string(no) + ",\"ok\":true}"); };
    bak("the terms are asked for, and the window can be hidden", iste() && acik(TK_GIZLE));
    takasKomut(TK_GIZLE);
    bak("hidden, it still waits for the terms", takasG == TG_ISTEK && takasBekler);
    takasDurdurur();
    int no = takasBekler;
    cevap(no);
    bak("terms that come under the question before closing: nothing was sent, and nothing says so", takasG == TG_KAPAT && takasSoz.empty() && !takasBekler);
    bak("asked for again", iste());
    takasDurdurur();
    no = takasBekler;
    takasKomut(TK_GERI);
    cevap(no);
    bak("back from the question before closing while the terms are read", takasG == TG_TAKASLAR && !takasBekler && takasSoz.empty());
    bak("asked for once more", iste());
    takasDurdurur();
    takasKomut(TK_GIZLE);
    bak("hidden from the question before closing: the question is gone with its wish", takasG == TG_TAKASLAR && !takasCikis);
    takasDurdurur();
    SendMessageW(takasPencere, WM_CLOSE, 0, 0);
    bak("and so with the cross of the window", takasG == TG_TAKASLAR && !takasCikis);
    takasBekler = 0;
    takasSartAc(s);
    bak("the last check can be hidden too", acik(TK_GIZLE));
    // while a job is waited for the pointer says so, and a press that would begin something is dropped
    takasKur(TG_TAKASLAR);
    SetCursor(LoadCursorW(nullptr, IDC_ARROW));
    PostMessageW(takasPencere, WM_MOUSEMOVE, 0, 0);
    PostMessageW(GetDlgItem(takasPencere, TK_ILANLAR), WM_KEYDOWN, VK_SPACE, 0);
    PostMessageW(GetDlgItem(takasPencere, TK_ILANLAR), WM_KEYUP, VK_SPACE, 0);
    beklerkenCiz();
    bak("while a job is waited for", GetCursor() == LoadCursorW(nullptr, IDC_WAIT) && takasG == TG_TAKASLAR);
    SetCursor(LoadCursorW(nullptr, IDC_ARROW));
    PostMessageW(takasPencere, WM_NCMOUSEMOVE, HTCAPTION, 0);
    beklerkenCiz();
    bak("the same on the surface of a window, which counts as its title bar", GetCursor() == LoadCursorW(nullptr, IDC_WAIT));
    SetCapture(takasPencere);
    PostMessageW(takasPencere, WM_LBUTTONUP, 0, 0);
    beklerkenCiz();
    bak("a button that was pressed before the job began does not keep the mouse", GetCapture() != takasPencere);
    takasAcik.clear();
    bak("no swap: it may", !kapanmaz());
    takasYaz = nullptr;
    // an offer is posted without the desk: Esc would end the window that has to say how it went
    auto esc = [&] {
      MSG k{};
      k.hwnd = takasPencere;
      k.message = WM_KEYDOWN;
      k.wParam = VK_ESCAPE;
      return beklerkenIletisi(k);
    };
    takasBekler = -1;
    esc();
    bak("Esc while an offer is posted: the window stays", takasPencere != nullptr);
    SendMessageW(takasPencere, WM_CLOSE, 0, 0);
    bak("nor does it go when it is closed from the taskbar", takasPencere != nullptr);
    bak("nor when the program is to close, which can still be answered with no", !takasDurdurur() && takasPencere != nullptr);
    takasBekler = 0;
    durumPencere = takasPencere;
    agGeciyor = true;
    bak("Esc in the window of the network while it is changed: the window stays", !esc() && takasPencere != nullptr);
    agGeciyor = false;
    durumPencere = nullptr;
    // a node that is silent for a while, and one whose network is known only later
    const HWND pencere = takasPencere;
    auto ag = [](const char* ad, bool var, bool cevap) {
      std::lock_guard<std::mutex> k(agKilit);
      agAgi = ad;
      agAgiVar = var;
      agCevapli = cevap;
    };
    ag("attack-test-1", true, true);
    takasYerim = simdikiKasa();
    ag("", false, false);
    parolaYer = takasYerim;
    parolaDolu = false;
    parolaYeriYazi();
    bak("a silent node does not make a known place unknown", parolaYer == takasYerim && yerSusuyor(parolaYer) && !baskaYer(parolaYer) && !takasYerEski());
    ag("", false, true);
    bak("a node that answers and names no network we know is another place", !yerSusuyor(parolaYer) && baskaYer(parolaYer));
    takasYerim = parolaYer = simdikiKasa();
    parolaDolu = true;
    takasKur(TG_ILANLAR);
    SetWindowTextW(takasA[0], L"attack-pass-1");
    masaBekci.ayrildi = true;
    ag("attack-test-1", true, true);
    bak("the network becomes known: the desk does nothing, keeps the password and does not speak of a change",
        takasYerDegisti() && takasPencere == pencere && takasYerim.belli && GetWindowTextLengthW(takasA[0]) == 13 && takasSoz == D(L"Ağ şimdi belli oldu. Hiçbir şey yapılmadı. Üstteki satıra bak, sonra düğmeye bir daha bas.") && !takasYerDegisti());
    bak("and still knows that its user has left the computer", masaBekci.ayrildi);
    masaBekci.ayrildi = false;
    bak("the same in a room", parolaYerDegisti() && parolaDolu && parolaYer.belli && !parolaYerDegisti());
    ag("", false, true);
    takasYerim = simdikiKasa();
    takasKur(TG_TAKASLAR);
    SetWindowTextW(takasA[0], L"attack-pass-1");
    ag("attack-test-1", true, true);
    bak("the same in the view with the swaps, which stays", takasYerDegisti() && takasG == TG_TAKASLAR && takasYerim.belli && GetWindowTextLengthW(takasA[0]) == 13);
    ag("", false, true);
    takasYerim = parolaYer = simdikiKasa();
    takasYerim.hesap++;
    parolaYer.hesap++;
    takasKur(TG_ILANLAR);
    takasSoz.clear();
    odaDurumYazi.clear();
    SetWindowTextW(takasA[0], L"attack-pass-1");
    bak("only the account is another one, and the network still not known: the press stops, and the sentence is about the account",
        takasYerDegisti() && GetWindowTextLengthW(takasA[0]) == 13 && takasSoz == D(L"Bu sırada ağ ya da hesap değişti. Üstteki yeni haline bak, sonra yeniden dene.") && parolaYerDegisti() && odaDurumYazi == D(L"HATA: Bu sırada ağ ya da hesap değişti. Hiçbir şey yapılmadı. Parolanın altındaki yeni haline bak, sonra yeniden dene."));
    parolaDolu = false;
    ag("", false, false);
    {
      const std::wstring susuyor = odaSusYazi();
      agAciliyor = true;
      const std::wstring aciliyor = odaSusYazi();
      agAciliyor = false;
      agAcilamadi = true;
      const std::wstring acilamadi = odaSusYazi();
      agAcilamadi = false;
      bak("a node that opens its chain, or could not start, is not called silent", susuyor != aciliyor && susuyor != acilamadi && aciliyor != acilamadi && susuyor == odaSusYazi());
    }
    {
      const std::string kim = "jj1qqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqlnm62e";
      izleAdres = kim;
      const bool baskasi = !izlenen().empty();
      agOdul = jj1Hex(kim);
      bak("a watched address that is this node's own is not another computer", baskasi && izlenen().empty());
      agOdul.clear();
      izleAdres.clear();
    }
    // work whose room was left: no sentence goes under, and its fee is not asked about in another room
    odaKalan.clear();
    odaBitti(odaNo - 1, "send", "a", 0, simdikiKasa());
    odaBitti(odaNo - 1, "send", "b", 1, simdikiKasa());
    bak("two results of rooms that were left are both kept", odaKalanAl() == L"a\nb" && odaKalan.empty());
    odaNo++;
    bak("the room in which the work began is gone", odaDuruyor(odaNo, ozPencere) && !odaDuruyor(odaNo - 1, ozPencere));
    DestroyWindow(takasPencere);
    CloseHandle(yaz);
    CloseHandle(oku);
  }
  { // a room can be left: above everything only during the passage, its panels above it, and they outlive it
    denemeKay = 30000;
    if (sabit.empty()) {
      varsayilanYer();
      boyutHesapla();
      sabitCiz();
    }
    auto bekle = [](const std::function<bool()>& oldu) {
      MSG m;
      for (const ULONGLONG son = GetTickCount64() + 20000; !oldu() && GetTickCount64() < son; Sleep(2))
        while (GetTickCount64() < son && PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) DispatchMessageW(&m);
      return oldu();
    };
    auto enUstte = [](HWND h) { return (GetWindowLongPtrW(h, GWL_EXSTYLE) & WS_EX_TOPMOST) != 0; };
    auto ustunde = [](HWND ust, HWND alt) { // ust lies above alt
      for (HWND h = alt; h; h = GetWindow(h, GW_HWNDPREV))
        if (h == ust) return true;
      return false;
    };
    auto gir = [&](int renk) {
      ozellikAc(renk);
      const bool yolda = sahne && ozPencere && enUstte(sahne) && enUstte(ozPencere);
      return bekle([] { return odaHazir && odaYaziBitti; }) && yolda;
    };
    Onay o;
    o.komut = "send";
    o.birim = 100000000;
    bak("a room: above everything during the passage", gir(0));
    bak("a room: like any other window after it", sahne && ozPencere && !enUstte(sahne) && !enUstte(ozPencere));
    bak("a room: the last check opens", onayPenceresi(0, o));
    { // the field has the ground of its box
      RECT r{};
      GetWindowRect(onayAlan, &r);
      MapWindowPoints(nullptr, onayPencere, (POINT*)&r, 2);
      uint32_t* px = nullptr;
      HDC dc;
      HBITMAP b = odaYuzey(dc, r.right - r.left, r.bottom - r.top, &px);
      const HBRUSH f = (HBRUSH)SendMessageW(onayPencere, WM_CTLCOLOREDIT, (WPARAM)dc, (LPARAM)onayAlan);
      const RECT ic{0, 0, r.right - r.left, r.bottom - r.top};
      FillRect(dc, &ic, f);
      GdiFlush();
      int fark = 0;
      for (int x : {2, (int)ic.right / 2, (int)ic.right - 3})
        for (int k : {0, 8, 16})
          fark = std::max(fark, std::abs((int)(px[(size_t)(ic.bottom / 2) * ic.right + x] >> k & 255) - (int)(onayPan.px[(size_t)(r.top + ic.bottom / 2) * onayPan.g + r.left + x] >> k & 255)));
      DeleteDC(dc);
      DeleteObject(b);
      bak("a field has the same ground as its box", fark <= 3);
    }
    bak("a room: it owns the last check, which is not above every program", ozPencere && GetWindow(onayPencere, GW_OWNER) == ozPencere && !enUstte(onayPencere));
    SetWindowPos(ozPencere, HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE); // as a click on the room does
    bak("a room: the last check stays above it", ustunde(onayPencere, ozPencere) && !enUstte(ozPencere));
    HWND panel = onayPencere;
    odaKapat();
    bak("a room: left from the front, with the passage above everything", sahne && enUstte(sahne) && enUstte(panel) && ustunde(panel, sahne));
    bak("a room: left, its panel is still there", bekle([] { return !sahne; }) && !ozPencere && IsWindow(panel) && onayPencere == panel && !GetWindow(panel, GW_OWNER));
    if (onayPencere) DestroyWindow(onayPencere);
    bool hazir = gir(1);
    onayPenceresi(1, o);
    panel = onayPencere;
    hazir = hazir && GetWindow(panel, GW_OWNER) == ozPencere && gir(2);
    bak("a room: another one opened, the panel is still there, and belongs to that one", hazir && ozRenk == 2 && IsWindow(panel) && onayPencere == panel && GetWindow(panel, GW_OWNER) == ozPencere && !enUstte(panel) && ustunde(panel, ozPencere));
    if (onayPencere) DestroyWindow(onayPencere);
    onayPenceresi(2, o);
    panel = onayPencere;
    denemeArkada = true;
    odaKapat();
    bak("a room: not in front, it closes at once and without the passage", !sahne && !ozPencere && !odaKapaniyor);
    bak("a room: and its panel is still there", IsWindow(panel) && onayPencere == panel);
    if (onayPencere) DestroyWindow(onayPencere);
    denemeArkada = false;
    hazir = gir(3);
    denemeArkada = true;
    onayPenceresi(3, o);
    bak("a room that is not in front owns no new panel", hazir && onayPencere && !GetWindow(onayPencere, GW_OWNER) && enUstte(onayPencere));
    if (onayPencere) DestroyWindow(onayPencere);
    // a result that came while another program was in front is not lost with the room; one that was seen is not said again
    odaKalan.clear();
    odaSonuc("send", "done one", 1, simdikiKasa());
    odaKapat();
    bak("a room: closed from behind, its result is kept", !sahne && odaKalan.size() == 1 && odaKalan[0].oda == 3 && odaKalan[0].yazi == L"done one");
    denemeArkada = false;
    hazir = gir(1);
    denemeArkada = true;
    odaKalan.assign(1, {1, L"done one"}); // the room has shown the one before
    odaSonuc("msg-send", "done three", 1, simdikiKasa());
    odaKalanSatiri(3); // that there is news in another room is no result
    bak("the program closes while a room is behind another program: what waits and what stands there are both said, once", hazir && odaKalanAl() == L"done one\ndone three" && odaKalanAl().empty());
    odaKalan.assign(1, {3, L"done one"});
    denemeArkada = false;
    hazir = gir(3);
    odaKalanGoster();
    bak("it says it when it is opened again", hazir && odaDurumYazi == L"done one" && odaKalan.empty());
    denemeArkada = true;
    odaKapat();
    bak("and once is enough", !sahne && odaKalan.empty());
    denemeArkada = false;
    hazir = gir(1);
    denemeArkada = true;
    odaSonuc("send", "done two", 1, simdikiKasa());
    SendMessageW(ozPencere, WM_ACTIVATE, WA_ACTIVE, 0);
    odaKapat();
    bak("a result that was looked at is not kept", hazir && !sahne && odaKalan.empty());
    denemeArkada = false;
    // panels that are open already belong to the room that is entered; the window of a site's request to none
    onayPenceresi(0, o);
    {
      std::lock_guard<std::mutex> k(kapiKilit);
      kapiSiradaki.no = "r1";
      kapiSiradaki.site = "defter.jj";
      kapiSiradaki.tur = "kimlik";
    }
    const bool disarida = enUstte(onayPencere) && !GetWindow(onayPencere, GW_OWNER);
    hazir = gir(0);
    bak("a panel from outside belongs to the room that is entered", hazir && disarida && GetWindow(onayPencere, GW_OWNER) == ozPencere && !enUstte(onayPencere) && ustunde(onayPencere, ozPencere));
    kapiPenceresiAc();
    bak("the request of a site belongs to no room", kapiPencere && !GetWindow(kapiPencere, GW_OWNER) && enUstte(kapiPencere));
    // the user has gone to another program during the passage: the room and its panel go below it
    {
      HWND baska = CreateWindowExW(WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW, L"STATIC", L"", WS_POPUP, denemeKay, 0, 10, 10, nullptr, nullptr, ornek, nullptr);
      SetWindowPos(baska, HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW);
      SetWindowPos(sahne, HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
      const bool once = ustunde(ozPencere, baska);
      odaArkayaKoy(baska);
      bak("a room goes below another program with its panel", once && ustunde(baska, onayPencere) && ustunde(onayPencere, ozPencere) && ustunde(ozPencere, sahne));
      DestroyWindow(baska);
    }
    // back from another program the keyboard is where it was
    auto gidipGel = [](HWND h) {
      SendMessageW(h, WM_ACTIVATE, WA_INACTIVE, 0);
      SetFocus(nullptr);
      SendMessageW(h, WM_ACTIVATE, WA_ACTIVE, 0);
      return GetFocus();
    };
    if (kapiPencere) DestroyWindow(kapiPencere);
    SetFocus(onayAlan);
    bak("the keyboard comes back: a panel", gidipGel(onayPencere) == onayAlan);
    if (onayPencere) DestroyWindow(onayPencere);
    SetFocus(ozAlan[1]);
    bak("the keyboard comes back: a room", GetFocus() == ozAlan[1] && gidipGel(ozPencere) == ozAlan[1]);
    SetFocus(ozAlan[1]);
    SendMessageW(ozPencere, WM_ACTIVATE, WA_INACTIVE, 0);
    EnableWindow(ozAlan[1], FALSE);
    SetFocus(nullptr);
    SendMessageW(ozPencere, WM_ACTIVATE, WA_ACTIVE, 0);
    bak("the keyboard comes back: that field is closed, the first open one", GetFocus() == ozAlan[0]);
    EnableWindow(ozAlan[1], TRUE);
    // the room is switched on again before a question goes
    static int acikti = -1;
    const HHOOK kanca = SetWindowsHookExW(
        WH_CBT,
        [](int n, WPARAM w, LPARAM l) -> LRESULT {
          wchar_t sinif[16] = L"";
          if (n == HCBT_DESTROYWND && GetClassNameW((HWND)w, sinif, 16) && (!wcscmp(sinif, L"JJOnay") || !wcscmp(sinif, L"JJUcret"))) acikti = IsWindowEnabled(ozPencere);
          return CallNextHookEx(nullptr, n, w, l);
        },
        nullptr, GetCurrentThreadId());
    bool hepsi = kanca != nullptr;
    for (const wchar_t* t : {L"dogru", L"vazgec"}) {
      onayTur = t;
      acikti = -1;
      const bool c = onaySor(ozPencere, 0, o);
      hepsi = hepsi && acikti == 1 && c == !wcscmp(t, L"dogru") && IsWindowEnabled(ozPencere);
    }
    onayTur.clear();
    bak("the room is on again before the last check goes", hepsi);
    hepsi = kanca != nullptr;
    for (const wchar_t* t : {L"dugme", L"esc", L"kapat"}) {
      ucretTur = t;
      acikti = -1;
      const bool c = ucretSor(ozPencere, 0, L"0.05", L"x");
      hepsi = hepsi && acikti == 1 && c == !wcscmp(t, L"dugme") && IsWindowEnabled(ozPencere);
    }
    ucretTur.clear();
    bak("the room is on again before the question about the fee goes", hepsi);
    {
      static bool ikinci;
      ikinci = false;
      ucretTur = L"-";
      SetTimer(nullptr, 0, 60, [](HWND, UINT, UINT_PTR no, DWORD) {
        if (!ucretPencere) return;
        KillTimer(nullptr, no);
        SendMessageW(ucretPencere, WM_CLOSE, 0, 0);
        ucretTur = L"dugme";
        ikinci = ucretSor(ozPencere, 0, L"0.05", L"x");
      });
      const bool ilk = ucretSor(ozPencere, 0, L"0.05", L"x");
      ucretTur.clear();
      bak("a fee that was refused does not get the yes of the next question", !ilk && ikinci);
    }
    if (kanca) UnhookWindowsHookEx(kanca);
    if (sahne) DestroyWindow(sahne);
    // enlarged and above everything: the curtain goes with the picture, and comes back with it
    {
      const RECT ekran = gorusEkran;
      const float o0 = ol, h0 = hedefOl;
      ana = CreateWindowExW(WS_EX_LAYERED | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, L"STATIC", L"", WS_POPUP, denemeKay, 0, 16, 16, nullptr, nullptr, ornek, nullptr);
      ShowWindow(ana, SW_SHOWNOACTIVATE);
      gorusEkran = RECT{30000, 0, 31920, 1080};
      gorusKirp = ustte = true;
      ol = hedefOl = 1.6f;
      perdeAyarla();
      yerineOtur();
      const bool vardi = perde && IsWindowVisible(perde);
      hazir = gir(0);
      bak("a room: the curtain of the picture is gone", vardi && hazir && !IsWindowVisible(ana) && !IsWindowVisible(perde));
      perdeAyarla(); // as the way of the picture to a new size does (Büyüt beside the clock)
      yerineOtur();  // as "Hep üstte" there does
      bak("a room: and does not come back while it is open", hazir && !IsWindowVisible(perde));
      odaKapat();
      bak("a room: left, the curtain is just below the picture", bekle([] { return !sahne; }) && IsWindowVisible(ana) && IsWindowVisible(perde) && ustunde(ana, perde));
      DestroyWindow(perde);
      DestroyWindow(ana);
      perde = ana = nullptr;
      gorusKirp = ustte = false;
      ol = o0;
      hedefOl = h0;
      gorusEkran = ekran;
    }
  }
  { // the forms say what is so
    denemeKay = 30000;
    if (sabit.empty()) {
      varsayilanYer();
      boyutHesapla();
      sabitCiz();
    }
    auto ac = [](int renk) {
      seciliHesap = 0;
      ozellikAc(renk);
      MSG m;
      for (const ULONGLONG son = GetTickCount64() + 20000; !(odaHazir && odaYaziBitti) && GetTickCount64() < son; Sleep(2))
        while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) DispatchMessageW(&m);
    };
    const std::string kendi = "jj1qqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqlnm62e";
    // the first account is never called 0
    const std::wstring ana0 = D(L"Ana hesap");
    KapiIstek k;
    k.tur = "imzala";
    auto adli = [&](const std::wstring& y) { return (y.find(ana0) != std::wstring::npos || y.find(D(L"ana hesap")) != std::wstring::npos || y.find(L"(main account)") != std::wstring::npos) && y.find(L"esap 0") == std::wstring::npos && y.find(L"ccount 0") == std::wstring::npos; };
    kazmaAdres = kendi;
    kazmaYer = KasaYeri{};
    bak("the first account has a name: request of a site, mining", adli(kapiYerYazi(k)) && adli(kazmaSarti()));
    bak("the first account has a name: sentences of the wallet", adli(genis(turkceCikti("names", "WARNING: the name a.jj expires in 5 days (account 0); x\r\n", 0))) && adli(genis(hataTurkce("a.jj does not belong to this account (account 0); owner: b"))));
    bak("another account keeps its number", hesapAdi(3) == std::wstring(D(L"Hesap ")) + L"3");
    ac(3);
    odaListeKur("names", "a.jj  (account 0)  30 days\r\nb.jj  (account 2)  30 days\r\n", simdikiKasa());
    bak("the first account has a name: list", odaSatirlar.size() == 2 && odaSatirlar[0].orta == ana0 && odaSatirlar[1].orta == std::wstring(D(L"hesap ")) + L"2");
    {
      OdaSatir h;
      const std::wstring a = genis(kendi);
      bak("the first account has a name: transactions", hareketSatiri({L"2026-12-25 10:00", L"received", L"+1,00 JJ", a, L"fee 0,00 JJ", L"account 0", L"final"}, h) && h.orta.find(ana0) != std::wstring::npos &&
                                                            hareketSatiri({L"2026-12-25 10:00", L"received", L"+1,00 JJ", a, L"fee 0,00 JJ", L"account 2", L"final"}, h) && h.orta.find(hesapAdi(2)) != std::wstring::npos);
      hareketSatiri({L"2026-12-25 10:00", L"sent", L"-1,00 JJ", a, L"fee 0,10 JJ", L"account 0", L"final"}, h);
      bak("the account stands before the fee, whose end is cut on a small screen", h.orta.find(ana0) != std::wstring::npos && h.orta.find(L"0,1") != std::wstring::npos ? h.orta.find(ana0) < h.orta.find(L"0,1") : ingilizce && h.orta.find(ana0) < h.orta.find(L"0.1"));
      Onay o;
      o.birim = 500000000;
      o.ucretBirim = 100000;
      bak("the sentence of a payment begins with a capital letter", odemeSozu(o).find(ingilizce ? L" JJ. The main account" : L" JJ. Ana hesap") != std::wstring::npos);
      bak("inside an English sentence it has its article", !ingilizce || (hesapSoz(0) == L"the main account" && kazmaSarti().find(L"Main account") == std::wstring::npos));
    }
    {
      auto bilinmez = [](const char* komut, const char* c, DWORD kod) {
        bool b = false;
        turkceCikti(komut, c, kod, &b);
        return b;
      };
      bool hepsi = true;
      for (const char* k : {"send", "name-transfer", "msg-send", "mail-send"}) // it said so, was stopped, or ended without a word; and not: refused, or done
        hepsi &= bilinmez(k, "ERROR: NOT KNOWN: x\r\n", 1) && bilinmez(k, "HATA: x\r\n", 998) && bilinmez(k, "", 0xc0000005) && !bilinmez(k, "ERROR: wrong password\r\n", 1) && !bilinmez(k, "HATA: x\r\n", 999) && !bilinmez(k, "", 0);
      bak("whether it went is not known: from the answer of the wallet", hepsi && !bilinmez("name-register", "ERROR: NOT KNOWN: x\r\n", 1) && !bilinmez("balance", "", 1));
      const std::string gitti = "x -> y";
      const std::string soz = D("HATA: Gidip gitmediği bilinmiyor. Yeniden gönderirsen karşı tarafa iki kez ulaşabilir.");
      bak("not known whether a message went: not sent to a list that never shows it", gonderiSozu(gitti, true) == soz && gonderiSozu(gitti, false) == gitti);
    }
    // what is missing is named; the button is quiet until nothing is
    ac(1);
    auto eksik = [](const wchar_t* ne) { return odaEksikYazi == ne; };
    bak("missing: the recipient", eksik(D(L"Kime (isim ya da jj1 adres)")) == false && !odaEksikYazi.empty() && std::wstring(D(L"Kime (isim ya da jj1 adres)")).rfind(odaEksikYazi + L" (", 0) == 0);
    SetWindowTextW(ozAlan[0], L"ayse");
    bak("missing: the text", eksik(D(L"Mesaj")));
    auto harf = [](HWND h, const wchar_t* y) {
      for (; *y; y++) SendMessageW(h, WM_CHAR, *y, 0);
    };
    harf(ozAlan[1], L"selam");
    bak("to a name: the first press asks for its address, so nothing is missing", eksik(L""));
    SetWindowTextW(ozAlan[0], genis(kendi).c_str());
    bak("missing: the password", eksik(D(L"Kasa parolas\u0131")));
    auto dugme = [&](double& karsitlik) { // draws the main button: is it filled with the colour, and can its text be read
      RECT r;
      GetClientRect(ozAna, &r);
      HDC dc;
      uint32_t* px = nullptr;
      HBITMAP bm = odaYuzey(dc, r.right, r.bottom, &px);
      DRAWITEMSTRUCT di{};
      di.hwndItem = ozAna;
      di.hDC = dc;
      di.rcItem = r;
      odaDugmeCiz(&di);
      GdiFlush();
      auto L = [](uint32_t p) { return 0.2126 * pow((p >> 16 & 255) / 255., 2.2) + 0.7152 * pow((p >> 8 & 255) / 255., 2.2) + 0.0722 * pow((p & 255) / 255., 2.2); };
      std::vector<double> ls;
      double doygun = 0;
      for (int y = r.bottom / 4; y < r.bottom * 3 / 4; y++)
        for (int x = r.right / 6; x < r.right * 5 / 6; x++) {
          const uint32_t p = px[(size_t)y * r.right + x];
          ls.push_back(L(p));
          doygun += abs((int)(p >> 8 & 255) - (int)(p >> 16 & 255));
        }
      doygun /= ls.size();
      std::sort(ls.begin(), ls.end());
      karsitlik = (ls.back() + 0.05) / (ls[ls.size() / 2] + 0.05);
      DeleteDC(dc);
      DeleteObject(bm);
      return doygun;
    };
    double k0 = 0, k1 = 0;
    const double sonuk = dugme(k0);
    auto altinda = [] { return odaPx[(size_t)(odaAnaYeri.bottom + ow(4)) * penW + (odaAnaYeri.left + odaAnaYeri.right) / 2]; };
    const uint32_t isiksiz = altinda();
    harf(ozParola, L"abc");
    bak("light below the button only when nothing is missing", altinda() != isiksiz && isiksiz == odaTemel[(size_t)(odaAnaYeri.bottom + ow(4)) * penW + (odaAnaYeri.left + odaAnaYeri.right) / 2]);
    bak("nothing is missing", eksik(L""));
    const double dolu = dugme(k1);
    bak("the button has its colour only when nothing is missing", dolu > 60 && sonuk < 40);
    bak("its text can be read meanwhile", k0 >= 4.5);
    // a field is a dark box with an edge that can be seen
    {
      auto L = [&](int x, int y) {
        const uint32_t p = odaPx[(size_t)y * penW + x];
        return 0.2126 * pow((p >> 16 & 255) / 255., 2.2) + 0.7152 * pow((p >> 8 & 255) / 255., 2.2) + 0.0722 * pow((p & 255) / 255., 2.2);
      };
      bool kutu = true;
      auto bakKutu = [&](const RECT& r) {
        int iyi = 0, n = 0;
        for (int x = r.left + ow(20); x < r.right - ow(20); x += 7, n++) {
          double kenar = 0;
          for (int y = r.top - ow(8) - 2; y <= r.top - ow(8) + 2; y++) kenar = std::max(kenar, L(x, y));
          const double ic = L(x, r.top - ow(3)), dis = L(x, r.top - ow(8) - 4);
          iyi += (kenar + 0.05) / (ic + 0.05) >= 3 && ic < dis * 0.7 && 1.05 / (ic + 0.05) >= 4.5;
        }
        kutu &= n > 5 && iyi >= n * 9 / 10;
      };
      for (int i = 0; i < 3; i++)
        if (odaAlanAcik[i]) bakKutu(odaAlanYeri[i]);
      bakKutu(odaParolaYeri);
      bakKutu(odaHesapYeri);
      bak("a field is a dark box with an edge", kutu);
    }
    // what was sent leaves the fields, and nothing else does
    gidenSil({"msg-send", kendi, "selam"});
    bak("sent: the text goes, the recipient stays", alanOku(ozAlan[1]).empty() && alanOku(ozAlan[0]) == kendi);
    SetWindowTextW(ozAlan[1], L"yeni");
    gidenSil({"msg-send", kendi, "selam"});
    bak("sent: another text that stands there by now stays", alanOku(ozAlan[1]) == "yeni");
    // a password does not wait for somebody else
    {
      auto dolu = [] { return GetWindowTextLengthW(ozParola) > 0; };
      const std::wstring uzun = D(L"Pencere iki dakika arkada kaldı, parola silindi. Yeniden yaz."), ayrildi = D(L"Bilgisayardan ayrıldın, parola silindi. Yeniden yaz.");
      auto notlar = [] { // the note beside the button, as it is drawn
        std::vector<uint32_t> p;
        for (int y = odaAnaYeri.top; y < odaAnaYeri.bottom; y++) p.insert(p.end(), odaPx + (size_t)y * penW + odaAnaYeri.right + ow(26), odaPx + (size_t)y * penW + penW - ow(154));
        return p;
      };
      auto git = [](WPARAM ne) { anaIslem(nullptr, WM_WTSSESSION_CHANGE, ne, 0); };
      auto saat = [](ULONGLONG t) { parolaBekci(t, false); };
      auto dolu2 = [] { return GetWindowTextLengthW(kP1) > 0 || GetWindowTextLengthW(kP2) > 0; };
      const std::vector<uint32_t> bos = notlar();
      SetWindowTextW(ozAlan[1], L"");
      odaEksikBak(); // a field with many lines does not say that it was filled by the program
      const std::vector<uint32_t> metin = notlar();
      SetWindowTextW(ozAlan[1], L"taslak");
      SetWindowTextW(ozParola, L"");
      const std::vector<uint32_t> parola = notlar();
      bak("what is missing is drawn beside the button", bos != metin && metin != parola && bos != parola);
      SetWindowTextW(ozParola, L"abc");
      saat(1000);
      saat(999000);
      bak("the password stays while the room is in front", dolu());
      denemeArkada = true;
      saat(1000000);
      saat(1119999);
      const bool once = dolu();
      denemeArkada = false;
      saat(1119999);
      denemeArkada = true;
      saat(1120000);
      saat(1239999);
      bak("less than two minutes behind, and again: it stays", once && dolu());
      Onay o;
      o.komut = "send";
      o.birim = 100000000;
      onayPenceresi(1, o);
      saat(1240000);
      bak("a question stands open: it stays", onayPencere && dolu());
      DestroyWindow(onayPencere);
      saat(1240000);
      bak("two minutes behind: the password goes, the text stays, and it says why", !dolu() && alanOku(ozAlan[1]) == "taslak" && odaParolaSoz == uzun && eksik(D(L"Kasa parolası")));
      const std::vector<uint32_t> neden = notlar();
      bak("and the reason is drawn in place of what is missing", neden != parola && neden != bos);
      denemeArkada = false;
      harf(ozParola, L"abc");
      bak("the reason goes with the first letter", dolu() && odaParolaSoz.empty() && notlar() == bos);
      bool hepsi = true;
      for (WPARAM ne : {WTS_SESSION_LOCK, WTS_CONSOLE_DISCONNECT, WTS_REMOTE_DISCONNECT}) {
        SetWindowTextW(ozParola, L"abc");
        git(ne);
        hepsi &= !dolu() && odaParolaSoz == ayrildi;
      }
      SetWindowTextW(ozParola, L"abc");
      anaIslem(nullptr, WM_POWERBROADCAST, PBT_APMSUSPEND, 0);
      bak("locked, disconnected or asleep: the password goes at once", hepsi && !dolu() && odaParolaSoz == ayrildi);
      SetWindowTextW(ozParola, L"abc");
      git(WTS_SESSION_UNLOCK);
      saat(1300000);
      bak("coming back takes nothing", dolu() && !odaBekci.ayrildi && odaParolaSoz.empty());
      SetWindowTextW(ozParola, L"");
      onayPenceresi(1, o);
      git(WTS_SESSION_LOCK);
      DestroyWindow(onayPencere);
      SetWindowTextW(ozParola, L"abc");
      saat(1300500);
      bak("locked while the field was empty and a question open: what is typed afterwards stays", dolu() && odaParolaSoz.empty());
      onayPenceresi(1, o);
      git(WTS_SESSION_LOCK);
      saat(1301000); // unlocked, the question in front again
      const bool durdu = dolu();
      DestroyWindow(onayPencere);
      saat(1302000);
      bak("locked while a question stood open: it goes after that, also in front", durdu && !dolu() && odaParolaSoz == ayrildi);
      SetWindowTextW(ozParola, L"abc");
      beklenen++;
      git(WTS_SESSION_LOCK);
      const bool isde = dolu() && odaParolaSoz.empty();
      SetWindowTextW(ozParola, L""); // the job empties it at its end
      beklenen--;
      SetWindowTextW(ozParola, L"yeni"); // typed before the next look
      saat(1303000);
      bak("locked during a job: nothing is asked for again after it, and what is typed then stays", isde && odaParolaSoz.empty() && alanOku(ozParola) == "yeni");
      SetWindowTextW(ozParola, L"");
      git(WTS_SESSION_LOCK);
      SetWindowTextW(ozParola, L"yeni");
      saat(1303500);
      bak("locked with an empty field: what is typed after that stays", alanOku(ozParola) == "yeni");
      { // the job itself has emptied the field
        SetWindowTextW(ozParola, L"");
        {
          const Iste iste;
          odaEksikBak();
          bak("while a job runs no password is missing", eksik(L""));
          SetWindowTextW(ozParola, L"abc");
          git(WTS_SESSION_LOCK);
          bak("and one that it uses is not said to be missing", dolu() && odaParolaSoz.empty());
          SetWindowTextW(ozParola, L"");
          odaIsteNo--;
          odaEksikBak();
          bak("a job of another room asks for nothing here", eksik(D(L"Kasa parolası")));
        }
        odaEksikBak();
      }
      bak("after it, it is", eksik(D(L"Kasa parolası")));
      { // why it was emptied is said before what else is missing
        SetWindowTextW(ozAlan[1], L"");
        odaEksikBak();
        const std::vector<uint32_t> metinsiz = notlar();
        SetWindowTextW(ozParola, L"abc");
        git(WTS_SESSION_LOCK);
        bak("the reason, with another field empty too", !dolu() && notlar() != metinsiz);
        SetWindowTextW(ozAlan[1], L"taslak");
        SetWindowTextW(ozAlan[0], L"ayse");
        odaParolaSoz.clear();
        odaYenile();
        const std::vector<uint32_t> isimle = notlar();
        SetWindowTextW(ozParola, L"abc");
        git(WTS_SESSION_LOCK);
        bak("the reason, with a name whose address was not asked yet", !dolu() && eksik(L"") && notlar() != isimle);
        SetWindowTextW(ozAlan[0], genis(kendi).c_str());
      }
      auto cevapli = [](bool c) {
        std::lock_guard<std::mutex> k(agKilit);
        agCevapli = c;
      };
      { // the dialog of the folder: the password is in use
        cevapli(true); // of a silent node the press asks nothing (parolaYerDegisti)
        ac(3);
        int s = 0;
        while (s < 5 && !(OZELLIK[3].komut[s] && !strcmp(OZELLIK[3].komut[s], "#klasor"))) s++;
        bak("the tab of the folder", s < 5);
        odaSekmeSec(s);
        SetWindowTextW(ozParola, L"abc");
        bool durdu2 = false;
        denemeKlasor = [&] {
          git(WTS_SESSION_LOCK);
          saat(1303900);
          durdu2 = dolu() && odaParolaSoz.empty();
          return std::wstring(L"C:\\yok");
        };
        ozCalistir(s);
        denemeKlasor = nullptr;
        saat(1304000);
        bak("locked while the folder is chosen: nobody says that the password is asked for again", durdu2 && !dolu() && odaParolaSoz.empty());
        ac(1);
        SetWindowTextW(ozAlan[0], genis(kendi).c_str());
        SetWindowTextW(ozAlan[1], L"taslak");
      }
      { // a name is being bought
        ac(3);
        isimSuruyor = true;
        odaEksikBak();
        const bool sakin = eksik(isimSuruyorSozu());
        ozCalistir(0);
        cevapli(false);
        bak("no second name at the same time: the button is quiet and says so", OZELLIK[3].komut[0] && !strcmp(OZELLIK[3].komut[0], "name-register") && sakin && odaDurumYazi == isimSuruyorSozu());
        isimSuruyor = false;
        { // it has ended, and its result was not taken yet: there is room for one
          std::lock_guard<std::mutex> kl(isimKilit);
          isimSonuc = "HATA: isim 5";
          isimKod = 1;
        }
        odaDurum(L"");
        odaEksikBak();
        bool dolu3 = eksik(isimSuruyorSozu());
        cevapli(true);
        ozCalistir(0);
        cevapli(false);
        bak("nor before it was said how the first one ended", dolu3 && odaDurumYazi == isimSuruyorSozu() && isimVar());
        {
          const Iste iste;
          odaIsteNo--; // a question of a room that was left (the fee) stands there
          SendMessageW(ozPencere, WM_APP + 5, 0, 0);
        }
        bak("and a question of another room does not hold that up", odaDurumYazi.rfind(L"HATA: isim 5", 0) == 0 && !isimVar() && !eksik(isimSuruyorSozu()));
        { // what became of the text that stands there, below what the next press is answered with
          const std::wstring belki = genis(D("HATA: Gidip gitmediği bilinmiyor. Yeniden gönderirsen karşı tarafa iki kez ulaşabilir."));
          auto altta = [&] { return odaDurumYazi.size() > belki.size() + 1 && odaDurumYazi.compare(odaDurumYazi.size() - belki.size() - 1, std::wstring::npos, L"\n" + belki) == 0; };
          ac(0);
          cevapli(true);
          SetWindowTextW(ozAlan[0], L"ayse");
          SetWindowTextW(ozAlan[1], L"50");
          isVer(0, "send", 0, {L"ayse", L"50"});
          odaBitti(odaNo, "send", dar(belki), 1, simdikiKasa(), true);
          SetWindowTextW(ozParola, L"");
          ozCalistir(0);
          bak("perhaps sent, and pressed again without the password: that still stands there", altta());
          SetWindowTextW(ozParola, L"abc");
          ozCalistir(0);
          bak("refused: too", altta() && odaDurumYazi.rfind(D(L"Önce kasa parolanı yaz."), 0) != 0);
          { // the wallet refuses the next attempt: that nobody knows it of the one before stays, and what was only refused does not pile up
            auto dene = [&](const wchar_t* c, bool belirsiz = false) {
              odaDurum(L""); // the press puts another sentence there first
              isVer(0, "send", 0, {L"ayse", L"50"});
              odaBitti(odaNo, "send", dar(c), 1, simdikiKasa(), belirsiz);
              odaIsSozuAlta(0);
            };
            dene(belki.c_str(), true);
            dene(L"HATA: bir");
            bool dur = odaDurumYazi == L"HATA: bir\n" + belki;
            dene(L"HATA: iki");
            bak("perhaps sent, and the next attempt refused by the wallet: both are said, and once", dur && isSozu(0, 0) == L"HATA: iki\n" + belki && odaDurumYazi == isSozu(0, 0));
            const std::wstring iki = isSozu(0, 0);
            isVer(0, "send", 0, {L"ayse", L"50"});
            bak("and both are kept for a room that was left", isBit(0, "send", 1, L"HATA: iki") == iki);
            const auto kalan = odaKalan;
            odaKalan.clear();
            odaDurum(L"");
            isVer(0, "send", 0, {L"ayse", L"50"});
            odaBitti(odaNo - 1, "send", "HATA: iki", 1, simdikiKasa()); // its room was left, and stands there again
            bak("the same where the room was left", odaDurumYazi.rfind(iki, 0) == 0 && odaDurumYazi.find(belki, iki.size()) == std::wstring::npos && odaDurumYazi.find(L"HATA: iki", 5) == std::wstring::npos);
            odaKalan = kalan;
            isVer(0, "send", 0, {L"ayse", L"51"});
            isBit(0, "send", 1, L"HATA: bir");
            dur = isSozu(0, 0) == L"HATA: bir";
            odaIsler[0].clear();
            dene(belki.c_str(), true);
            isVer(0, "send", 0, {L"ayse", L"50"});
            dur &= isSozu(0, 0).empty() && !odadaBekler(0); // it runs: nothing is said of it yet, and its text does not wait
            isBit(0, "send", 0, L"");
            isVer(0, "send", 0, {L"ayse", L"50"});
            isBit(0, "send", 1, L"HATA: bir");
            bak("not for another text, nor after one that was sent", dur && isSozu(0, 0) == L"HATA: bir");
            odaIsler[0].clear();
            // the tabs of the names share a field
            isVer(3, "name-transfer", 4, {L"abc", L"jj1x"});
            isBit(3, "name-transfer", 1, belki, true);
            isVer(3, "name-register", 0, {L"abc"});
            isBit(3, "name-register", 1, L"HATA: bir");
            dur = isSozu(3, 4) == belki && isSozu(3, 0) == L"HATA: bir";
            isAlan(3, 0, L"abcd", 0);
            bak("a name refused in one tab: what is said in the other one stays, until the name is changed", dur && isSozu(3, 4).empty() && isSozu(3, 0).empty());
            odaIsler[3].clear();
          }
          isVer(0, "send", 0, {L"ayse", L"50"});
          isBit(0, "send", 0, L"");
          odaDurum(L"");
          SetWindowTextW(ozParola, L"abc");
          static bool sorulurken;
          sorulurken = false;
          denemeBeklerken = [] { sorulurken = odadaBekler(0); };
          ozCalistir(0);
          bak("sent, and the same once more is being asked about: its text is one that was not sent", sorulurken);
          bak("sent, and the same once more is refused: the text waits, with that sentence", odadaBekler(0) && !isSozu(0, 0).empty() && isSozu(0, 0) == odaDurumYazi);
          odaIsler[0].clear();
          isVer(0, "send", 0, {L"ayse", L"50"});
          isBit(0, "send", 0, L"");
          const std::optional<OdaIs> e = isBirak(0, "send");
          bool geri = e && odadaBekler(0);
          isGeriKoy(0, e, odaNo - 1);
          bak("a no from a room that was left: what stands in the new one was written anew", odadaBekler(0) && odaIsler[0].empty());
          isGeriKoy(0, e, odaNo);
          geri &= !odadaBekler(0);
          isBirak(0, "send");
          SetWindowTextW(ozAlan[1], L"51"); // written on while the question stood there
          isGeriKoy(0, e, odaNo);
          bak("a no puts back that it was sent, but only for the same text", geri && odadaBekler(0) && odaIsler[0].empty());
          odaIsler[0].clear();
          ac(1);
          odaTaslak[0].var = true; // and when its room was left: the text that waits there
          odaTaslak[0].alan = {L"ayse", L"50"};
          geri = odadaBekler(0);
          isGeriKoy(0, e, odaNo - 1);
          bak("the same for the text of a room that was left", geri && !odaTaslak[0].var && !odadaBekler(0));
          odaIsler[0].clear();
          SetWindowTextW(ozAlan[0], L"ayse");
          SetWindowTextW(ozAlan[1], L"metin");
          isVer(1, "msg-send", 0, {L"ayse", L"metin"});
          odaBitti(odaNo, "msg-send", dar(belki), 1, simdikiKasa(), true);
          ozCalistir(0);
          bak("a message: below the answer about its recipient", altta());
          odaIsler[1].clear();
          cevapli(false);
        }
        ac(1);
        SetWindowTextW(ozAlan[0], genis(kendi).c_str());
        SetWindowTextW(ozAlan[1], L"taslak");
      }
      // the other windows
      takasAc();
      auto masa = [] { return takasA[0] && GetWindowTextLengthW(takasA[0]) > 0; };
      takasKur(TG_ILANLAR);
      if (takasA[0]) {
        SetWindowTextW(takasA[0], L"abc");
        denemeArkada = true;
        saat(1400000);
        saat(1519999);
        const bool kaldi = masa();
        saat(1520000);
        bak("the swap desk: two minutes", kaldi && !masa() && takasSoz == uzun);
        denemeArkada = false;
        SetWindowTextW(takasA[0], L"abc");
        bak("the swap desk: its reason goes with the first letter", takasSoz.empty());
        git(WTS_SESSION_LOCK);
        bak("the swap desk: locked", !masa() && takasSoz == ayrildi);
      } else bak("the swap desk has its password field", false);
      takasKur(TG_ILANVER);
      if (takasA[0] && takasA[2]) {
        SetWindowTextW(takasA[0], L"5");
        SetWindowTextW(takasA[2], L"abc");
        git(WTS_SESSION_LOCK);
        bak("the swap desk: only its password", alanOku(takasA[0]) == "5" && alanOku(takasA[2]).empty());
        SetWindowTextW(takasA[0], L"6");
        bak("the swap desk: an amount does not take the reason away", takasSoz == ayrildi);
        SetWindowTextW(takasA[2], L"a");
        bak("the swap desk: a letter of the password does", takasSoz.empty());
      } else bak("the offer form has its password field", false);
      takasKur(TG_ILANIM);
      if (takasA[2]) {
        SetWindowTextW(takasA[2], L"abc");
        git(WTS_SESSION_LOCK);
        bak("the swap desk: taking an offer back", alanOku(takasA[2]).empty() && takasSoz == ayrildi);
        SetWindowTextW(takasA[2], L"abc");
        beklenen++;
        git(WTS_SESSION_LOCK);
        takasKur(TG_ILANIM); // a new field
        beklenen--;
        SetWindowTextW(takasA[2], L"yeni");
        saat(1530000);
        bak("the swap desk: what is typed into a new field stays", alanOku(takasA[2]) == "yeni");
        beklenen++;
        git(WTS_SESSION_LOCK);
        SetWindowTextW(takasA[2], L"");
        beklenen--;
        SetWindowTextW(takasA[2], L"yeni");
        saat(1530100);
        bak("the swap desk: or into the same one after a job", alanOku(takasA[2]) == "yeni");
        SetWindowTextW(takasA[2], L"");
        beklenen++;
        git(WTS_SESSION_LOCK);
        beklenen--;
        SetWindowTextW(takasA[2], L"yeni");
        saat(1530150);
        bak("the swap desk: locked during a job with nothing typed, what comes later stays", alanOku(takasA[2]) == "yeni");
      } else bak("the form that takes an offer back has its password field", false);
      takasKur(TG_ILANVER);
      if (takasA[0] && takasA[2]) {
        SetWindowTextW(takasA[2], L"abc");
        beklenen++;
        git(WTS_SESSION_LOCK);
        takasKomut(TK_YON); // the same password in a new field
        const bool durur = alanOku(takasA[2]) == "abc";
        beklenen--;
        saat(1530200);
        bak("the swap desk: locked, and the form was made again: the password from before goes", durur && alanOku(takasA[2]).empty() && takasSoz == ayrildi);
      }
      takasKur(TG_ILANLAR);
      if (takasA[0]) {
        const bool devam = takasDevam;
        SetWindowTextW(takasA[0], L"abc");
        beklenen++;
        git(WTS_SESSION_LOCK);
        takasDevam = true;
        takasKaydir(1);
        const bool durur = masa();
        beklenen--;
        saat(1530300);
        bak("the swap desk: locked, and the list was scrolled: the password from before goes", durur && !masa() && takasSoz == ayrildi);
        takasDevam = devam;
        takasBas = 0;
      }
      { // at 1366x768 and 150 % the place in the desk is 329 x 54 pixels, the letters 18
        Gdiplus::Graphics g(odaDC);
        Gdiplus::FontFamily aile(L"Segoe UI");
        Gdiplus::Font f(&aile, 18, Gdiplus::FontStyleRegular, Gdiplus::UnitPixel);
        bool iyi = true;
        for (const std::wstring& y : {uzun, ayrildi}) {
          Gdiplus::RectF o;
          g.MeasureString(y.c_str(), -1, &f, Gdiplus::RectF(0, 0, 329, 5000), &o);
          iyi &= o.Height <= 54;
        }
        bak("the swap desk: the reason fits on a small screen", iyi);
      }
      if (takasPencere) DestroyWindow(takasPencere);
      kapiSiradaki = KapiIstek{};
      kapiSiradaki.no = "1";
      kapiSiradaki.tur = "imzala";
      kapiPenceresiAc();
      if (kapiParola) {
        SetWindowTextW(kapiParola, L"abc");
        saat(1600000);
        const bool kaldi = GetWindowTextLengthW(kapiParola) > 0;
        git(WTS_SESSION_LOCK);
        bak("the request of a site: locked", kaldi && !GetWindowTextLengthW(kapiParola) && kapiPan.durum == ayrildi);
        beklenen++;
        git(WTS_SESSION_LOCK);
        beklenen--;
        SetWindowTextW(kapiParola, L"yeni");
        saat(1600100);
        const bool bosken = alanOku(kapiParola) == "yeni";
        beklenen++;
        git(WTS_SESSION_LOCK);
        SetWindowTextW(kapiParola, L"");
        beklenen--;
        SetWindowTextW(kapiParola, L"yeni");
        saat(1600200);
        bak("the request of a site: locked during a job, what is typed after it stays", bosken && alanOku(kapiParola) == "yeni");
      } else bak("the request of a site has its password field", false);
      kapiSoylendi = true;
      if (kapiPencere) DestroyWindow(kapiPencere);
      const std::string agAdi0 = agAgi; // a network for which there is no wallet
      const bool agVar0 = agAgiVar;
      agAgi = "bekci-test-1";
      agAgiVar = true;
      odaYenile();
      bak("no wallet: the button of a message is quiet, and a wallet is what is missing", kasaYok() && eksik(D(L"Cüzdan")));
      ac(3);
      odaSekmeSec([] {
        int s = 0;
        while (s < 4 && !(OZELLIK[3].komut[s] && !strcmp(OZELLIK[3].komut[s], "#ac"))) s++;
        return s;
      }());
      const bool sitesiz = eksik(D(L"Cüzdan"));
      SetWindowTextW(ozAlan[0], L"ayse");
      bak("no wallet: its own site is missing one, a name is not", sitesiz && eksik(L""));
      const bool var0 = agVar;
      const int maden0 = agMaden;
      agVar = true;
      agMaden = 0;
      ac(0);
      odaSekmeSec([] {
        int s = 0;
        while (s < 4 && !kazmaSekmesi(OZELLIK[0].komut[s])) s++;
        return s;
      }());
      const std::wstring kur = anaDugmeYazisi();
      agMaden = 1;
      {
        const int bekler0 = agBekler, hiz0 = agHiz;
        agBekler = 1;
        agHiz = 5;
        const std::wstring fare = kaziyorNotu();
        std::map<std::string, std::string> d = jsonAlanlar("{\"mining\":true,\"miningHeld\":5}");
        madenOku(d);
        const std::wstring ag = kaziyorNotu();
        const bool durur = !kazmaKivilcimi();
        d = jsonAlanlar("{\"mining\":true}");
        madenOku(d);
        bak("mining waits for the network: no sparks meanwhile", durur && kazmaKivilcimi());
        bak("mining waits for the network: said in place of the mouse and of the speed", ag == D(L"Kazma açık, ağı bekliyor: düğüm en yeni bloğa yetişince kazar.") && ag != fare && kaziyorNotu() == fare && fare == D(L"Kazma açık, şu an bekliyor: fare ve klavye bir dakika durunca kazar."));
        agBekler = bekler0;
        agHiz = hiz0;
      }
      bak("no wallet: the button of the mining tab says what it does", kur == D(L"Cüzdan kur") && anaDugmeYazisi() == std::wstring(D(L"Kazmayı durdur")));
      agMaden = 0;
      {
        std::vector<AgSecenek> liste(1);
        liste[0].kapi = agKapi + 1;
        liste[0].ad = "other";
        liste[0].acik = liste[0].deneme = true;
        liste[0].maden = 1;
        {
          std::lock_guard<std::mutex> k(agListeKilit);
          liste.swap(agListe);
        }
        const bool baska = !baskaKazan().empty();
        ozCalistir(odaSekme);
        bak("and does it while another network mines", baska && kasaPencere);
        if (kasaPencere) DestroyWindow(kasaPencere);
        std::lock_guard<std::mutex> k(agListeKilit);
        liste.swap(agListe);
      }
      agVar = var0;
      agMaden = maden0;
      ac(1);
      SetWindowTextW(ozAlan[0], genis(kendi).c_str());
      SetWindowTextW(ozAlan[1], L"taslak");
      kasaPenceresiAc();
      bool ayni = kasaPencere != nullptr;
      for (int n : {4, 0, 3}) { // the buttons at the bottom stand in one line, below the sentence
        kasaAdim(n);
        RECT a, b;
        GetWindowRect(kKur, &a);
        GetWindowRect(kVazgec, &b);
        POINT ust{0, a.top};
        ScreenToClient(kasaPencere, &ust);
        ayni = ayni && a.top == b.top && a.bottom == b.bottom && ust.y >= pw(kasaPan, 497 + KASA_SOZ);
      }
      bak("the making of a wallet: its buttons stand in one line, below the sentence", ayni);
      SetWindowTextW(kP1, L"12345678");
      SetWindowTextW(kP2, L"12345678");
      kasaNokta(false);
      git(WTS_SESSION_LOCK);
      bak("the making of a wallet: locked, and dots again", !GetWindowTextLengthW(kP1) && !GetWindowTextLengthW(kP2) && SendMessageW(kP1, EM_GETPASSWORDCHAR, 0, 0) && SendMessageW(kP2, EM_GETPASSWORDCHAR, 0, 0) && kasaPan.durum == ayrildi);
      auto noktali = [] { return SendMessageW(kP1, EM_GETPASSWORDCHAR, 0, 0) && SendMessageW(kP2, EM_GETPASSWORDCHAR, 0, 0); };
      kasaNokta(false);
      git(WTS_SESSION_LOCK);
      bak("the making of a wallet: locked with empty fields, dots again too", noktali());
      SetWindowTextW(kP1, L"");
      SetWindowTextW(kP2, L"");
      beklenen++;
      git(WTS_SESSION_LOCK);
      beklenen--;
      SetWindowTextW(kP1, L"yeni");
      saat(1640000);
      bak("the making of a wallet: locked during a job with nothing typed, what comes later stays", alanOku(kP1) == "yeni");
      SetWindowTextW(kP1, L"12345678");
      beklenen++;
      git(WTS_SESSION_LOCK);
      SetWindowTextW(kP1, L"");
      beklenen--;
      SetWindowTextW(kP1, L"yeni");
      saat(1650000);
      bak("the making of a wallet: locked during a job, what is typed after it stays", alanOku(kP1) == "yeni");
      SetWindowTextW(kP1, L"12345678");
      SetWindowTextW(kP2, L"12345678");
      kasaNokta(false);
      beklenen++;
      git(WTS_SESSION_LOCK);
      beklenen--;
      const std::wstring c0 = denemeCuzdan;
      denemeCuzdan = L"C:\\Windows\\System32\\timeout.exe"; // no wallet program: it fails
      kasaKurBas();
      denemeCuzdan = c0;
      const std::wstring neden2 = kasaPan.durum;
      saat(1700000);
      bak("the making of a wallet fails after a lock: why it failed stays", !dolu2() && neden2.rfind(D(L"Cüzdan kurulamadı. "), 0) == 0 && kasaPan.durum == neden2 && noktali());
      if (kasaPencere) DestroyWindow(kasaPencere);
      agAgi = agAdi0;
      agAgiVar = agVar0;
      odaYenile();
      { // Windows itself: the session is listened to, and the timer runs
        WNDCLASSW c{};
        c.hInstance = ornek;
        c.lpfnWndProc = korunan<anaIslem>;
        c.lpszClassName = L"JJBekciDene";
        RegisterClassW(&c);
        const HWND h = CreateWindowExW(WS_EX_TOOLWINDOW, c.lpszClassName, L"", WS_POPUP, denemeKay, 0, 16, 16, nullptr, nullptr, ornek, nullptr);
        bak("the session is listened to", bekciKur(h));
        SetWindowTextW(ozParola, L"abc");
        denemeArkada = true;
        odaBekci.geride = GetTickCount64() - PAROLA_GERIDE;
        MSG m;
        for (const ULONGLONG son = GetTickCount64() + 6000; dolu() && GetTickCount64() < son; Sleep(5))
          while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) DispatchMessageW(&m);
        bak("the timer runs", !dolu() && odaParolaSoz == uzun);
        DestroyWindow(h);
      }
      denemeArkada = false;
      odaBekci = Bekci{};
    }
    { // where the messages will stand: why there are none
      const bool vardi = agVar;
      const std::wstring kasa = denemeKasa;
      auto soz = [&](bool ag, const wchar_t* k) {
        agVar = ag;
        denemeKasa = k;
        ac(1);
        wchar_t t[300] = L"";
        GetWindowTextW(ozCikti, t, 300);
        return std::wstring(t);
      };
      wchar_t ben[MAX_PATH] = L"";
      GetModuleFileNameW(nullptr, ben, MAX_PATH); // a file that is there: it is not read
      bak("no node: the list of messages says so", soz(false, ben) == D(L"Düğüme ulaşılamadı. JJ ağı bu bilgisayarda çalışıyor mu?"));
      bak("no wallet: it says that", soz(true, L"C:\\no\\such\\wallet.json") == D(L"Henüz cüzdanın yok."));
      bak("both there: how to read them", soz(true, ben) == D(L"Mesajlarını görmek için Gelenler'e geç ve kasa parolanı yaz."));
      odaSaat();
      agVar = false;
      odaSaat();
      wchar_t t[300] = L"";
      GetWindowTextW(ozCikti, t, 300);
      bak("the node goes away: the list says so without being opened again", std::wstring(t) == D(L"Düğüme ulaşılamadı. JJ ağı bu bilgisayarda çalışıyor mu?"));
      agVar = vardi;
      denemeKasa = kasa;
      ac(1);
    }
    // the address of a recipient stands on the screen to its end, also in the tallest form; screens and scales
    {
      const int w0 = penW, h0 = penH, a0 = odaSekmeAlt;
      const float s0 = penS;
      ac(2);
      kimeBag = KimeBag{};
      kimeBag.yazilan = "ayse-yilmaz.jj";
      kimeBag.adres = kendi;
      KasaYeri uzunAg;
      uzunAg.belli = uzunAg.deneme = true;
      uzunAg.ag = "jj-test-net-of-the-longest-name1";
      kimeBag.soz = kimeSoz("ayse-yilmaz.jj", kendi, uzunAg); // the longest line a network can have
      uzunAg.ag = "jj-testnet-1";
      const std::wstring kisaSoz = kimeSoz("ayse-yilmaz.jj", kendi, uzunAg);
      const std::string enUzunSonuc = "HATA: " + std::string(D("Cüzdan programı bitmedi ve durduruldu. Bir şeyin gönderilip gönderilmediği bilinmiyor; yeniden denemeden önce Hareketler'e bak."));
      SetWindowTextW(ozAlan[0], L"ayse-yilmaz.jj");
      SetWindowTextW(ozAlan[1], L"konu");
      SetWindowTextW(ozAlan[2], L"metin");
      odaDurum(kimeBag.soz);
      kimeBag.yer = parolaYer;
      odaEksikBak();
      bak("the address was asked: the password is missing", eksik(D(L"Kasa parolası")));
      SetWindowTextW(ozAlan[0], L"mehmet");
      bak("another recipient: its address comes first, no password yet", eksik(L""));
      SetWindowTextW(ozAlan[0], L"ayse-yilmaz.jj");
      bool sigar = true, kisaSigar = true, sonucSigar = true, ustSigar = true, etiketSigar = true;
      std::string olmaz, sonucOlmaz;
      for (int oda : {2, 1}) {
        if (oda == 1) ac(1);
        for (const auto& e : {std::array<int, 3>{1920, 1080, 96}, {1920, 1080, 144}, {2560, 1440, 144}, {3840, 2160, 192}, {1366, 768, 96}, {1366, 768, 120}, {1366, 768, 144}}) {
          penW = e[0];
          penH = e[1];
          denemeDpi = e[2];
          penS = std::clamp(std::min(penW / 1920.f, penH / 1080.f), 0.5f, 2.4f);
          odaSekmeAlt = ow(300) + ow(56);
          odaYerlesim();
          const Gdiplus::RectF y = odaAltYer();
          Gdiplus::Graphics g(odaDC);
          Gdiplus::FontFamily aile(L"Segoe UI");
          Gdiplus::Font f(&aile, (float)oyazi(17), Gdiplus::FontStyleRegular, Gdiplus::UnitPixel);
          Gdiplus::RectF o;
          g.MeasureString(gorunen(kimeBag.soz).c_str(), -1, &f, Gdiplus::RectF(0, 0, y.Width, 5000), &o);
          const bool iyi = o.Height <= y.Height + 1 && y.GetBottom() <= penH - ow(72) && odaAlanYeri[oda].bottom - odaAlanYeri[oda].top >= ow(36);
          if (!iyi) olmaz += " " + std::to_string(oda) + ":" + std::to_string(e[0]) + "@" + std::to_string(e[2]) + " " + std::to_string((int)o.Height) + ">" + std::to_string((int)y.Height);
          g.MeasureString(gorunen(kisaSoz).c_str(), -1, &f, Gdiplus::RectF(0, 0, y.Width, 5000), &o);
          kisaSigar &= o.Height <= y.Height + 1 || (oda == 2 && e[1] == 768 && e[2] == 144);
          g.MeasureString(genisMetin(enUzunSonuc).c_str(), -1, &f, Gdiplus::RectF(0, 0, y.Width, 5000), &o);
          sonucSigar &= o.Height <= y.Height + 1;
          odaBaska = 15 & ~(1 << oda);
          odaAnaKutu = true;
          odaSecilen = 0;
          g.MeasureString(odaBaskaYazi().c_str(), -1, &f, Gdiplus::RectF(0, 0, (float)ow(894), 5000), &o);
          odaBaska = 0;
          odaAnaKutu = false;
          odaSecilen = -1;
          ustSigar &= o.Height <= ow(178) + 1;
          sigar &= iyi || (e[1] == 768 && e[2] == 144); // there is no room for all of it there
          Gdiplus::Font fe(&aile, (float)oyazi(12), Gdiplus::FontStyleRegular, Gdiplus::UnitPixel);
          const int h1 = seciliHesap;
          for (int n : {0, 12}) {
            seciliHesap = n;
            etiketSigar &= aralikliBoy(g, buyukHarf(odaHesapEtiketi(g, fe)), fe, ow(16) / 10.f) <= odaHesapYeri.right - odaHesapYeri.left + ow(20);
          }
          seciliHesap = h1;
        }
        penW = w0;
        penH = h0;
        penS = s0;
        odaSekmeAlt = a0;
        denemeDpi = 0;
        odaYerlesim();
      }
      for (int oda : {0, 3}) { // below the other forms too, whichever has the most fields
        ac(oda);
        for (const auto& e : {std::array<int, 3>{1920, 1080, 96}, {1920, 1080, 144}, {2560, 1440, 144}, {3840, 2160, 192}, {1366, 768, 96}, {1366, 768, 120}, {1366, 768, 144}}) {
          penW = e[0];
          penH = e[1];
          denemeDpi = e[2];
          penS = std::clamp(std::min(penW / 1920.f, penH / 1080.f), 0.5f, 2.4f);
          odaSekmeAlt = ow(300) + ow(56);
          const int sekme0 = odaSekme;
          for (odaSekme = 0; odaSekme < 5; odaSekme++) {
            if (!OZELLIK[oda].komut[odaSekme] || !OZELLIK[oda].parola[odaSekme] || odaListeIsi(OZELLIK[oda].komut[odaSekme])) continue;
            odaYerlesim();
            Gdiplus::Graphics g(odaDC);
            Gdiplus::FontFamily aile(L"Segoe UI");
            Gdiplus::Font f(&aile, (float)oyazi(17), Gdiplus::FontStyleRegular, Gdiplus::UnitPixel);
            Gdiplus::RectF o;
            const Gdiplus::RectF y = odaAltYer();
            g.MeasureString(genisMetin(enUzunSonuc).c_str(), -1, &f, Gdiplus::RectF(0, 0, y.Width, 5000), &o);
            if (o.Height > y.Height + 1) sonucOlmaz += " " + std::to_string(oda) + "/" + std::to_string(odaSekme) + ":" + std::to_string(e[0]) + "@" + std::to_string(e[2]) + " " + std::to_string((int)o.Height) + ">" + std::to_string((int)y.Height);
          }
          odaSekme = sekme0;
        }
        penW = w0;
        penH = h0;
        penS = s0;
        odaSekmeAlt = a0;
        denemeDpi = 0;
        odaYerlesim();
      }
      bak(("the newest result stands there to its end in the rooms of the wallet and the names" + sonucOlmaz).c_str(), sonucOlmaz.empty());
      { // an error can be read in every colour
        bool okunur = true;
        for (int oda = 0; oda < 4; oda++) {
          ac(oda);
          odaDurum(L"HATA: x");
          double en = 0;
          auto isik = [](int r, int g, int b) {
            auto k = [](double v) { return (v /= 255) <= 0.03928 ? v / 12.92 : pow((v + 0.055) / 1.055, 2.4); };
            return 0.2126 * k(r) + 0.7152 * k(g) + 0.0722 * k(b);
          };
          for (int y = odaHataYeri.top + ow(10); y < odaHataYeri.bottom - ow(10); y++)
            for (int x : {(int)odaHataYeri.left + 3, (int)odaHataYeri.right - 4}) {
              const uint32_t p = odaPx[(size_t)y * penW + x];
              en = std::max(en, isik(p >> 16 & 255, p >> 8 & 255, p & 255));
            }
          okunur = okunur && odaHataYeri.bottom > odaHataYeri.top + ow(20) && (isik(ODA_HATA.GetR(), ODA_HATA.GetG(), ODA_HATA.GetB()) + 0.05) / (en + 0.05) >= 7; // without its own dark ground it stays below that
        }
        bak("an error can be read in every room", okunur);
      }
      bak(("the address to be compared stands there to its end" + olmaz).c_str(), sigar);
      bak("on a network with an ordinary name it does so in the form of a message on every screen", kisaSigar);
      bak("the newest of several results stands there to its end", sonucSigar);
      odaSecilen = 0;
      odaBaska = 8;
      bak("above the tabs, what would be lost is said first", odaBaskaYazi().find(OZELLIK[0].baslik) < odaBaskaYazi().find(OZELLIK[3].baslik));
      odaSecilen = -1;
      odaBaska = 0;
      bak("what stands above the tabs is there to its end", ustSigar);
      bak("the label of the account is no wider than its field", etiketSigar);
      ac(2);
    }
    // every tab: something is missing, the button is grey; the way out and the wallet's own room are no form
    {
      bool gri = true;
      for (int r = 0; r < 4; r++) {
        ac(r);
        for (int i = 0; i < 5; i++) {
          const char* k = OZELLIK[r].komut[i];
          if (!OZELLIK[r].sekme[i] || !k) continue;
          odaSekmeSec(i);
          double c = 0;
          const bool ister = strcmp(k, "#ac") && !kazmaSekmesi(k) && !takasSekmesi(k) && (OZELLIK[r].parola[i] || (OZELLIK[r].alanlar[i] && *OZELLIK[r].alanlar[i]));
          if (ister && (odaEksikYazi.empty() || dugme(c) >= 40 || c < 4.5)) gri = false;
        }
      }
      bak("every tab with an empty form has a grey button", gri);
      ac(1);
    }
    // the moving lights never run under a text
    {
      int cizilen = 0;
      bool ustunde = false;
      int isikVar = -1;
      for (int u = 0; u < (int)uclar.size() && isikVar < 0; u++) { // a tip in the margin with the text that says what it is
        float px, py;
        if (uclar[u].renk == ozRenk && odaUcYeri(u, px, py) && odaYaziUzakligi(odaYaziYerleri(), px, py) > ow(40)) isikVar = u, odaIpucuX = (int)px, odaIpucuY = (int)py;
      }
      odaIpucu = L"deneme deneme deneme";
      odaYenile();
      const RECT ipucu = odaIpucuYeri;
      bak("the text about a tip has its place", isikVar >= 0 && ipucu.right > ipucu.left);
      const RECT yer[] = {odaAlanYeri[0], odaAlanYeri[1], odaParolaYeri, odaHesapYeri, odaAnaYeri, odaSekmeYeri[0], odaSekmeYeri[1], odaCiktiYeri, {penW - ow(334), ow(54), penW - ow(154), ow(98)}, {ow(154), ow(96), ow(754), ow(330)}, {ow(154), penH - ow(72), penW - ow(154), penH - ow(40)},
                          {odaAnaYeri.left, odaAnaYeri.bottom, penW - ow(154), penH - ow(76)}, ipucu};
      for (int u = 0; u < (int)yollar.size(); u += 3)
        for (float t : {0.35f, 0.6f, 0.8f, 0.95f}) odaIsiklar.push_back({u, t, 0.f});
      odaIsikCiz(0);
      for (const RECT& i : odaIsikEski) {
        cizilen++;
        for (const RECT& r : yer) {
          RECT o;
          ustunde = ustunde || IntersectRect(&o, &i, &r);
        }
      }
      odaIpucu.clear();
      odaYenile();
      odaIsiklar.clear();
      odaIsikCiz(0);
      bak("a light runs beside the texts, never under them", cizilen > 0 && !ustunde);
    }
    if (sahne) {
      odaPanelBirak();
      DestroyWindow(sahne);
    }
  }
  bak("an exception ends one piece of work, not the program", !korumali("test", [] { throw std::runtime_error("on purpose"); }));
  fprintf(f, "ok: it took %d seconds\n", (int)((GetTickCount64() - basladi) / 1000));
  fprintf(f, kotu ? "%d BAD\n" : "all ok\n", kotu);
  fclose(f);
  return kotu ? 1 : 0;
}
