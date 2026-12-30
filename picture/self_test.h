// where a text stands in the memory of this program: every piece that can be written to is looked through. The text is given unreadable (each byte ^ 0x55), so that the search does not find itself.
// Gives the kinds of the pieces, or nothing. Other threads take and give back memory meanwhile, so nothing is read through a pointer: ReadProcessMemory on this process gives an error for a page that has
// gone, where a pointer would fault. A heap is walked only while it is locked, and not every heap may be locked: Microsoft calls the result undefined for one that was made without a lock (HEAP_NO_SERIALIZE), and on Windows Server 2022 the
// program ended there. Such a heap never has the low-fragmentation layer: walked are the heap of the process and those that have it. What is found in another one is "elsewhere"
struct IzYeri {
  const BYTE* p;
  size_t n;
  const char* tur;
};
struct Iz { // a part of a text that stands nowhere else, as Windows writes it and as UTF-8. Its letters are of a script that the program does not use: a few of them are enough
  std::vector<BYTE> genis, dar;
};
static const char* denemeNerede = ""; // what a trial does just now that could end the program: said if it does (denemeCoktu)
static std::string izBul(const Iz& iz) {
  std::vector<IzYeri> parca;
  parca.reserve(1 << 18);
  HANDLE yigin[256];
  const DWORD adet = std::min<DWORD>(GetProcessHeaps(256, yigin), 256);
  for (DWORD i = 0; i < adet; i++) {
    ULONG katman = 0;
    denemeNerede = "asks what a heap is";
    if (yigin[i] != GetProcessHeap() && (!HeapQueryInformation(yigin[i], HeapCompatibilityInformation, &katman, sizeof katman, nullptr) || katman != 2)) continue;
    denemeNerede = "locks a heap";
    if (!HeapLock(yigin[i])) continue;
    denemeNerede = "walks through a heap";
    PROCESS_HEAP_ENTRY e{};
    while (HeapWalk(yigin[i], &e))
      if (!(e.wFlags & (PROCESS_HEAP_REGION | PROCESS_HEAP_UNCOMMITTED_RANGE)) && parca.size() < parca.capacity()) parca.push_back({(const BYTE*)e.lpData, e.cbData, e.wFlags & PROCESS_HEAP_ENTRY_BUSY ? "in use" : "freed"});
    HeapUnlock(yigin[i]);
  }
  denemeNerede = "looks through the memory";
  std::sort(parca.begin(), parca.end(), [](const IzYeri& a, const IzYeri& b) { return a.p < b.p; });
  std::map<std::string, int> bulunan;
  const size_t K = 1 << 20;
  BYTE* const t = (BYTE*)VirtualAlloc(nullptr, K + 4096, MEM_COMMIT, PAGE_READWRITE);
  if (!t) return "no memory";
  MEMORY_BASIC_INFORMATION m;
  for (const BYTE* a = nullptr; VirtualQuery(a, &m, sizeof m); a = (const BYTE*)m.BaseAddress + m.RegionSize) {
    const DWORD izin = m.Protect & 0xff;
    if (m.State != MEM_COMMIT || (m.Protect & PAGE_GUARD) || (izin != PAGE_READWRITE && izin != PAGE_WRITECOPY && izin != PAGE_EXECUTE_READWRITE) || m.AllocationBase == t) continue;
    for (size_t o = 0; o < m.RegionSize; o += K) {
      SIZE_T n = 0;
      const size_t al = std::min(m.RegionSize - o, K + iz.genis.size() * 2);
      if (!ReadProcessMemory(GetCurrentProcess(), (const BYTE*)m.BaseAddress + o, t, al, &n) && !n) continue;
      for (const bool genis1 : {true, false}) {
        const std::vector<BYTE>& v = genis1 ? iz.genis : iz.dar;
        const size_t ilk = v[0] == 0x55; // a letter that is not zero: most of the memory is, and is passed over quickly
        for (size_t i = 0; i + v.size() <= n && i < K; i++) {
          const void* const b = memchr(t + i + ilk, v[ilk] ^ 0x55, n - i - ilk);
          if (!b) break;
          i = (const BYTE*)b - t - ilk;
          if (i + v.size() > n || i >= K) break;
          size_t k = 0;
          while (k < v.size() && t[i + k] == (BYTE)(v[k] ^ 0x55)) k++;
          if (k < v.size()) continue;
          const BYTE* const y = (const BYTE*)m.BaseAddress + o + i;
          std::string tur;
          if (m.Type == MEM_IMAGE) tur = "a variable";
          else if (m.Type == MEM_MAPPED) tur = "a mapped piece";
          else {
            auto p = std::upper_bound(parca.begin(), parca.end(), y, [](const BYTE* v, const IzYeri& x) { return v < x.p; });
            if (p != parca.begin() && y < (p - 1)->p + (p - 1)->n) tur = std::string("a piece ") + (p - 1)->tur + " of " + std::to_string((p - 1)->n);
            else {
              ULONG_PTR alt = 0, ust = 0;
              GetCurrentThreadStackLimits(&alt, &ust);
              tur = (ULONG_PTR)y >= alt && (ULONG_PTR)y < ust ? "the stack" : "elsewhere (another stack)";
            }
          }
          bulunan[tur + (genis1 ? ", wide" : ", narrow")]++;
        }
      }
    }
  }
  SecureZeroMemory(t, K + 4096);
  VirtualFree(t, 0, MEM_RELEASE);
  denemeNerede = "";
  std::string s;
  for (const auto& b : bulunan) s += (s.empty() ? "" : "; ") + b.first + (b.second > 1 ? " x" + std::to_string(b.second) : "");
  return s;
}
static Silinen<std::wstring> izYazi(Iz& iz, size_t boy) { // a text of so many letters, with new ones each time. Looked for is not its first letter: whoever empties a text without wiping it sets that one to zero, and leaves the others
  Silinen<std::wstring> y;
  const size_t n = std::min<size_t>(boy - 1, 12);
  y.reserve(boy);
  for (size_t i = 0; i < n; i++) y += (wchar_t)(0xA000 + (int)rast(0, 1164.9f));
  std::string d = dar(y);
  Silen dSil(d);
  iz = Iz{};
  for (const wchar_t c : y) iz.genis.push_back((BYTE)(c ^ 0x55)), iz.genis.push_back((BYTE)((c >> 8) ^ 0x55));
  for (const char c : d) iz.dar.push_back((BYTE)(c ^ 0x55));
  const Silinen<std::wstring> parca = y; // at the beginning, in the middle and at the end of a long one
  y.assign(1, L'g');
  y += parca;
  while (y.size() + 2 * n + 2 <= boy) {
    if (y.size() >= boy / 2 && y.size() < boy / 2 + 7) y += parca;
    y += L"kelime ";
  }
  if (y.size() < boy) {
    if (boy < 40) y.assign(1, L'g'); // a short one: only at the end, so that no smaller place of a field in which it is typed has held it whole
    while (y.size() + n < boy) y += L'.';
    y += parca;
  }
  return y;
}
static bool izCizim(const std::string& bulunan) { // nothing, or only freed pieces. What the program frees it wipes (operator delete, tried below), and so are its fields before their window goes (tried below, too): a freed piece is a copy that Windows made for itself, of a line in a field with many lines or of what is drawn, and gave back as it is. When it makes them is not ours to say
  for (size_t a = 0; a < bulunan.size(); a = bulunan.find("; ", a) == std::string::npos ? bulunan.size() : bulunan.find("; ", a) + 2)
    if (bulunan.compare(a, 13, "a piece freed")) return false;
  return true;
}
static __declspec(noinline) void izDerin(const std::function<void()>& is) { // called so far down on the stack that a search after it does not cover what it has left there
  volatile BYTE* const p = (volatile BYTE*)_alloca(1 << 17);
  p[0] = 0;
  is();
  p[1] = 0;
}
static void izYaz(HWND h, const std::wstring& y) { // typed one by one, as a user does: until its last letter stands there no old place of the field holds the whole trace
  for (const wchar_t c : y) SendMessageW(h, WM_CHAR, c, 0);
}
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
      while (!oldu() && PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) { // asked after each message: with slow frames there is always another one, and what lasts for a moment only would be over before it is asked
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
  oldu = !hesapNo() && alanOku(ozAlan[0]).empty() && alanOku(ozAlan[1]).empty();
  SetWindowTextW(ozHesap, L"3");
  bak("the text waits with its own account, and stands there when that one is chosen", oldu && alanOku(ozAlan[0]) == "ayse" && alanOku(ozAlan[1]) == "bir\r\niki uc taslak-7f3");
  const std::wstring metin3 = alanHam(ozAlan[1]); // from here on it is one of the first account
  for (int i = 0; i < 2; i++) SetWindowTextW(ozAlan[i], L"");
  SetWindowTextW(ozHesap, L"0");
  SetWindowTextW(ozAlan[0], L"ayse");
  SetWindowTextW(ozAlan[1], metin3.c_str());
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
    const char* const nerede[] = {"", ", also when its room was left", ", also when its room fades just then"};
    for (int son = 0; son < 3; son++)
      for (const int boy : {18, 5, 3000}) { // and nowhere in the memory, neither its text nor its subject
        Iz iz, konuIz;
        SetWindowTextW(ozAlan[0], L"ayse");
        {
          const Silinen<std::wstring> konu = izYazi(konuIz, boy == 5 ? 5 : 14), metin = izYazi(iz, boy);
          SetWindowTextW(ozAlan[1], konu.c_str());
          SetWindowTextW(ozAlan[2], L"");
          if (boy == 18) izYaz(ozAlan[2], metin);
          else SetWindowTextW(ozAlan[2], metin.c_str());
          std::array<std::wstring, 3> a{L"ayse", konu, metin};
          const SilenHepsi aSil(a);
          isVer(2, "mail-send", 0, a);
        }
        const bool gorur = !izBul(iz).empty() && !izBul(konuIz).empty();
        const int no = odaNo;
        if (son) odaGec(1);
        if (son == 1) don(vardi, 20000);
        else if (!son) {
          std::vector<std::string> a{"mail-send", "ayse"};
          for (const int i : {1, 2}) a.push_back(alanOku(ozAlan[i]));
          const SilenHepsi aSil(a);
          gidenSil(a);
        }
        const bool soner = son < 2 || (odaSonuyor && ozPencere && ozRenk == 2);
        odaBitti(no, "mail-send", "gitti", 0, simdikiKasa());
        gidenBitti(2, "mail-send");
        if (son == 2) don(vardi, 20000);
        don([] { return false; }, 300);
        const std::string bulunan = izBul(iz), konusu = izBul(konuIz);
        bak((std::string("a mail that was sent is held nowhere by the program") + nerede[son] + ", " + std::to_string(boy) + " letters" + (bulunan.empty() ? "" : ": " + bulunan) + (konusu.empty() ? "" : "; its subject: " + konusu)).c_str(), gorur && soner && izCizim(bulunan) && izCizim(konusu));
        if (son) {
          odaGec(2);
          don(vardi, 20000);
        }
        odaKalan.clear();
      }
    for (const bool acik : {true, false}) { // one that was read: another one is opened, or the room is left
      Iz iz;
      odaSekmeSec(1);
      odaListeSil();
      for (int i = 0; i < 2; i++) {
        OdaSatir r;
        r.tur = 2;
        r.ad = L"ayse.jj";
        r.konu = L"konu";
        if (i) r.metin = L"baska";
        else r.metin = izYazi(iz, 3000);
        odaSatirlar.push_back(std::move(r));
      }
      odaSatirAc(0);
      const bool gorur = !izBul(iz).empty();
      if (acik) {
        sil(odaSatirlar[0].metin);
        odaSatirAc(1); // a shorter one, over it
      } else {
        odaGec(1);
        don(vardi, 20000);
      }
      don([] { return false; }, 300);
      const std::string bulunan = izBul(iz);
      bak((std::string("a mail that was read is held nowhere by the program when ") + (acik ? "another one stands there" : "its room was left") + (bulunan.empty() ? "" : ": " + bulunan)).c_str(), gorur && izCizim(bulunan));
      if (acik) odaSatirAc(-1);
      else {
        odaGec(2);
        don(vardi, 20000);
      }
      odaSekmeSec(0);
    }
    { // what the program frees: nothing of it is left, neither in a freed piece nor anywhere else
      Iz iz;
      auto p = std::make_unique<std::wstring>(izYazi(iz, 3000).c_str());
      const bool gorur = !izBul(iz).empty();
      p.reset();
      const std::string bulunan = izBul(iz);
      bak(("a text that the program frees is wiped" + (bulunan.empty() ? "" : ": " + bulunan)).c_str(), gorur && bulunan.empty());
    }
    { // of the texts that may go nothing is kept once the question is over
      Iz iz;
      kapanYazi = izYazi(iz, 18);
      const bool gorur = !izBul(iz).empty();
      kapanBitti();
      const std::string bulunan = izBul(iz);
      bak((std::string("the texts that may go are nowhere in the memory after the question") + (bulunan.empty() ? "" : ": " + bulunan)).c_str(), gorur && bulunan.empty());
    }
    { // a text that is read out of its field and then not sent: a short one stood on the stack, which nothing else wipes. Looked for at once, before another call covers it
      Iz iz;
      SetWindowTextW(ozAlan[0], L"jj1x");
      SetWindowTextW(ozAlan[1], L"konu");
      SetWindowTextW(ozAlan[2], izYazi(iz, 5).c_str());
      SetWindowTextW(ozParola, L"");
      const std::string onceki = izBul(iz);
      auto cevapli = [](bool c) { // else it is refused before a field is read
        std::lock_guard<std::mutex> k(agKilit);
        return agCevapli.exchange(c);
      };
      const bool cevap0 = cevapli(true);
      izDerin([] { ozCalistir(0); });
      cevapli(cevap0);
      const std::string bulunan = izBul(iz);
      bak(("a mail that waits for the password: its text is not left on the stack: " + bulunan + ", before: " + onceki + ", " + dar(odaDurumBu())).c_str(),
          !onceki.empty() && onceki.find("stack") == std::string::npos && !bulunan.empty() && bulunan.find("stack") == std::string::npos && odaDurumBu().find(D(L"Önce kasa parolanı yaz.")) != std::wstring::npos);
    }
    for (int nasil = 0; nasil < 2; nasil++) { // a longer text that stood there before the one that was sent: put there, or typed over by the user
      Iz iz[2];
      for (int i = 0; i < 2; i++) {
        SetWindowTextW(ozAlan[i + 1], izYazi(iz[i], 3000).c_str());
        if (nasil) {
          SendMessageW(ozAlan[i + 1], EM_SETSEL, 0, -1);
          izYaz(ozAlan[i + 1], L"kisa");
        } else SetWindowTextW(ozAlan[i + 1], L"kisa");
      }
      const bool gorur = !izBul(iz[0]).empty() && !izBul(iz[1]).empty();
      gidenSil({"mail-send", "ayse", "kisa", "kisa"});
      const std::string konusu = izBul(iz[0]), bulunan = izBul(iz[1]);
      bak((std::string("a longer text that a mail had before it was sent is in no field any more, ") + (nasil ? "typed over: " : "another put there: ") + bulunan + "; its subject: " + konusu).c_str(),
          gorur && alanOku(ozAlan[1]).empty() && alanOku(ozAlan[2]).empty() && bulunan.find("in use") == std::string::npos && konusu.find("in use") == std::string::npos);
    }
    { // a window that goes while texts stand in its fields. Looked for at once: later the memory may have been used again
      Iz iz[3];
      const HWND a[] = {ozAlan[1], ozAlan[2], ozCikti};
      for (int i = 0; i < 3; i++) {
        ShowWindow(a[i], SW_HIDE); // not painted: Windows copies what it paints, and this is about the fields themselves
        SetWindowTextW(a[i], izYazi(iz[i], 3000).c_str());
      }
      bool gorur = true;
      for (const Iz& x : iz) gorur &= !izBul(x).empty();
      DestroyWindow(ozPencere);
      std::string bulunan;
      for (const Iz& x : iz) bulunan += izBul(x);
      bak(("the fields of a room that is gone are nowhere in the memory" + (bulunan.empty() ? "" : ": " + bulunan)).c_str(), gorur && !ozPencere && bulunan.empty());
    }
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
    gir(3); // its page stands there, and something waits in the room of the wallet too
    odaKalan.push_back({0, L"odendi"});
    isimSayfa = {2, "abcde", L"", L"x"};
    odaDurum(L"x");
    isimTamam();
    bak("the end of a purchase is read: that something waits in another room is still said", odaDurumYazi == yerKoy(D(L"Cüzdandan haber var: {1} odası."), OZELLIK[0].baslik) && !isimSayfa.hal);
    odaKalan.clear();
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
  {
    Gdiplus::Font f(&aile, (float)oyazi(17), Gdiplus::FontStyleRegular, Gdiplus::UnitPixel);
    const std::wstring uzun = buyukHarf(OZELLIK[1].liste), kisa = uzun.substr(0, uzun.find(L"   "));
    const float gen = aralikliBoy(g, uzun, f, ow(34) / 10.f);
    bak("the heading of the messages gives way to the words beside it", kisa.size() < uzun.size() && odaListeBasligi(g, f, uzun, gen + 1) == uzun && odaListeBasligi(g, f, uzun, gen - 1) == kisa && odaListeBasligi(g, f, kisa, 1) == kisa);
  }
}
static FILE* denemeDosya = nullptr;
static LONG WINAPI denemeCoktu(EXCEPTION_POINTERS* e) { // a crash is said in the file of the trial, with its place: a runner keeps nothing else of it
  auto yer = [](const void* p) {
    HMODULE m = nullptr;
    char ad[MAX_PATH] = "?";
    if (GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCWSTR)p, &m)) GetModuleFileNameA(m, ad, MAX_PATH);
    const char* const s = strrchr(ad, '\\');
    fprintf(denemeDosya, " %s+%llx", s ? s + 1 : ad, (unsigned long long)((const BYTE*)p - (const BYTE*)m));
  };
  const EXCEPTION_RECORD& r = *e->ExceptionRecord;
  fprintf(denemeDosya, "BAD: the program crashed, %08lx, kind %llu, thread %s, while it %s, at", r.ExceptionCode, r.NumberParameters ? (unsigned long long)r.ExceptionInformation[0] : 0ULL,
          GetWindowThreadProcessId(ozAna, nullptr) == GetCurrentThreadId() ? "of the windows" : "another", *denemeNerede ? denemeNerede : "tried something else");
  yer(r.ExceptionAddress);
  fputs(", called from", denemeDosya);
  void* d[40];
  for (USHORT i = 0, n = RtlCaptureStackBackTrace(0, 40, d, nullptr); i < n; i++) yer(d[i]);
  fputs("\n", denemeDosya);
  fflush(denemeDosya);
  return EXCEPTION_CONTINUE_SEARCH;
}
static std::string adresYap(char c) { // a jj1 address that holds
  static const std::string H = "qpzry9x8gf2tvdw0s3jn54khce6mua7l";
  std::vector<uint8_t> d{3, 3, 0, 10, 10, 0};
  d.insert(d.end(), 52, (uint8_t)H.find(c));
  std::vector<uint8_t> t = d;
  t.insert(t.end(), 6, 0);
  const uint32_t k = bechTop(t) ^ 0x2bc830a3u;
  for (int i = 0; i < 6; i++) d.push_back((uint8_t)(k >> 5 * (5 - i) & 31));
  std::string s = "jj1";
  for (size_t i = 5; i < d.size(); i++) s += H[d[i]];
  return s;
}
// the screen gets another size while a room or the desk for swaps is open. The real one is not touched (denemeEkran)
static void ekranDene(const std::function<void(const char*, bool)>& bak) {
  const RECT BUYUK{0, 0, 1920, 1080}, KUCUK{0, 0, 1366, 768};
  auto don = [&](const std::function<bool()>& oldu, int ms) {
    MSG m;
    for (const ULONGLONG son = GetTickCount64() + ms; !oldu() && GetTickCount64() < son; Sleep(2))
      while (!oldu() && GetTickCount64() < son && PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) DispatchMessageW(&m); // asked after each message: where a frame takes longer than the clock's step there is always one more, and a short passage is over before the last
    return oldu();
  };
  auto vardi = [] { return !akisVar() && odaHazir && odaYaziBitti; };
  auto gir = [&](int r, const RECT& e) {
    denemeEkran = e;
    ozellikAc(r);
    return don(vardi, 20000);
  };
  auto kurulu = [&] { return vardi() && penW == denemeEkran.right && penH == denemeEkran.bottom; };
  auto gec = [&](const RECT& e) {
    denemeEkran = e;
    odaYeniSon = odaYeniAra = 0; // as if the last change were long over: the waiting between them has a trial of its own
    return don(kurulu, 5000);
  };
  typedef std::vector<std::array<int, 6>> Yerler; // which part, seen or not, and where
  auto yerler = [](HWND p) {
    Yerler y;
    RECT r;
    GetClientRect(p, &r);
    y.push_back({-1, 1, 0, 0, (int)r.right, (int)r.bottom});
    for (HWND c = GetWindow(p, GW_CHILD); c; c = GetWindow(c, GW_HWNDNEXT)) {
      const bool var = (GetWindowLongW(c, GWL_STYLE) & WS_VISIBLE) != 0;
      GetWindowRect(c, &r);
      MapWindowPoints(nullptr, p, (POINT*)&r, 2);
      LOGFONTW f{};
      GetObjectW((HFONT)SendMessageW(c, WM_GETFONT, 0, 0), sizeof f, &f);
      if (var) y.push_back({GetDlgCtrlID(c), (int)f.lfHeight, (int)r.left, (int)r.top, (int)r.right, (int)r.bottom});
    }
    return y;
  };
  auto icinde = [](const Yerler& y) {
    bool o = y.size() > 2;
    for (const auto& r : y) o &= r[2] >= 0 && r[3] >= 0 && r[4] <= y[0][4] && r[5] <= y[0][5] && r[4] > r[2] && r[5] > r[3];
    return o;
  };
  auto yaz = [](HWND h, const wchar_t* y) { SendMessageW(h, EM_REPLACESEL, TRUE, (LPARAM)y); }; // as if it were typed: it can be taken back
  const int kay0 = denemeKay;
  denemeKay = 30000;
  denemeHiz = 6;
  for (int r = 0; r < 4; r++) {
    std::string olmaz;
    for (const auto& [kucuk, buyuk, dpi] : {std::tuple<RECT, RECT, int>{KUCUK, BUYUK, 0}, {KUCUK, BUYUK, 120}, {{0, 0, 1024, 768}, BUYUK, 144}, {BUYUK, {0, 0, 2560, 1440}, 168}}) { // the letters do not get smaller with the screen
      denemeDpi = dpi;
      const std::string ne = " " + std::to_string(kucuk.right) + "@" + std::to_string(dpi) + ":";
      Yerler taze[2][5];
      for (int e = 0; e < 2; e++) {
        gir(r, e ? buyuk : kucuk);
        for (int k = 0; k < 5; k++) {
          odaSekmeSec(k);
          taze[e][k] = yerler(ozPencere);
        }
        RECT c;
        GetClientRect(ozCik, &c);
        Gdiplus::Graphics g(odaDC);
        Gdiplus::FontFamily aile(L"Segoe UI");
        Gdiplus::Font f(&aile, (float)oyazi(15), Gdiplus::FontStyleRegular, Gdiplus::UnitPixel), fk(&aile, (float)odaTusYazi(), Gdiplus::FontStyleRegular, Gdiplus::UnitPixel);
        Gdiplus::RectF soz, tus;
        g.MeasureString(D(L"Dışarı çık"), -1, &f, Gdiplus::PointF(0, 0), &soz);
        g.MeasureString(L"Esc", -1, &fk, Gdiplus::PointF(0, 0), &tus);
        const CikisYeri y = odaCikisYeri(g, c.right, c.bottom); // where the button draws them
        if (y.yazi.X < 0 || soz.Width > y.yazi.Width + 1 || tus.Width > y.tus.Width || y.yazi.GetRight() > y.tus.X || y.tus.GetRight() > c.right) olmaz += ne + "the way out";
      }
      odaSekmeSec(0);
      const HWND pencere = ozPencere;
      for (int k = 0; k < 5; k++) {
        if (!OZELLIK[r].sekme[k]) continue;
        odaSekmeSec(k);
        for (int e = 0; e < 2; e++) {
          const bool oldu = gec(e ? buyuk : kucuk);
          const Yerler y = yerler(ozPencere);
          if (!oldu || ozPencere != pencere || y != taze[e][k] || !icinde(y) || odaTemel.size() != (size_t)penW * penH || odaDuran.size() != odaTemel.size() || odaSekme != k || odaCizgiX != odaSekmeYeri[k].left)
            olmaz += ne + std::to_string(k) + (e ? "+" : "-") + (icinde(y) ? "" : "outside");
        }
      }
    }
    denemeDpi = 0;
    bak(("room " + std::to_string(r) + ", another screen: every part is where a new room has it, in each tab, and the way out has its words" + olmaz).c_str(), olmaz.empty());
    gir(r, BUYUK);
    odaSekmeSec(0);
    const int n = r == 0 || r == 3 ? 0 : r; // the field with the text
    const HWND a = ozAlan[n], p = ozParola;
    SetWindowTextW(a, L"");
    yaz(a, L"birinci");
    yaz(p, L"parola-9");
    SendMessageW(a, EM_SETSEL, 2, 5);
    odaDurum(L"sonuc burada");
    const bool oldu = gec(KUCUK);
    DWORD b = 0, s = 0;
    SendMessageW(a, EM_GETSEL, (WPARAM)&b, (LPARAM)&s);
    bak(("room " + std::to_string(r) + ", another screen: what was typed, the password and the result stay").c_str(),
        oldu && ozAlan[n] == a && alanOku(a) == "birinci" && b == 2 && s == 5 && SendMessageW(a, EM_CANUNDO, 0, 0) && ozParola == p && alanOku(p) == "parola-9" && odaDurumYazi == L"sonuc burada" && !odaTaslak[r].var);
    SetWindowTextW(a, L"");
    if (r != 1) continue;
    // an open conversation
    for (int dpi : {0, 120, 144}) {
    denemeDpi = dpi;
    const std::string ne = dpi ? " @" + std::to_string(dpi) : "";
    gir(1, BUYUK);
    odaSekmeSec(0);
    std::string l = "{\"mesajlar\":[";
    const std::string A(88, 'a'), kim = adresYap('p');
    const long long simdi = _time64(nullptr) * 1000LL;
    for (int i = 0; i < 60; i++)
      l += (i ? "," : "") + ("{\"id\":\"" + std::to_string(100 + i)) + "\",\"gecici\":\"q" + std::to_string(i) + "\",\"yon\":\"" + (i % 3 ? "gelen" : "giden") + "\",\"kisi\":\"" + A + "\",\"kisiJj\":\"" + kim +
           "\",\"kisiAd\":\"ayse.jj\",\"metin\":" + jsonMetin(i % 2 ? "kisa " + std::to_string(i) : std::to_string(i) + std::string(300, 'x') + " " + std::string(40, 'y')) + ",\"zaman\":" + std::to_string(simdi - 100000 + i * 1000) +
           ",\"imzaTamam\":true,\"imzaTuru\":\"hesap\"}";
    odaListeKur("msg-read", l + "],\"son\":true}\r\n", simdikiKasa());
    odaSatirAc(0);
    yaz(ozAlan[1], L"cevap");
    const std::wstring form = odaForm;
    auto sigar = [] {
      bool o = konusmaAlt <= penH && konusma.size() > 1;
      for (const Balon& x : konusma) {
        const RECT y = balonYeri(x);
        o &= y.left >= odaCiktiYeri.left && y.right <= odaCiktiYeri.right;
      }
      return o;
    };
    bool acik = konusmaAcik() && gec(KUCUK) && konusmaAcik() && odaForm == form && !form.empty() && alanOku(ozAlan[1]) == "cevap" && sigar();
    bak(("another screen: the open conversation stays open at its newest end, with the answer that was begun" + ne).c_str(), acik && !konusmaKay && konusma.back().i == 59 && balonYeri(konusma.back()).bottom <= konusmaAlt);
    for (int i = 0; i < 12; i++) konusmaTeker(120);
    auto orada = [](const KonusmaYeri& x, const KonusmaYeri& y) { return !x.id.empty() && x.id == y.id && (x.ust >= 0 || y.ust >= 0 ? abs(x.ust - y.ust) <= 30 : abs(MulDiv(x.ust, y.boy, x.boy) - y.ust) <= 2); };
    const KonusmaYeri okunan = konusmaYeriAl();
    acik = gec(BUYUK) && konusmaAcik() && sigar();
    const KonusmaYeri sonra = konusmaYeriAl();
    acik &= gec(KUCUK) && konusmaAcik() && sigar();
    bak(("another screen: and where it was read, the same text stands at the upper edge" + ne).c_str(), acik && orada(okunan, sonra) && orada(okunan, konusmaYeriAl()));
    konusmaTeker(-120 * 100);
    konusmaKay = 1; // nearly at the newest end, and what came is not seen to its end
    konusmaYeni = true;
    acik = gec(BUYUK) && konusmaAcik();
    bak(("another screen: the newest is seen there: nothing new is said to be below it" + ne).c_str(), acik && !konusmaKay && !konusmaYeni);
    gec(KUCUK);
    odaSatirAc(-1);
    std::string uzun;
    for (int i = 0; i < 1600; i++) uzun += "kelime ";
    odaListeKur("msg-read", l + ",{\"id\":\"300\",\"gecici\":\"q300\",\"yon\":\"gelen\",\"kisi\":\"" + A + "\",\"kisiJj\":\"" + kim + "\",\"kisiAd\":\"ayse.jj\",\"metin\":" + jsonMetin(uzun) + ",\"zaman\":" + std::to_string(simdi) +
                                ",\"imzaTamam\":true,\"imzaTuru\":\"hesap\"}],\"son\":true}\r\n", simdikiKasa());
    odaSatirAc(0);
    konusmaTeker(120 * 3);
    konusmaKay += konusmaUst - 40 - balonYeri(konusma.back()).top; // the newest one is long, and only its beginning was read
    konusmaYeni = true;
    const KonusmaYeri basi = konusmaYeriAl();
    acik = konusmaAcik() && basi.id == "300" && basi.ust == -40 && gec(BUYUK) && konusmaAcik();
    bak(("another screen: whoever reads the beginning of a long newest message stays there, and its end is still below" + ne).c_str(), acik && konusmaKay > 0 && konusmaYeni && orada(basi, konusmaYeriAl()));
    gec(KUCUK);
    SetWindowTextW(ozAlan[1], L"");
    odaSatirAc(-1);
    mesajSil();
    }
    denemeDpi = 0;
  }
  for (int dpi : {0, 120, 144}) { // an open mail
    denemeDpi = dpi;
    const std::string ne = dpi ? " @" + std::to_string(dpi) : "";
    gir(2, BUYUK);
    odaSekmeSec(1);
    OdaSatir r;
    r.tur = 2;
    r.ad = L"ayse.jj";
    r.konu = L"konu";
    for (int i = 0; i < 200; i++) r.metin += L"satir " + std::to_wstring(i) + L"\r\n";
    odaListeSil();
    odaSatirlar.push_back(r);
    odaSatirAc(0);
    SendMessageW(ozCikti, EM_LINESCROLL, 0, 70);
    const LRESULT ust = SendMessageW(ozCikti, EM_GETFIRSTVISIBLELINE, 0, 0);
    RECT c;
    const bool oldu = ust >= 60 && gec(KUCUK);
    GetWindowRect(ozCikti, &c);
    bak(("another screen: an open mail stays open, at the same line" + ne).c_str(), oldu && odaAcikSatir == 0 && IsWindowVisible(ozCikti) && SendMessageW(ozCikti, EM_GETFIRSTVISIBLELINE, 0, 0) == ust && c.bottom - penY <= odaCiktiYeri.bottom && c.right - penX - denemeKay == odaCiktiYeri.right);
    // one long paragraph, and a part of it is marked
    gec(BUYUK);
    odaSatirAc(-1);
    odaSatirlar[0].metin = L"ilk satir\r\n";
    for (int i = 0; i < 2500; i++) odaSatirlar[0].metin += L"kelime" + std::to_wstring(i) + (i % 7 ? L" " : L" uzunca ");
    odaSatirAc(0);
    SendMessageW(ozCikti, EM_LINESCROLL, 0, 61);
    SendMessageW(ozCikti, EM_SETSEL, 4000, 4040);
    auto ustSatir = [] { return SendMessageW(ozCikti, EM_GETFIRSTVISIBLELINE, 0, 0); };
    auto harfi = [&] { return SendMessageW(ozCikti, EM_LINEINDEX, (WPARAM)ustSatir(), 0); };
    auto secili = [] {
      DWORD x = 0, y = 0;
      SendMessageW(ozCikti, EM_GETSEL, (WPARAM)&x, (LPARAM)&y);
      return x == 4000 && y == 4040;
    };
    const LRESULT okunan = harfi();
    bool ayni = okunan > 500, isaret = true;
    for (int k = 0; k < 4; k++) {
      ayni &= gec(KUCUK) && SendMessageW(ozCikti, EM_LINEFROMCHAR, (WPARAM)okunan, 0) == ustSatir();
      isaret &= secili();
      ayni &= gec(BUYUK) && harfi() == okunan;
      isaret &= secili();
    }
    bak(("another screen: what is marked in an open mail stays marked" + ne).c_str(), isaret);
    bak(("another screen: a long paragraph does not creep, however often the screen changes" + ne).c_str(), ayni);
    gec(KUCUK);
    SendMessageW(ozCikti, EM_LINESCROLL, 0, 9);
    const LRESULT yeni = harfi();
    bak(("another screen: whoever reads on is taken from there" + ne).c_str(), yeni > okunan && gec(BUYUK) && SendMessageW(ozCikti, EM_LINEFROMCHAR, (WPARAM)yeni, 0) == ustSatir());
    odaSatirAc(-1);
    denemeDpi = 0;
  }
  { // work goes on, and says how it ended
    gir(3, BUYUK);
    const int no = odaNo;
    const HWND p = ozPencere;
    bool icinde2 = false;
    denemeBeklerken = [&] { denemeEkran = KUCUK; };
    arkada([] { Sleep(1500); });
    icinde2 = penW == KUCUK.right;
    odaDurum(L"bitti");
    bak("another screen while work is waited for: the room follows at once, and what comes of it is said there", icinde2 && no == odaNo && ozPencere == p && odaDurumYazi == L"bitti" && icinde(yerler(ozPencere)));
  }
  { // on the way
    denemeEkran = BUYUK;
    const int g0 = std::exchange(denemeGiris, 1);
    ozellikAc(0);
    don([] { return odaAciliyor; }, 5000);
    bak("another screen while a room is entered: it is laid out when it is there", gec(KUCUK) && icinde(yerler(ozPencere)));
    denemeGiris = g0;
    gec(BUYUK);
    const bool gitti = odaGec(1) && don([] { return akisYolda(); }, 5000);
    const bool vardi1 = gitti && (gec(KUCUK) || don(kurulu, 15000));
    bak((std::string("and from room to room") + (!gitti ? ": it was not seen on its way" : !vardi1 ? ": it did not arrive" : "")).c_str(), vardi1 && ozRenk == 1 && icinde(yerler(ozPencere)));
  }
  { // the web is drawn sharp again, and the lights of the other rooms find their places
    gir(1, KUCUK);
    const float once = odaKatOlcek;
    kartIsik[3] = true;
    const bool vardi1 = don([] { return kartPen[3] && IsWindowVisible(kartPen[3]); }, 5000);
    const int boy = kartBoy[3].cx;
    bool oldu = gec(BUYUK) && don([] { return odaKatOlcek == oS1; }, 20000) && oS1 > once;
    bak("a larger screen: the web is drawn anew for it", oldu && don([] { return !odaKeskinGeldi; }, 5000));
    oldu = don([] { return kartPen[3] && IsWindowVisible(kartPen[3]); }, 5000);
    bak("another screen: the light of another room has its new size", vardi1 && oldu && kartBoy[3].cx > boy && kartBoy[3].cx == 2 * ow(24));
    kartIsik[3] = false;
  }
  { // Windows says another size each time it is asked
    gir(1, BUYUK);
    std::vector<double> an;
    don([&] {
      if (odaYeniSon > 0 && (an.empty() || an.back() != odaYeniSon)) an.push_back(odaYeniSon);
      denemeEkran = penW == BUYUK.right ? KUCUK : BUYUK;
      return an.size() >= 5;
    }, 20000);
    bak("a screen that changes without end: the room lays itself out less and less often", an.size() >= 5 && an[4] - an[0] >= 3500 && an[4] - an[3] >= 1900);
    const double sonuncu = odaYeniSon;
    const RECT kalan = penW == BUYUK.right ? KUCUK : BUYUK; // the one that the room does not have
    denemeEkran = kalan;
    bak("and it comes to the size that stays", penW != kalan.right && don(kurulu, 5000) && odaYeniSon != sonuncu && icinde(yerler(ozPencere)));
    gec(KUCUK);
    odaYeniSon = odaYeniAra = 0; // whatever is laid out from here on is seen by it
    auto kaldi = [&] { return penW == KUCUK.right && penH == KUCUK.bottom && !odaYeniSon; };
    denemeEkran = RECT{0, 0, 1366, 0};
    don([] { return false; }, 200);
    bool durdu = kaldi();
    odaEkranBul(true);
    durdu &= kaldi();
    denemeEkran = BUYUK;
    denemeEkranYok = true;
    don([] { return false; }, 200);
    durdu &= kaldi();
    odaEkranBul(true);
    bak("a screen that Windows cannot name: the room keeps its size, and is not laid out for nothing", durdu && kaldi());
    DestroyWindow(sahne);
    penW = penH = 0;
    ozellikAc(1);
    const bool acildi = don(vardi, 20000) && penW == std::max(GetSystemMetrics(SM_CXSCREEN), 640) && penH == std::max(GetSystemMetrics(SM_CYSCREEN), 480) && icinde(yerler(ozPencere));
    denemeEkranYok = false;
    bak("a room is opened while Windows can name no screen: it stands there all the same", acildi && gec(KUCUK) && icinde(yerler(ozPencere)));
    gir(1, BUYUK);
  }
  { // Windows cuts the window by itself, and the screen is the old one again before the room has looked
    odaYerBak = 0; // the change before this one is long over
    SetWindowPos(ozPencere, nullptr, 0, 0, 1366, 768, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
    SendMessageW(ozPencere, WM_DISPLAYCHANGE, 32, MAKELPARAM(1920, 1080));
    auto tam = [] {
      RECT r;
      return GetWindowRect(ozPencere, &r) && r.right - r.left == penW && r.bottom - r.top == penH;
    };
    bak("a room that Windows has cut has its size again", don(tam, 2000) && penW == 1920);
  }
  { // the picture was put on another screen: the room stays where it is, until its own screen goes
    const int mx = merkezX, my = merkezY;
    denemeEkran2 = RECT{1920, 0, 1920 + 1366, 768};
    merkezX = 2600, merkezY = 400;
    gir(1, BUYUK);
    const bool orada = penX == 1920 && penW == 1366;
    merkezX = 960, merkezY = 540;
    don([] { return penX != 1920; }, 400);
    bak("the picture goes to another screen: an open room does not go with it, and is not laid out for nothing", orada && penX == 1920 && penW == 1366 && !odaYeniSon);
    denemeEkran2 = RECT{0, 0, 0, 0};
    bak("the screen of the room goes: the room comes to the other one", don([] { return penX == 0 && penW == 1920; }, 3000) && icinde(yerler(ozPencere)));
    merkezX = mx, merkezY = my;
  }
  { // the other screen becomes the main one: all places are counted from there, and Windows takes the window along
    denemeEkran2 = RECT{1920, 0, 3840, 1080};
    gir(1, BUYUK);
    const bool orada = penX == 0 && penW == 1920;
    denemeEkran2 = RECT{-1920, 0, 0, 1080};
    SetWindowPos(ozPencere, nullptr, denemeKay - 1920, 0, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
    SendMessageW(ozPencere, WM_DISPLAYCHANGE, 32, MAKELPARAM(1920, 1080));
    don([] { return false; }, 600);
    RECT r;
    bak("another screen becomes the main one: the room stays on its own", orada && penX == -1920 && penW == 1920 && GetWindowRect(ozPencere, &r) && r.left == denemeKay - 1920);
    denemeEkran2 = RECT{0, 0, 0, 0};
  }
  { // the picture is made smaller behind an open room, and then the screen larger: the way out still draws the picture it came from
    const std::vector<uint32_t> s0 = sabit;
    const int w0 = PW, h0 = PH;
    const float x0 = ox, y0 = oy, l0 = ol;
    auto resim = [](int w, int h, float o) {
      PW = w, PH = h, ox = w / 2.f, oy = h / 2.f, ol = o;
      sabit.assign((size_t)w * h, 0xFFD97706);
    };
    auto tam = [] {
      std::lock_guard<std::mutex> k(odaKilit);
      return odaDiger.size() == (size_t)odaRW * odaRH && odaSecili.size() == odaDiger.size() && !odaDiger.empty();
    };
    resim(800, 600, 0.5f);
    gir(0, KUCUK);
    const bool once = tam() && odaRW == 800;
    resim(300, 200, 0.2f);
    const bool buyudu = gec(BUYUK) && don([] { return odaKatOlcek == oS1 && !odaKeskinGeldi; }, 20000);
    const bool sonra = tam() && oRx == odaRW / 2.f && oS0 == 0.5f;
    bak("the picture is made smaller and the screen larger: what the room goes back through has one size", once && buyudu && sonra);
    if (sonra) odaKapat();
    bak("and the way out of the room comes to its end", sonra && don([] { return !sahne; }, 10000));
    sabit = s0, PW = w0, PH = h0, ox = x0, oy = y0, ol = l0;
  }
  if (sahne) DestroyWindow(sahne);
  auto kenarlar = [&](HWND p) { // the taskbar comes to each edge of the large screen, and the window lies there
    bool iyi = true;
    for (int k = 0; k < 4; k++) {
      RECT r;
      GetWindowRect(p, &r);
      const int g = r.right - r.left, y = r.bottom - r.top, kalin = 110;
      denemeCalisma = RECT{k == 0 ? kalin : 0, k == 1 ? kalin : 0, 1920 - (k == 2 ? kalin : 0), 1080 - (k == 3 ? kalin : 0)};
      SetWindowPos(p, nullptr, denemeKay + (k == 2 ? 1920 - g : 0), k == 3 ? 1080 - y : 0, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
      SendMessageW(p, WM_SETTINGCHANGE, SPI_SETWORKAREA, 0);
      iyi &= GetWindowRect(p, &r) && r.left - denemeKay >= denemeCalisma.left && r.top >= denemeCalisma.top && r.right - denemeKay <= denemeCalisma.right && r.bottom <= denemeCalisma.bottom;
      denemeCalisma = RECT{0, 0, 0, 0};
    }
    return iyi;
  };
  { // the windows in the middle: on a smaller screen with large letters they would end below it
    for (int dpi : {144, 168}) {
    denemeDpi = dpi;
    const std::string olcek = " @" + std::to_string(dpi);
    Onay o;
    o.komut = "send";
    o.birim = 100000000;
    o.adres = std::wstring(62, L'q');
    o.isim = L"ayse.jj";
    o.ucret = o.uyari = L"Bu bir denemedir. Bu bir denemedir. Bu bir denemedir. Bu bir denemedir. Bu bir denemedir. Bu bir denemedir.";
    auto dene = [&](const char* ad, const std::function<void()>& ac, HWND& p, Panel& P, bool kuculur = true) {
      denemeEkran = KUCUK;
      ac();
      const Yerler taze = yerler(p);
      DestroyWindow(p);
      denemeEkran = BUYUK;
      ac();
      const HWND h = p;
      const Yerler genis1 = yerler(p);
      if (onayAlan) yaz(onayAlan, L"1");
      auto gec2 = [&](const RECT& e, UINT ne, WPARAM w) {
        denemeEkran = e;
        SendMessageW(p, ne, w, 0);
        RECT r;
        return GetWindowRect(p, &r) && r.left >= denemeKay && r.top >= 0 && r.right <= denemeKay + e.right && r.bottom <= e.bottom && P.zemin.size() == (size_t)P.g * P.y;
      };
      const bool kucuk = gec2(KUCUK, WM_DISPLAYCHANGE, 32) && yerler(p) == taze && (taze != genis1) == kuculur && icinde(taze);
      denemeEkran = BUYUK;
      SendMessageW(p, WM_DISPLAYCHANGE, 32, 0);
      const bool cubuk = kenarlar(p);
      const bool buyuk = gec2(BUYUK, WM_SETTINGCHANGE, SPI_SETWORKAREA) && yerler(p) == genis1;
      bak((std::string(ad) + ", the taskbar at each edge: it stands beside it" + olcek).c_str(), cubuk);
      bak((std::string(ad) + ", a smaller screen: it stands there whole, laid out as a new one, and back" + olcek).c_str(), kucuk && buyuk && p == h && (!onayAlan || alanOku(onayAlan) == "1"));
      DestroyWindow(p);
    };
    dene("the last check", [&] { onayPenceresi(0, o); }, onayPencere, onayPan);
    dene("the question about the fee", [] { ucretPenceresi(0, L"0.05", L"x"); }, ucretPencere, ucretPan);
    dene("the window at the end", [] { kapanPenceresi(); }, kapanPencere, kapanPan, dpi > 144); // it is low enough, if the letters are not very large
    std::wstring uzun;
    for (int i = 0; i < 60; i++) uzun += L"Satir " + std::to_wstring(i) + L"\n";
    dene("a question about a network", [&] { sorPenceresi(uzun, L"Deneme", L"Evet"); }, sorPencere, sorPan);
    denemeEkran = RECT{0, 0, 2560, 1440};
    sorPenceresi(uzun, L"Deneme", L"Evet");
    sorKaydir((int)((sorTam - sorKutu()) * 0.55f / (pyazi(sorPan, 16) * 1.33f)));
    const float pay = sorKay / sorTam;
    const bool once = !sorOkundu && pay > 0.2f;
    auto sorGec = [&](const RECT& e) {
      denemeEkran = e;
      SendMessageW(sorPencere, WM_DISPLAYCHANGE, 32, 0);
      return sorTam == yaziBoyu(uzun, L"Segoe UI", (float)pyazi(sorPan, 16), (float)pw(sorPan, 568)) && !sorOkundu;
    };
    const float tam0 = sorTam;
    bool ayni = sorGec(RECT{0, 0, 1024, 768}) && sorTam < tam0 && fabsf(sorKay / sorTam - pay) < 0.02f;
    ayni &= sorGec(RECT{0, 0, 2560, 1440}) && fabsf(sorKay / sorTam - pay) < 0.02f;
    bak(("a question about a network, a smaller screen: its text is measured again, and stands at the same place" + olcek).c_str(), once && ayni);
    sorKaydir(1000);
    bak(("and it is read to its end only by the user" + olcek).c_str(), sorOkundu);
    DestroyWindow(sorPencere);
    // the request of a site: its text fits on the large screen only
    auto istek = [] {
      kapiSiradaki = KapiIstek{};
      kapiSiradaki.no = "ekran";
      kapiSiradaki.site = "defter.jj";
      kapiSiradaki.tur = "imzala";
      kapiSiradaki.metin = "bir\niki\nuc\ndort\nbes";
      kapiSiradaki.yer = simdikiKasa();
      kapiPenceresiAc();
    };
    dene("the request of a site", istek, kapiPencere, kapiPan);
    denemeEkran = BUYUK;
    istek();
    const bool sigdi = kapiPencere && !kY.tasiyor;
    denemeEkran = KUCUK;
    SendMessageW(kapiPencere, WM_DISPLAYCHANGE, 32, 0);
    const bool tasti = kY.tasiyor;
    denemeEkran = BUYUK;
    SendMessageW(kapiPencere, WM_DISPLAYCHANGE, 32, 0);
    bak(("the request of a site, a smaller screen: it says that its text goes on" + olcek).c_str(), sigdi && tasti && !kY.tasiyor);
    DestroyWindow(kapiPencere);
    { // the state of the network: a note that breaks into another number of lines on the smaller screen
      const bool vardi1 = agVar;
      std::string surum = "0.2.0";
      std::wstring cumle;
      for (int i = 0; i < 12; i++) cumle += D(L"Bu birkaç dakika sürebilir. Düğüm hazır olunca bakiyen ve isimlerin görünür.") + std::wstring(L" ");
      std::vector<AgNot> notlar{{D(L"Düğüme ulaşılamıyor."), L"", L"netsh advfirewall firewall add rule name=JJ dir=in"}};
      std::swap(agSurum, surum);
      std::swap(agNotlar, notlar);
      agVar = true;
      bool bulundu = false, iyi = true;
      for (int n = 80; n < 700 && !bulundu; n += 5) {
        agNotlar[0].uzun = cumle.substr(0, n);
        denemeEkran = KUCUK;
        durumAc(0);
        const std::vector<DurumYer> y0 = durumYer;
        const Yerler p0 = yerler(durumPencere);
        DestroyWindow(durumPencere);
        denemeEkran = BUYUK;
        durumAc(0);
        const Yerler p1 = yerler(durumPencere);
        for (size_t i = 0; i < std::min(y0.size(), durumYer.size()); i++) bulundu |= fabsf(y0[i].uzunYuk - durumYer[i].uzunYuk) > 12;
        if (bulundu) {
          denemeEkran = KUCUK;
          SendMessageW(durumPencere, WM_DISPLAYCHANGE, 32, 0);
          iyi = y0.size() == durumYer.size() && !memcmp(y0.data(), durumYer.data(), y0.size() * sizeof y0[0]) && yerler(durumPencere) == p0;
          denemeEkran = BUYUK;
          SendMessageW(durumPencere, WM_DISPLAYCHANGE, 32, 0);
          iyi &= yerler(durumPencere) == p1 && kenarlar(durumPencere);
        }
        DestroyWindow(durumPencere);
      }
      agVar = vardi1;
      std::swap(agSurum, surum);
      std::swap(agNotlar, notlar);
      bak(("the state of the network, a smaller screen: its texts are measured again, and back" + olcek).c_str(), bulundu && iyi);
    }
    { // the window beside the clock has a place of its own
      denemeEkran = BUYUK;
      tepsiPenceresiAc(POINT{1900, 1070}, false);
      RECT once1, sonra1;
      GetWindowRect(tepsiPencere, &once1);
      denemeEkran = KUCUK;
      SendMessageW(tepsiPencere, WM_DISPLAYCHANGE, 32, 0);
      bak(("the window of the icon, a smaller screen: it is left where it stands" + olcek).c_str(), tepsiPencere && GetWindowRect(tepsiPencere, &sonra1) && EqualRect(&once1, &sonra1) && once1.right - denemeKay > KUCUK.right);
      if (tepsiPencere) DestroyWindow(tepsiPencere);
    }
    { // Windows can name no screen, or none with a place on it
      denemeEkran = BUYUK;
      onayPenceresi(0, o);
      yaz(onayAlan, L"1");
      const Yerler once1 = yerler(onayPencere);
      auto saglam = [&] {
        BITMAP b{};
        return onayPencere && GetObjectW(onayPan.bmp, sizeof b, &b) && b.bmWidth == onayPan.g && b.bmHeight == onayPan.y && onayPan.zemin.size() == (size_t)onayPan.g * onayPan.y && yerler(onayPencere) == once1;
      };
      bool iyi = saglam();
      for (int k = 0; k < 3 && iyi; k++) {
        denemeEkran = k == 0 ? RECT{0, 0, 1366, 0} : KUCUK;
        if (k == 1) denemeCalisma = RECT{0, 0, 1366, 0};
        denemeEkranYok = k == 2;
        SendMessageW(onayPencere, WM_DISPLAYCHANGE, 32, 0);
        iyi = saglam();
        denemeCalisma = RECT{0, 0, 0, 0};
      }
      if (iyi) panelCiz(onayPan);
      bak(("a screen that Windows cannot name: an open window stays whole" + olcek).c_str(), iyi && alanOku(onayAlan) == "1");
      if (iyi) DestroyWindow(onayPencere);
      denemeEkranYok = true;
      onayPenceresi(0, o);
      bak(("and one that is opened then stands there" + olcek).c_str(), onayPencere && icinde(yerler(onayPencere)));
      if (onayPencere) DestroyWindow(onayPencere);
      denemeEkranYok = false;
    }
    }
    denemeDpi = 0;
  }
  { // the desk
    denemeEkran = KUCUK;
    takasAc();
    takasKur(TG_ILANVER);
    const Yerler taze = yerler(takasPencere);
    DestroyWindow(takasPencere);
    denemeEkran = BUYUK;
    takasAc();
    takasKur(TG_ILANVER);
    const Yerler genis1 = yerler(takasPencere);
    const HWND a = takasA[0], p = takasA[2];
    yaz(a, L"12");
    yaz(p, L"parola-9");
    auto haber = [&](const RECT& e) {
      denemeEkran = e;
      SendMessageW(takasPencere, WM_DISPLAYCHANGE, 32, MAKELPARAM(e.right, e.bottom));
      RECT r;
      return GetWindowRect(takasPencere, &r) && r.left >= denemeKay && r.top >= 0 && r.right <= denemeKay + e.right && r.bottom <= e.bottom;
    };
    bool oldu = haber(KUCUK);
    const Yerler y = yerler(takasPencere);
    bak("the desk for swaps, a smaller screen: it stands there whole, laid out as a new one", oldu && y == taze && y != genis1 && icinde(y));
    bak("the desk for swaps, another screen: what was typed and the password stay", takasA[0] == a && alanOku(a) == "12" && SendMessageW(a, EM_CANUNDO, 0, 0) && takasA[2] == p && alanOku(p) == "parola-9" && takasG == TG_ILANVER);
    oldu = haber(BUYUK);
    bak("the desk for swaps, and back: as it was", oldu && yerler(takasPencere) == genis1 && takasPan.zemin.size() == (size_t)takasPan.g * takasPan.y);
    bak("the desk for swaps, the taskbar at each edge: it stands beside it", kenarlar(takasPencere));
    haber(BUYUK);
    takasKur(TG_ILANLAR);
    oldu = haber(KUCUK);
    bak("the desk for swaps, the list too", oldu && icinde(yerler(takasPencere)));
    auto icerde = [&] {
      RECT r;
      return GetWindowRect(takasPencere, &r) && r.left >= denemeKay && r.top >= 0 && r.right <= denemeKay + denemeEkran.right && r.bottom <= denemeEkran.bottom;
    };
    SetWindowPos(takasPencere, nullptr, denemeKay + 900, 300, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE); // as Windows can leave it: the size is right, the place is not
    bool yerinde = !icerde();
    SendMessageW(takasPencere, WM_SETTINGCHANGE, SPI_SETWORKAREA, 0);
    yerinde &= icerde();
    ShowWindow(takasPencere, SW_HIDE);
    SetWindowPos(takasPencere, nullptr, denemeKay + 900, 300, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
    yerinde &= !icerde();
    takasAc();
    bak("the desk for swaps: with the size it has it comes back onto the screen, also when it was hidden meanwhile", yerinde && icerde());
    DestroyWindow(takasPencere);
  }
  denemeEkran = RECT{0, 0, 0, 0};
  denemeHiz = 1;
  denemeKay = kay0;
}
// what the swap desk says inside an open room (desk_strip.h)
static void masaDene(const std::function<void(const char*, bool)>& bak) {
  const int kay0 = denemeKay, tut0 = denemeTut;
  const bool acik0 = haberAcik, arkada0 = denemeArkada;
  denemeKay = 30000;
  denemeArkada = false;
  haberAcik = true;
  if (sabit.empty()) { // a room is entered from the picture
    varsayilanYer();
    boyutHesapla();
    sabitCiz();
  }
  MSG m;
  auto kapa = [] {
    if (sahne) DestroyWindow(sahne);
    if (ozPencere) DestroyWindow(ozPencere);
  };
  auto gir = [&](int r) {
    ozellikAc(r);
    for (const ULONGLONG son = GetTickCount64() + 20000; !(odaHazir && odaYaziBitti) && GetTickCount64() < son; Sleep(2))
      while (GetTickCount64() < son && PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) DispatchMessageW(&m);
    kartSaat();
    return ozPencere && ozRenk == r && odaHazir;
  };
  auto temiz = [] {
    haberSira.clear();
    haberBorc.clear();
    haberVar = haberVerildi = haberListede = haberSessiz = false;
    for (int& n : haberYerSay) n = 0;
    haberBakis = 0;
    masaGeri(HB_SORU | HB_TAKAS | HB_UYARI);
    takasSoru.clear();
    takasSoruHal.clear();
    kartSira.clear();
    std::fill(kartIsik, kartIsik + 4, false);
    kartT = -1;
  };
  auto soru = [](const char* takas, long long son) {
    const std::string jj = "{\"units\":1,\"places\":8,\"coin\":\"JJ\"}", nim = "{\"units\":1,\"places\":5,\"coin\":\"NIM-test\"}";
    return "{\"step\":\"lock-jj\",\"swap\":\"" + std::string(takas) + "\",\"terms\":\"" + std::string(64, 'a') + "\",\"with\":\"jj1qqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqlnm62e\",\"getAt\":\"a\",\"paysFrom\":\"b\",\"until\":" + std::to_string(son) +
           ",\"fee\":" + jj + ",\"otherFeeEach\":null,\"give\":" + jj + ",\"get\":" + nim + ",\"lockedForMs\":1,\"otherLockedForMs\":1}";
  };
  auto hal = [](const std::string& sorular) { takasGeldi("{\"type\":\"state\",\"questions\":[" + sorular + "],\"swaps\":[],\"ended\":[],\"offers\":[]}"); };
  auto gorunur = [] { return kartPen[KART_MASA] && IsWindowVisible(kartPen[KART_MASA]); };
  auto pencereYazisi = [](HWND h) {
    wchar_t y[300] = L"";
    GetWindowTextW(h, y, 300);
    return std::wstring(y);
  };
  auto yazi = [&] { return pencereYazisi(kartPen[KART_MASA]); };
  auto bekler = [](int kutu) { return std::any_of(haberSira.begin(), haberSira.end(), [&](const Haber& h) { return h.kutu == kutu; }) || (haberVar && haberBu.kutu == kutu); };
  auto dur = [](double t) { // as if so much of its time had passed, in front and in full
    kartSaat();
    masaT = t;
    masaGor = std::max(0.0, t - KART_GELIS);
    Sleep(20);
    kartSaat();
  };
  const long long simdi = _time64(nullptr) * 1000, saat = 3600000;
  if (takasPencere) DestroyWindow(takasPencere);
  temiz();
  for (int r = 0; r < 4; r++) {
    denemeTut = TUT_PERDE;
    gir(r);
    hal(soru("s1", simdi + 2 * saat) + "," + soru("s2", simdi + saat));
    kartSaat();
    const std::wstring y = gorunur() ? yazi() : L"";
    bak(("desk in room " + std::to_string(r) + ": a question comes as a card, with the earliest hour and the key").c_str(),
        masaKarti() && y.find(yerKoy(D(L"Bir takas kararını bekliyor, en geç {1}."), takasSaat(simdi + saat))) == 0 && y.find(masaAlti()) != std::wstring::npos && y.find(L"F2") != std::wstring::npos);
    dur(KART_GELIS + 1000);
    bak("desk in a room: a card of one second was not seen: Windows still has to say it", masaKarti() && !masaSoz[1].goruldu && bekler(HB_SORU));
    dur(KART_GELIS + MASA_GOR + 1);
    bak("desk in a room: after two seconds in front it was seen, and Windows does not say it", masaSoz[1].goruldu && !bekler(HB_SORU));
    dur(KART_SURE + KART_GIDIS);
    kartSaat();
    bak("desk in a room: after seven seconds it is a line, and stays", !masaKarti() && gorunur() && masaCizilen[0] == L's');
    hal(soru("s1", simdi + 2 * saat));
    kartSaat();
    bak("desk in a room: one was answered: the line says the hour of the other, and no notice comes", gorunur() && !masaKarti() && yazi().find(takasSaat(simdi + 2 * saat)) != std::wstring::npos && !bekler(HB_SORU));
    hal(soru("s1", simdi + 2 * saat) + "," + soru("s3", simdi + saat));
    kartSaat();
    bak("desk in a room: a new question after one that was seen is said", masaKarti() && bekler(HB_SORU));
    takasSoru[0].son = takasSoru[1].son = simdi - 1;
    kartSaat();
    bak("desk in a room: its hour has passed: it goes", !gorunur() && !masaSoz[1].var);
    hal("");
    temiz();
    kapa();
  }
  { // who has seen it
    gir(0);
    hal(soru("s1", simdi + saat));
    kartSaat();
    denemeArkada = true;
    masaT = KART_GELIS + 1;
    masaGor = MASA_GOR - 1;
    Sleep(20);
    kartSaat();
    kartSaat();
    bak("desk in a room: behind another program its time stands still, and nobody has seen it", !masaSoz[1].goruldu && masaT == KART_GELIS + 1 && bekler(HB_SORU));
    denemeArkada = false;
    denemeTut = TUT_YOK;
    dur(KART_GELIS + MASA_GOR + 1);
    bak("desk in a room: on a locked computer nobody has seen it", !masaSoz[1].goruldu && masaGor == 0 && bekler(HB_SORU));
    denemeTut = TUT_PERDE;
    kapa();
    bak("desk in a room: the room was left before that: Windows has it to say", bekler(HB_SORU) && masaSoz[1].kart);
    if (!haberSira.empty()) haberBu = haberSira[0]; // Windows has shown it, and its time is over
    haberSira.clear();
    haberVar = haberGoruldu = true;
    haberVerildi = false;
    gir(1);
    kartSaat();
    bak("desk in a room: Windows has said it meanwhile: the next room has the line and no card", !masaKarti() && gorunur() && masaCizilen[0] == L's');
    temiz();
    kapa();
  }
  { // money in danger, plain news, and which comes first
    gir(3);
    auto uyari = [&](int onem, long long son, const wchar_t* y) {
      Haber h;
      h.kutu = HB_UYARI, h.ust = L"JJ", h.yazi = y, h.masa = L"k", h.onem = onem, h.son = son;
      haberKoy(h);
    };
    takasHaber("bitti", D(L"Bir takas bitti."));
    hal(soru("s1", simdi + saat));
    uyari(2, simdi + saat, L"uyari");
    kartSaat();
    const bool once = masaNe == 0;
    masaSoz[0].goruldu = true;
    dur(KART_SURE + KART_GIDIS);
    kartSaat();
    const bool sonra = masaNe == 1;
    dur(KART_SURE + KART_GIDIS);
    kartSaat();
    bak("desk in a room: money in danger, then a question, then news", once && sonra && masaNe == 2);
    dur(KART_SURE + KART_GIDIS);
    kartSaat();
    bak("desk in a room: one line for all of them, the most urgent", !masaKarti() && gorunur() && yazi().find(L"uyari") == 0);
    masaSoz[0].son = simdi - 1;
    kartSaat();
    bak("desk in a room: the hour of a warning has passed: it says now", yazi().find(takasHemen()) == 0);
    uyari(-1, 0, L"");
    kartSaat();
    bak("desk in a room: nothing is in danger any more: the next one stands there", gorunur() && !masaSoz[0].var && yazi().find(yerKoy(D(L"Bir takas kararını bekliyor, en geç {1}."), takasSaat(simdi + saat))) == 0);
    haberAcik = false;
    temiz();
    takasHaber("bitti", D(L"Bir takas bitti."));
    hal(soru("s1", simdi + saat));
    kartSaat();
    bak("desk in a room: with the notices off only what waits is shown", !masaSoz[2].var && masaSoz[1].var && gorunur());
    haberAcik = true;
    temiz();
  }
  { // beside the cards of the rooms
    kartVer(1);
    kartSaat();
    kartT = 1000;
    hal(soru("s1", simdi + saat));
    kartSaat();
    const bool bekledi = !masaKarti() && kartT >= 1000;
    kartT = KART_SURE + KART_GIDIS;
    kartVer(2);
    kartSaat();
    kartSaat();
    kartSaat();
    bak("desk in a room: it pushes no card away, and comes before the next", bekledi && masaKarti() && kartT < 0 && kartSira.size() == 1);
    temiz();
    EnableWindow(ozPencere, FALSE);
    hal(soru("s1", simdi + saat));
    kartSaat();
    const bool yok = !gorunur() && !masaGit();
    EnableWindow(ozPencere, TRUE);
    kartSaat();
    bak("desk in a room: nothing over a question of the program, and it comes after it", yok && masaKarti() && gorunur());
    temiz();
    kapa();
  }
  { // a click and F2
    auto f2 = [] {
      MSG t{};
      t.hwnd = ozAlan[0], t.message = WM_KEYDOWN, t.wParam = VK_F2, t.lParam = 1;
      return odaTusu(t);
    };
    for (int n = 0; n < 2; n++) {
      gir(0);
      SetWindowTextW(ozAlan[0], L"ayse.jj");
      SetWindowTextW(ozParola, L"parola-7");
      const HWND once = ozPencere;
      const bool bos = !f2() && !takasPencere;
      hal(soru("s1", simdi + saat));
      kartSaat();
      if (n) f2();
      else {
        SendMessageW(kartPen[KART_MASA], WM_LBUTTONDOWN, 0, 0);
        SendMessageW(kartPen[KART_MASA], WM_LBUTTONUP, 0, 0);
      }
      kartSaat();
      bak(n ? "desk in a room: F2 opens it, and does nothing when nothing stands there; the room stays as it is" : "desk in a room: a click opens it, and the room stays as it is",
          bos && takasVar() && ozPencere == once && ozRenk == 0 && alanOku(ozAlan[0]) == "ayse.jj" && alanOku(ozParola) == "parola-7" && !gorunur() && !masaSoz[1].var);
      SetWindowTextW(ozParola, L"");
      SetWindowTextW(ozAlan[0], L"");
      if (takasPencere) DestroyWindow(takasPencere);
      temiz();
      kapa();
    }
    bool bos = true;
    for (int r = 0; r < 4; r++) { // the key is nobody else's
      gir(r);
      for (const HWND a : {ozAlan[0], ozAlan[1], ozAlan[2], ozParola, ozHesap, ozCikti}) {
        if (!a) continue;
        const std::string y = alanOku(a);
        const HWND once = ozPencere;
        SendMessageW(a, WM_KEYDOWN, VK_F2, 1);
        bos &= alanOku(a) == y && ozPencere == once && !takasPencere;
      }
      for (int id = 0; id < 200; id++)
        if (const HWND d = GetDlgItem(ozPencere, id)) bos &= pencereYazisi(d).find(L"F2") == std::wstring::npos;
      kapa();
    }
    bak("F2 is free in every field of the four rooms", bos);
  }
  { // a question, and whether the desk is in front
    denemeTut = TUT_PERDE;
    takasAc();
    takasKur(TG_TAKASLAR);
    denemeMasaOnde = true;
    hal(soru("s1", simdi + saat));
    const bool sus = !bekler(HB_SORU);
    denemeMasaOnde = false;
    takasSoruBak(500);
    const bool bir = !bekler(HB_SORU);
    takasSoruBak(500);
    bak("the desk goes out of sight before its question was seen: it is said, though not for a moment without any window in front", sus && bir && bekler(HB_SORU));
    takasGeldik();
    const bool geri = !bekler(HB_SORU) && KillTimer(takasPencere, TAKAS_SORU_SAAT);
    denemeMasaOnde = true;
    for (int i = 0; i < 4; i++) takasSoruBak(500);
    denemeMasaOnde = false;
    for (int i = 0; i < 4; i++) takasSoruBak(500);
    bak("the desk is in front again for two seconds: its question was seen, and is not said any more", geri && !bekler(HB_SORU));
    hal(soru("s1", simdi + saat) + "," + soru("s2", simdi + saat));
    bak("the desk is open but not in front: a new question is said at once", bekler(HB_SORU));
    temiz();
    denemeMasaOnde = true;
    takasKur(TG_ILANLAR);
    hal(soru("s4", simdi + saat));
    for (int i = 0; i < 6; i++) takasSoruBak(500);
    denemeMasaOnde = false;
    for (int i = 0; i < 2; i++) takasSoruBak(500);
    bak("the desk shows another list: its question was not seen", bekler(HB_SORU));
    temiz();
    takasKur(TG_TAKASLAR);
    denemeMasaOnde = true;
    denemeTut = TUT_YOK;
    hal(soru("s5", simdi + saat));
    for (int i = 0; i < 6; i++) takasSoruBak(500);
    bak("the desk stands there on a locked computer: its question was not seen", takasSoruHal.size() == 1 && !takasSoruHal.begin()->second.goruldu);
    temiz();
    denemeTut = TUT_PERDE;
    const std::string ilk = soru("s6", simdi + saat);
    auto degis = [&](const char* neyi, const char* neye) {
      std::string y = ilk;
      const size_t i = y.find(neyi);
      return i == std::string::npos ? std::string() : y.replace(i, strlen(neyi), neye);
    };
    auto soylenir = [&](const std::string& yeni) { // the first was seen on the desk, the desk is left, and then this one is asked
      temiz();
      denemeMasaOnde = true;
      hal(ilk);
      for (int i = 0; i < 4; i++) takasSoruBak(500);
      denemeMasaOnde = false;
      for (int i = 0; i < 4; i++) takasSoruBak(500);
      if (bekler(HB_SORU) || yeni.empty()) return -1;
      hal(yeni);
      const int n = bekler(HB_SORU);
      haberGeri(HB_SORU);
      hal(yeni);
      for (int i = 0; i < 4; i++) takasSoruBak(500);
      return n + 2 * bekler(HB_SORU);
    };
    bak("new terms with another network fee only: the same question, not said again", soylenir(degis("\"fee\":{\"units\":1,", "\"fee\":{\"units\":2,")) == 0 && soylenir(degis("\"terms\":\"aaaa", "\"terms\":\"bbbb")) == 0);
    bak("new terms with another amount, another side or another last moment: a new question, said once",
        soylenir(degis("\"give\":{\"units\":1,", "\"give\":{\"units\":2,")) == 1 && soylenir(degis("\"get\":{\"units\":1,", "\"get\":{\"units\":2,")) == 1 && soylenir(degis("jj1qqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqlnm62e", "jj1qqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqpqsw5qpl")) == 1 &&
            soylenir(soru("s6", simdi + 2 * saat)) == 1);
    temiz();
    denemeMasaOnde = true;
    hal(ilk);
    if (!takasSoru.empty()) takasSartAc(TakasSart(takasSoru[0]));
    const bool ilkUcret = takasG == TG_ONAY && takasSart.ucret.n == 1;
    const std::string ilkOzet = takasSart.ozet;
    std::string pahali = degis("\"fee\":{\"units\":1,", "\"fee\":{\"units\":2,");
    if (const size_t i = pahali.find("aaaa"); i != std::string::npos) pahali.replace(i, 4, "bbbb"); // the wallet names other terms by another hash
    hal(pahali);
    bak("the network fee changes while the question is being answered: the new one stands there and is what a yes would name, though no notice says it",
        ilkUcret && takasG == TG_ONAY && takasSart.ucret.n == 2 && takasSart.ozet != ilkOzet && takasSoz == D(L"Şartlar yenilendi. Yeniden bak, sonra tutarı yaz.") && !bekler(HB_SORU));
    takasSoz.clear();
    takasKur(TG_TAKASLAR);
    denemeTut = 0;
    ShowWindow(takasPencere, SW_SHOWMINNOACTIVE);
    bak("a desk that is minimised is not in front", !takasOnde());
    DestroyWindow(takasPencere);
    temiz();
  }
  { // a purchase that was cut off, in the other rooms
    bool hepsi = true;
    denemeTut = TUT_PERDE;
    for (int r = 0; r < 3; r++) {
      gir(r);
      haberVer(3, L"JJ", D(L"Yarım kalan bir isim alımı var. Bitirmek için süre sınırlı."), HB_YARIM);
      kartSaat();
      kartSaat();
      const bool var = kartSira.size() == 1 && kartSira[0].renk == 3 && kartSira[0].ust == D(L"Yarım kalan isim alımı") && kartPen[4] && IsWindowVisible(kartPen[4]) && bekler(HB_YARIM);
      kartT = KART_GELIS + 1000;
      kartSira[0].gor = 2000;
      Sleep(20);
      kartSaat();
      const bool goruldu = !bekler(HB_YARIM) && kartSira.size() == 1;
      kartT = KART_SURE + KART_GIDIS;
      kartSaat();
      kartSaat();
      hepsi &= var && goruldu && kartSira.empty() && kartIsik[3];
      haberVer(3, L"JJ", L"x", HB_YARIM);
      kartSaat();
      haberGeri(HB_YARIM, 3);
      kartSaat();
      hepsi &= kartSira.empty() && !kartIsik[3];
      temiz();
      kapa();
    }
    bak("a purchase that was cut off: a card in each other room, seen there it is not said by Windows, and it goes when it is finished", hepsi);
  }
  { // places: every room, several screens and scales
    const int w0 = penW, h0 = penH, renk0 = ozRenk, dpi0 = denemeDpi;
    const float s0 = penS;
    std::string olmaz;
    auto kes = [](const RECT& a, const RECT& b) {
      RECT c;
      return IntersectRect(&c, &a, &b) != 0;
    };
    const std::wstring z = takasSaat(simdi);
    for (const auto& e : {std::array<int, 3>{1920, 1080, 96}, {1920, 1080, 144}, {2560, 1440, 96}, {2560, 1440, 168}, {3840, 2160, 192}, {1366, 768, 96}, {1366, 768, 120}, {1280, 1024, 96}, {1024, 768, 96}, {3440, 1440, 96}, {1080, 1920, 96}}) {
      penW = e[0], penH = e[1], denemeDpi = e[2];
      penS = std::clamp(std::min(penW / 1920.f, penH / 1080.f), 0.5f, 2.4f);
      const int sag = penW - ow(154);
      for (ozRenk = 0; ozRenk < 4; ozRenk++)
        for (const std::wstring& y : {yerKoy(D(L"Bir takas kararını bekliyor, en geç {1}."), z), yerKoy(D(L"Takas masası {1} olmadan açılmazsa paranı kaybedebilirsin."), z), takasHemen(), std::wstring(D(L"Takas masası kapalı olduğu için açık takasın ilerlemiyor."))})
          for (const bool kart : {true, false}) {
            const MasaOlcu o = masaOlc(y, kart);
            const RECT r = masaYer(o.w, o.h);
            bool iyi = o.sigar && r.top >= 0 && r.bottom <= ow(96) + 1 && !kes(r, RECT{sag - ow(180), ow(54), sag, ow(98)}) && !kes(r, RECT{ow(154), ow(100), sag, penH});
            for (int k = 0; k < 4; k++) {
              if (k == ozRenk) continue;
              const POINT p = kartIsikYer(ozRenk, k);
              iyi &= !kes(r, RECT{p.x - ow(24), p.y - ow(24), p.x + ow(24), p.y + ow(24)});
            }
            for (int yon = 0; yon < 4; yon++)
              if (const int k2 = KOMSU[ozRenk][yon]; k2 >= 0) {
                RECT ad = kenarYaziYeri(yon);
                if (yon == UST || yon == ALT) ad = RECT{penW / 2 - kartAdEni(k2) / 2, ad.top, penW / 2 + kartAdEni(k2) / 2, ad.bottom};
                iyi &= !kes(r, ad);
              }
            if (!iyi) olmaz += " " + std::to_string(e[0]) + "x" + std::to_string(e[1]) + "@" + std::to_string(e[2]) + ":" + std::to_string(ozRenk) + (kart ? "k" : "s") + std::to_string(o.w) + "/" + std::to_string(masaEni()) + "," + std::to_string(o.h) + "/" + std::to_string(ow(94));
          }
    }
    ozRenk = renk0;
    penW = w0, penH = h0, penS = s0, denemeDpi = dpi0;
    bak(("desk in a room: its strip lies over nothing else, and its text stands there to its end" + olmaz).c_str(), olmaz.empty());
  }
  denemeMasaOnde = true;
  denemeTut = tut0;
  haberAcik = acik0;
  denemeArkada = arkada0;
  denemeKay = kay0;
}
static int kendiniDene(const std::wstring& yol) {
  if (agKlasor.empty()) return 4; // it writes and deletes settings
  if (GetEnvironmentVariableW(L"JJ_SELF_TRIAL", nullptr, 0)) return 5; // started by a trial that has lost its guard (agGec)
  SetEnvironmentVariableW(L"JJ_SELF_TRIAL", L"1");
  FILE* f = _wfopen(yol.c_str(), L"wb");
  if (!f) return 2;
  denemeDosya = f;
  SetUnhandledExceptionFilter(denemeCoktu);
  int kotu = 0;
  denemeKendi = true;
  const ULONGLONG basladi = GetTickCount64();
  auto bak = [&](const char* ne, bool iyi) {
    fprintf(f, "%s: %s\n", iyi ? "ok" : "BAD", ne);
    fflush(f);
    kotu += !iyi;
  };
  denemeGiris = 6; // a room is entered more than two hundred times
  akisDene(bak);
  ekranDene(bak);
  masaDene(bak);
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
    { // a payment that was signed waits until a block has it: as handed.rs of the wallet program says it
      const std::string kim = "jj1" + std::string(59, 'q'), zaman = "28.12.2026 09:01", kisa = "jj1qqqqqqqqq…qqqqqq";
      const std::string odeme = "the payment of 1.234,50 JJ to " + kim + ", signed " + zaman, isim = "the transfer of alice.jj to " + kim + ", signed " + zaman;
      const std::string bilinmeyen = hataTurkce("a sentence that is not known here");
      auto say = [&](const std::string& l, const char* komut = "send", DWORD kod = 1) { return turkceCikti(komut, l + "\r\n", kod); };
      const std::string simdi = ". Nothing was sent now. ", yine = " To pay a second time all the same: add --second-payment", yeni = "send-again 0a1b2c3d";
      struct Ret {
        std::string l;
        bool odeme; // the sentence names it
        std::string id; // of the one that is offered
      };
      const std::string arkada = "the same payment waits behind an earlier one: " + odeme + ". The node does not have it now. An earlier transaction of this account is missing there: ",
                        arkadaSon = ". The payment can go once that number is used. A new one would use it, and then BOTH can be paid";
      const Ret ret[] = {
          {"the same payment waits already: " + odeme + ". It is in no block yet. A second one is paid as well" + simdi + "It does not have to be sent again. If you want to pay a second time, add --second-payment", true, ""},
          {"you have made the same payment before, and it has not gone: " + odeme + ". The node does not have it now. A new one takes its number, so only one of the two can be paid" + simdi + "To hand over the first one: " + yeni + ". To make a new one in its place: add --instead 0a1b2c3d", true, "0a1b2c3d"},
          {arkada + isim + arkadaSon + simdi + "To hand over the earlier one: send-again 11112222." + yine, true, "11112222"},
          {"another transaction waits in place of the same payment: " + odeme + ". It has the same number, and is in no block yet. If it does not enter one, the payment can still go, and BOTH can be paid" + simdi + "Wait until that one is in a block that stays: the history says then that the payment did not go." + yine, true, ""},
          {"the same payment may not go: " + odeme + ". Block 812 has another transaction of this account with its number, and that block can still be left. Then the payment can go after all, and BOTH can be paid" + simdi + "Wait until that block stays: the history says then that the payment did not go." + yine, true, ""},
          {"the same payment may have been paid: " + odeme + ". Its number was used, and this node does not show by what. A new one could be paid as well" + simdi + "Look for it with another node: history --blocks 900 --node <address>. This node does not show it." + yine, true, ""},
          {"not known what became of the same payment: " + odeme + ". This node does not say it now. BOTH can be paid" + simdi + "Look at the history. If you want to pay a second time, add --second-payment", true, ""},
          {"another run of this wallet has just sent the same: " + odeme + ". Nothing was sent now.", true, ""},
          {"this node does not say what became of " + odeme + ", and a new transaction could take its number. Nothing was sent. Try again later, or use another node (--node).", true, ""},
          {"this node is behind: it does not have block 812 yet, in which a payment of this wallet was seen. Nothing was sent. Wait until it has caught up, or use another node (--node). If that block is gone for good (the network was begun anew): " + yeni, false, "0a1b2c3d"},
          {"ALREADY PAID: " + odeme + " is in block 812. Nothing was sent.", true, ""},
          {"this node is behind: x", false, ""}, // other words one day
          {"the node's answer changed while this command ran: look again. Nothing was sent.", false, ""},
          {"BUSY: another run of this wallet is sending at this moment. Nothing was sent.", false, ""},
          {"UNREADABLE FILE: C:\\Users\\x\\jj\\handed-over.json cannot be read. It holds payments that were signed and may not have gone yet. Do not delete it: move it to another folder and look at the history. A payment that is not there may still go: anybody who has it can hand it over. Nothing was sent.", false, ""},
          {"cannot lock C:\\Users\\x\\jj\\handed-over.lock: not supported. If this folder cannot lock files (some network folders cannot), copy the keystore and handed-over.json together to a folder of this computer and use them there. Nothing was sent.", false, ""},
          {"cannot write C:\\Users\\x\\jj\\handed-over.json: no space left. Nothing was sent.", false, ""},
          {"NOT WRITTEN: C:\\Users\\x\\jj\\handed-over.json. It could not be read again if this were written; it stays as it is. Nothing was sent.", false, ""},
      };
      auto teklif = [&](const std::string& soz, bool birak = false) { // what is offered with that sentence
        std::lock_guard<std::mutex> k(yineKilit);
        std::optional<Yine> o;
        for (const Yine& y : yineler)
          if (y.soz == soz) o = y;
        if (birak) yineler.clear();
        return o;
      };
      auto soyle = [](std::string s) {
        while (!s.empty() && (s.back() == '\n' || s.back() == '\r')) s.pop_back();
        return s;
      };
      teklif("", true);
      std::set<std::string> ayri{bilinmeyen};
      int n = 0;
      for (const Ret& r : ret) {
        bool belirsiz = true;
        const std::string o = turkceCikti("send", "ERROR: " + r.l + "\r\n", 1, &belirsiz);
        bak(("a payment that waits: refusal " + std::to_string(++n) + " has its own sentence, and it is known that nothing went").c_str(),
            o.rfind("HATA: ", 0) == 0 && ayri.insert(o.substr(6)).second && o.find(bilinmeyen) == std::string::npos && o.find('{') == std::string::npos && o.find("--") == std::string::npos && o.find("send-again") == std::string::npos && o.find("and a new") == std::string::npos && o.find("in block 812") == std::string::npos && !belirsiz &&
                o.find(ingilizce ? "othing was sent" : "içbir şey gönderilmedi") != std::string::npos && r.odeme == (o.find(kisa) != std::string::npos && o.find(zaman) != std::string::npos && o.find(ingilizce ? "1,234.50 JJ" : "1.234,50 JJ") != std::string::npos));
        const std::optional<Yine> t = teklif(soyle(o), true);
        bak(("a payment that waits: refusal " + std::to_string(n) + " offers what the wallet names, and nothing else").c_str(), t ? t->ret && t->id == r.id && !r.id.empty() : r.id.empty());
      }
      say("ERROR: " + ret[1].l), say("ERROR: " + ret[2].l), say("ERROR: " + ret[9].l);
      {
        const auto a = teklif(soyle(say("ERROR: " + ret[1].l))), b = teklif(soyle(say("ERROR: " + ret[2].l))), c = teklif(soyle(say("ERROR: " + ret[9].l)));
        bak("a payment that is offered again: which one it is. Behind an earlier one it is the earlier one", a && !a->odeme.isim && a->odeme.kime == kim && a->odeme.an == zaman && b && b->odeme.isim && b->odeme.ne == "alice.jj" && c && c->odeme.ne.empty());
        const std::string bas = "you have made the same payment before, and it has not gone: " + odeme + simdi;
        say("ERROR: " + bas + yeni);
        bak("an offer goes when the same sentence comes without one", !teklif(soyle(say("ERROR: " + bas + "x"))));
        const auto d = teklif(soyle(say("ERROR: " + arkada + "one that this wallet does not keep" + arkadaSon + simdi + yine.substr(1))), true);
        bak("a payment that waits behind one that is not kept: nothing is offered", !d);
      }
      { // the id comes from its place in the wallet's own lines only
        std::string olmaz;
        for (const std::string& s : {std::string("0a1b2c3"), std::string("0a1b2c3d4"), std::string("0A1B2C3D"), std::string("0a1b2c3g"), std::string("0a1b2c3d\" x"), std::string("0a1b2c3d, x"), std::string("<id>"), std::string()}) {
          const std::string l = "you have made the same payment before, and it has not gone: " + odeme + simdi + "To hand over the first one: send-again " + s;
          if (teklif(soyle(say("ERROR: " + l)), true)) olmaz += " [" + s + "]";
        }
        for (const std::string& l : {"ERROR: node rejected the transaction: \"you have made the same payment before, and it has not gone: x. " + yeni + "\"", "ERROR: the same payment waits already: " + odeme + ". " + yeni, "x TOO OLD TO GO BY ITSELF: " + odeme + ". " + yeni,
                                     "DID NOT GO: " + odeme + ". " + yeni, "ERROR: DID NOT GO: " + odeme + ". " + yeni})
          if (teklif(soyle(say(l)), true)) olmaz += " " + l.substr(0, 40);
        say("TOO OLD TO GO BY ITSELF: " + odeme + ". " + yeni, "msg-read", 0);
        std::lock_guard<std::mutex> k(yineKilit);
        bak(("a payment that is offered again: its number has eight digits, and stands in a line of the wallet" + olmaz).c_str(), olmaz.empty() && yineler.empty());
      }
      bak("a payment that waits: a name that is being bought elsewhere is something else", hataTurkce("BUSY: another run of this wallet is buying alice.jj at this moment. Nothing was sent.") != hataTurkce(ret[13].l));
      std::vector<std::string> elde;
      for (const std::string& w : {odeme, isim}) {
        elde.push_back("handed over again: " + w + ". The node did not have it. It is the same payment, not a new one.");
        elde.push_back("tried again, no clear answer: " + w + ". The node gave no answer that says what became of it. It is the same payment, not a new one.");
        elde.push_back("TOO OLD TO GO BY ITSELF: " + w + ". This node does not have it. It is more than a day old, so it is not handed over by itself any more. To hand it over: send-again 0a1b2c3d. It cannot be called back: anybody who has it can still hand it over, until another transaction of this account has its number.");
        elde.push_back("GIVEN UP FOR A NEWER ONE: " + w + ". This node does not have it, and it is not handed over by itself: the payment of 7,00 JJ to " + kim + ", signed 28.12.2026 09:05 has the same number, and you asked for that one later. Only one of the two can be paid. To hand over the earlier one all the same: send-again 0a1b2c3e.");
        for (const char* neden : {"the balance does not cover it now", "its fee is below what the node takes now"})
          elde.push_back("REFUSED FOR NOW: " + w + ". The node does not have it and does not take it now (" + neden + "). It is kept and tried again. Once another transaction of this account has its number, it cannot go any more.");
        elde.push_back("ANOTHER ONE WAITS IN PLACE OF: " + w + ". Another transaction of this account with its number waits at the node. Once that one is in a block that stays, this payment cannot go any more. Do not send it anew before that: both could be paid.");
        elde.push_back("DID NOT GO: " + w + ". Block 812 has another transaction of this account with its number, so it cannot go any more. If it is still to be paid, send it anew.");
        elde.push_back("MAY NOT GO: " + w + ". Block 812 has another transaction of this account with its number. That block can still be left; if it stays, this payment cannot go any more. Do not send it anew before that: both could be paid.");
        elde.push_back("NOT KNOWN WHAT BECAME OF: " + w + ". It MAY HAVE BEEN PAID: its number was used, and this node does not show by what. It is not handed over any more. Before you pay again, look for it with another node: history --blocks 900 --node <address>. This node does not show it.");
        elde.push_back("WARNING: this takes the number of " + w + ". Once this is in a block that stays, that payment cannot go any more. Do not send it anew before that: both could be paid.");
        elde.push_back("WARNING: this node is behind: it does not have block 812 yet, in which " + w + " was seen, and this takes its number. If that block comes back, that payment is paid. Do not send it anew.");
      }
      const size_t adli = elde.size();
      for (const char* s : {"handed over again: x", "tried again, no clear answer: x", "TOO OLD TO GO BY ITSELF: x", "GIVEN UP FOR A NEWER ONE: x", "REFUSED FOR NOW: x", "ANOTHER ONE WAITS IN PLACE OF: x", "DID NOT GO: x", "MAY NOT GO: x", "NOT KNOWN WHAT BECAME OF: x", "WARNING: this takes the number of x"}) elde.push_back(s); // other words one day
      const std::string yazilmaz = "WARNING: C:\\Users\\x\\jj\\handed-over.json was written, but it may be lost if the computer loses its power now: x", bakilmaz = "WARNING: cannot reach node: x.";
      elde.insert(elde.end(), {"note: it is kept, and the next command hands it over again if the node does not have it. It can be paid only once.",
                               "WARNING: this has not gone now, but it could not be taken out of the file of payments, so it may be handed over later: x", "WARNING: what was seen of the kept payments could not be noted: cannot write C:\\x: y.", yazilmaz,
                               "note: another run of this wallet is using the file of kept payments; they were not looked at now.", bakilmaz + " The purchase goes on without it.", bakilmaz + " The swaps go on without it."});
      for (int i : {14, 15, 16, 17}) elde.push_back("WARNING: " + ret[i].l.substr(0, ret[i].l.find(" Nothing was sent.")));
      for (int i : {14, 15, 16, 17}) // as the steps of a swap and of a name say them
        for (const char* son : {" The purchase goes on without it.", " The swaps go on without it."})
          bak("a payment that waits: the same reason where the work goes on without the file", say(elde[elde.size() - 4 + (i - 14)] + son, "balance", 0) == say(elde[elde.size() - 4 + (i - 14)], "balance", 0));
      const std::string belki = say(elde[8], "balance", 0), kesin = say(elde[7], "balance", 0), odenmis = say(elde[9], "balance", 0);
      bak("a payment that waits: one that may not go is not over, and is not to be sent again yet",
          belki.rfind(dar(D(L"Gitmeyebilir: ")), 0) == 0 && belki.find(ingilizce ? "do not send it again now" : "şimdi yeniden gönderme") != std::string::npos && belki.find(kisa) != std::string::npos && belki.find(zaman) != std::string::npos &&
              belki.find(ingilizce ? "cannot go" : "artık gidemez") == std::string::npos && kesin.find(ingilizce ? "cannot go" : "artık gidemez") != std::string::npos);
      bak("a payment that waits: one whose number was used may have been paid", odenmis.rfind(dar(D(L"Ödenmiş olabilir: ")), 0) == 0);
      std::string olmaz;
      std::set<std::string> sozler;
      for (size_t n = 0; n < elde.size(); n++) {
        const std::string o = say(elde[n], "balance", 0);
        const bool ad = n < adli;
        if (o.empty() || !sozler.insert(o).second || o.find('{') != std::string::npos || o.find("--") != std::string::npos || (ad && (o.find(kisa) == std::string::npos || o.find(zaman) == std::string::npos || o.find(n < adli / 2 ? "234" : "alice.jj") == std::string::npos))) olmaz += " " + std::to_string(n + 1);
      }
      bak(("a payment that waits: what the wallet says of it beside other work has a sentence for each case" + olmaz).c_str(), olmaz.empty());
      bak("a payment that waits: that another wallet has some is no news", say("note: C:\\x\\handed-over.json also holds 2 payment(s) of another network or another wallet. They are left alone.", "balance", 0).empty());
      { // send-again: the first words say what came of it
        const std::string blok = "another transaction of this account with its number was seen in block 812 earlier, and this node does not show that block now";
        const std::vector<std::pair<std::string, bool>> son = {
            {"AT THE NODE: " + odeme + ". It waits there for the next block.", true}, {"IN A BLOCK: " + odeme + ": in block 812, kept until that block stays.", true}, {"DONE: " + odeme + ": in block 812, and it stays there.", true},
            {"NOT TAKEN: " + odeme + ". The node does not take it now (the balance does not cover it now). It is still kept.", false}, {"NOT TAKEN: " + odeme + ". The node does not take it now (an earlier transaction of this account is missing there). It is still kept.", false},
            {"NOT TAKEN: " + odeme + ". The node does not take it now (reason: size). It is still kept.", false}, {"NO CLEAR ANSWER: " + odeme + ". This node does not say what became of it. It is still kept, and can be paid only once.", false},
            {"ANOTHER ONE WAITS IN PLACE OF: " + odeme + ": another transaction of this account with its number waits at the node. Nothing was sent.", false}, {"MAY NOT GO: " + odeme + ": may not go: block 812 has another. Nothing was sent.", false},
            {"DID NOT GO: " + odeme + ": did not go. Nothing was sent.", false}, {"NOT KNOWN WHAT BECAME OF: " + odeme + ": not known what became of it. It may have been paid. Nothing was sent.", false},
            {"SEEN EARLIER: " + odeme + ": was seen in block 812 earlier, and this node does not show that block now. It is still kept. Nothing was sent.", false}, {"SEEN EARLIER: " + odeme + ": " + blok + ". It is still kept. Nothing was sent.", false},
            {"NOT KEPT: this wallet knows no payment 0a1b2c3d. There was none, or it has been over for more than seven days: look at the history before you send anything anew. Nothing was sent.", false}};
        std::set<std::string> gorulen{bilinmeyen};
        std::string yanlis;
        for (const auto& [l, oldu] : son) {
          bool belirsiz = true;
          const std::string o = turkceCikti("send-again", (oldu ? "" : "ERROR: ") + l + "\r\n", oldu ? 0 : 1, &belirsiz);
          if (oldu != (o.rfind("HATA: ", 0) != 0) || o.size() < 20 || belirsiz || !gorulen.insert(oldu ? o : o.substr(6)).second || o.find('{') != std::string::npos || (l.rfind("NOT KEPT", 0) != 0 && (o.find(kisa) == std::string::npos || o.find(zaman) == std::string::npos))) yanlis += " " + l.substr(0, l.find(": "));
        }
        bak(("a payment that is handed over again: each outcome has its own sentence" + yanlis).c_str(), yanlis.empty());
        bool belirsiz = false;
        turkceCikti("send-again", "", 0xc0000005, &belirsiz);
        bak("a payment that is handed over again, and the program ended without a word: not known", belirsiz);
      }
      { // other things that can stand where a time or an address does
        const std::string s = say("TOO OLD TO GO BY ITSELF: the payment of 5,00 JJ to (no valid address), signed while the clock of this computer was ahead. x", "balance", 0), u = say("TOO OLD TO GO BY ITSELF: " + odeme + " UTC. x", "balance", 0);
        bak("a payment that waits: no valid address, no time, and a time without its zone", s.find(D("(geçersiz adres)")) != std::string::npos && s.find(D("bilgisayarın saati ileriyken imzalandı")) != std::string::npos && u.find(zaman + " UTC") != std::string::npos);
      }
      bak("the work of others: only the warnings, or all that is said of earlier payments", eldeSozu(elde[0] + "\r\nx\r\n" + elde[10] + "\n", true) == say(elde[10], "balance", 0) && eldeSozu(elde[0] + "\r\nx\r\n" + elde[10]) == say(elde[0], "balance", 0) + say(elde[10], "balance", 0));
      teklif("", true);
      const std::string once = elde[0] + "\r\n", gitti = "sent: 5,00 JJ -> jj1qqqqqqq…qqqqqq  (fee 0,10 JJ)  (processed in the next block)";
      const std::string o = say(once + gitti, "send", 0), r = say(once + "ERROR: " + ret[0].l);
      bak("a payment that waits: the result of this sending stands first, and it below", o == say(gitti, "send", 0) + say(elde[0], "balance", 0) && r == say("ERROR: " + ret[0].l) + say(elde[0], "balance", 0) && r.rfind("HATA: ", 0) == 0);
      bool belirsiz = false;
      const std::string cokme = turkceCikti("send", once, 0xc0000005, &belirsiz);
      bak("a payment that waits: a sentence about it is no answer to this sending: whether that went is not known", belirsiz && cokme == turkceCikti("send", "", 0xc0000005) + say(elde[0], "balance", 0));
      const std::string dugum = say("ERROR: node rejected the transaction: \"DID NOT GO: x\"");
      std::string yazilan; // the log takes the first words of a line it does not know: as far as the colon, and there the payment begins
      for (const Ret& r : ret) yazilan += kendiSozu("ERROR: " + r.l);
      for (const std::string& s : elde) yazilan += kendiSozu(s);
      bak("a payment that waits: neither its recipient nor its amount is for the log", yazilan.find("jj1") == std::string::npos && yazilan.find("234") == std::string::npos && yazilan.find("alice") == std::string::npos);
      bak("a payment that waits: a node's words do not become such a sentence", dugum.find(dar(D(L"Gitmedi: "))) == std::string::npos);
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
      haberBorc.clear();
      haberVar = haberVerildi = haberListede = haberGec = false;
      haberSessiz = false;
      for (int& n : haberYerSay) n = 0;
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
    { // the mark in the colour of the room
      auto renkler = [](HICON i) { // the two colours that most of it has
        std::map<uint32_t, int> say;
        ICONINFO b{};
        if (!i || !GetIconInfo(i, &b)) return std::vector<uint32_t>{};
        BITMAP o{};
        GetObjectW(b.hbmColor, sizeof o, &o);
        BITMAPINFO bi{};
        bi.bmiHeader = {sizeof bi.bmiHeader, o.bmWidth, -o.bmHeight, 1, 32};
        std::vector<uint32_t> px((size_t)o.bmWidth * o.bmHeight);
        const HDC dc = GetDC(nullptr);
        GetDIBits(dc, b.hbmColor, 0, o.bmHeight, px.data(), &bi, DIB_RGB_COLORS);
        ReleaseDC(nullptr, dc);
        DeleteObject(b.hbmColor);
        DeleteObject(b.hbmMask);
        for (uint32_t p : px)
          if (p >> 24 == 255) say[p & 0xFFFFFF]++;
        std::vector<std::pair<int, uint32_t>> l;
        for (auto& s : say) l.push_back({-s.second, s.first});
        std::sort(l.begin(), l.end());
        std::vector<uint32_t> r;
        for (size_t n = 0; n < l.size() && n < 2 && o.bmWidth == GetSystemMetrics(SM_CXICON); n++) r.push_back(l[n].second);
        std::sort(r.begin(), r.end());
        return r;
      };
      auto ton = [](int r, float beyaz) {
        uint32_t c = 0;
        for (int k = 0; k < 3; k++) c = c << 8 | (uint32_t)lroundf(R4[r][k] + (255 - R4[r][k]) * beyaz);
        return c;
      };
      bool hepsi = true;
      for (int r = 0; r < 4; r++) {
        std::vector<uint32_t> ol{ton(r, 0), ton(r, 0.45f)};
        std::sort(ol.begin(), ol.end());
        hepsi &= renkler(haberSimgesi(r)) == ol && haberSimgesi(r) == haberSimgesi(r);
      }
      const std::vector<uint32_t> oz = renkler(haberSimgesi(4));
      bak("the mark in a notice: two tones of the colour of its room, and its own colours where it is about none", hepsi && oz.size() == 2 && (oz[0] & 255) > (oz[0] >> 16) && (oz[1] & 255) < (oz[1] >> 16) && haberSon.hBalloonIcon == haberSimgesi(1) && haberRengi(Haber{3, HB_SONUC}) == 3 && haberRengi(Haber{-1, HB_SORU}) == 0 && haberRengi(Haber{}) == 4);
    }
    bak("the notice itself", haberSon.uFlags == NIF_INFO && haberSon.dwInfoFlags == (NIIF_USER | NIIF_LARGE_ICON) && haberSon.szInfoTitle == std::wstring(L"JJ") && haberSon.szInfo == std::wstring(kutuYazi(1)));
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
    { // a purchase that was cut off, and the room that lists it
      const bool arkada0 = denemeArkada;
      denemeArkada = false;
      temiz();
      bak("the room of the names is entered", gir(3) && odaOnde());
      KasaYeri kasa;
      kasa.yol = L"C:\\x\\k.json", kasa.ag = "x-1", kasa.belli = true;
      KasaYeri baska = kasa;
      baska.yol = L"C:\\y\\k.json";
      auto bilinen = [&](const KasaYeri& y, std::vector<YarimIsim> l) {
        std::lock_guard<std::mutex> k(yarimKilit);
        yarimYer = y;
        yarimlar = l;
      };
      auto isim_ = [](const char* durum) {
        YarimIsim y;
        y.ad = "abcde", y.durum = durum, y.depozito = 100000000, y.kalan = 90;
        return y;
      };
      auto soyle = [] {
        haberSira.clear();
        haberVar = haberVerildi = false;
        haberSira.push_back(Haber{3, HB_YARIM, L"JJ", L"cut off"});
      };
      const std::string yok = "You have no name yet. Register one: name-register <name>\r\n";
      soyle();
      haberIleri();
      odaHazir = false; // still on the way into it
      haberIleri();
      odaHazir = true;
      const bool bekler = haberSira.size() == 1 && !haberVar;
      haberSira.push_back(Haber{-1, 0, L"JJ", L"other"});
      haberIleri();
      const bool oteki = haberVar && hedef() == -1 && haberSira.size() == 1 && haberSira[0].kutu == HB_YARIM;
      denemeArkada = true;
      haberVar = haberVerildi = false;
      haberIleri();
      bak("cut off: no notice comes up over the room that lists it nor on the way into it, and it holds up no other one", bekler && oteki && haberVar && haberBu.kutu == HB_YARIM);
      bilinen(kasa, {isim_("ready")});
      denemeArkada = true;
      soyle();
      odaListeKur("names", yok, kasa);
      const bool durur = haberSira.size() == 1, satir = odaSatirlar.size() == 1 && odaSatirlar[0].sag == L"90" + std::wstring(D(L" blok"));
      denemeArkada = false;
      SendMessageW(ozPencere, WM_ACTIVATE, WA_ACTIVE, 0);
      const bool gorundu = haberSira.empty();
      soyle();
      odaListeKur("names", yok, kasa);
      bak("the room lists it: its notice goes when the room is in front, and not while another program is", durur && gorundu && haberSira.empty());
      bak("and its line says how many blocks are left", satir);
      YarimIsim onun = isim_("sent");
      onun.baskasi = true;
      bilinen(kasa, {onun});
      odaListeKur("names", yok, kasa);
      bak("its second step is sent, and the name is somebody else's: its line says that, and not that the network is waited for", odaSatirlar.size() == 1 && odaSatirlar[0].orta.rfind(D(L"başkası aldı"), 0) == 0 && odaSatirlar[0].metin.empty());
      denemeArkada = true;
      for (const char* durum : {"sent", "burned"}) {
        bilinen(kasa, {isim_(durum)});
        bak(("nothing can be cut off or saved any more: " + std::string(durum)).c_str(), yarimKesikYok(kasa));
      }
      bilinen(kasa, {});
      soyle();
      odaListeKur("names", yok, kasa);
      const bool bitti = haberSira.empty();
      bilinen(baska, {isim_("ready")});
      soyle();
      odaListeKur("names", yok, kasa);
      const bool baskasi = haberSira.empty();
      bilinen(KasaYeri{}, {});
      soyle();
      odaListeKur("names", yok, kasa);
      bak("it was finished, or is of another wallet: the notice goes. Not before a list was read", bitti && baskasi && haberSira.size() == 1);
      bilinen(KasaYeri{}, {});
      denemeArkada = arkada0;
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
    takasSoru.assign(1, TakasSart{});
    takasHaber("soru", L"x", HB_SORU, takasSoruNo(takasSoru[0]));
    haberVer(-1, L"desk", L"x", HB_TAKAS);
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
      // its notice was lost, and the desk goes on saying how things stand
      {
        const DWORD adim0 = denemeAdim;
        auto kaybol = [&] {
          denemeVar = false;
          denemeAdim = 30;
          ileti(WM_APP + 7, 0, NIN_BALLOONSHOW);
          ileti(WM_APP + 7, 0, NIN_BALLOONTIMEOUT);
          denemeAdim = adim0;
        };
        auto borcta = [] { return !haberVar && haberSira.empty() && haberBorc.size() == 1 && haberBorc[0].kutu == HB_SORU; };
        hal("");
        temiz();
        hal(soru("s5"));
        kaybol();
        const bool ilk5 = borcta();
        hal(soru("s5"));
        const bool hala = borcta();
        haberBak(GetTickCount64() + 31000);
        const bool yine5 = kac() == 1 && haberVar && haberBorc.empty();
        kaybol();
        hal("");
        haberDondu();
        haberBak(GetTickCount64() + 86400000);
        bak("a question whose notice was lost: still asked, it is owed once and given again; no longer asked, it is gone", ilk5 && hala && yine5 && !haberVar && haberSira.empty() && haberBorc.empty());
        hal(soru("s6") + "," + soru("s7"));
        kaybol();
        const bool iki67 = borcta() && haberBorc[0].neler.size() == 2;
        hal(soru("s7"));
        const bool kalir7 = borcta() && haberBorc[0].neler.size() == 1 && haberBorc[0].neler[0].rfind("s7 lock-jj ", 0) == 0 && haberBorc[0].deneme == 1;
        haberBak(GetTickCount64() + 31000);
        bak("two ask with one lost notice, and one is answered: it is owed for the other, with its own times", iki67 && kalir7 && kac() == 1 && haberVar && haberBu.neler.size() == 1);
        hal("");
        temiz();
        hal(soru("sa") + "," + soru("sb"));
        kaybol();
        const bool ikisi = takasSoru.size() == 2;
        const std::string sa = ikisi ? takasSoruNo(takasSoru[0]) : "", sb = ikisi ? takasSoruNo(takasSoru[1]) : "";
        haberSoruGoruldu(sb);
        const bool yalniz = ikisi && borcta() && haberBorc[0].neler == std::vector<std::string>{sa};
        hal(soru("sb"));
        haberBak(GetTickCount64() + 31000);
        bak("one was seen elsewhere, and then the other is answered: nothing is said of the one that was seen", yalniz && kac() == 0 && !haberVar && haberBorc.empty());
        hal("");
        temiz();
        hal(soru("s8") + "," + soru("s9"));
        const std::string s8 = takasSoru.size() == 2 ? takasSoruNo(takasSoru[0]) : "", s9 = takasSoru.size() == 2 ? takasSoruNo(takasSoru[1]) : "";
        const bool biri = haberSoruGoruldu(s8) && haberVar && haberBu.neler.size() == 1;
        const bool oteki = haberSoruGoruldu(s9) && !haberVar && haberSira.empty();
        bak("one question was seen elsewhere: its notice goes once it stands for no other", biri && oteki && !haberSoruGoruldu(s9));
        hal("");
        temiz();
      }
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
    haberVer(3, L"cut off", L"x", HB_YARIM);
    *haberSon.szInfoTitle = 0;
    tepsiKoy();
    bak("so is one about a purchase that was cut off", haberVerildi && haberBu.kutu == HB_YARIM && haberSon.szInfoTitle == std::wstring(L"cut off") && haberSira.empty());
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
    { // Windows shows none while something fills the screen, or ends one before anybody has seen it
      const DWORD adim0 = denemeAdim;
      std::vector<std::wstring> verilen; // what Windows was given, in this order
      denemeVerirken = [&](const std::wstring& y) { verilen.push_back(y); };
      auto kaybol = [&] { // as Windows says it then: shown, and its time is over, now and then twice. Never on the screen, and over after some hundredths of a second
        denemeVar = false;
        denemeAdim = 30;
        ileti(WM_APP + 7, 0, NIN_BALLOONSHOW);
        ileti(WM_APP + 7, 0, NIN_BALLOONTIMEOUT);
        ileti(WM_APP + 7, 0, NIN_BALLOONTIMEOUT);
        denemeAdim = adim0;
      };
      auto kapandi = [&](DWORD ms) { // it stands there, and is over after so long
        denemeVar = false;
        ileti(WM_APP + 7, 0, NIN_BALLOONSHOW);
        denemeVar = true;
        don(300, [] { return haberEkranda; }); // the timer that looks
        denemeVar = false;
        denemeAdim = ms;
        ileti(WM_APP + 7, 0, NIN_BALLOONTIMEOUT);
        denemeAdim = adim0;
      };
      auto borcta = [&] { return !haberVar && !haberVerildi && haberSira.empty() && haberBorc.size() == 1; };
      auto verildi = [&](int kutu) { return haberVar && haberVerildi && haberBu.kutu == kutu && haberSira.empty() && haberBorc.empty(); };
      denemeTut = TUT_ON;
      haberVer(-1, L"question", L"x", HB_SORU);
      don(600, [] { return false; });
      const bool durdu2 = !haberVar && haberSira.size() == 1;
      denemeTut = 0;
      don(2000, [] { return haberVar; });
      bak("something fills the screen: a notice waits, and comes by itself soon after that", durdu2 && verildi(HB_SORU) && !haberBu.tutAn);
      kaybol();
      bak("ended before anybody saw it: it is owed, and counts as one that is there", borcta() && haberDuruyor(HB_SORU, -1));
      bool sirali = true;
      for (const ULONGLONG ara : {30000ull, 120000ull, 600000ull}) {
        const ULONGLONG s = GetTickCount64();
        haberBak(s + ara - 2000);
        sirali &= borcta();
        haberBak(s + ara + 2000);
        sirali &= verildi(HB_SORU) && haberSon.szInfoTitle == std::wstring(L"question");
        kaybol();
      }
      bak("it is given again after half a minute, two and ten minutes", sirali);
      haberBak(GetTickCount64() + 86400000);
      const bool sustu = borcta() && haberDuruyor(HB_SORU, -1);
      haberCek(true);
      haberSal();
      haberBak(GetTickCount64());
      const bool menuden = verildi(HB_SORU);
      kaybol();
      haberBak(GetTickCount64() + 86400000);
      const bool birKez = borcta();
      if (birKez) haberBorc[0].geriAn -= 61000; // more than a minute later
      const bool girdi = gir(0);
      kapa();
      don(2000, [] { return haberVar; });
      bak("after that not by the clock, but whenever the user is back: a menu was open, or a room", sustu && menuden && birKez && girdi && verildi(HB_SORU));
      kapandi(344); // the fastest X that was measured
      bak("once it was seen it is over", !haberVerildi && haberBorc.empty() && haberSira.empty());
      temiz();
      haberVer(-1, L"question", L"x", HB_SORU);
      kaybol();
      const bool once2 = borcta(), vardi2 = haberGeri(HB_SORU);
      haberBak(GetTickCount64() + 31000);
      bak("answered meanwhile: it does not come again, and Windows takes it out of its list", once2 && vardi2 && !haberVar && haberBorc.empty() && haberSira.empty() && !*haberSon.szInfo);
      temiz();
      ileti(WM_APP + 12, 1, 0);
      kaybol();
      const bool once3 = borcta();
      haberVer(1, L"JJ", kutuYazi(3), 3);
      bak("a newer notice says it too: the owed one goes", once3 && verildi(3));
      temiz();
      haberVer(3, L"JJ", isHaberYazi(3), HB_SONUC);
      kaybol();
      const bool once4 = borcta();
      tikla();
      bak("it is clicked in the list of Windows, where one can stay that nobody saw: its room opens", once4 && ozPencere && ozRenk == 3 && haberBorc.empty());
      kapa();
      temiz();
      haberVer(-1, L"JJ", L"first start", 0);
      kaybol();
      const bool once5 = borcta();
      haberCek(false);
      haberSal();
      bak("the window of the icon was opened: the notice of the first start has done its work", once5 && haberBorc.empty() && haberSira.empty());
      temiz();
      denemeTut = TUT_ON;
      haberVer(-1, L"question", L"x", HB_SORU);
      for (int n = 0; n < 30; n++) haberVer(n % 4, L"JJ", std::to_wstring(n), HB_SONUC);
      bak("no more than twelve wait, and the question stays the first", haberSira.size() == HABER_EN && haberSira[0].kutu == HB_SORU && haberSira.back().yazi == L"29");
      denemeTut = 0;
      temiz();
      const bool hazirDi = odaHazir;
      const HWND baska = CreateWindowExW(0, L"STATIC", L"", WS_POPUP, 0, 0, 10, 10, nullptr, nullptr, nullptr, nullptr);
      odaHazir = true;
      const DWORD biz = GetCurrentProcessId();
      const bool kural = perdeOrter(nullptr, biz) && perdeOrter(GetShellWindow(), biz) && perdeOrter(FindWindowW(L"Shell_TrayWnd", nullptr), biz) && perdeOrter(baska, biz) && !perdeOrter(baska, biz + 1);
      odaHazir = false;
      bak("under the curtain of a room: only a window of another program in front lets a notice through, and only once the room is there", baska && kural && perdeOrter(baska, biz + 1));
      odaHazir = true;
      const HWND sahne0 = sahne;
      sahne = baska;
      const int perdeli = tutar(baska, biz, 5), arkada = tutar(baska, biz + 1, 5), mesgul = tutar(baska, biz + 1, 2), kilitli = tutar(baska, biz + 1, 1);
      sahne = nullptr;
      const int perdesiz = tutar(baska, biz, 5);
      sahne = sahne0;
      bak("the curtain counts only while it is there, and what Windows says counts beside it", perdeli == TUT_PERDE && !arkada && mesgul == TUT_WINDOWS && !perdesiz);
      bak("a locked computer is a reason of its own", kilitli == TUT_YOK);
      sahne = baska;
      const HWND ustteki = CreateWindowExW(WS_EX_TOPMOST, L"STATIC", L"", WS_POPUP, 0, 0, 10, 10, nullptr, nullptr, nullptr, nullptr); // from the start: on Server 2022 it was red with one that was made so later
      bak("one window of this trial stays above all others, the other one does not", (GetWindowLongPtrW(ustteki, GWL_EXSTYLE) & WS_EX_TOPMOST) && !(GetWindowLongPtrW(baska, GWL_EXSTYLE) & WS_EX_TOPMOST));
      const bool ustunde = tutar(ustteki, biz + 1, 5) == TUT_PERDE;
      sahne = nullptr;
      const bool perdesizUst = !tutar(ustteki, biz + 1, 5);
      sahne = baska;
      DestroyWindow(ustteki);
      bak("a window of another program that stays above all others does not free the screen from the curtain, one that does not stay there does", ustunde && perdesizUst && !tutar(baska, biz + 1, 5));
      sahne = sahne0;
      odaHazir = hazirDi;
      // the program of the taskbar: what it puts in front for a moment is no other program, a folder is
      WNDCLASSW kl{};
      kl.lpfnWndProc = DefWindowProcW;
      kl.hInstance = GetModuleHandleW(nullptr);
      kl.lpszClassName = L"CabinetWClass";
      const ATOM klasor = RegisterClassW(&kl);
      const HWND dosya = CreateWindowExW(0, L"CabinetWClass", L"", WS_POPUP, 0, 0, 10, 10, nullptr, nullptr, kl.hInstance, nullptr);
      bak("of the taskbar's program only a folder counts as another program", klasor && dosya && kabukMu(baska, biz) && !kabukMu(baska, biz + 1) && !kabukMu(dosya, biz) && !kabukMu(baska, 0) && kabukMu(nullptr, biz));
      if (dosya) DestroyWindow(dosya);
      UnregisterClassW(L"CabinetWClass", kl.hInstance);
      { // a real window as large as the monitor; it cannot be seen
        MONITORINFO mi{sizeof mi};
        GetMonitorInfoW(MonitorFromPoint(POINT{0, 0}, MONITOR_DEFAULTTOPRIMARY), &mi);
        const RECT& e = mi.rcMonitor;
        bool tutarAyni = true;
        auto doldurur = [&](DWORD bicim, int eksik, DWORD kim) {
          const HWND h = CreateWindowExW(WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW, L"STATIC", L"", bicim, e.left, e.top, e.right - e.left, e.bottom - e.top - eksik, nullptr, nullptr, nullptr, nullptr);
          SetLayeredWindowAttributes(h, 0, 0, LWA_ALPHA);
          ShowWindow(h, SW_SHOWNOACTIVATE);
          SetWindowPos(h, nullptr, e.left, e.top, e.right - e.left, e.bottom - e.top - eksik, SWP_NOZORDER | SWP_NOACTIVATE);
          const bool evet = onDoldurur(h, kim);
          tutarAyni &= tutar(h, kim, 5) == (evet ? TUT_ON : 0);
          DestroyWindow(h);
          return evet;
        };
        bak("a window of another program that covers its monitor: a film. Not one with a title bar or a frame, nor a smaller one, nor one of this program",
            doldurur(WS_POPUP, 0, biz + 1) && !doldurur(WS_POPUP | WS_CAPTION, 0, biz + 1) && !doldurur(WS_POPUP | WS_THICKFRAME, 0, biz + 1) && !doldurur(WS_POPUP, 1, biz + 1) && !doldurur(WS_POPUP, 0, biz) && !onDoldurur(nullptr, biz));
        bak("such a window holds a notice back", tutarAyni && !sahne);
      }
      if (baska) DestroyWindow(baska);
      bak("what Windows says of notices: a film, a game and a presentation hold them back, and nothing else but a locked screen, which is asked for by itself", !durumDolu(1) && durumDolu(2) && durumDolu(3) && durumDolu(4) && !durumDolu(5) && !durumDolu(6) && !durumDolu(7) && !durumDolu(0));
      // when is one unseen
      bak("unseen: never on the screen and over within half a second, or over within two seconds while the screen is taken", haberGorulmedi(false, 499, false) && !haberGorulmedi(false, 500, false) && !haberGorulmedi(true, 63, false) && !haberGorulmedi(true, 344, false) && haberGorulmedi(true, 1999, true) && !haberGorulmedi(true, 2000, true) && haberGorulmedi(false, 63, true));
      temiz();
      haberVer(-1, L"question", L"x", HB_SORU);
      kapandi(344);
      const bool xBitti = haberBorc.empty() && !haberVerildi;
      temiz();
      haberVer(-1, L"question", L"x", HB_SORU);
      denemeVar = true;
      ileti(WM_APP + 7, 0, NIN_BALLOONSHOW);
      denemeVar = false;
      denemeAdim = 344;
      ileti(WM_APP + 7, 0, NIN_BALLOONTIMEOUT); // this thread was busy, and no timer looked
      denemeAdim = adim0;
      bak("closed with its X after a third of a second: it is over, also if nothing looked in between", xBitti && haberBorc.empty() && !haberVerildi);
      temiz();
      haberVer(-1, L"question", L"x", HB_SORU);
      denemeAdim = 30;
      denemeVar = false;
      ileti(WM_APP + 7, 0, NIN_BALLOONSHOW);
      Sleep(600); // busy
      ileti(WM_APP + 7, 0, NIN_BALLOONTIMEOUT);
      denemeAdim = adim0;
      bak("Windows ended it at once, and this thread was busy: it is owed", borcta());
      temiz();
      denemeVar = true; // of another program
      haberVer(-1, L"question", L"x", HB_SORU);
      ileti(WM_APP + 7, 0, NIN_BALLOONSHOW);
      don(100, [] { return false; });
      denemeAdim = 60;
      ileti(WM_APP + 7, 0, NIN_BALLOONTIMEOUT);
      denemeAdim = adim0;
      denemeVar = false;
      bak("another one stood there as it was given: that is not this one", borcta());
      temiz();
      haberVer(-1, L"question", L"x", HB_SORU);
      denemeVar = false;
      ileti(WM_APP + 7, 0, NIN_BALLOONSHOW);
      denemeVar = true;
      don(300, [] { return haberEkranda; });
      denemeTut = TUT_PERDE; // a room was opened
      denemeAdim = 100;
      ileti(WM_APP + 7, 0, NIN_BALLOONTIMEOUT);
      denemeAdim = adim0;
      denemeVar = false;
      denemeTut = 0;
      bak("it had just come when the curtain of a room came over it: it is owed", borcta());
      // no wait is without end
      for (const int neden : {TUT_WINDOWS, TUT_ON, TUT_PERDE, TUT_YOK}) {
        temiz();
        denemeTut = neden;
        haberVer(-1, L"question", L"x", HB_SORU);
        auto beri = [](ULONGLONG ms) {
          if (!haberSira.empty() && haberSira[0].tutAn) haberSira[0].tutAn = GetTickCount64() - ms;
          haberIleri();
        };
        beri(590000);
        const bool once6 = !haberVar && haberSira.size() == 1;
        beri(600000);
        if (neden & TUT_KESIN) {
          bak(neden == TUT_PERDE ? "the curtain of a room holds it back for as long as it is there" : "a locked computer holds it back for as long as it is locked", once6 && !haberVar && haberSira.size() == 1);
          continue;
        }
        const bool verildi6 = verildi(HB_SORU);
        kaybol();
        const bool borc6 = borcta() && !haberBorc[0].deneme && haberBorc[0].sonra;
        haberBak(GetTickCount64() + 31000);
        const bool yine6 = !haberVar && haberSira.size() == 1;
        denemeTut = 0;
        haberIleri();
        kapandi(1000);
        bak(neden == TUT_ON ? "a window covers its monitor for ten minutes: it is given once all the same; lost, it is owed with all its tries" : "Windows says for ten minutes that it is busy: given once all the same; lost, it is owed with all its tries", once6 && verildi6 && borc6 && yine6 && !haberVerildi && haberBorc.empty());
      }
      denemeTut = 0;
      // a try because the user is back is none by the clock
      temiz();
      haberVer(-1, L"question", L"x", HB_SORU);
      kaybol();
      const ULONGLONG saat7 = haberBorc.empty() ? 0 : haberBorc[0].sonra;
      bool dakika = true;
      for (int n = 0; n < 3; n++) {
        haberCek(true);
        haberSal();
        haberBak(GetTickCount64());
        kaybol();
        haberDondu(); // at once again
        dakika &= borcta();
        if (dakika) haberBorc[0].geriAn -= 61000;
      }
      bak("the user is back again within a minute: it is not tried for that a second time", dakika);
      bak("tried three times because the user was back: the tries by the clock are left", borcta() && haberBorc[0].deneme == 1 && haberBorc[0].kez == 4 && saat7 && haberBorc[0].sonra == saat7);
      // the list of Windows
      temiz();
      haberVer(-1, L"question", L"first", HB_SORU);
      kaybol();
      verilen.clear();
      haberBak(GetTickCount64() + 31000);
      bak("given again: the earlier try is taken out of the list of Windows first", verilen == std::vector<std::wstring>{L"", L"first"});
      kaybol();
      denemeTut = TUT_ON;
      haberBak(GetTickCount64() + 121000);
      verilen.clear();
      const bool bekler8 = !haberVar && haberSira.size() == 1;
      haberGeri(HB_SORU);
      denemeTut = 0;
      bak("answered while its next try waits for the screen: out of the list as well", bekler8 && verilen == std::vector<std::wstring>{L""} && haberSira.empty());
      temiz();
      haberVer(-1, L"JJ", L"question", HB_SORU);
      kaybol();
      haberVer(3, L"JJ", L"result", HB_SONUC);
      kapandi(3000);
      const bool ikiYer = haberVar && !haberVerildi && haberBorc.size() == 1;
      tikla();
      const bool hicbiri9 = tepsiPencere && !takasPencere && !ozPencere && haberBorc.size() == 1;
      kapa();
      temiz();
      haberVer(-1, L"JJ", L"question", HB_SORU);
      kaybol();
      denemeTut = TUT_ON;
      haberBak(GetTickCount64() + 31000); // on its way to be given again
      denemeTut = 0;
      tikla();
      bak("a click in the list of Windows: two can be meant, the window of the icon opens and nothing is lost; one can be meant, its place opens", ikiYer && hicbiri9 && takasPencere && !tepsiPencere && haberSira.empty() && haberBorc.empty());
      if (takasPencere) DestroyWindow(takasPencere);
      takasKapat();
      kapa();
      // what is owed and what is new
      temiz();
      haberVer(1, L"JJ", kutuYazi(3), 3);
      kaybol();
      const bool once10 = borcta();
      haberVer(1, L"JJ", kutuYazi(1), 1);
      bak("a message and a mail are owed, and a message comes: one notice says both", once10 && verildi(3) && haberBu.yazi == kutuYazi(3) && hedef() == 1);
      temiz();
      auto uyar = [](const wchar_t* y, long long son = 0) {
        Haber h;
        h.kutu = HB_UYARI, h.ust = L"JJ", h.yazi = y, h.son = son;
        haberYolla(h);
      };
      denemeTut = TUT_ON;
      haberVer(-1, L"question", L"x", HB_SORU);
      uyar(L"until 17:40");
      uyar(L"at once");
      const bool tek = haberSira.size() == 2 && haberSira[0].yazi == L"at once";
      denemeTut = 0;
      temiz();
      uyar(L"until 17:40");
      kaybol();
      const bool borc11 = borcta();
      uyar(L"at once");
      const bool yeni11 = verildi(HB_UYARI) && haberBu.yazi == L"at once";
      uyar(L"later still");
      kaybol(); // the older one is lost only now
      don(600, [] { return haberVar; });
      bak("a warning takes the place of every one before it that waits, is owed or is lost later, and goes first", tek && borc11 && yeni11 && verildi(HB_UYARI) && haberBu.yazi == L"later still");
      temiz();
      uyar(L"until 17:40", _time64(nullptr) * 1000 - 1);
      const bool gecti = haberBu.yazi == takasHemen() && haberSon.szInfo == takasHemen();
      temiz();
      uyar(L"until 17:40", _time64(nullptr) * 1000 + 600000);
      bak("the hour that a warning says has passed while it waited: it says that it is now", gecti && haberBu.yazi == L"until 17:40");
      {
        const long long simdi = 1000000000000LL, saat = 3600000LL;
        TakasAcik a, b;
        a.id = "a", b.id = "b", a.kayip = b.kayip = true, a.donus = simdi + 9 * saat, b.donus = simdi - 1;
        const std::vector<TakasAcik> l{a, b};
        bak("two swaps are at stake: the sentence is that of the more urgent one, whichever is the reason", takasEnAcil(l, simdi).id == "b" && takasEnAcil({a}, simdi).id == "a");
      }
      // a cut-off purchase had to wait for the screen, and a room stands behind another program
      temiz();
      const bool girdi12 = gir(0);
      denemeTut = TUT_PERDE;
      haberVer(3, L"JJ", L"cut off", HB_YARIM);
      const bool durur12 = !haberVar && haberSira.size() == 1;
      const bool arkada0 = denemeArkada;
      denemeArkada = true;
      denemeTut = 0;
      haberIleri();
      const bool geldi12 = ozPencere && verildi(HB_YARIM);
      haberCek(true);
      haberSal();
      haberBak(GetTickCount64());
      bak("a cut-off purchase had to wait: it is given once another program is in front, though a room is open behind it, and so after a menu", girdi12 && durur12 && geldi12 && verildi(HB_YARIM));
      denemeArkada = arkada0;
      kapa();
      // a notice that was given after ten minutes, and how it ends
      auto zorla = [&] {
        temiz();
        denemeTut = TUT_ON;
        haberVer(-1, L"question", L"x", HB_SORU);
        if (!haberSira.empty()) haberSira[0].tutAn = GetTickCount64() - 600000;
        haberIleri();
        return verildi(HB_SORU) && haberBu.zorla;
      };
      const bool zor1 = zorla();
      kapandi(1000);
      bak("given although a film goes on, and closed by the user: it is over", zor1 && !haberVerildi && haberBorc.empty() && haberSira.empty());
      auto uzerine = [&](int tut) { // it stands there, and that comes over it
        const bool v = zorla();
        ileti(WM_APP + 7, 0, NIN_BALLOONSHOW);
        denemeVar = true;
        don(300, [] { return haberEkranda; });
        denemeVar = false;
        denemeTut = tut;
        denemeAdim = 800;
        ileti(WM_APP + 7, 0, NIN_BALLOONTIMEOUT);
        denemeAdim = adim0;
        return v && borcta();
      };
      const bool perde1 = uzerine(TUT_ON | TUT_PERDE), kilit1 = uzerine(TUT_YOK);
      denemeTut = 0;
      bak("such a one, and the curtain of our own room or the lock comes over it: it is owed", perde1 && kilit1);
      // each has its own ten minutes
      temiz();
      denemeTut = TUT_ON;
      haberVer(3, L"JJ", L"result", HB_SONUC);
      if (!haberSira.empty()) haberSira[0].tutAn = GetTickCount64() - 600000;
      uyar(L"until 17:40");
      const bool kendi = haberVar && haberBu.kutu == HB_SONUC && haberSira.size() == 1 && haberSira[0].kutu == HB_UYARI && haberSira[0].tutAn;
      temiz();
      uyar(L"until 17:40");
      const ULONGLONG eskiAn = GetTickCount64() - 590000;
      if (!haberSira.empty()) haberSira[0].tutAn = eskiAn;
      uyar(L"until 17:50");
      const bool devral = haberSira.size() == 1 && haberSira[0].yazi == L"until 17:50" && haberSira[0].tutAn == eskiAn;
      temiz();
      haberVer(-1, L"question", L"x", HB_SORU);
      haberVer(3, L"JJ", L"result", HB_SONUC);
      for (Haber& s : haberSira) s.tutAn = eskiAn;
      denemeTut = 0;
      haberIleri();
      const bool bosta = haberVar && haberBu.kutu == HB_SORU && haberSira.size() == 1 && !haberSira[0].tutAn;
      bak("each waits ten minutes of its own: a warning that is put before it takes nothing from it, a newer warning goes on with those of the older one, and a free screen ends them for all", kendi && devral && bosta);
      // nobody was there
      temiz();
      haberVer(-1, L"question", L"x", HB_SORU);
      kaybol();
      bool donus = true;
      for (const WPARAM ne : {WTS_SESSION_LOCK, WTS_SESSION_UNLOCK, WTS_CONSOLE_CONNECT, WTS_REMOTE_CONNECT}) {
        if (!haberBorc.empty()) haberBorc[0].geriAn = 0;
        ileti(WM_WTSSESSION_CHANGE, ne, 0);
        don(1000, [] { return haberVar; });
        donus &= ne == WTS_SESSION_LOCK ? borcta() : verildi(HB_SORU);
        if (haberVar) kaybol();
      }
      bak("the computer is unlocked or connected to again: the user is back, and what is owed is given", donus);
      // Windows never says that it shows it
      temiz();
      haberVer(-1, L"question", L"x", HB_SORU);
      haberBak(haberAn + 19000);
      const bool bekler13 = verildi(HB_SORU);
      haberBak(haberAn + 21000);
      const bool borc13 = borcta();
      haberVer(3, L"JJ", L"result", HB_SONUC);
      const bool baska13 = haberVar && haberBu.kutu == HB_SONUC && haberBorc.size() == 1;
      kapandi(3000);
      haberBak(GetTickCount64() + 31000);
      bak("Windows never says that it shows it: it is owed, also when another one comes", bekler13 && borc13 && baska13 && verildi(HB_SORU));
      temiz();
      haberVer(-1, L"question", L"x", HB_SORU);
      haberBak(haberAn + 21000);
      wcscpy_s(haberSon.szInfo, L"-");
      ileti(WM_APP + 7, 0, NIN_BALLOONSHOW);
      const bool gec13 = verildi(HB_SORU) && !haberBu.kez && haberSon.szInfo == std::wstring(L"-");
      kapandi(3000);
      bak("and says it later: it stands there as if nothing had been", gec13 && !haberVerildi && haberBorc.empty());
      temiz();
      haberVer(-1, L"question", L"x", HB_SORU);
      haberBak(haberAn + 21000);
      haberGeri(HB_SORU);
      wcscpy_s(haberSon.szInfo, L"-");
      ileti(WM_APP + 7, 0, NIN_BALLOONSHOW);
      bak("it was answered by then: it is taken back as it comes up", !haberVar && !*haberSon.szInfo);
      // the places in the list of Windows
      temiz();
      haberVer(3, L"JJ", L"result", HB_SONUC);
      kaybol();
      const bool biri14 = haberYerler() == 1 << 4;
      haberGeri(HB_SONUC, 3);
      const bool alindi14 = !haberYerler();
      haberVer(-1, L"JJ", L"question", HB_SORU);
      kapandi(3000);
      tikla();
      bak("one was read, and taken out of the list of Windows: it counts no more, and a click on the other opens its place", biri14 && alindi14 && takasPencere && !tepsiPencere);
      if (takasPencere) DestroyWindow(takasPencere);
      takasKapat();
      kapa();
      temiz();
      haberVer(3, L"JJ", L"result", HB_SONUC);
      kaybol();
      tikla();
      const bool tiklandi14 = ozPencere && !haberYerler();
      kapa();
      temiz();
      haberVer(3, L"JJ", L"result", HB_SONUC);
      kapandi(3000);
      haberVer(2, L"JJ", L"mail", HB_MAIL);
      kapandi(3000);
      const bool duran14 = haberYerler() == 1 << 4;
      tikla();
      bak("one was clicked there: it counts no more. One that was only followed by another does", tiklandi14 && duran14 && tepsiPencere && !ozPencere);
      kapa();
      temiz();
      haberVer(3, L"JJ", L"result", HB_SONUC);
      haberGeri(HB_SONUC, 3); // read, and Windows has not said that it shows it ("do not disturb")
      const bool gidecek14 = haberGec;
      haberVer(2, L"JJ", L"mail", HB_MAIL);
      kapandi(3000);
      const bool ikisi14 = haberYerler() == 1 << 4;
      tikla();
      bak("one was read before Windows had shown it, and another was given: a click in the list of Windows does not guess", gidecek14 && ikisi14 && tepsiPencere && !ozPencere && haberYerler() == 1 << 4);
      kapa();
      temiz();
      haberVer(2, L"JJ", L"mail", HB_MAIL);
      kapandi(3000);
      haberVer(3, L"JJ", L"result", HB_SONUC);
      haberGeri(HB_SONUC, 3);
      tikla();
      bak("the same while none is given after it: the click can have been on either, and nothing is over", haberGec && haberYerler() == 1 << 3 && tepsiPencere && !ozPencere);
      kapa();
      // the warning, as the desk gives it
      {
        const long long simdi = _time64(nullptr) * 1000, saat = 3600000LL;
        TakasAcik a, b;
        a.id = "a", b.id = "b", a.kayip = b.kayip = true, a.donus = simdi + 9 * saat, b.donus = simdi - 1;
        std::map<std::string, TakasDendi> dendi, dendi2;
        temiz();
        takasUyarVer({a}, simdi, 1000, dendi, L"one");
        const bool ilk15 = verildi(HB_UYARI) && haberBu.son == a.donus && haberBu.yazi == takasAcikHaberi(a, simdi) && haberBu.onem == 1;
        takasUyarVer({a, b}, simdi, 2000, dendi, L"one");
        const bool ikinci15 = haberSira.size() == 1 && haberSira[0].yazi == takasHemen() && !haberSira[0].son && haberSira[0].onem == 3;
        bak("the desk's own warning: its kind, its hour, and the sentence of the more urgent swap", ilk15 && ikinci15);
        // said for b long ago, and now a is the reason
        dendi.clear();
        temiz();
        takasUyarVer({b}, simdi, 1000, dendi, L"one");
        temiz();
        takasUyarVer({a, b}, simdi, 1000 + 29 * 60000, dendi, L"one");
        const bool soyledi = haberVar && haberBu.yazi == takasHemen();
        temiz();
        takasUyarVer({a, b}, simdi, 1000 + 31 * 60000, dendi, L"one");
        const bool sustu15 = !haberVar;
        takasUyarVer({a, b}, simdi, 1000 + 60 * 60000, dendi, L"one");
        bak("the more urgent one was said because of another: its half hour begins anew", soyledi && sustu15 && haberVar);
        // nothing is at stake any more
        bool hepsi15 = true;
        for (const int nerede : {0, 1, 2}) { // it stands there, waits, is owed
          dendi.clear();
          temiz();
          denemeTut = nerede == 1 ? TUT_ON : 0;
          takasUyarVer({b}, simdi, 1000, dendi, L"one");
          if (nerede == 2) kaybol();
          const bool once15 = haberDuruyor(HB_UYARI, -1);
          takasUyarVer({}, simdi, 2000, dendi2, L"two");
          const bool baskasi15 = haberDuruyor(HB_UYARI, -1);
          takasUyarVer({}, simdi, 2000, dendi, L"one");
          hepsi15 &= once15 && baskasi15 && !haberDuruyor(HB_UYARI, -1);
        }
        bak("no swap of that wallet is at stake any more: its warning goes, wherever it is. Not when another wallet has none", hepsi15);
        // two wallets
        TakasAcik c = a;
        c.id = "c", c.kayip = false; // it only does not go on
        dendi.clear(), dendi2.clear();
        temiz();
        denemeTut = TUT_ON;
        takasUyarVer({b}, simdi, 1000, dendi, L"one");
        takasUyarVer({c}, simdi, 1000, dendi2, L"two");
        const bool bekleyen = haberSira.size() == 1 && haberSira[0].masa == L"one";
        denemeTut = 0;
        temiz();
        dendi.clear(), dendi2.clear();
        takasUyarVer({b}, simdi, 1000, dendi, L"one");
        kaybol();
        takasUyarVer({a}, simdi, 1000, dendi2, L"two");
        const bool borclu15 = borcta() && haberBorc[0].masa == L"one";
        temiz();
        dendi.clear(), dendi2.clear();
        denemeTut = TUT_ON;
        takasUyarVer({a}, simdi, 1000, dendi, L"one");
        takasUyarVer({b}, simdi, 1000, dendi2, L"two");
        const bool gecer15 = haberSira.size() == 1 && haberSira[0].masa == L"two";
        denemeTut = 0;
        bak("a warning of another wallet takes the place of one that waits or is owed only if no less is at stake", bekleyen && borclu15 && gecer15);
        // the desk is unlocked, or its window opens
        bool acilir = true;
        for (const bool pencere : {false, true})
          for (const int nerede : {0, 1, 2}) {
            takasKapat();
            takasHazir = false;
            dendi.clear();
            temiz();
            denemeTut = nerede == 1 ? TUT_ON : 0;
            takasUyarVer({b}, simdi, 1000, dendi, L"one");
            if (nerede == 2) kaybol();
            const bool once15 = haberDuruyor(HB_UYARI, -1);
            if (pencere) takasAc();
            else takasGeldi("{\"type\":\"state\",\"questions\":[],\"swaps\":[],\"ended\":[],\"offers\":[]}");
            acilir &= once15 && !haberDuruyor(HB_UYARI, -1);
            denemeTut = 0;
            if (takasPencere) DestroyWindow(takasPencere);
          }
        bak("the desk is unlocked or its window opens: its warning goes, wherever it is", acilir);
        takasKapat();
      }
      // Windows answers within the call
      temiz();
      haberVer(-1, L"question", L"x", HB_SORU);
      kaybol();
      denemeVerirken = [&](const std::wstring& y) {
        verilen.push_back(y);
        if (verilen.size() < 9) haberTiklandi(NIN_BALLOONHIDE);
      };
      verilen.clear();
      haberBak(GetTickCount64() + 31000);
      bak("Windows says something while it is being given one: none is given twice", verilen == std::vector<std::wstring>{L"", L"x"} && verildi(HB_SORU));
      denemeVerirken = nullptr;
      temiz();
    }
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
    ileti(WM_APP + 7, 0, NIN_BALLOONSHOW);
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
    SetWindowTextW(ozAlan[1], L"taslak");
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
    SetWindowTextW(ozAlan[1], L"");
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
      SetWindowTextW(ozAlan[1], L"taslak");
      ileti(WM_APP + 12, 2, 0);
      tikla();
      const bool yolda = akisVar();
      bak("another room with a text in it: its notice leads there, to the first account, and the text waits", yolda && varsin() && ozRenk == 2 && alanOku(ozHesap) == "0" && odaTaslak[1].var && odaBaskaYazi().empty());
      odaGec(1);
      bak("and stands there again", varsin() && ozRenk == 1 && alanOku(ozAlan[1]) == "taslak" && !odaTaslak[1].var && alanOku(ozHesap) == "4");
      SetWindowTextW(ozAlan[1], L"");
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
      const bool gorulmedi = !haberVar && !haberVerildi && haberBorc.size() == 1;
      ac();
      const bool durur = !haberVar && haberBorc.size() == 1;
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
      temiz();
      haberVer(3, L"JJ", L"cut off", HB_YARIM);
      goster();
      ac();
      const bool yarimDurur = !haberVar && geriAlindi() && haberSira.size() == 1;
      kapat_();
      haberBak(GetTickCount64());
      const bool yarimYine = haberVar && haberBu.kutu == HB_YARIM && hedef() == 3;
      ac();
      haberGeri(HB_YARIM, 3); // the room of the names has shown it
      kapat_();
      haberBak(GetTickCount64());
      bak("a purchase that was cut off is said again when it is closed, unless its room has shown it", yarimDurur && yarimYine && !haberVar && haberSira.empty());
      { // the menu took it back, and what was chosen there is a window of the program
        auto yarimSirada = [] { return !haberVar && haberSira.size() == 1 && haberSira[0].kutu == HB_YARIM; };
        temiz();
        haberVer(3, L"JJ", L"cut off", HB_YARIM);
        goster();
        ac();
        durumAc(0);
        kapat_();
        haberBak(GetTickCount64());
        const bool bekler1 = durumPencere && yarimSirada();
        tepsiKoy(); // as when a notice stays although it was taken back
        const bool bekler2 = yarimSirada();
        haberVer(-1, L"question", L"x", HB_SORU);
        const bool gecer = haberVar && haberBu.kutu == HB_SORU && haberSira.size() == 1;
        haberGeri(HB_SORU);
        const bool bekler3 = yarimSirada();
        if (durumPencere) DestroyWindow(durumPencere);
        haberBak(GetTickCount64());
        const bool sonra = haberVar && haberVerildi && haberBu.kutu == HB_YARIM && haberSira.empty();
        bak("a purchase that was cut off is not said again over a window of the program, holds up no other one, and comes when that is closed", bekler1 && bekler2 && gecer && bekler3 && sonra);
        temiz();
        durumAc(0);
        haberVer(3, L"JJ", L"cut off", HB_YARIM);
        const bool hemen = durumPencere && haberVar && haberBu.kutu == HB_YARIM;
        goster();
        tepsiKoy(); // the taskbar is there anew: what stood there is gone with the old one
        const bool durur = yarimSirada();
        if (durumPencere) DestroyWindow(durumPencere);
        haberBak(GetTickCount64());
        bak("one that is new is said at once, whatever is open; given again it waits as well", hemen && durur && haberVar && haberBu.kutu == HB_YARIM);
        temiz();
      }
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
        { // it was clicked, and it stays
          auto tiklandi = [&] {
            kapa();
            temiz();
            denemeVar = true;
            haberVer(3, L"x", L"y");
            goster();
            tikla();
            return !haberVar && sahne; // its room opens as ever
          };
          const bool acti = tiklandi(), erken4 = kondu(400), gider2 = kondu(1020), yine = kondu(1400) || kondu(3100);
          bak("one that was clicked and stands there all the same: it goes with its icon, once", acti && !erken4 && gider2 && !yine);
          tiklandi();
          for (const ULONGLONG son = GetTickCount64() + 5000; haberBakis == 1 && GetTickCount64() < son; Sleep(2))
            while (haberBakis == 1 && PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) DispatchMessageW(&m);
          bak("a timer looks for the clicked one", haberBakis == 2 && tepsiVar);
          tiklandi();
          denemeVar = false; // as Windows does it nearly always
          const bool kalir = !kondu(1020) && !kondu(3100) && !haberBakis;
          kapa();
          temiz();
          haberVer(3, L"x", L"y");
          goster();
          tikla(); // in the list of Windows: none stands there
          denemeVar = true;
          bak("clicked and gone, or clicked in the list of Windows: the icon stays", kalir && !haberBakis && !kondu(1020) && !kondu(2000));
          kapa();
          temiz();
          haberVer(3, L"x", L"y");
          goster();
          haberVer(2, L"x", L"next");
          tikla();
          const bool verildi = haberVar && haberBu.yazi == L"next" && !kondu(1020);
          goster();
          bak("clicked, and the next one comes up: what stands there is that one", verildi && haberVar && !haberBakis && !kondu(2000));
          kapa();
          temiz();
        }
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
        const bool bekler = !haberVar && !haberVerildi && haberBorc.size() == 1;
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
          const bool hicbiri = !geriAlindi() && !kondu(1020) && !kondu(3100) && !haberBakis;
          wcscpy_s(haberSon.szInfo, L"-");
          denemeVar = true;
          goster();
          const bool yine2 = geriAlindi() && kondu(1020);
          wcscpy_s(haberSon.szInfo, L"-");
          goster();
          bak(acildi ? "closed before Windows had shown it, and it comes up late: taken back then and not before, and looked for, each time" : "read before Windows had shown it, and it comes up late: taken back then and not before, and looked for, each time", hicbiri && yine2 && geriAlindi() && haberBakis == 1);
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
        kapat_();
        const bool erken2 = !geriAlindi() && !haberVar;
        goster();
        bak("closed before that: taken back all the same when Windows shows it, and not before", erken2 && geriAlindi());
        haberVer(3, L"x", L"y");
        ac();
        kapat_();
        haberVer(3, L"x", L"z");
        goster();
        haberCekBak(haberGosterAn + 1000);
        bak("another one was given meanwhile: that one stays", !haberGec && haberVar && haberVerildi && !geriAlindi() && !kondu(400));
        temiz();
        haberVer(3, L"x", L"y");
        ac();
        const bool gidecekti = haberGec;
        tepsiKoy();
        const bool yeniSimge = gidecekti && !haberGec && !geriAlindi();
        kapat_();
        bak("the icon was put there anew: the one that was to go is gone with the old one", yeniSimge);
        temiz();
        std::vector<std::wstring> soylenen;
        denemeVerirken = [&](const std::wstring& y) { soylenen.push_back(y); };
        haberVer(3, L"x", L"first", HB_SONUC);
        haberGeri(HB_SONUC, 3);
        haberVer(3, L"x", L"second", HB_SONUC);
        denemeVerirken = nullptr;
        bak("one that was read before Windows had shown it: nothing empty is sent, and the next one is given and stays", soylenen == std::vector<std::wstring>{L"first", L"second"} && haberVar && !haberGec);
        temiz();
        // with "do not disturb" on it goes into the list of Windows, and is never said to be shown
        haberVer(3, L"x", L"y", HB_SONUC);
        haberGeri(HB_SONUC, 3);
        haberBak(haberAn + 25000);
        const bool dahaDegil = haberGec && !geriAlindi() && !haberBakis;
        goster();
        bak("read, and never said to be shown: it is let be, and taken back if it comes up after all", dahaDegil && geriAlindi());
        temiz();
        haberVer(3, L"x", L"y", HB_SONUC);
        haberBak(haberAn + 20000);
        wcscpy_s(haberSon.szInfo, L"-");
        const bool borclu = haberBorc.size() == 1;
        haberGeri(HB_SONUC, 3);
        const bool okununca = !geriAlindi() && haberBorc.empty();
        goster();
        bak("the same, read only after 20 s: not owed any more, and taken back if it comes up after all", borclu && okununca && geriAlindi());
        temiz();
        // Windows says that it shows it, and it is not there yet
        auto bekle = [&](auto ne) {
          for (const ULONGLONG son = GetTickCount64() + 5000; !ne() && GetTickCount64() < son; Sleep(2))
            while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) DispatchMessageW(&m);
          return ne();
        };
        denemeVar = denemeBurada = false;
        haberVer(3, L"x", L"y");
        haberVer(2, L"x", L"next");
        goster();
        acikBasla(nullptr); // no window of the icon: a slow computer needs a second to make it
        haberCekBak(haberGosterAn + 900);
        const bool dahaYok = !haberVar && haberGec && !geriAlindi();
        denemeBurada = true;
        haberCekBak(haberGosterAn + 900);
        const bool gelince = geriAlindi() && !haberGec;
        acikBitti(nullptr);
        bak("Windows says it before the notice is there: taken back when it is", dahaYok && gelince);
        temiz();
        denemeBurada = false;
        denemeVar = true; // of another program
        haberVer(3, L"x", L"y", HB_SONUC);
        goster();
        haberGeri(HB_SONUC, 3);
        haberCekBak(haberGosterAn + 500);
        const bool baskasiVar = haberGec && !geriAlindi();
        denemeVar = false;
        haberCekBak(haberGosterAn + 500);
        const bool baskasiGitti = haberGec && !geriAlindi();
        denemeVar = true; // ours
        haberCekBak(haberGosterAn + 500);
        denemeBurada = true;
        bak("another one stood there as it was given: that one is not taken for it", baskasiVar && baskasiGitti && geriAlindi());
        temiz();
        denemeBurada = false;
        denemeVar = true; // of another program, and it stays
        haberVer(3, L"x", L"y", HB_SONUC);
        goster();
        haberGeri(HB_SONUC, 3);
        haberCekBak(haberGosterAn + 999);
        const bool halaVar = haberGec && !geriAlindi();
        haberCekBak(haberGosterAn + 1000);
        bak("and if that one stays: ours is taken back a second after Windows has said that it shows it", halaVar && !haberGec && geriAlindi());
        temiz();
        denemeVar = false;
        denemeBurada = false;
        haberVer(3, L"x", L"y", HB_SONUC);
        haberVer(2, L"x", L"next");
        goster();
        haberGeri(HB_SONUC, 3);
        const bool sirada = !haberVar && haberSira.size() == 1 && !geriAlindi();
        const bool sonraki = bekle([] { return !haberGec; }) && haberVar; // at once, not with the next look of the clock (haberBak)
        const ULONGLONG gecti = GetTickCount64() - haberGosterAn;
        denemeBurada = true;
        bak("it never comes: after a second, and then the next one is given", sirada && sonraki && hedef() == 2 && gecti >= 1000);
        temiz();
        denemeBurada = false;
        haberVer(3, L"x", L"y", HB_SONUC);
        haberVer(2, L"x", L"next");
        goster();
        haberGeri(HB_SONUC, 3);
        const bool bekliyor = haberGec && !haberVar;
        haberBak(haberGosterAn + 1000);
        denemeBurada = true;
        bak("the same if the timer that looks were not there: the clock does it", bekliyor && !haberGec && hedef() == 2);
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
        // the program closes, and its icon goes. Each look at the screen is 10 ms
        static int bakis, soyler, cikar, kalir;
        static bool erkenAlindi, simgesizdi;
        // Windows says that it shows it at this look, and it is there at that one (-1: never) · gone so many looks after it was taken back (-1: it stays until the icon goes) · given so long ago ·
        // 1: the window of the icon was opened before Windows had shown it, 2: after that
        auto kapanir = [&](int dedi, int cik, int git, int yas, int acildi = 0, bool baskasi = false) {
          temiz();
          haberGec = false;
          haberVer(3, L"x", L"y");
          if (!dedi) goster();
          denemeVar = cik == 0 || baskasi;
          if (acildi) ac();
          const bool yol = acildi == 1 ? haberGec && !haberVar : acildi == 2 ? haberBakis == 1 && !haberVar && !haberGec : haberVar;
          wcscpy_s(haberSon.szInfo, L"-");
          haberAn = GetTickCount64() - yas;
          bakis = 0;
          soyler = dedi;
          cikar = cik;
          kalir = git;
          erkenAlindi = simgesizdi = false;
          denemeUyu = [] {
            bakis++;
            haberAn -= 10;
            simgesizdi |= !tepsiVar;
            const bool alindi = !*haberSon.szInfo;
            erkenAlindi |= alindi && (bakis <= soyler || bakis <= cikar);
            if (!alindi && bakis == soyler) PostMessageW(ana, WM_APP + 7, 0, NIN_BALLOONSHOW);
            if (!alindi && bakis == cikar) denemeVar = true;
            if (alindi && denemeVar && kalir >= 0 && kalir-- == 0) denemeVar = false;
          };
          haberGider();
          denemeUyu = nullptr;
          pencereOrt(false);
          const bool gitti = yol && geriAlindi() && !tepsiVar && !haberVar && !haberGec && !haberBakis && !erkenAlindi && !simgesizdi;
          if (acildi) kapat_();
          tepsiKoy();
          return gitti;
        };
        const bool k1 = kapanir(0, 0, 2, 5000) && !denemeVar && bakis == 3;
        bak("the program closes while a notice stands there: taken back, and the icon goes once it has left the screen", k1);
        const bool k2 = kapanir(5, 8, 1, 0) && !denemeVar && bakis == 10;
        bak("it is not on the screen yet: waited for, and taken back then and not before", k2);
        const bool k3 = kapanir(-1, -1, 0, 0) && bakis >= 90 && bakis <= 101;
        bak("it never comes: a second after it was given, and no longer", k3);
        const bool k4 = kapanir(0, 0, -1, 5000) && bakis == 30;
        bak("it stays although it was taken back: the icon goes all the same", k4);
        const bool k5 = kapanir(0, -1, 0, 5000) && !bakis;
        bak("one that has left the screen long ago holds nothing up", k5);
        const bool k7 = kapanir(6, -1, 1, 0, 0, true) && bakis == 8;
        bak("another one stands there: ours is taken back only when Windows has said that it shows it", k7);
        const bool k8 = kapanir(5, 8, 1, 0, 1) && !denemeVar && bakis == 10, k9 = kapanir(0, 0, 2, 5000, 2) && !denemeVar && bakis == 3;
        bak("the window of the icon had been opened, before it was shown or after: the same", k8 && k9);
        // what is still open. The window of the network is looked at while the program waits
        static bool acikti, ortulu;
        static const auto sor = (HRESULT(WINAPI*)(HWND, DWORD, PVOID, DWORD))(void*)GetProcAddress(GetModuleHandleW(L"dwmapi.dll"), "DwmGetWindowAttribute"); // pencereOrt has loaded it
        acikti = ortulu = false;
        durumAc(0);
        temiz();
        haberVer(3, L"x", L"y");
        haberAn = GetTickCount64() - 900;
        denemeUyu = [] {
          haberAn -= 50;
          DWORD c = 0;
          acikti = durumPencere && IsWindowVisible(durumPencere);
          ortulu = acikti && sor && SUCCEEDED(sor(durumPencere, 14 /* DWMWA_CLOAKED */, &c, sizeof c)) && c;
        };
        haberGider();
        denemeUyu = nullptr;
        pencereOrt(false);
        tepsiKoy();
        bak("a window that is still open is not to be seen meanwhile, and is not closed", acikti && ortulu && durumPencere);
        if (durumPencere) DestroyWindow(durumPencere);
        temiz();
        haberGec = false;
        denemeVar = true; // of another program
        wcscpy_s(haberSon.szInfo, L"-");
        haberGider();
        const bool k6 = !geriAlindi() && !tepsiVar;
        denemeVar = false;
        tepsiKoy();
        bak("none of ours is out: only the icon goes", k6);
        temiz();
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
    std::vector<AgNot> notlar{{D(L"Düğüme ulaşılamıyor."), D(L"JJ ağı bu bilgisayarda çalışmıyor. Başlat menüsündeki JJ ile aç."), L"netsh advfirewall firewall add rule name=JJ dir=in action=allow protocol=TCP localport=7801"},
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
  // messages that stay open: the lines of the program, without one (the process itself: attacks.py, session)
  {
    std::deque<MoHaber>& olan = moHaberler;
    HANDLE oku = nullptr;
    const std::string biz(88, 'a'), o(88, 'b');
    const long long saat = 1800000000000;
    auto satir = [&](const std::string& s, ULONGLONG simdi = 1000) {
      const bool iyi = moSatir(s, simdi, saat);
      if (!iyi) moKapat(MO_COKTU);
      return iyi;
    };
    auto yazilan = [&] {
      std::string s;
      for (DWORD n = 0; oku && PeekNamedPipe(oku, nullptr, 0, nullptr, &n, nullptr) && n;) {
        std::string b(n, 0);
        ReadFile(oku, &b[0], n, &n, nullptr);
        s += b.substr(0, n);
      }
      return s;
    };
    auto ilk = [&](const char* biter = "1800003000000", const char* kutu = "yeni") {
      return "{\"tamam\":true,\"biter\":" + std::string(biter) + ",\"bosluk\":900000,\"enCok\":4000,\"kutu\":\"" + kutu + "\",\"adres\":\"" + biz + "\"}";
    };
    auto ac = [&](bool hazir = true) {
      moKapat(MO_ISTEK);
      if (oku) CloseHandle(oku);
      CreatePipe(&oku, &moYaz, nullptr, 2 * MO_BORU);
      moYeri = simdikiKasa();
      moNo = 0;
      moSon = 1000;
      if (hazir) satir(ilk());
      olan.clear();
    };
    auto to = [](int n, const char* s) { return "{\"to\":" + std::to_string(n) + "," + s + "}"; };
    auto bir = [&](int ne, const char* kod = "") { return olan.size() == 1 && olan[0].olan == ne && olan[0].kod == kod; };
    ac(false);
    moOku(true, 1000);
    moGonder(o, "merhaba", 1000);
    bak("session: nothing is written before the first answer", yazilan().empty() && !moAcik(simdikiKasa()));
    bak("session: the first answer opens it", satir(ilk()) && moAcik(simdikiKasa()) && bir(MO_ACIK) && moEnCok == 4000 && moBosluk == 900000);
    {
      const std::string y = yazilan();
      bak("session: then what waited, in its order", y.find("\"is\":\"oku\"") < y.find("\"is\":\"gonder\"") && y.find("\"kime\":\"" + o + "\",\"metin\":\"merhaba\"") != std::string::npos && std::count(y.begin(), y.end(), '\n') == 2);
    }
    for (const std::string& s : {ilk("1799999999999"), ilk("1800009000000"), ilk("1800003000000", "?"), std::string("{\"tamam\":true}"), std::string("x"), std::string("[]"), std::string("{\"bitti\":\"bos\"}")}) {
      ac(false);
      bak("session: a first answer that cannot be", !satir(s) && !moVar());
    }
    for (const char* k : {"yeni", "eski", "yok", "bilinmiyor"}) {
      ac(false);
      bak("session: it opens whatever the node says of the own mailbox, also nothing", satir(ilk("1800003000000", k)) && moHazir && moKutu == k);
      ac();
      moOku(false, 1000);
      satir(to(1, ("\"mesajlar\":[],\"son\":true,\"kutu\":\"" + std::string(k) + "\"").c_str()));
      bak("session: a reading says it anew", moKutu == k);
    }
    for (const char* k : {"parola", "kasa", "dugum", "ag", "surec"}) {
      ac(false);
      const int no = moGonder(o, "a", 1000);
      satir("{\"tamam\":false,\"hata\":\"" + std::string(k) + "\"}");
      bak("session: it is not opened: the message has not gone, and the room hears why", !moVar() && olan.size() == 2 && olan[0].olan == MO_GITMEDI && olan[0].no == no && olan[1].olan == MO_KAPANDI && olan[1].neden == MO_ACILMADI && olan[1].kod == k);
    }
    ac();
    bak("session: a text that is longer than the program takes is not given to it", !moGonder(o, std::string(4001, 'x'), 1000) && moGonder(o, std::string(4000, 'x'), 1000));
    for (const char* k : {"kayit", "uzun"}) {
      ac();
      moGonder(o, "a", 1000);
      bak("session: a line that it could not read: the message has not gone, and it goes on", satir("{\"to\":null,\"hata\":\"" + std::string(k) + "\"}") && bir(MO_GITMEDI, k) && moVar());
      olan.clear();
      moGonder(o, "a", 1000);
      moGonder(o, "b", 1000);
      bak("session: with two on their way it is not known which", !satir("{\"to\":null,\"hata\":\"" + std::string(k) + "\"}") && olan.size() == 3 && olan[0].olan == MO_BILINMEZ && olan[1].olan == MO_BILINMEZ);
    }
    ac();
    moOku(false, 1000);
    satir(to(1, "\"mesajlar\":[],\"son\":true,\"eskiAnahtar\":true"));
    bak("session: that there is an older key is heard later, too, and goes with it", moEskiAnahtar && (moKapat(MO_ISTEK), !moEskiAnahtar));
    // reading
    ac();
    bak("session: a reading that the user asks for says that the user is there, once a minute", moOku(true, 62000) == 2 && moOku(true, 63000) == 3 && [&] {
      const std::string y = yazilan();
      return y.find("\"burada\"") < y.find("\"oku\"") && y.find("\"burada\"") == y.rfind("\"burada\"");
    }());
    bak("session: the word that the user is there is answered, and nobody hears of it", satir(to(1, "\"tamam\":true")) && olan.empty());
    satir(to(2, "\"mesajlar\":[{\"id\":\"1\"},{\"id\":\"2\"}],\"gosterilmeyen\":[\"ab\"]"));
    bak("session: half a reading is none", olan.empty());
    satir(to(2, "\"mesajlar\":[{\"id\":\"3\"}],\"son\":true,\"gidenEksik\":true,\"dahaVar\":true,\"kutu\":\"eski\""));
    bak("session: with its last line it is one", bir(MO_OKUNDU) && olan[0].no == 2 && olan[0].mesaj.size() == 3 && olan[0].atlanan.size() == 1 && olan[0].gidenEksik && olan[0].dahaVar && moKutu == "eski");
    olan.clear();
    satir(to(3, "\"mesajlar\":[{\"id\":\"1\"}]"));
    satir(to(3, "\"hata\":\"dugum\""));
    bak("session: a reading that failed on its way shows no short list", bir(MO_OKUNAMADI, "dugum") && olan[0].mesaj.empty() && moVar());
    ac();
    moOku(false, 90000);
    bak("session: a reading that the room begins by itself holds nothing open", yazilan().find("burada") == std::string::npos);
    // sending
    for (const char* k : {"saat", "uzun", "eski-cuzdan", "kutu-yok", "bitti", "dugum", "kasa", "ag", "ret", "adres", "parola"}) {
      ac();
      moGonder(o, "a", 1000);
      satir(to(1, ("\"hata\":\"" + std::string(k) + "\"").c_str()));
      bak("session: refused, and nothing has gone out", bir(MO_GITMEDI, k) && moVar());
    }
    for (const char* k : {"dolu", "bilinmiyor", "yeni-bir-kod"}) {
      ac();
      moGonder(o, "a", 1000);
      satir(to(1, ("\"hata\":\"" + std::string(k) + "\"").c_str()));
      bak("session: any other word: not known whether it went", bir(MO_BILINMEZ, k) && moVar());
    }
    ac();
    moGonder(o, "a", 1000);
    satir(to(1, "\"tamam\":true,\"zaman\":1800000000001"));
    bak("session: it has gone", bir(MO_GITTI) && olan[0].zaman == saat + 1);
    satir(to(1, "\"kopya\":true,\"id\":\"0123456789abcdef\""));
    bak("session: and there is a copy", olan.size() == 2 && olan[1].olan == MO_KOPYA && olan[1].id == "0123456789abcdef" && moIsler.empty());
    ac();
    moGonder(o, "a", 1000);
    bak("session: a yes with the number of another line is no yes to this one", !satir(to(2, "\"tamam\":true,\"zaman\":1800000000001")) && !moVar() && olan.size() == 2 && olan[0].olan == MO_BILINMEZ);
    ac();
    moGonder(o, "a", 1000);
    satir(to(1, "\"tamam\":true,\"zaman\":1800000000001"));
    bak("session: after the yes no word can take it back", !satir(to(1, "\"hata\":\"ret\"")) && !moVar() && olan.size() == 3 && olan[0].olan == MO_GITTI && olan[1].olan == MO_KOPYA && !olan[1].kopyaBelli);
    ac();
    moGonder(o, "a", 1000);
    satir(to(1, "\"tamam\":true,\"zaman\":1800000000001"));
    satir(to(1, "\"kopya\":false,\"id\":\"0123456789abcdef\""));
    bak("session: an id without a copy: the node did not say", olan.size() == 2 && olan[1].olan == MO_KOPYA && olan[1].id == "0123456789abcdef" && !olan[1].kopyaBelli && moVar());
    for (const std::string& s : {to(2, "\"tamam\":true"), to(1, "\"tamam\":true"), to(1, "\"kopya\":true"), to(1, "\"mesajlar\":[]"), std::string("{\"tamam\":true}"), to(1, "\"tamam\":true,\"zaman\":1") + "x", std::string("{\"bitti\":\"?\"}")}) {
      ac();
      moGonder(o, "a", 1000);
      const bool iyi = satir(s);
      bak("session: an answer that cannot come here ends it, and the message is not called unsent", !iyi && !moVar() && olan.size() == 2 && olan[0].olan == MO_BILINMEZ && olan[1].neden == MO_COKTU);
    }
    ac();
    bak("session: no short address, no empty text", !moGonder("jj1q", "a", 1000) && !moGonder(o.substr(1), "a", 1000) && !moGonder(o, "", 1000) && yazilan().empty());
    bak("session: a text that the pipe does not hold is not taken", !moGonder(o, std::string(MO_BORU, 'a'), 1000) && moVar());
    // the pipe holds what we give it: the window never waits for a program that does not read
    {
      ac();
      const std::string uzun(100000, 'a');
      moEnCok = 100000;
      int alinan = 0;
      for (int n = 0; n < 5; n++) alinan += moGonder(o, uzun, 1000) != 0;
      const size_t once = yazilan().size();
      satir(to(1, "\"hata\":\"ret\""));
      const size_t sonra = yazilan().size();
      bak("session: only as much as the pipe holds is on its way", alinan == 5 && once > 200000 && once < 201000 && sonra > 100000 && sonra < 101000);
      moKapat(MO_ISTEK);
      int bilinmez = 0, gitmedi = 0;
      for (const MoHaber& h : olan) bilinmez += h.olan == MO_BILINMEZ, gitmedi += h.olan == MO_GITMEDI;
      bak("session: what was never given to the program has not gone out", bilinmez == 2 && gitmedi == 3);
    }
    // silence
    ac();
    moGonder(o, "a", 1000);
    moSon = 1000;
    moSaat(101000);
    bak("session: 100 seconds are waited for", moVar());
    satir(to(1, "\"tamam\":true,\"zaman\":5"), 101000);
    moSaat(201000);
    bak("session: counted from its last word", moVar());
    olan.clear();
    moSaat(201001);
    bak("session: gone, and only the copy is not known", !moVar() && olan.size() == 2 && olan[0].olan == MO_KOPYA && !olan[0].kopyaBelli && olan[1].neden == MO_SUSTU);
    ac();
    moSon = 1000;
    moSaat(10000000);
    bak("session: without a question silence is no fault", moVar());
    ac(false);
    moSaat(121000);
    const bool bekledi = moVar();
    moSaat(121001);
    bak("session: the opening has its own time", bekledi && !moVar() && olan.size() == 1 && olan[0].kod == "surec");
    // its ends
    for (auto [ne, neden] : {std::pair<const char*, int>{"bos", MO_BOS}, {"sure", MO_SURE}, {"istek", MO_ISTEK}, {"saat", MO_SAAT}, {"ag", MO_AG}}) {
      ac();
      moGonder(o, "a", 1000);
      satir("{\"bitti\":\"" + std::string(ne) + "\"}");
      bak("session: it ends by itself: what waited has not gone out", !moVar() && olan.size() == 2 && olan[0].olan == MO_GITMEDI && olan[1].neden == neden && moAdres.empty() && !moEnCok);
    }
    ac();
    moGonder(o, "a", 1000);
    denemeOturum = true;
    ayrilisBak(WM_WTSSESSION_CHANGE, WTS_SESSION_LOCK);
    denemeOturum = false;
    bak("session: the computer is left: it ends at once, and the message is not called unsent", !moVar() && olan.size() == 2 && olan[0].olan == MO_BILINMEZ && olan[1].neden == MO_AYRILDI);
    ac();
    moYeri.hesap++;
    bak("session: for another account it is none", !moAcik(simdikiKasa()));
    moSaat(1000);
    bak("session: and ends", !moVar() && (olan.empty() ? 0 : olan.back().neden) == MO_YER);
    {
      ac();
      moPostaNesil = moNesil;
      std::string s = to(1, "\"mesajlar\":[]");
      moPosta(moNesil, s, false);
      const bool vardi = moPostasi.size() == 1;
      moKapat(MO_ISTEK);
      moPosta(moNesil - 1, s, false);
      const bool gec = moPostasi.empty(); // a line that came too late
      ac();
      moOku(false, 1000);
      satir(to(1, "\"mesajlar\":[{\"metin\":\"a\"}],\"son\":true"));
      const bool okundu = bir(MO_OKUNDU);
      moKapat(MO_ISTEK);
      bak("session: a reading that the room has not shown yet goes with it", okundu && olan.size() == 2 && olan[0].olan == MO_OKUNAMADI && olan[0].mesaj.empty());
      bak("session: no text of it stays between the threads", vardi && gec && moPostasi.empty());
    }
    moKapat(MO_ISTEK);
    if (oku) CloseHandle(oku);
    moHaberler.clear();
    MSG m;
    while (PeekMessageW(&m, ana, WM_APP + 19, WM_APP + 19, PM_REMOVE)) {}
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
    // in the taskbar (Windows+M): closed from there, and another room chosen meanwhile
    {
      auto kucult = [] {
        ShowWindow(ozPencere, SW_SHOWMINNOACTIVE);
        return odaKucuk() && !IsWindowVisible(sahne);
      };
      const bool kucuk = gir(1) && kucult();
      odaKapat();
      bak("a room in the taskbar is closed: it goes at once, without its passage over the desktop", kucuk && !sahne && !ozPencere);
      const bool yine = gir(1) && kucult(), gecti = yine && odaGec(0);
      bak("another room is chosen while one is in the taskbar: it comes back first, and the view goes over with its curtain", gecti && akisVar() && !odaKucuk() && IsWindowVisible(sahne));
      if (sahne) DestroyWindow(sahne);
    }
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
    // the room goes into the taskbar, and comes back
    {
      auto gor = [](HWND h) { return IsWindowVisible(h) != 0; };
      RECT once{}, sonra{};
      GetWindowRect(ozPencere, &once);
      const bool perdeli = gor(sahne) && (tutar(nullptr, GetCurrentProcessId(), 5) & TUT_PERDE) && odaOnde();
      SetFocus(ozAlan[1]);
      SendMessageW(ozPencere, WM_ACTIVATE, WA_INACTIVE, 0);
      ShowWindow(ozPencere, SW_SHOWMINNOACTIVE);
      bak("Windows can put a room into the taskbar, and its curtain and its panel go with it", (GetWindowLongW(ozPencere, GWL_STYLE) & WS_MINIMIZEBOX) && perdeli && odaKucuk() && !gor(sahne) && !gor(onayPencere));
      bak("there it is not in front, and holds no notice back", !odaOnde() && !(tutar(nullptr, GetCurrentProcessId(), 5) & TUT_PERDE));
      const int g = penW, y = penH;
      denemeEkran = RECT{0, 0, g - 100, y - 100};
      odaEkranSaat();
      const bool durdu = penW == g && penH == y && odaKucuk();
      denemeEkran = RECT{0, 0, 0, 0};
      bak("there it is not laid out anew: it is on no screen", durdu);
      SetFocus(nullptr);
      SendMessageW(ozPencere, WM_ACTIVATE, MAKEWPARAM(WA_ACTIVE, 1), 0); // Windows says it while the room is still small
      odaOne();
      GetWindowRect(ozPencere, &sonra);
      bak("it is chosen: it comes back where it was, over its curtain, with its panel", !odaKucuk() && gor(sahne) && gor(onayPencere) && ustunde(onayPencere, ozPencere) && ustunde(ozPencere, sahne) && EqualRect(&once, &sonra) && odaOnde() && (tutar(nullptr, GetCurrentProcessId(), 5) & TUT_PERDE));
      if (GetActiveWindow() != ozPencere) gunluk("kucuk oda: etkin pencere baska");
      bak("and the keyboard is in the field where it was", GetFocus() == ozAlan[1]);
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
    { // "Hep üstte" and the program's own windows: the picture stays below them, whatever puts it in its place
      const bool once = std::exchange(ustte, false);
      const DWORD altta = anaBicim();
      ustte = true;
      ana = CreateWindowExW(anaBicim(), L"STATIC", L"", WS_POPUP, denemeKay, 0, 16, 16, nullptr, nullptr, ornek, nullptr);
      bak("on top: it is so from the moment it is made, and only then", !once && enUstte(ana) && !(altta & WS_EX_TOPMOST));
      ShowWindow(ana, SW_SHOWNOACTIVATE);
      std::string nasil;
      auto bakYer = [&](const char* ne, bool iyi) { // red: what stood where, for this differs from one Windows to the next
        if (!iyi) {
          nasil = std::string(ne) + " (picture on top " + (enUstte(ana) ? "yes" : "no");
          for (HWND h : {durumPencere, tepsiPencere}) nasil += !h ? ", no window" : ustunde(h, ana) ? ", window above it" : ", window below it";
          nasil += LockSetForegroundWindow(LSFW_UNLOCK) ? ", may come to the front)" : ", may not come to the front)";
        }
        bak(iyi ? ne : nasil.c_str(), iyi);
      };
      menuYap(0, POINT{});
      bakYer("on top: with no window of the program it is above others", enUstte(ana));
      durumPenceresiAc();
      menuYap(0, POINT{}); // a menu that is closed without a choice
      const bool bir = durumPencere && enUstte(ana) && ustunde(durumPencere, ana);
      tepsiPenceresiAc(POINT{}, false);
      menuYap(0, POINT{});
      bakYer("on top: below the window of the network and that of the icon, and still above others", bir && tepsiPencere && enUstte(ana) && ustunde(durumPencere, ana) && ustunde(tepsiPencere, ana));
      for (HWND h : {durumPencere, tepsiPencere}) SetWindowPos(h, ana, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE); // as if Windows had lifted it for a menu: a program behind others may not lift its own
      const bool kalkti = ustunde(ana, durumPencere) && ustunde(ana, tepsiPencere);
      yerineOtur();
      bakYer("on top: lifted by Windows, it goes below them again", kalkti && enUstte(ana) && ustunde(durumPencere, ana) && ustunde(tepsiPencere, ana));
      auto yer = [](UINT bayrak) { // where the picture lets Windows put it
        WINDOWPOS y{ana, HWND_TOP, 0, 0, 0, 0, bayrak};
        anaIslem(ana, WM_WINDOWPOSCHANGING, 0, (LPARAM)&y);
        return y.hwndInsertAfter;
      };
      bak("on top: Windows cannot lift it above them, and what leaves the order alone stays as it is", yer(SWP_NOMOVE | SWP_NOSIZE) == durumPencere && yer(SWP_NOZORDER) == HWND_TOP);
      bak("a menu that opened nothing: the keyboard goes back to the window of the program that had it", klavyeGeriMi(durumPencere, ana));
      bak("but not if another window has it now, if the picture had it, or if it was another program's",
          !klavyeGeriMi(durumPencere, tepsiPencere) && !klavyeGeriMi(ana, ana) && !klavyeGeriMi(GetShellWindow(), ana) && !klavyeGeriMi(nullptr, ana));
      ustte = false;
      yerineOtur();
      bak("not on top: it is below other windows again", !enUstte(ana));
      if (tepsiPencere) DestroyWindow(tepsiPencere);
      if (durumPencere) DestroyWindow(durumPencere);
      DestroyWindow(ana);
      ana = nullptr;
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
    { // what became of a purchase, in the words of the wallet program
      KasaYeri y;
      y.ag = "x-1";
      auto oku = [&](const std::string& ek, std::vector<YarimIsim>& l) {
        return yarimOku("a line before\r\n{\"type\":\"names-unfinished\",\"network\":\"x-1\",\"height\":9,\"names\":[{\"name\":\"abcde\",\"account\":2,\"owner\":null,\"why\":null,\"depositBack\":null,\"deposit\":{\"coin\":\"JJ\",\"units\":100000000,\"places\":8}," + ek + "}]}\r\n", y, l);
      };
      const struct {
        const char* ek;
        int ne;
      } T[] = {{"\"state\":\"ready\"", YI_SURER}, {"\"state\":\"waiting\"", YI_SURER}, {"\"state\":\"sent\"", YI_BEKLER}, {"\"state\":\"sent\",\"owner\":\"jj1x\"", YI_BASKASI}, {"\"state\":\"busy\"", YI_ALIYOR},
               {"\"state\":\"burned\"", YI_YENI}, {"\"state\":\"past\"", YI_YENI}, {"\"state\":\"burned\",\"owner\":\"jj1x\"", YI_YOK}, {"\"state\":\"refused\"", YI_YOK},
               {"\"state\":\"unsent\"", YI_YOK}, {"\"state\":\"own\"", YI_YOK}, {"\"state\":\"taken\",\"depositBack\":true,\"owner\":\"jj1x\"", YI_SURER},
               {"\"state\":\"taken\",\"depositBack\":false,\"owner\":\"jj1x\"", YI_YOK}, {"\"state\":\"unknown\",\"why\":\"blocks\"", YI_SURER}, {"\"state\":\"unknown\",\"why\":\"behind\"", YI_SURER},
               {"\"state\":\"unknown\",\"why\":\"queue\"", YI_SURER}, {"\"state\":\"unknown\",\"why\":\"nowhere\"", YI_ALINIR}, {"\"state\":\"unknown\",\"why\":\"old\"", YI_YENI},
               {"\"state\":\"ready\",\"deposit\":{\"units\":99999999}", YI_ALINIR}, {"\"state\":\"ready\",\"deposit\":null", YI_ALINIR}, {"\"state\":\"something new\"", YI_YOK}};
      bool hepsi = true;
      for (const auto& t : T) {
        std::vector<YarimIsim> l;
        std::string s = t.ek; // the trial's own field replaces the one of the pattern: a key stands only once
        std::string g = "{\"type\":\"names-unfinished\",\"network\":\"x-1\",\"names\":[{\"name\":\"abcde\",\"account\":2,";
        if (s.find("\"owner\"") == s.npos) g += "\"owner\":null,";
        if (s.find("\"deposit\"") == s.npos) g += "\"deposit\":{\"coin\":\"JJ\",\"units\":100000000,\"places\":8},";
        const bool oldu = yarimOku(g + s + "}]}\n", y, l) && l.size() == 1 && l[0].hesap == 2 && yarimNe(l[0]) == t.ne;
        if (!oldu) gunluk("yarim isim: %s", t.ek);
        hepsi &= oldu;
      }
      bak("a purchase that was cut off: every state of the wallet program", hepsi);
      std::vector<YarimIsim> l;
      const bool kendi_ = oku("\"state\":\"ready\"", l) && l.size() == 1;
      y.ag = "x-2";
      bak("a purchase that was cut off: only of the network that was asked for", kendi_ && !oku("\"state\":\"ready\"", l) && l.size() == 1);
      isimYolBasla(false);
      bool yol = true;
      const struct {
        const char* l;
        int adim, blok, en;
      } A[] = {{"step 1/2: commitment for abcde.jj sent (fee 0,001 JJ, deposit 1,00 JJ locked); the name stays hidden until it is 3 blocks deep", 1, 0, 3},
               {"waiting for the commitment to be mined (chain height 7)...", 1, 0, 3},
               {"commitment mined in block 8; waiting for 2 more block(s)...", 2, 1, 3},
               {"commitment mined in block 8; waiting for 1 more block(s)...", 2, 2, 3},
               {"waiting for the commitment to be mined (chain height 9)...", 1, 0, 3}, // its block is no longer in the chain
               {"commitment mined in block 10; waiting for 1 more block(s)...", 2, 2, 3},
               {"a line that is not known", 2, 2, 3},
               {"commitment is 3 blocks deep (block 8)", 3, 3, 3},
               {"step 2/2: abcde.jj revealed (1,00 JJ burned, processed in the next block). Your page: x", 4, 3, 3}};
      for (const auto& a : A) {
        isimSatirGeldi(a.l);
        yol &= isimYol.adim == a.adim && isimYol.blok == a.blok && isimYol.blokEn == a.en;
      }
      bak("the purchase of a name: every step from the lines of the wallet program", yol);
      isimYolBasla(false); // one that goes on: it is not said how many blocks there are in all
      isimSatirGeldi("resuming the earlier commitment for abcde.jj");
      isimSatirGeldi("commitment mined in block 8; waiting for 2 more block(s)...");
      const std::wstring kalan2 = isimAdimlari(isimYol)[1].alt;
      isimSatirGeldi("commitment mined in block 8; waiting for 1 more block(s)...");
      bak("a purchase that goes on: only the blocks that are still to come are counted", kalan2 == yerKoy(D(L"Kalan blok: {1}. İsmin bu sırada gizli"), L"2") && isimAdimlari(isimYol)[1].alt == yerKoy(D(L"Kalan blok: {1}. İsmin bu sırada gizli"), L"1") && isimYol.kilitli);
      isimYolBasla(false);
      isimSatirGeldi("asking the chain for the earlier commitment for abcde.jj");
      const bool sorar = isimYol.adim == 3 && !isimYol.kilitli;
      isimSatirGeldi("step 1/2: commitment for abcde.jj sent (fee 0,001 JJ, deposit 1,00 JJ locked); the name stays hidden until it is 3 blocks deep");
      const bool yeniden = isimYol.adim == 1 && isimYol.kilitli;
      isimYolBasla(false);
      isimSatirGeldi("asking the chain for the earlier commitment for abcde.jj");
      isimSatirGeldi("the second step of your purchase of abcde.jj is sent: your deposit comes back in the next block if the other registration came after your commitment");
      bak("the chain is asked about an earlier purchase: no deposit of this one is locked, and a second step that was sent counts as sent", sorar && yeniden && isimYol.adim == 4 && !isimYol.kilitli);
      isimYolBasla(false);
      bool bekler = true;
      isimSatirGeldi("step 1/2: commitment for abcde.jj sent (fee 0,001 JJ, deposit 1,00 JJ locked); the name stays hidden until it is 3 blocks deep");
      isimSatirGeldi("commitment mined in block 8; waiting for 2 more block(s)...");
      const std::wstring olagan = isimAdimlari(isimYol)[1].alt;
      for (int n = 0; n < 2; n++) { // each can come more than once
        isimSatirGeldi("the node does not answer; it is asked again for 30 seconds");
        bekler &= isimYol.adim == 2 && isimYol.blok == 1 && isimYol.kilitli && isimAdimlari(isimYol)[1].alt == D(L"Düğüm cevap vermedi; yeniden soruluyor");
        isimSatirGeldi("the node is opening; it is asked again for 5 minutes");
        bekler &= isimYol.adim == 2 && isimYol.blok == 1 && isimAdimlari(isimYol)[1].alt == D(L"Düğüm açılıyor; hazır olması bekleniyor");
        isimSatirGeldi("the node is opening; and something else stands behind it");
        bekler &= !isimYol.bekler && isimYol.adim == 2 && isimAdimlari(isimYol)[1].alt == olagan; // any other line: it goes on
        isimSatirGeldi("the node is opening; it is asked again for 5 minutes");
        isimSatirGeldi("");
        bekler &= isimYol.bekler == 2;
        isimSatirGeldi("commitment mined in block 8; waiting for 2 more block(s)...");
        bekler &= isimAdimlari(isimYol)[1].alt == olagan;
      }
      isimSatirGeldi("commitment is 3 blocks deep (block 8)");
      isimSatirGeldi("the node does not answer; it is asked again for 30 seconds");
      bekler &= isimAdimlari(isimYol)[2].alt == D(L"Düğüm cevap vermedi; yeniden soruluyor") && isimAdimlari(isimYol)[1].alt == isimAdimlari([] { IsimYol y = isimYol; y.bekler = 0; return y; }())[1].alt;
      bak("the wallet program waits for the node: said in the step that is at work, until its next line", bekler);
      {
        IsimYol y;
        auto kalir = [&](int ne, ULONGLONG ms) {
          y.bekler = ne, y.beklerAn = 1000;
          isimBekleBak(y, 1000 + ms);
          return y.bekler == ne;
        };
        bak("and no longer than it asks again: that the node is back it does not say", kalir(1, 29000) && !kalir(1, 30000) && kalir(2, 299000) && !kalir(2, 300000));
      }
      isimYolBasla(false);
      isimSatirGeldi("asking the chain for the earlier commitment for abcde.jj");
      isimSatirGeldi("the deposit of 100,00 JJ of the earlier purchase of abcde.jj is burned: its commitment in block 7 is too old");
      bak("the first deposit burned: the asking is over, and nothing of the new purchase is sent yet", !isimYol.adim && !isimYol.kilitli);
      {
        const std::string hata = "ERROR: NOT KNOWN: x (the commitment is kept in x; run y again)", sure = D(" Bunun için belli sayıda blok var; geçerse depozito yanar.");
        auto son = [&](const std::string& h, int adim, bool kilitli) {
          IsimYol y;
          y.adim = adim, y.kilitli = kilitli;
          return isimKesikSozu(turkceCikti("name-register", h, 1), h, y);
        };
        auto biter = [&](const std::string& s) { return s.size() > sure.size() && s.compare(s.size() - sure.size(), sure.size(), sure) == 0; };
        bool hepsi = biter(son(hata, 0, false));
        for (const char* h : {"ERROR: node rejected it: \"queue-full\" (the commitment is kept in x; run y again)", "ERROR: node rejected it: insufficient balance (5,00 JJ needed) (the commitment is kept in x; run y again)", "ERROR: the commitment is neither pending nor in a recent block (the commitment is kept in x; run y again)"})
          hepsi &= biter(son(h, 3, true));
        bak("every end with a deposit that can still be saved says that the time for it is limited", hepsi && !biter(son("ERROR: abcde.jj was registered first by jj1x; your deposit is refunded in the next block", 3, true)) && !biter(son("ERROR: NOT KNOWN: x", 0, false)));
        IsimYol y;
        y.adim = 1, y.kilitli = true;
        const bool bilinmez = kayitVerildi(hata, 1, y), sessiz = kayitVerildi("", 1, y) || kayitVerildi("ERROR: x", 998, y);
        y.devam = true;
        const bool devam = kayitVerildi("", 1, y) && kayitVerildi("ERROR: x", 998, y) && !kayitVerildi("ERROR: x", 1, y);
        y = {};
        bak("whether the registration was handed over: known from what is locked, not from the step alone", bilinmez && !sessiz && devam && !kayitVerildi(hata, 1, y));
      }
      isimYolBasla(false);
      {
        const std::string gitti = "ERROR: the second step of your purchase of abcde.jj is sent, and it is not known who has the name now: the node does not say it. Look later with names-unfinished",
                          acilir = "ERROR: the node is still opening: http://127.0.0.1:1. Try again later (the commitment is kept in C:\\x\\name-commits.json; run name-register abcde --finish again)";
        const std::string g = turkceCikti("name-register", gitti, 1), a = turkceCikti("name-register", acilir, 1), eski = turkceCikti("name-register", "the second step of your purchase of abcde.jj is sent: your deposit comes back in the next block if the other registration came after your commitment", 0);
        IsimYol y;
        y.adim = 2, y.kilitli = true;
        const std::string kilitliSoz = isimKesikSozu(a, acilir, y);
        y.adim = 3, y.kilitli = false;
        const std::string acikSoz = isimKesikSozu(a, acilir, y);
        const std::string yeni = ingilizce ? "the same name again" : "Aynı ismi yeniden al", depozito = ingilizce ? "deposit" : "depozito";
        auto kac = [](std::string s, const std::string& p) {
          int n = 0;
          for (size_t i = 0; (i = s.find(p, i)) != std::string::npos; i += p.size()) n++;
          return n;
        };
        bak("the second step is sent and nobody says who has the name: a sentence of its own, and no word of a deposit that comes back",
            belirsizMi(gitti, 1) && isimGitti(gitti) && !isimGitti(acilir) && g.find("abcde.jj") != std::string::npos && g.find(depozito) == std::string::npos && g != eski && g != turkceCikti("name-register", "ERROR: not known at all", 1) &&
                isimSonSozu(IS_GITTI, "abcde") != isimSonSozu(IS_BILINMIYOR, "abcde") && isimSonSozu(IS_GITTI, "abcde") != isimSonSozu(IS_YOK, "abcde"));
        bak("the node is still opening: that is said, and what becomes of the deposit, once", !belirsizMi(acilir, 1) && a.find(D("Düğüm açılıyor, zincir okunuyor. Birkaç dakika sonra yeniden dene.")) != std::string::npos && !kac(a, depozito) && !kac(a, yeni) && kac(kilitliSoz, yeni) == 1 && kac(acikSoz, D(" Yeni depozito kilitlenmedi. Ağ dönünce aynı ismi yeniden dene.")) == 1);
      }
      bak("the price of a name comes from its length", isimBedeli(1) == 50000000000 && isimBedeli(4) == 500000000 && isimBedeli(5) == 100000000 && isimBedeli(32) == 100000000);
    }
    { // said of a payment that waits, while a list is read: below the button, and the list stays
      const std::string soz = "DID NOT GO: the payment of 5,00 JJ to " + kendi + ", signed 28.12.2026 09:01. Block 812 has another transaction of this account with its number, so it cannot go any more. x\r\n";
      const std::wstring gitmedi = odaSozu(turkceCikti("balance", soz, 0), 0), once = odaDurumYazi;
      auto liste = [&](const char* komut, const std::string& satir) {
        odaDurumYazi.clear();
        odaListeKur(komut, turkceCikti(komut, soz + satir, 0), simdikiKasa());
        return odaSatirlar.size() == 1 && odaDurumYazi.find(gitmedi) != std::wstring::npos;
      };
      bak("a payment that waits: said below the list of the accounts", liste("balance", "account 0  jj1abc…def  5,00 JJ\r\nchain height 9\r\n"));
      const bool hareket = liste("history", "2026-12-25 10:00  did-not-go  5,00 JJ  " + kendi + "  fee 0,00 JJ  account 0  did not go\r\nblocks 5 to 9\r\nolder ones: --blocks <number>\r\n");
      bak("a payment that waits: and below the transactions, with nothing else of the lines there", hareket && odaDurumYazi.find(L"--blocks") == std::wstring::npos);
      odaDurumYazi = once;
    }
    odaListeKur("names", "a.jj  (account 0)  30 days\r\nb.jj  (account 2)  30 days\r\n", simdikiKasa());
    bak("the first account has a name: list", odaSatirlar.size() == 2 && odaSatirlar[0].orta == ana0 && odaSatirlar[1].orta == std::wstring(D(L"hesap ")) + L"2");
    {
      OdaSatir h;
      const std::wstring a = genis(kendi);
      bak("the first account has a name: transactions", hareketSatiri({L"2026-12-25 10:00", L"received", L"+1,00 JJ", a, L"fee 0,00 JJ", L"account 0", L"final"}, h) && h.orta.find(ana0) != std::wstring::npos &&
                                                            hareketSatiri({L"2026-12-25 10:00", L"received", L"+1,00 JJ", a, L"fee 0,00 JJ", L"account 2", L"final"}, h) && h.orta.find(hesapAdi(2)) != std::wstring::npos);
      bak("a payment that did not go is named so among the transactions, and does not wait for a block",
          hareketSatiri({L"2026-12-25 10:00", L"did-not-go", L"5,00 JJ", a, L"fee 0,00 JJ", L"account 0", L"did not go"}, h) && h.konu == D(L"artık gidemez") && h.soluk && h.sag == rakam(std::wstring(L"5,00 JJ")) && h.adres == a && h.ad.rfind(D(L"Gitmedi"), 0) == 0 &&
              hareketSatiri({L"2026-12-25 10:00", L"did-not-go", L"0,00 JJ", L"alice.jj", L"fee 0,00 JJ", L"account 0", L"did not go"}, h) && h.konu == D(L"artık gidemez") && h.sag.empty() && h.ad == std::wstring(D(L"Gitmedi")) + L": alice.jj");
      bak("one that may not go is one that was sent, and not one that waits for a block",
          hareketSatiri({L"2026-12-25 10:00", L"sent", L"-1,00 JJ", a, L"fee 0,10 JJ", L"account 0", L"may not go"}, h) && h.konu == D(L"gitmeyebilir, bekle") && !h.soluk && h.ad.rfind(D(L"Gönderildi"), 0) == 0);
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
    { // after a sending the balance is read again, and that reading can be the first one that says it
      ac(0);
      const std::wstring once = denemeCuzdan;
      wchar_t gecici[MAX_PATH] = L"";
      GetTempPathW(MAX_PATH, gecici);
      denemeCuzdan = std::wstring(gecici) + L"jj-says-" + std::to_wstring(GetCurrentProcessId()) + L".cmd";
      bool kaldi = true;
      for (const char* ne : {"DID NOT GO: ", "MAY NOT GO: ", "NOT KNOWN WHAT BECAME OF: "}) {
        const std::string l1 = ne + ("the payment of 5,00 JJ to " + kendi) + ", signed 28.12.2026 09:01. Block 812 has another transaction of this account with its number, so it cannot go any more. x";
        if (FILE* d = _wfopen(denemeCuzdan.c_str(), L"wb")) {
          fprintf(d, "@echo %s\r\n@echo account 0  jj1abc  5,00 JJ\r\n", l1.c_str());
          fclose(d);
        }
        odaDurumYazi.clear();
        odaSonuc("send", "done one", 0, simdikiKasa());
        kaldi &= odaDurumYazi == L"done one\n" + odaSozu(turkceCikti("balance", l1 + "\r\n", 0), 0) && odaSatirlar.size() == 1;
      }
      bak("a payment that waits: said by the balance after a sending: it stays below the result", kaldi);
      { // both on one result: the list of the names says it, and has the name that the result calls not shown yet
        ac(3);
        const IsimSayfa sayfa0 = isimSayfa;
        const std::string l1 = "DID NOT GO: the payment of 5,00 JJ to " + kendi + ", signed 28.12.2026 09:01. Block 812 has another transaction of this account with its number, so it cannot go any more. x";
        if (FILE* d = _wfopen(denemeCuzdan.c_str(), L"wb")) {
          fprintf(d, "@echo %s\r\n@echo abcde.jj  (account 0)  365 days left\r\n", l1.c_str());
          fclose(d);
        }
        isimSayfa = {};
        isimSayfa.hal = 2;
        isimSayfa.ad = "abcde";
        isimSayfa.soz = L"not shown yet";
        isimSayfa.acik = {"not shown yet", "the list has it", {"abcde", "", false, 5}, simdikiKasa()};
        odaDurumYazi.clear();
        odaSonuc("name-renew", "not shown yet", 0, simdikiKasa());
        bak("what did not go stands below the result of a name, and the result says what the list has", odaDurumYazi == L"the list has it\n" + odaSozu(turkceCikti("balance", l1 + "\r\n", 0), 0) && isimSayfa.soz == L"the list has it" && isimSayfa.acik.yeni.empty());
        isimSayfa = sayfa0;
        ac(0);
      }
      DeleteFileW(denemeCuzdan.c_str());
      denemeCuzdan = once;
      odaDurumYazi.clear();
    }
    { // an earlier payment is handed over again: beside a refusal, and from its line in the list. The wallet program here is one that writes down what it was given
      wchar_t gecici[MAX_PATH] = L"";
      GetTempPathW(MAX_PATH, gecici);
      const std::wstring once = denemeCuzdan, yol = std::wstring(gecici) + L"jj-again-" + std::to_wstring(GetCurrentProcessId()), verilen = yol + L".txt";
      denemeCuzdan = yol + L".cmd";
      const std::string w = "the payment of 5,00 JJ to " + kendi + ", signed 28.12.2026 09:01", ad = "the transfer of alice.jj to " + kendi + ", signed 28.12.2026 09:02";
      const std::string eski = "TOO OLD TO GO BY ITSELF: " + w + ". x To hand it over: send-again 0a1b2c3d. It cannot be called back", eskiAd = "TOO OLD TO GO BY ITSELF: " + ad + ". x To hand it over: send-again 0a1b2c3e. It cannot be called back",
                        yenisi = "GIVEN UP FOR A NEWER ONE: the payment of 6,00 JJ to " + kendi + ", signed 28.12.2026 09:03. x send-again 0a1b2c3f.";
      auto program = [&](const std::string& cevap, const std::string& liste, int kod) {
        DeleteFileW(verilen.c_str());
        if (FILE* d = _wfopen(denemeCuzdan.c_str(), L"wb")) {
          fprintf(d, "@echo off\r\nfindstr \"^\" > \"%%~dpn0.in\"\r\ntype \"%%~dpn0.in\" >> \"%%~dpn0.txt\"\r\nfindstr /C:\"send-again\" \"%%~dpn0.in\" > nul\r\nif errorlevel 1 goto liste\r\necho %s\r\nexit /b %d\r\n:liste\r\n", cevap.c_str(), kod);
          for (size_t a = 0; a < liste.size();) {
            const size_t j = std::min(liste.find('\n', a), liste.size());
            fprintf(d, "echo %s\r\n", liste.substr(a, j - a).c_str());
            a = j + 1;
          }
          fclose(d);
        }
      };
      auto girdi = [&] {
        std::string s;
        if (FILE* d = _wfopen(verilen.c_str(), L"rb")) {
          char t[4096];
          for (size_t n; (n = fread(t, 1, sizeof t, d)) > 0;) s.append(t, n);
          fclose(d);
        }
        return s;
      };
      auto kac = [](const std::string& s, const char* p) {
        int n = 0;
        for (size_t i = 0; (i = s.find(p, i)) != std::string::npos; i += strlen(p)) n++;
        return n;
      };
      auto gorunur = [] { return ozYine && (GetWindowLongW(ozYine, GWL_STYLE) & WS_VISIBLE) && !IsRectEmpty(&odaYineYeri); };
      auto bas = [] { SendMessageW(ozPencere, WM_COMMAND, MAKEWPARAM(O_YINE, BN_CLICKED), (LPARAM)ozYine); };
      const std::string hesap = "account 0  jj1abc  5,00 JJ", yanit = "AT THE NODE: " + w + ". It waits there for the next block.";
      const std::string ret = turkceCikti("send", "ERROR: you have made the same payment before, and it has not gone: " + w + ". x To hand over the first one: send-again 0a1b2c3d. To make a new one in its place: add --instead 0a1b2c3d\r\n", 1);
      const std::string baska = turkceCikti("send", "ERROR: the same payment waits already: " + w + ". x\r\n", 1);
      ac(0);
      odaDurumYazi.clear();
      odaYenile();
      const bool yokken = !gorunur();
      odaDurum(odaSozu(baska, 1));
      const bool bekleyende = !gorunur();
      odaDurum(odaSozu(ret, 1));
      bak("the same payment has not gone: beside the refusal it can be handed over again, and beside no other one", yokken && bekleyende && gorunur());
      odaDurum(L"x");
      bak("and only as long as that sentence stands there", !gorunur());
      SetWindowTextW(ozParola, L"gizli-parola");
      program(yanit, eski + "\n" + hesap, 0);
      odaDurum(odaSozu(ret, 1));
      denemeYine = 0;
      denemeYineSoru.clear();
      bas();
      bak("it is asked first: which payment, to whom in full, signed when", denemeYineSoru.find(rakam(std::wstring(L"5,00")) + L" JJ") != std::wstring::npos && denemeYineSoru.find(genis(kendi)) != std::wstring::npos && denemeYineSoru.find(L"28.12.2026 09:01") != std::wstring::npos);
      bak("a no gives nothing to the wallet, and the offer stays", girdi().empty() && gorunur());
      denemeYine = 1;
      bas();
      std::string g = girdi();
      bak("a yes: the wallet is given send-again and the number, once, and no word that signs a new one", kac(g, "\"send-again\",\"0a1b2c3d\"") == 1 && !kac(g, "second-payment") && !kac(g, "instead") && !kac(g, "\"send\""));
      bak("and no password", !kac(g, "gizli-parola"));
      const std::wstring oldu = odaSozu(turkceCikti("send-again", yanit + "\r\n", 0), 0);
      bak("what came of it stands below the button, and the offer is gone", odaDurumYazi.rfind(oldu, 0) == 0 && !gorunur());
      auto satirlar_ = [] {
        std::string s;
        for (const OdaSatir& r : odaSatirlar) s += (r.yine.empty() ? "-" : r.yine) + " ";
        return s;
      };
      bak("a payment that goes only when the user says so has its line on top of the accounts", satirlar_() == "0a1b2c3d - " && odaSatirlar[0].tur == 3 && !odaSatirlar[0].konu.empty() && odaSatirlar[0].sag == rakam(std::wstring(L"5,00 JJ")) && odaSatirlar[0].orta.find(L"28.12.2026 09:01") != std::wstring::npos);
      // refused: said too, and the list is read again
      program("ERROR: DID NOT GO: " + w + ": x. Nothing was sent.", hesap, 1);
      yineSec("0a1b2c3d");
      g = girdi();
      bak("its line hands it over; refused, that is said, and the list is read again", kac(g, "\"send-again\",\"0a1b2c3d\"") == 1 && odaDurumYazi.rfind(L"HATA: ", 0) == 0 && odaDurumYazi.find(genis(std::string("28.12.2026 09:01"))) != std::wstring::npos && satirlar_() == "- ");
      // the lists
      auto liste = [&](const char* komut, const std::string& l) {
        odaDurumYazi.clear();
        odaListeKur(komut, turkceCikti(komut, l, 0), simdikiKasa());
        return satirlar_();
      };
      const std::string hepsi = eski + "\r\n" + eskiAd + "\r\n" + yenisi + "\r\n", gecmis = "2026-12-25 10:00  received  +1,00 JJ  " + kendi + "  fee 0,00 JJ  account 0  final\r\n";
      bak("above the transactions too", liste("history", hepsi + gecmis) == "0a1b2c3d 0a1b2c3e 0a1b2c3f - ");
      bak("without another line as well", liste("history", hepsi) == "0a1b2c3d 0a1b2c3e 0a1b2c3f ");
      bak("among the names only the transfer of a name", liste("names", hepsi + "a.jj  (account 0)  30 days\r\n") == "0a1b2c3e - " && odaSatirlar[0].ad.find(L"alice.jj") != std::wstring::npos);
      bak("two that look alike have a line each", liste("balance", eski + "\r\nTOO OLD TO GO BY ITSELF: " + w + ". x send-again 99999999. x\r\n" + hesap + "\r\n") == "0a1b2c3d 99999999 - ");
      bak("and one that is not said any more has none", liste("balance", hesap + "\r\n") == "- ");
      liste("history", hepsi + gecmis);
      program(yanit, hepsi + gecmis, 0);
      denemeYineSoru.clear();
      yineSec("0a1b2c3e");
      const bool devir = denemeYineSoru.find(L"alice.jj") != std::wstring::npos;
      yineSec("0a1b2c3f");
      bak("the question says that it is the transfer of a name, and that a newer one was asked for", devir && denemeYineSoru.find(D(L"\n\nOnun yerine bir yenisini istemiştin. İkisinden yalnız biri ödenir; bunu verirsen yenisi gitmeyebilir.")) != std::wstring::npos);
      bak("the transactions stay the list that is read", odaListeTur == "history" && kac(girdi(), "\"history\"") == 2 && !kac(girdi(), "\"balance\""));
      { // the line itself, with a click
        odaSatirYeri.clear();
        liste("history", hepsi + gecmis);
        program(yanit, gecmis, 0);
        denemeYineSoru.clear();
        odaSatirYeri.push_back({RECT{ow(200), ow(500), ow(400), ow(540)}, 0});
        SendMessageW(ozPencere, WM_LBUTTONDOWN, 0, MAKELPARAM(ow(300), ow(520)));
        bak("a click on the line asks the same", denemeYineSoru.find(L"28.12.2026 09:01") != std::wstring::npos && kac(girdi(), "\"0a1b2c3d\"") == 1);
      }
      { // a step of a swap takes the number of one: the desk is another process, and its line is said in the wallet's room
        const std::string u = "WARNING: this takes the number of " + w + ". x";
        const auto kalan = odaKalan;
        odaDurumYazi.clear();
        takasUyari(u);
        bak("a step of a swap takes the place of a payment: the wallet's room says so", odaDurumYazi.find(odaSozu(eldeSozu(u), 0)) != std::wstring::npos);
        odaDurumYazi.clear();
        takasUyari(eski);
        bak("and nothing else that the desk says there", odaDurumYazi.empty());
        if (!takasYaz) { // from the desk itself, while it is still open
          if (FILE* d = _wfopen(denemeCuzdan.c_str(), L"wb")) {
            fprintf(d, "@echo off\r\necho %s 1>&2\r\necho %s 1>&2\r\nfindstr \"^\" > nul\r\n", eski.c_str(), u.c_str());
            fclose(d);
          }
          const HWND once = std::exchange(takasPencere, CreateWindowExW(0, L"STATIC", L"", 0, 0, 0, 0, 0, HWND_MESSAGE, nullptr, ornek, nullptr));
          std::string geldi;
          int n = 0;
          bool acikken = false;
          const bool acildi = takasSurec("{}\n");
          MSG m;
          for (const ULONGLONG son = GetTickCount64() + 20000; acildi && !n && GetTickCount64() < son; Sleep(10))
            while (PeekMessageW(&m, takasPencere, TKM_SATIR, TKM_UYARI, PM_REMOVE)) {
              std::string s;
              if (takasPostaAl(m.lParam, s) && m.message == TKM_UYARI) n++, geldi = s, acikken = takasYaz != nullptr;
            }
          takasKapat();
          DestroyWindow(std::exchange(takasPencere, once));
          bak("the desk says it while it is open: that line comes, and no other", acildi && acikken && n == 1 && geldi.rfind("WARNING: this takes the number of " + w, 0) == 0);
        }
        { // the purchase of a name puts its own sentences together: the warning stands behind them, whole and once
          program("", "step 1/2: commitment for abcde.jj sent (fee 0,001 JJ, deposit 1,00 JJ locked); the name stays hidden until it is 3 blocks deep\n" + u + "\nERROR: node rejected the transaction: x", 0);
          if (FILE* d = _wfopen(denemeCuzdan.c_str(), L"ab")) {
            fprintf(d, "exit /b 1\r\n");
            fclose(d);
          }
          const int istek = yarimIstek;
          const bool surer = isimSuruyor;
          isimYolBasla(false);
          isimAlVe("{}", "abcde", simdikiKasa(), {});
          std::string s;
          {
            std::lock_guard<std::mutex> kl(isimKilit);
            s.swap(isimSonuc);
            isimAcik = {};
            isimBiten = {};
            isimBelirsiz = false;
          }
          isimYolBasla(false);
          isimSuruyor = surer;
          yarimIstek = istek;
          {
            std::lock_guard<std::mutex> kl(yarimKilit);
            yarimBizim.pop_back();
          }
          const std::string elde = eldeSozu(u);
          bak("the purchase of a name takes the place of a payment: said behind its result", s.rfind("HATA: ", 0) == 0 && s.size() > elde.size() + 40 && s.compare(s.size() - elde.size(), std::string::npos, elde) == 0 && s.find(elde.substr(0, elde.size() - 2)) == s.size() - elde.size());
        }
        odaKalan = kalan;
      }
      denemeYine = -1;
      SetWindowTextW(ozParola, L"");
      for (const wchar_t* u : {L".cmd", L".in", L".txt"}) DeleteFileW((yol + u).c_str());
      denemeCuzdan = once;
      {
        std::lock_guard<std::mutex> k(yineKilit);
        yineler.clear();
      }
      odaDurumYazi.clear();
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
    // the room of messages: people, and the conversation with one of them
    {
      const std::string ayse = adresYap('p'), veli = adresYap('z'), A(88, 'a'), V(88, 'b');
      bak("messages: the addresses of this trial hold", jj1Dogru(ayse) && jj1Dogru(veli) && ayse != veli);
      const long long simdi = _time64(nullptr) * 1000;
      auto kayit = [&](const char* id, const char* yon, const std::string& kisi, const std::string& jj, const char* ad, long long once, const std::string& metin, bool imza = true) {
        return "{\"id\":\"" + std::string(id) + "\",\"gecici\":\"z" + id + "\",\"yon\":\"" + yon + "\",\"kisi\":\"" + kisi + "\",\"kisiJj\":\"" + jj + "\",\"kisiAd\":\"" + ad + "\",\"metin\":" + jsonMetin(metin) +
               ",\"zaman\":" + std::to_string(simdi - once) + ",\"imzaTamam\":" + (imza ? "true" : "false") + ",\"imzaTuru\":\"hesap\"}";
      };
      auto okuma = [](std::initializer_list<std::string> l, const char* ek = ",\"son\":true") {
        std::string s = "{\"mesajlar\":[";
        for (const std::string& x : l) s += (s.back() == '[' ? "" : ",") + x;
        return s + "]" + ek + "}\r\n";
      };
      auto oku = [](const std::string& c, MesajOkuma& o) {
        std::string kod;
        o = MesajOkuma();
        const bool iyi = mesajOku(c, o, kod);
        return iyi ? std::string("ok") : kod;
      };
      const std::string k1 = kayit("1", "gelen", A, ayse, "ayse.jj", 5000, "selam"), k2 = kayit("2", "giden", A, ayse, "", 4000, "merhaba\nnasilsin"), k3 = kayit("3", "gelen", V, veli, "ayse.jj", 9000, "ben veli"),
                        k4 = kayit("4", "gelen", A, ayse, "ayse.jj", 1000, "ben ayse", false);
      MesajOkuma o;
      bak("messages: a reading in two lines", oku(okuma({k1, k2}, ",\"enCok\":4000,\"kutu\":\"yeni\"") + okuma({k3}, ",\"son\":true,\"gosterilmeyen\":[\"q\"],\"gidenEksik\":true,\"dahaVar\":true"), o) == "ok" && o.l.size() == 3 && o.enCok == 4000 && o.kutu == "yeni" &&
                                                         o.atlanan.size() == 1 && o.gidenEksik && o.dahaVar && o.l[1].giden && !o.l[0].giden);
      for (const std::string& c : {okuma({k1}, ""), std::string(), std::string("no messages\r\n"), okuma({k1}) + okuma({k2}), okuma({k1}, ",\"son\":true").substr(0, 200), okuma({kayit("5", "kimden", A, ayse, "", 1, "x")}), okuma({kayit("5", "gelen", "ab", ayse, "", 1, "x")}),
                                   okuma({kayit("5", "gelen", A, ayse.substr(0, 61) + "q", "", 1, "x")}), okuma({"1"}), std::string("{\"son\":true}")})
        bak("messages: what is no whole reading is none", oku(c, o).empty());
      bak("messages: refused with a word", oku("{\"hata\":\"parola\"}\r\n", o) == "parola");
      oku(okuma({k1, k1, k2}), o);
      bak("messages: the same one twice is one", o.l.size() == 2);
      {
        oku(okuma({kayit("9", "gelen", V, veli, "", -86400000 * 3, "yarindan"), k1, k3, k4, k2, kayit("0", "gelen", A, ayse, "", 5000, "ayni an"), kayit("8", "gelen", V, veli, "", 2000, "imzasiz", false)}), o);
        const std::vector<MesajKisi> k = mesajKisileri(o.l, simdi);
        auto id = [&](const MesajKisi& x) {
          std::string s;
          for (size_t i : x.l) s += o.l[i].id;
          return s;
        };
        bak("messages: people by their address, not by a name; the newest first, and a time that is still to come is now", k.size() == 3 && k[0].kisi == V && k[1].kisi == A);
        bak("messages: in the order of time, and of the id where two are equal", id(k[1]) == "012" && id(k[0]) == "39");
        bak("messages: a signature that does not hold stands in no conversation and moves nobody", k[2].kisi.empty() && k[2].jj.empty() && id(k[2]) == "84");
        oku(okuma({kayit("7", "gelen", A, ayse, "", -86400000 * 3, "uc gun sonra"), kayit("8", "gelen", A, ayse, "", -86400000 * 2, "iki gun sonra")}), o);
        const std::vector<MesajKisi> gelecek = mesajKisileri(o.l, simdi);
        bak("messages: times that are still to come are all the same", gelecek.size() == 1 && o.l[gelecek[0].l[0]].id == "7");
      }
      // in the room
      std::map<uint64_t, long long> okunanlar;
      {
        std::lock_guard<std::mutex> kl(kutuKilit);
        okunanlar.swap(kutuOkunan[0]);
      }
      KasaYeri yer = simdikiKasa();
      yer.hesap = 0;
      const std::string hepsi = okuma({k1, k2, k3, k4}, ",\"son\":true,\"enCok\":20,\"gosterilmeyen\":[\"q\"],\"kutu\":\"yok\"");
      odaDurumYazi.clear();
      odaListeKur("msg-read", hepsi, yer);
      bak("messages: one row for each of them", odaSatirlar.size() == 3 && odaSatirlar[0].ad == L"ayse.jj" && odaSatirlar[1].ad == L"ayse.jj" && odaSatirlar[0].adres != odaSatirlar[1].adres && odaSatirlar[2].uyari && odaSatirlar[2].adres.empty());
      bak("messages: how many are not read, and the last text of each", odaSatirlar[0].yeni == 1 && odaSatirlar[1].yeni == 1 && odaSatirlar[2].yeni == 1 && odaSatirlar[0].giden && odaSatirlar[0].metin == L"merhaba\nnasilsin" && !odaSatirlar[1].giden && odaSatirlar[1].metin == L"ben veli");
      bak("messages: what can never be opened counts as read at once, and nothing else does", kutuOkunduMu("q") && !kutuOkunduMu("z1") && !kutuOkunduMu("z3") && kutuBilinen[0].count(kutuIz("z1")));
      bak("messages: nobody can write to us yet: said", mesajUyari() == kutuSozu("yok") && !mesajUyari().empty() && odaDurumYazi.empty());
      SetWindowTextW(ozAlan[0], genis(kendi).c_str());
      SetWindowTextW(ozAlan[1], L"yarim kalmis");
      odaSekmeSec(1);
      odaSatirAc(0);
      bak("messages: opened, that conversation is read and the others are not", konusmaAcik() && kutuOkunduMu("z1") && !kutuOkunduMu("z3") && !kutuOkunduMu("z4") && konusma.size() == 2);
      bak("messages: a text that stands there is not given to somebody else", alanOku(ozAlan[0]) == ayse && alanOku(ozAlan[1]).empty() && odaSekme == 0);
      {
        const RECT a = balonYeri(konusma[0]), b = balonYeri(konusma[1]);
        bak("messages: what came on the left, what went on the right, one below the other", a.left == odaCiktiYeri.left && b.right == odaCiktiYeri.right && a.right < b.right && b.left > a.left && a.bottom <= b.top && a.top >= konusmaUst && b.bottom <= konusmaAlt);
        bak("messages: the text under the mouse", konusmaBul({a.left + 3, a.top + 3}) == konusma[0].i && konusmaBul({b.right - 3, b.top + 3}) == konusma[1].i && konusmaBul({a.left + 3, konusmaAlt + 2}) == -1);
      }
      bak("messages: an answer can be begun", odaCevapYeri.right > odaCevapYeri.left);
      odaSatirAc(-1);
      bak("messages: back in the list it is not counted any more, and the text still stands", !konusmaAcik() && odaSatirlar.size() == 3 && !odaSatirlar[0].yeni && odaSatirlar[1].yeni == 1 && alanOku(ozAlan[0]) == kendi && alanOku(ozAlan[1]) == "yarim kalmis");
      SetWindowTextW(ozAlan[1], L"");
      odaSatirAc(1);
      bak("messages: with nothing written the form is the answer to that person", odaSekme == 0 && alanOku(ozAlan[0]) == veli && konusmaAcik());
      odaSatirAc(-1);
      bak("messages: and that of the list again when it is left", alanOku(ozAlan[0]) == kendi);
      odaSatirAc(2);
      bak("messages: nobody can be answered where the signature does not hold", konusmaAcik() && odaCevapYeri.right == odaCevapYeri.left && alanOku(ozAlan[0]).empty() && kutuOkunduMu("z4"));
      odaCevapYaz();
      bak("messages: nor by another way", alanOku(ozAlan[0]).empty());
      {
        const std::string biz(88, 'c');
        odaListeKur("msg-read", okuma({kayit("55", "giden", biz, veli, "", 1, "not"), kayit("56", "giden", A, ayse, "", 1, "x"), k1, k2, k3, k4}, (",\"son\":true,\"adres\":\"" + biz + "\"").c_str()), yer);
        bak("messages: one to ourselves lies in our own box and is not counted as new", kutuOkunduMu("z55") && !kutuOkunduMu("z56"));
        odaListeKur("msg-read", hepsi, yer);
      }
      // read again
      odaSatirAc(-1);
      odaSatirAc(0);
      odaListeKur("msg-read", okuma({k1, k2, kayit("6", "gelen", A, ayse, "", 100, "yeni geldi"), k3}), yer);
      bak("messages: read again: the open conversation stays open and has the new one", konusmaAcik() && mesajAcikKim() == A && konusma.size() == 3 && kutuOkunduMu("z6"));
      odaDurumYazi.clear();
      odaListeKur("msg-read", "{\"hata\":\"parola\"}\r\n", yer);
      bak("messages: a reading that fails takes nothing away, and says why", konusmaAcik() && konusma.size() == 3 && odaDurumYazi == L"HATA: " + mesajNeden("parola"));
      odaDurumYazi.clear();
      odaListeKur("msg-read", okuma({k1}, ""), yer);
      bak("messages: nor does half of one", konusma.size() == 3 && !odaDurumYazi.empty());
      {
        odaListeKur("msg-read", okuma({kayit("60", "gelen", A, ayse, "ayse", 9, "x"), kayit("61", "gelen", V, veli, "", 5, "y")}), yer);
        odaListeKur("msg-read", okuma({kayit("60", "gelen", A, ayse, "", 9, "x"), kayit("61", "gelen", V, veli, "", 5, "y"), kayit("62", "gelen", A, ayse, "", 7, "z", false)}), yer);
        bool adlar = mesajlar.l.size() == 3;
        for (const Mesaj& m : mesajlar.l) adlar &= m.id == "61" || m.ad == (m.id == "60" ? L"ayse" : L"");
        bak("messages: a name that is known stays when the node does not say it, for whoever signed", adlar);
        odaListeKur("msg-read", okuma({k1, k2, kayit("6", "gelen", A, ayse, "", 100, "yeni geldi"), k3}), yer);
        odaSatirAc(0);
        odaDurumYazi.clear();
      }
      // what was sent just now
      sonGiden = {A, "77", simdi, true};
      mesajEkle(ayse, "simdi gitti", yer);
      bak("messages: what has gone stands there at once", konusma.size() == 4 && mesajlar.l[konusma.back().i].giden && mesajlar.l[konusma.back().i].metin == L"simdi gitti");
      mesajEkle(ayse, "simdi gitti", yer);
      bak("messages: said twice it still stands there once", konusma.size() == 4);
      odaListeKur("msg-read", okuma({k1, k2, kayit("77", "giden", A, ayse, "", 0, "simdi gitti")}), yer);
      bak("messages: and once, also when its copy is read", konusma.size() == 3);
      sonGiden = {V, "", simdi, false};
      odaSatirAc(-1);
      SetWindowTextW(ozAlan[0], genis(veli).c_str());
      SetWindowTextW(ozAlan[1], L"");
      odaDurumYazi = L"calisiyor";
      mesajEkle(veli, "kopyasiz", yer);
      bak("messages: to somebody new: his conversation is open, with an empty form", odaSatirlar.size() == 2 && mesajAcikKim() == V && mesajlar.l.back().kopyasiz && alanOku(ozAlan[0]) == veli && alanOku(ozAlan[1]).empty() && odaDurumYazi.empty());
      odaSatirAc(-1);
      bak("messages: and that of the list is free, with nothing below it", alanOku(ozAlan[0]).empty() && odaDurumYazi.empty() && !formYazili(-1));
      bak("messages: without a copy, and not known whether there is one: two things", [&] {
        const bool belli = mesajlar.l.back().kopyasiz;
        const MesajOkuma eski = mesajlar;
        sonGiden = {V, "99", simdi, false, false};
        mesajEkle(veli, "belirsiz", yer);
        const bool belirsiz = mesajlar.l.back().id == "99" && !mesajlar.l.back().kopyasiz;
        mesajlar = eski;
        mesajSatirlari();
        mesajYenidenAc(genis(ayse));
        return belli && belirsiz;
      }());
      KasaYeri baska = yer;
      baska.hesap = 1;
      sonGiden = {V, "88", simdi, true};
      mesajEkle(veli, "baska hesaptan", baska);
      bak("messages: not among those of another account", mesajlar.l.size() == 4);
      odaListeKur("msg-read", okuma({kayit("70", "gelen", A, ayse, "", 9, "x"), kayit("71", "gelen", V, veli, "", 5, "y")}), baska);
      bak("messages: a reading that ends when another account stands in the box shows nothing", mesajlar.l.size() == 4 && mesajYeri == yer);
      SetWindowTextW(ozHesap, L"1");
      odaListeKur("msg-read", okuma({kayit("70", "gelen", A, ayse, "", 9, "x"), kayit("71", "gelen", V, veli, "", 5, "y")}), baska);
      bak("messages: another account: no numbers, the counter does not know it", !konusmaAcik() && odaSatirlar.size() == 2 && !odaSatirlar[0].yeni && !odaSatirlar[1].yeni && !kutuOkunduMu("z70"));
      SetWindowTextW(ozHesap, L"0");
      // a text belongs to the conversation it was written in
      {
        const std::string uc = okuma({k1, k3, k4}), ters = okuma({k1, kayit("6", "gelen", V, veli, "", 1, "simdi geldi"), k3, k4});
        const std::wstring A1 = genis(ayse), V1 = genis(veli);
        auto yaz = [](const wchar_t* y) { // as with the keys
          for (; *y; y++) SendMessageW(ozAlan[1], WM_CHAR, *y, 0);
        };
        auto form = [](const std::string& kim, const char* metin) { return alanOku(ozAlan[0]) == kim && alanOku(ozAlan[1]) == metin; };
        auto kilit = [](int i) { return (GetWindowLongW(ozAlan[i], GWL_STYLE) & ES_READONLY) != 0; };
        auto satir = [](const std::string& kim) {
          for (int i = 0; i < (int)odaSatirlar.size(); i++)
            if (odaSatirlar[i].adres == genis(kim)) return i;
          return -1;
        };
        for (HWND h : {ozAlan[0], ozAlan[1], ozParola}) SetWindowTextW(h, L"");
        odaSekmeSec(1);
        odaListeKur("msg-read", uc, yer);
        bak("messages: beside the list the recipient can be typed", !kilit(0) && !kilit(1));
        odaSatirAc(0);
        bak("messages: an address that only the conversation has put there is nothing written", form(ayse, "") && !odaYazili() && !odadaBekler(1) && yaziHepsi().empty());
        bak("messages: beside a conversation it is shown and cannot be typed", kilit(0) && !kilit(1) && !alanYazilir(0));
        yaz(L"ayse'ye");
        bak("messages: with a text beside it something is written", odaYazili() && odadaBekler(1));
        odaDurum(L"sonuc A");
        odaSatirAc(1);
        bak("messages: the next one has a form of its own, with nothing in it and nothing below it", form(veli, "") && odaDurumYazi.empty() && odaYazili() && odadaBekler(1));
        SendMessageW(ozAlan[1], EM_UNDO, 0, 0);
        bak("messages: undo brings nothing of another one", form(veli, ""));
        yaz(L"veli'ye");
        const std::wstring hepsi1 = yaziHepsi();
        bak("messages: both of them are asked about when the program closes", hepsi1.find(L"ayse'ye") != std::wstring::npos && hepsi1.find(L"veli'ye") != std::wstring::npos);
        odaSatirAc(-1);
        bak("messages: in the list each has a mark and what was written, and the form is that of the list", form("", "") && odaDurumYazi.empty() && odaSatirlar.size() == 3 && odaSatirlar[satir(ayse)].taslak && odaSatirlar[satir(ayse)].metin == L"ayse'ye" && odaSatirlar[satir(veli)].taslak &&
                                                                                                                       odaSatirlar[satir(veli)].metin == L"veli'ye" && !odaSatirlar[2].taslak);
        odaSatirAc(satir(ayse));
        bak("messages: back again: the text is there, and what became of the last one", form(ayse, "ayse'ye") && odaDurumYazi == L"sonuc A");
        SendMessageW(ozAlan[1], EM_SETSEL, 0, -1);
        SendMessageW(ozAlan[1], WM_CLEAR, 0, 0);
        const bool bos1 = form(ayse, "");
        SendMessageW(ozAlan[1], EM_UNDO, 0, 0);
        const bool geri = form(ayse, "ayse'ye");
        SendMessageW(ozAlan[1], EM_SETSEL, 0, -1);
        SendMessageW(ozAlan[1], EM_REPLACESEL, TRUE, (LPARAM)L"ayse'ye");
        bak("messages: taken out, brought back, written over: for the same person", bos1 && geri && form(ayse, "ayse'ye") && mesajAcikKim() == A);
        odaListeKur("msg-read", ters, yer);
        bak("messages: a reading that brings the other one to the top: the same conversation, the same text", satir(veli) == 0 && mesajAcikKim() == A && form(ayse, "ayse'ye"));
        odaListeKur("msg-read", "{\"hata\":\"parola\"}\r\n", yer);
        bak("messages: and one that fails", mesajAcikKim() == A && form(ayse, "ayse'ye"));
        odaListeKur("msg-read", okuma({k4}), yer);
        bak("messages: one in which nobody of them stands: their rows stay, and the text", konusmaAcik() && form(ayse, "ayse'ye") && konusma.empty() && satir(veli) >= 0 && odaSatirlar.size() == 3 && odaSatirlar[satir(ayse)].ad == L"ayse.jj");
        odaYenile();
        odaListeKur("msg-read", uc, baska);
        bak("messages: one of another account too, and it shows nothing", mesajYeri == yer && konusmaAcik() && form(ayse, "ayse'ye"));
        odaListeKur("msg-read", uc, yer);
        // what is not known of a text stays with that text
        isVer(1, "msg-send", 0, {A1, L"ayse'ye", L""});
        isBit(1, "msg-send", 1, L"HATA: a", true);
        odaDurumYazi.clear();
        odaSatirAc(satir(veli));
        const bool susar = odaDurumYazi.empty() && isSozu(1, 0).empty();
        yaz(L"!");
        isVer(1, "msg-send", 0, {V1, L"veli'ye!", L""}); // this one goes, meanwhile
        isBit(1, "msg-send", 0, L"");
        gidenSil({"msg-send", veli, "veli'ye!"});
        const bool gitti = form(veli, "");
        yaz(L"veli'ye!");
        odaSatirAc(satir(ayse));
        bak("messages: whether it went is said beside that text only, and stays true whatever is written to others", susar && gitti && odaDurumYazi == L"HATA: a" && isSozu(1, 0) == L"HATA: a");
        yaz(L"!");
        bak("messages: and goes with the text", isSozu(1, 0).empty() && alanOku(ozAlan[1]).size() == 8);
        odaDurumYazi.clear();
        // the form of the list
        odaSatirAc(-1);
        SetWindowTextW(ozAlan[0], L"mehmet");
        yaz(L"m");
        kimeBag.yazilan = "mehmet";
        kimeBag.adres = veli;
        kimeBag.yer = yer;
        kimeBag.soz = L"mehmet kim";
        odaDurum(kimeBag.soz);
        odaSatirAc(satir(veli));
        const bool gizli = odaDurumYazi.empty() && !kimeBagTutar("mehmet", yer);
        odaListeKur("msg-read", ters, yer);
        odaSatirAc(satir(ayse));
        odaSatirAc(-1);
        bak("messages: that of the list keeps its recipient, its text and the question about the address", gizli && form("mehmet", "m") && kimeBagTutar("mehmet", yer));
        SendMessageW(ozAlan[1], WM_CHAR, 8, 0);
        odaListeKur("msg-read", uc, yer);
        bak("messages: a recipient without a text stays as well", form("mehmet", ""));
        kimeBag = KimeBag{};
        odaDurumYazi.clear();
        // those whose signature does not hold
        odaSatirAc(2);
        yaz(L"x");
        bak("messages: beside a conversation the recipient is shown, not asked for", !wcscmp(odaAlanEtiketi(0), D(L"Kime")));
        bak("messages: where nobody signed nothing can be written, and that is said in place of what is missing", form("", "") && kilit(0) && kilit(1) && konusmaAcik() && odaEksikBul() == cevapYokSozu() && (odaYenile(), odaNotu() == cevapYokSozu()));
        // another room, and back
        odaSatirAc(satir(ayse));
        taslakAl();
        DestroyWindow(ozPencere);
        const bool bekler = odadaBekler(1) && !ozPencere;
        ac(2);
        bak("messages: the room of the mails has nothing of it", odaSatirlar.empty() && alanOku(ozAlan[0]).empty() && !odaYazili() && !konusmaAdresi() && odadaBekler(1));
        DestroyWindow(ozPencere);
        ac(1);
        bak("messages: after another room: the same conversation, with its text and nothing that was read", bekler && konusmaAcik() && form(ayse, "ayse'ye!") && kilit(0) && mesajlar.l.empty() && odaSatirlar.size() == 2);
        odaYenile();
        odaListeKur("msg-read", uc, yer);
        bak("messages: read there: still that one", mesajAcikKim() == A && form(ayse, "ayse'ye!") && konusma.size() == 1);
        odaSatirAc(satir(veli));
        const bool v1 = form(veli, "veli'ye!");
        odaSatirAc(-1);
        bak("messages: and the others have waited too", v1 && form("mehmet", ""));
        // given to a job, and done
        odaSatirAc(satir(veli));
        isVer(1, "msg-send", 0, {V1, L"veli'ye!", L""});
        taslakAl();
        DestroyWindow(ozPencere);
        isBit(1, "msg-send", 0, L"");
        taslakVerilen(1);
        const std::wstring kalan = yaziHepsi();
        ac(1);
        bak("messages: one that has gone meanwhile does not wait; the room opens with the list", kalan.find(L"veli'ye") == std::wstring::npos && kalan.find(L"ayse'ye!") != std::wstring::npos && !konusmaAcik() && form("mehmet", "") && odaSatirlar.size() == 1 && odaSatirlar[0].taslak);
        odaListeKur("msg-read", uc, yer);
        odaSatirAc(satir(veli));
        yaz(L"q");
        isVer(1, "msg-send", 0, {V1, L"q", L""});
        odaSatirAc(satir(ayse));
        isBit(1, "msg-send", 0, L"");
        const bool ayri = !isBirak(1, "msg-send");
        odaSatirAc(-1);
        bak("messages: nor in the form of another conversation", ayri && !odaSatirlar[satir(veli)].taslak && odaSatirlar[satir(ayse)].taslak && !formlar.count({0, V1}));
        odaSatirAc(satir(veli));
        yaz(L"yolda");
        isVer(1, "msg-send", 0, {V1, L"yolda", L""});
        odaSatirAc(satir(ayse));
        taslakAl();
        DestroyWindow(ozPencere);
        const bool yolda = formlar.count({0, V1}) && formlar[{0, V1}].metin == L"yolda";
        isBit(1, "msg-send", 0, L"");
        taslakVerilen(1);
        bak("messages: nor in one that was not open when the room was left", yolda && !formlar.count({0, V1}));
        ac(1);
        odaListeKur("msg-read", uc, yer);
        // each account has its own
        const std::wstring anaBekler = yerKoy(D(L"Göndermediğin bir yazı bekliyor: {1}."), hesapSoz(0)), ikiBekler = yerKoy(D(L"Göndermediğin bir yazı bekliyor: {1}."), hesapSoz(2)), gecti = yerKoy(D(L"Bu yazı {1} ile yazılmıştı; oda o hesaba geçti."), hesapSoz(2));
        auto hesap = [](const wchar_t* n) { SetWindowTextW(ozHesap, n); }; // as if it was typed
        auto birak = [&](int secili) { // to another room, where this account is chosen, and back
          taslakAl();
          DestroyWindow(ozPencere);
          seciliHesap = secili;
          ozellikAc(1);
          MSG m;
          for (const ULONGLONG son = GetTickCount64() + 20000; !(odaHazir && odaYaziBitti) && GetTickCount64() < son; Sleep(2))
            while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) DispatchMessageW(&m);
          while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) DispatchMessageW(&m);
        };
        odaIsler[1].clear();
        odaDurumYazi.clear();
        odaSatirAc(satir(ayse));
        bak("accounts: nothing waits with another one", form(ayse, "ayse'ye!") && baskaHesapSozu().empty());
        KasaYeri iki2 = yer;
        iki2.hesap = 2;
        hesap(L"2");
        bak("accounts: another one: the text leaves the fields, and it is said with which it waits", formHesap == 2 && form("", "") && !kilit(0) && satirVar(mesajUyari(), anaBekler));
        bak("accounts: and everything that was read with the one before is gone at once", !mesajVar && mesajlar.l.empty() && !konusmaAcik() && odaSatirlar.empty() && genis(alanOku(ozCikti)) == odaBosSoz() && IsWindowVisible(ozCikti));
        {
          RECT k;
          GetWindowRect(ozCikti, &k);
          MapWindowPoints(nullptr, ozPencere, (POINT*)&k, 2);
          bak("the sentence in place of the rows stands below the warnings", k.top == odaListeUst() && k.top > odaCiktiYeri.top + oyazi(13) && k.bottom == odaCiktiYeri.bottom);
        }
        odaListeKur("msg-read", uc, iki2);
        bak("accounts: no row of its list has a text of the one before, and its form is empty", form("", "") && odaSatirlar.size() == 3 && std::none_of(odaSatirlar.begin(), odaSatirlar.end(), [](const OdaSatir& r) { return r.taslak; }));
        yaz(L"liste iki");
        odaSatirAc(satir(ayse));
        yaz(L"iki");
        hesap(L"0");
        const bool sifir = form(ayse, "ayse'ye!") && satirVar(mesajUyari(), ikiBekler) && !satirVar(mesajUyari(), anaBekler);
        odaSatirAc(-1);
        bak("accounts: the first one again: its texts are there, in the form and in the rows", sifir && form("mehmet", "") && odaSatirlar[satir(ayse)].metin == L"ayse'ye!");
        hesap(L"2");
        bak("accounts: and those of the other one", form("", "liste iki") && odaSatirlar[satir(ayse)].taslak && odaSatirlar[satir(ayse)].metin == L"iki");
        SetWindowTextW(ozAlan[1], L"");
        // the same words to the same person, once from each
        odaSatirAc(satir(ayse));
        SetWindowTextW(ozAlan[1], L"ayse'ye!");
        isVer(1, "msg-send", 0, {A1, L"ayse'ye!", L""});
        isBit(1, "msg-send", 0, L"");
        odaSatirAc(-1);
        const bool gitti2 = satir(ayse) < 0;
        hesap(L"0");
        bak("accounts: what has gone from one has not gone from the other", gitti2 && odaSatirlar[satir(ayse)].taslak && odadaBekler(1));
        odaSatirAc(satir(ayse));
        isVer(1, "msg-send", 0, {A1, L"ayse'ye!", L""});
        isBit(1, "msg-send", 1, L"HATA: a", true);
        hesap(L"2");
        odaListeKur("msg-read", uc, iki2);
        odaSatirAc(satir(ayse));
        SetWindowTextW(ozAlan[1], L"ayse'ye!");
        isVer(1, "msg-send", 0, {A1, L"ayse'ye!", L""});
        const bool yalniz = isBit(1, "msg-send", 1, L"HATA: b") == L"HATA: b";
        hesap(L"0");
        bak("accounts: what is not known of one is not said of the other, and not forgotten", yalniz && isSozu(1, 0) == L"HATA: a" && satirVar(odaDurumYazi, L"HATA: a") && !satirVar(odaDurumYazi, L"HATA: b"));
        odaIsler[1].clear();
        odaDurumYazi.clear();
        { // a box that is empty, and another one that was never read
          odaSatirAc(-1);
          odaListeKur("msg-read", okuma({}, ",\"son\":true,\"kutu\":\"yok\""), yer);
          const bool orada = satirVar(mesajUyari(), mesajYokSozu()) && satirVar(mesajUyari(), kutuSozu("yok"));
          hesap(L"2");
          bak("accounts: nothing that is true of the box of one is said beside the number of another", orada && !konusmaAcik() && mesajUyari() == anaBekler && !satirVar(genis(alanOku(ozCikti)), mesajYokSozu()));
          odaListeKur("msg-read", "{\"hata\":\"parola\"}\r\n", yer);
          bak("accounts: nor that it could not be read", odaDurumYazi.empty() && mesajUyari() == anaBekler && !konusmaAcik());
          hesap(L"0");
          odaSatirAc(satir(ayse));
        }
        // out of the room, and back
        hesap(L"2");
        SetWindowTextW(ozAlan[1], L"iki");
        birak(0);
        bak("accounts: the room goes back to that of the text that was seen when it was left, and says so", hesapNo() == 2 && form(ayse, "iki") && satirVar(odaDurumYazi, gecti));
        odaSatirAc(-1);
        const bool durur = satirVar(odaDurumYazi, gecti);
        odaSatirAc(satir(ayse));
        bak("accounts: that is still said beside another form, and once", durur && odaDurumYazi == gecti && form(ayse, "iki"));
        hesap(L"0");
        const bool kalkti = !satirVar(odaDurumYazi, gecti) && form(ayse, "ayse'ye!");
        odaSatirAc(-1);
        const bool kalkti2 = !satirVar(odaDurumYazi, gecti);
        odaSatirAc(satir(ayse));
        bak("accounts: another one is chosen: it is not true any more, beside no form", kalkti && kalkti2 && !satirVar(odaDurumYazi, gecti));
        hesap(L"2");
        odaSatirAc(-1);
        birak(0);
        bak("accounts: a text in a row of the list was seen as well", hesapNo() == 2 && !konusmaAcik() && odaSatirlar.size() == 1 && odaSatirlar[0].metin == L"iki" && satirVar(odaDurumYazi, gecti));
        odaSekmeSec(1);
        const bool sekmede = satirVar(odaDurumYazi, gecti);
        hesap(L"0");
        bak("accounts: and in the other tab it goes with another choice", sekmede && !satirVar(odaDurumYazi, gecti));
        hesap(L"2");
        odaSekmeSec(0);
        odaSatirAc(0);
        SetWindowTextW(ozAlan[1], L"");
        odaSatirAc(-1);
        birak(0);
        bak("accounts: nothing of it was seen: the room stays with the chosen one, with its texts, and says nothing of another one", hesapNo() == 0 && formHesap == 0 && form("mehmet", "") && odaSatirlar.size() == 1 && odaSatirlar[0].metin == L"ayse'ye!" && !satirVar(odaDurumYazi, gecti) && baskaHesapSozu().empty());
        birak(3);
        bak("accounts: a chosen one is left alone only if nothing was seen", hesapNo() == 0);
        hesap(L"3");
        birak(3);
        const bool uc3 = hesapNo() == 3 && form("", "") && odaSatirlar.empty() && satirVar(mesajUyari(), anaBekler);
        hesap(L"0");
        bak("accounts: one without any text: the list is empty, and where a text waits is said", uc3 && odaSatirlar.size() == 1);
        odaDurumYazi.clear();
        odaListeKur("msg-read", uc, yer);
        // below the button: what belongs to the form goes with it, what belongs to the room stays as long as it is true
        {
          const std::wstring haber3 = isHaberYazi(3);
          odaSatirAc(satir(ayse));
          odaDurum(L"HATA: dugum sustu");
          odaSusSon = odaDurumYazi;
          odaSustu = true;
          odaSatirAc(-1);
          const bool orada = odaDurumYazi == odaSusSon;
          odaSaat(); // another sentence would be right by now: the same way as when the node answers
          const bool gitti = odaDurumYazi.empty() && !odaSustu;
          odaSatirAc(satir(ayse));
          bak("below the button: a silent node is said beside every form, and beside none when it answers", orada && gitti && odaDurumYazi.empty());
          odaKalan.assign(1, {3, L"site"});
          odaKalanSatiri(3);
          odaSatirAc(-1);
          const bool var = odaDurumYazi == haber3;
          odaKalan.clear();
          odaSatirAc(satir(ayse));
          bak("below the button: news in another room is said as long as it waits there", var && odaDurumYazi.empty());
          odaDurum(L"sonuc A");
          odaKalanSatiri(3);
          odaSatirAc(-1);
          const bool bos = odaDurumYazi.empty();
          odaSatirAc(satir(ayse));
          bak("below the button: the result of the press comes back, and without that news", bos && odaDurumYazi == L"sonuc A");
          odaSonucYaz(L"sonuc A");
          odaKalan.assign(1, {1, L"site cikti", false, true});
          odaKalanGoster();
          const bool ikisi = odaDurumYazi == L"site cikti\nsonuc A";
          odaSatirAc(-1);
          const bool kalir = odaDurumYazi == L"site cikti";
          odaSatirAc(satir(ayse));
          bak("below the button: what became of work elsewhere stays in sight, the result with its form", ikisi && kalir && odaDurumYazi == L"sonuc A\nsite cikti");
          odaSatirAc(-1);
          odaSekmeSec(1); // where the room stands after a reading
          odaDurum(L"HATA: dugum sustu\nsite cikti");
          odaSusSon = L"HATA: dugum sustu";
          odaSustu = true;
          odaSatirAc(satir(veli));
          const bool baskasi = odaSekme == 0 && odaDurumYazi == L"site cikti\nHATA: dugum sustu";
          odaSustu = false;
          satirCikar(odaDurumYazi, odaSusSon);
          odaSatirAc(satir(ayse));
          bak("below the button: also with a click in the tab of the reading", baskasi && odaDurumYazi == L"sonuc A\nsite cikti");
          mesajlar.kutu = "yok";
          odaSonucYaz(D(L"Mesaj gönderildi.") + (L"\n" + kutuSozu("yok")));
          odaSatirAc(satir(veli));
          sonGiden = {V, "8c", simdi, true};
          sonGiden.kutu = "yeni";
          mesajEkle(veli, "uc", yer);
          odaBaskaSoz.clear();
          odaDurumYazi.clear();
          odaSatirAc(satir(ayse));
          bak("below the button: a sentence about the own mailbox does not come back with the result", odaDurumYazi == D(L"Mesaj gönderildi.") && mesajUyari().empty());
          odaDurum(D(L"Mesaj kopyalandı; mesajlar kapanınca panodan silinir."));
          odaSatirAc(-1);
          const bool kop = odaDurumYazi.empty();
          odaSatirAc(satir(ayse));
          bak("below the button: that something was copied is said once", kop && odaDurumYazi.empty());
          odaBaskaSoz.clear();
          odaGorulmedi = false;
          odaDurumYazi.clear();
        }
        // a notice is clicked while a text waits
        odaSatirAc(satir(ayse));
        SetWindowTextW(ozParola, L"p");
        haberAc(Haber{1, HB_MESAJ});
        const bool parolali = mesajVar && odaSekme == 0;
        SetWindowTextW(ozParola, L"");
        haberAc(Haber{1, HB_MESAJ});
        bak("a notice of a new message leads to the box, also when a text waits here, but not over a password", parolali && !mesajVar && odaSekme == 1 && !konusmaAcik() && odaSatirlar.size() == 1 && odaSatirlar[0].metin == L"ayse'ye!");
        // nothing was read, and a row stands there because of its text
        odaListeKur("msg-read", okuma({}, ",\"son\":true,\"dahaVar\":true,\"kutu\":\"bilinmiyor\""), yer);
        const std::wstring hic = D(L"Hiçbir mesaj okunamadı; gelmiş olanlar olabilir.");
        const bool ilk = mesajUyari() == hic && odaAltYazi().empty();
        {
          odaYenile();
          bak("above the list: the warnings, and the rows below them", !odaSatirYeri.empty() && odaSatirYeri[0].r.top == odaListeUst() && odaListeUst() > odaCiktiYeri.top + oyazi(13));
        }
        odaSatirAc(0);
        const bool govde = mesajUyari().empty();
        odaSatirAc(-1);
        bak("a reading of nothing: its sentence stands above the rows of texts as long as they stand in its place", ilk && govde && mesajUyari() == hic);
        odaDurumYazi.clear();
        odaListeKur("msg-read", uc, yer);
        // the own mailbox is announced with a sending
        odaListeKur("msg-read", okuma({k1, k3, k4}, ",\"son\":true,\"kutu\":\"yok\""), yer);
        const bool yok = satirVar(mesajUyari(), kutuSozu("yok"));
        odaSatirAc(satir(veli));
        sonGiden = {V, "8a", simdi, true};
        sonGiden.kutu = "bilinmiyor";
        mesajEkle(veli, "bir", yer);
        const bool halaYok = satirVar(mesajUyari(), kutuSozu("yok"));
        sonGiden = {V, "8b", simdi, true};
        sonGiden.kutu = "yeni";
        mesajEkle(veli, "iki", yer);
        bak("the own mailbox: said as the last sending found it", yok && halaYok && mesajUyari().empty());
        odaDurumYazi.clear();
        odaListeKur("msg-read", uc, yer);
        // something new is there
        odaSatirAc(satir(ayse));
        taslakAl();
        DestroyWindow(ozPencere);
        odaKutuIste = 1;
        ac(1);
        bak("messages: a notice leads to the list, not to the conversation that was open", odaSekme == 1 && !konusmaAcik() && odaForm.empty() && odaSatirlar.size() == 1 && odaSatirlar[0].taslak);
        odaListeKur("msg-read", uc, yer);
        odaSatirAc(satir(ayse));
        odaKutuBasa();
        bak("messages: something new is there: the list of before goes, what was written stays", !mesajVar && mesajlar.l.empty() && odaSekme == 1 && !konusmaAcik() && odaSatirlar.size() == 1 && odaSatirlar[0].taslak && odaYazili() && odaForm.empty() && form("mehmet", ""));
        odaListeKur("msg-read", uc, yer);
        odaSatirAc(satir(ayse));
        SendMessageW(ozAlan[1], EM_SETSEL, 0, -1);
        SendMessageW(ozAlan[1], WM_CLEAR, 0, 0);
        SetWindowTextW(ozHesap, L"1");
        const bool kapandi = !konusmaAcik() && form("", "");
        odaListeKur("msg-read", uc, baska);
        const bool okundu = odaSatirlar.size() == 3 && !konusmaAcik() && form("", "");
        SetWindowTextW(ozHesap, L"0");
        bak("messages: another account closes a conversation in which nothing was written, and its address goes", kapandi && okundu && !konusmaAcik() && form("mehmet", ""));
        odaListeKur("msg-read", uc, yer);
        odaSatirAc(satir(ayse));
        yaz(L"gizli");
        odaSatirAc(satir(veli));
        yaz(L"gitti");
        isVer(1, "msg-send", 0, {V1, L"gitti", L""});
        isBit(1, "msg-send", 0, L"");
        DestroyWindow(ozPencere);
        const bool silindi = formlar.empty() && odaIsler[1].empty();
        ac(1);
        bak("messages: the room is closed: no text is kept", silindi && !odadaBekler(1) && yaziHepsi().empty() && formlar.empty() && odaForm.empty() && form("", "") && odaSatirlar.empty());
        odaListeKur("msg-read", uc, yer);
        odaKutuBasa();
        bak("messages: something new is there and nothing was written: the box is empty", odaSatirlar.empty() && !odaYazili() && (GetWindowLongW(ozCikti, GWL_STYLE) & WS_VISIBLE));
      }
      // what was read, and what was not
      {
        const std::wstring eksik = D(L"Gönderdiklerinin bir kısmı ya da tamamı okunamadı."), dahasi = D(L"Her şey okunamadı; daha fazla mesaj olabilir.");
        auto kutuda = [] { return genis(alanOku(ozCikti)); };
        odaDurumYazi.clear();
        odaListeKur("msg-read", okuma({}), yer);
        bak("messages: none in a whole reading", kutuda() == D(L"Son 7 günde mesaj yok.") && mesajUyari().empty() && odaDurumYazi.empty());
        for (const char* ek : {",\"son\":true,\"dahaVar\":true,\"kutu\":\"bilinmiyor\"", ",\"son\":true,\"gidenEksik\":true"}) {
          odaDurumYazi.clear();
          odaListeKur("msg-read", okuma({}, ek), yer);
          bak("messages: none in one with a gap: there may be some, unless the gap is among what was sent", kutuda() == (strstr(ek, "gidenEksik") ? D(L"Son 7 günde gelen mesaj yok.") : D(L"Hiçbir mesaj okunamadı; gelmiş olanlar olabilir.")) && mesajUyari() == (strstr(ek, "gidenEksik") ? eksik : std::wstring()));
        }
        odaDurumYazi.clear();
        odaListeKur("msg-read", okuma({k1, k2}, ",\"son\":true,\"dahaVar\":true,\"kutu\":\"bilinmiyor\""), yer);
        bak("messages: some, and there may be more; the own mailbox is not known: nothing is said of it", mesajUyari() == dahasi && odaDurumYazi.empty());
        odaSatirAc(0);
        odaYenile();
        const int ust = konusmaUst;
        bak("messages: it stands above the conversation, and no click takes it away", konusmaBasi() == std::wstring(D(L"Son 7 gün; hepsi okunamadı, daha fazlası olabilir")) && mesajUyari() == dahasi && !*konusmaSonu());
        odaDurumYazi.clear();
        odaListeKur("msg-read", okuma({k1, k2}, ",\"son\":true,\"gidenEksik\":true,\"kutu\":\"eski\""), yer);
        odaYenile();
        bak("messages: of what was sent something is missing: said, and in the heading of the conversation as long as it is open", odaDurumYazi.empty() && mesajUyari() == eksik + L"\n" + kutuSozu("eski") && konusmaUst > ust + oyazi(13) && konusmaBasi() == std::wstring(D(L"Son 7 günün mesajları")));
        // a mark of what was read is one of what stands here
        const HWND a0 = ana;
        ana = CreateWindowExW(0, L"STATIC", L"", 0, 0, 0, 0, 0, HWND_MESSAGE, nullptr, ornek, nullptr);
        auto gider = [&] { // the notice is told to go
          MSG o{};
          bool v = false;
          while (ana && PeekMessageW(&o, ana, WM_APP + 12, WM_APP + 12, PM_REMOVE)) v |= o.lParam == 1;
          return v;
        };
        std::map<uint64_t, long long> kv;
        auto say = [&](std::initializer_list<const char*> l) {
          std::lock_guard<std::mutex> kl(kutuKilit);
          kutuVar[0].clear();
          for (const char* z : l) kutuVar[0][kutuIz(z)] = simdi / 86400000;
          kutuOkunan[0].clear();
        };
        {
          std::lock_guard<std::mutex> kl(kutuKilit);
          kv.swap(kutuVar[0]);
        }
        odaSatirAc(-1);
        say({"z1", "zyeni"});
        odaListeKur("msg-read", okuma({k1, k2}, ",\"son\":true,\"dahaVar\":true,\"gosterilmeyen\":[]"), yer);
        odaSatirAc(0);
        bak("messages: one that the reading does not name stays unread, and its notice stays", kutuOkunduMu("z1") && !kutuOkunduMu("zyeni") && yeniKutu[0] == 1 && !gider());
        odaSatirAc(-1);
        say({"z1", "z3"});
        odaListeKur("msg-read", okuma({k1, k3}), yer);
        bak("messages: all of them stand here: the notice goes, and none is read yet", gider() && yeniKutu[0] == 2);
        kutuZarf({}, true);
        bak("messages: of nothing nothing follows", !gider());
        odaListeKur("msg-read", okuma({k1, k3}, ",\"son\":true,\"gosterilmeyen\":[\"z1\"]"), yer);
        bak("messages: a key that is not to be shown and has the mark of one that is: it is not read", !kutuOkunduMu("z1"));
        if (ana) DestroyWindow(ana);
        ana = a0;
        {
          std::lock_guard<std::mutex> kl(kutuKilit);
          kv.swap(kutuVar[0]);
          kutuSay();
        }
        // how many, and ids that differ only at their end
        const std::string uzunId(63, 'e');
        odaListeKur("msg-read", okuma({kayit((uzunId + "1").c_str(), "gelen", A, ayse, "", 9, "x"), kayit((uzunId + "2").c_str(), "gelen", A, ayse, "", 8, "Sen: y"), kayit("n", "gelen", "", "", "", 0, "z", false)}), yer);
        bak("messages: two that are not read, of one person; and one that names nobody", odaSatirlar.size() == 2 && odaSatirlar[0].yeni == 2 && odaSatirlar[0].sag.rfind(L"2 ", 0) == 0 && odaSatirlar[1].uyari);
        bak("messages: a text that begins like the mark of an own one is not one", !odaSatirlar[0].giden && odaSatirlar[0].metin == L"Sen: y");
        // without a copy
        odaListeKur("msg-read", okuma({k1}), yer);
        sonGiden = {A, "", simdi + 1, false};
        mesajEkle(ayse, "kopyasiz", yer);
        sonGiden = {A, "99", simdi + 2, false, false};
        mesajEkle(ayse, "belirsiz", yer);
        odaListeKur("msg-read", okuma({k1, k2}), yer);
        const std::vector<Mesaj>& l = mesajlar.l;
        bak("messages: read again: what went without a copy still stands there, with its mark", l.size() == 4 && l[2].kopyasiz && !l[2].kopyaBelirsiz && l[2].metin == L"kopyasiz" && !l[3].kopyasiz && l[3].kopyaBelirsiz);
        odaListeKur("msg-read", okuma({k1, kayit("99", "giden", A, ayse, "", 0, "belirsiz")}), yer);
        bak("messages: and when its copy is there after all it is one like the others", l.size() == 3 && l[1].id == "99" && !l[1].kopyaBelirsiz && l[2].kopyasiz);
        // the memory of the rows
        odaSatirAc(-1);
        mesajSil();
        const std::wstring iz = L"izli!"; // a string that goes takes only its first letter with it
        odaListeKur("msg-read", okuma({kayit("5", "gelen", A, ayse, "", 9, "gizli!")}), yer);
        auto durur = [&] {
          const std::string_view hepsi((const char*)odaSatirlar.data(), odaSatirlar.capacity() * sizeof(OdaSatir));
          return hepsi.find(std::string_view((const char*)iz.data(), iz.size() * sizeof(wchar_t))) != std::string_view::npos;
        };
        const bool once = durur();
        odaListeSil();
        bak("messages: a short text does not stay behind in the memory of the list", once && odaSatirlar.capacity() && !durur());
        { // a click copies a message. On a window station of its own: it has a clipboard of its own, and that of whoever uses this computer is not touched
          std::string nerede = "it was not tried";
          bool gorur = false, konur = false, ayni = true, isaret = false, kalir = false, gider = false, baskasi = false, elle = false, yarida = false, alandan = false, kullanici = false;
          std::thread([&] {
            const HWINSTA eski = GetProcessWindowStation(), yeni_ = CreateWindowStationW(nullptr, 0, WINSTA_ALL_ACCESS, nullptr);
            if (!yeni_ || !SetProcessWindowStation(yeni_)) return;
            const HDESK masa = CreateDesktopW(L"jj-trial", nullptr, nullptr, 0, GENERIC_ALL, nullptr);
            std::wstring ad = masa && SetThreadDesktop(masa) ? masaAdi() : L"";
            if (ad.find(L"\\jj-trial") != std::wstring::npos && _wcsnicmp(ad.c_str(), L"WinSta0", 7)) { // else nothing is copied here: it would be the clipboard of the user
              auto duran = [](const wchar_t* ad = nullptr) { // what stands there: the text, or what a mark holds
                std::wstring o;
                if (!OpenClipboard(nullptr)) return std::wstring(L"?");
                if (const HANDLE b = GetClipboardData(ad ? RegisterClipboardFormatW(ad) : CF_UNICODETEXT)) {
                  const wchar_t* p = (const wchar_t*)GlobalLock(b);
                  if (ad) o = std::to_wstring(*(const DWORD*)p);
                  else o = p;
                  GlobalUnlock(b);
                }
                CloseClipboard();
                return o;
              };
              const wchar_t* const marklar[] = {L"ExcludeClipboardContentFromMonitorProcessing", L"CanIncludeInClipboardHistory", L"CanUploadToCloudClipboard"};
              Iz izi;
              {
                const Silinen<std::wstring> y = izYazi(izi, 40);
                gorur = !izBul(izi).empty();
                izDerin([&] { konur = panoyaKoy(y, true); });
              }
              nerede = izBul(izi); // it stands on the clipboard now
              isaret = true;
              for (const wchar_t* m : marklar) isaret &= duran(m) == L"0";
              const bool v = mesajVar, tv = mesajTamVar;
              mesajTamVar = false;
              mesajVar = true;
              panoyaKoy(L"a message", true);
              panoSaat();
              kalir = duran() == L"a message"; // it still stands in the room
              mesajVar = false;
              { // somebody else has the clipboard, as while the computer is locked: later, then
                std::promise<bool> tutuyor;
                std::promise<void> yeter;
                std::thread tutan([&] {
                  const HWND h = SetThreadDesktop(masa) ? CreateWindowExW(0, L"STATIC", L"", 0, 0, 0, 0, 0, HWND_MESSAGE, nullptr, nullptr, nullptr) : nullptr;
                  const bool o = h && OpenClipboard(h);
                  tutuyor.set_value(o);
                  yeter.get_future().wait();
                  if (o) CloseClipboard();
                  if (h) DestroyWindow(h);
                });
                gider = tutuyor.get_future().get();
                panoSaat();
                gider &= panoDurur;
                yeter.set_value();
                tutan.join();
              }
              gider &= duran() == L"a message";
              panoSaat();
              gider &= duran().empty() && !panoDurur;
              panoyaKoy(L"a message", true);
              panoyaKoy(L"an address"); // without our mark, as from another program
              for (const wchar_t* m : marklar) isaret &= duran(m).empty();
              panoDurur = true;
              panoSaat();
              baskasi = duran() == L"an address" && !panoDurur;
              denemePano = true;
              yarida = !panoyaKoy(L"a message", true) && duran() == L"a message";
              denemePano = false;
              panoSaat();
              yarida &= duran().empty() && !panoDurur;
              if (const HWND alan = CreateWindowExW(0, L"EDIT", L"own copy", WS_POPUP, 0, 0, 100, 20, nullptr, nullptr, nullptr, nullptr)) { // of this thread, which waits for the other process
                SendMessageW(alan, EM_SETSEL, 0, -1);
                SendMessageW(alan, WM_COPY, 0, 0);
                alandan = duran() == L"own copy" && GetClipboardOwner() == alan;
                alandan &= panoyaKoy(L"an address") && duran() == L"an address";
                DestroyWindow(alan);
              }
              mesajVar = v, mesajTamVar = tv;
              std::wstring satir = L"cmd.exe /c echo by hand, and long enough to be taken|"; // a pipe, but from another program
              for (const std::wstring& p : resimKomutu()) satir += L" \"" + p + L"\"";
              satir += std::wstring(L" ") + panoSozu();
              STARTUPINFOW si{};
              si.cb = sizeof si;
              si.lpDesktop = &ad[0];
              PROCESS_INFORMATION pi{};
              if (CreateProcessW((sistemKlasoru() + L"\\cmd.exe").c_str(), &satir[0], nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) {
                DWORD kod = 0;
                if (WaitForSingleObject(pi.hProcess, 20000) == WAIT_OBJECT_0) GetExitCodeProcess(pi.hProcess, &kod);
                CloseHandle(pi.hThread);
                CloseHandle(pi.hProcess);
                elle = kod == 2 && duran() == L"an address";
              }
              for (const wchar_t* y : {L"jj1qqqq", L"a", L"\u4f60\u597d", L"\u011f\u0131\u015f \U0001F600\ntwo lines\r\nand \"three\" --setup ", L" "}) ayni &= panoyaKoy(y) && duran() == y;
            }
            SetProcessWindowStation(eski);
          }).join();
          { // here is the desktop of the user. The process gets no text at all, so there is nothing that it could write
            wchar_t ci[64];
            const DWORD n = GetEnvironmentVariableW(L"CI", ci, 64);
            SetEnvironmentVariableW(L"CI", nullptr);
            HANDLE oku = nullptr, yaz = nullptr;
            PROCESS_INFORMATION pi{};
            std::vector<std::wstring> k = resimKomutu();
            k.push_back(panoSozu());
            if (CreatePipe(&oku, &yaz, nullptr, 0)) {
              const bool acildi = surecAc(k, false, oku, nullptr, nullptr, 0, pi);
              CloseHandle(oku);
              CloseHandle(yaz);
              DWORD kod = 0;
              if (acildi) {
                if (WaitForSingleObject(pi.hProcess, 20000) == WAIT_OBJECT_0) GetExitCodeProcess(pi.hProcess, &kod);
                CloseHandle(pi.hThread);
                CloseHandle(pi.hProcess);
              }
              kullanici = kod == 4;
            }
            SetEnvironmentVariableW(L"CI", n && n < 64 ? ci : nullptr);
          }
          bak(("messages: one that was copied stands on the clipboard, and nowhere in the memory of the program" + (nerede.empty() ? "" : ": " + nerede)).c_str(), gorur && konur && nerede.empty());
          bak("what is copied arrives as it is, letter by letter", konur && ayni);
          bak("a copied message is marked for Windows: in no history of the clipboard, on no other device; an address is not", isaret);
          bak("it stays on the clipboard as long as the messages stand there", kalir);
          bak("the messages are closed: it goes, also when somebody else held the clipboard at first", gider);
          bak("but what was copied after it stays", baskasi);
          bak("one that arrived there although copying was said to have failed goes too", yarida);
          bak("a text is copied also when a field of this window copied the one before", alandan);
          bak("a trial cannot write to the clipboard of the user", kullanici);
          bak("whoever starts by hand what puts a text there: nothing happens", elle);
        }
        mesajSil();
        odaDurumYazi.clear();
      }
      // a long one
      {
        std::string s = "{\"mesajlar\":[";
        for (int i = 0; i < 300; i++) s += (i ? "," : "") + kayit(std::to_string(1000 + i).c_str(), i % 3 ? "gelen" : "giden", A, ayse, "", 1000 * (400 - i), i % 7 ? "kisa " + std::to_string(i) : std::string(1500, 'w') + "\nson satir");
        odaListeKur("msg-read", s + "],\"son\":true}\r\n", yer);
        odaSatirAc(0);
        const size_t ilkOlculen = konusma.size();
        bak("messages: only what is near the end is measured when it opens", ilkOlculen >= 2 && ilkOlculen < 60 && konusmaKalan == 300 - ilkOlculen);
        bool sira = true;
        for (size_t i = 0; i + 1 < konusma.size(); i++) sira &= konusma[i].ust + konusma[i].boy < konusma[i + 1].ust;
        const RECT son = balonYeri(konusma.back());
        bak("messages: a long conversation opens at its newest end", sira && son.bottom <= konusmaAlt && son.bottom > konusmaAlt - ow(40));
        SendMessageW(ozPencere, WM_MOUSEWHEEL, MAKEWPARAM(0, 120), 0);
        bak("messages: the wheel moves it", balonYeri(konusma.back()).top > son.top);
        bool altta = false;
        for (int i = 0; i < 40 && !altta; i++) {
          konusmaTeker(24);
          for (const Balon& b : konusma) {
            const RECT r = balonYeri(b);
            altta |= r.top < konusmaAlt - 2 && r.bottom > konusmaAlt + 2 && konusmaBul({r.left + 3, konusmaAlt + 1}) == -1 && konusmaBul({r.left + 3, konusmaAlt - 1}) == b.i;
          }
        }
        bak("messages: what is cut off below cannot be clicked", altta);
        for (int i = 0; i < 40; i++) konusmaTeker(120 * 100);
        const RECT ilk = balonYeri(konusma[0]);
        for (size_t i = 0; i + 1 < konusma.size(); i++) sira &= konusma[i].ust + konusma[i].boy < konusma[i + 1].ust && mesajlar.l[konusma[i].i].zaman < mesajlar.l[konusma[i + 1].i].zaman;
        bak("messages: going up brings all of them, each in its place", sira && konusma.size() == 300 && !konusmaKalan);
        bak("messages: up to the oldest and no further", ilk.top >= konusmaUst && ilk.top < konusmaUst + ow(80) && konusmaKay == konusmaEnCok());
        {
          const std::wstring son1 = konusmaSonu();
          mesajlar.dahaVar = true;
          const std::wstring son2 = konusmaSonu();
          mesajlar.dahaVar = false;
          mesajlar.gidenEksik = true;
          bak("messages: that this is the oldest is said after a whole reading only", son1 == D(L"En eskisi bu") && son2.empty() && !*konusmaSonu());
          mesajlar.gidenEksik = false;
        }
        for (int i = 0; i < 40; i++) konusmaTeker(-120 * 100);
        bak("messages: and back", konusmaKay == 0);
      }
      // the longest text
      odaSekmeSec(0);
      SetWindowTextW(ozAlan[1], L"yirmi harf tam burda");
      mesajEnCok = 20;
      odaEksikBak();
      const bool sigar = odaUzunYazi.empty();
      SetWindowTextW(ozAlan[1], L"yirmi harf tam burd\u015f"); // twenty letters, twenty-one bytes
      odaEksikBak();
      SetWindowTextW(ozParola, L"");
      odaEksikBak();
      bak("messages: too long is said while it is typed, also before the password is", sigar && !odaEksikYazi.empty() && odaNotu() == mesajUzun(21, 20));
      mesajEnCok = 0;
      // how a sending ended
      auto sonuc = [](const char* c, DWORD kod, bool& belirsiz) {
        std::string y;
        belirsiz = false;
        return mesajSonucu(c, kod, y, &belirsiz) ? std::to_string(kod) + (belirsiz ? "?" : "") : std::string("-");
      };
      bool b2 = false;
      bak("messages: it has gone", sonuc("{\"tamam\":true,\"alici\":\"x\",\"zaman\":5,\"kopya\":true,\"id\":\"9\"}\n", 0, b2) == "0" && sonGiden.id == "9" && sonGiden.kopya);
      {
        const std::string yok = "{\"tamam\":true,\"alici\":\"" + A + "\",\"zaman\":5,\"kopya\":false,\"id\":", bos = yok + "null}\n", var = yok + "\"9\"}\n";
        const std::wstring saklanmadi = D(L"Kopyası saklanamadı; sonra yeniden okuyamazsın."), belirsizdir = D(L"Kopyasının saklanıp saklanmadığı bilinmiyor.");
        auto soz = [&](const std::string& c, const std::string& kendisi) {
          std::string y;
          DWORD kod = 0;
          mesajSonucu(c, kod, y, nullptr, kendisi);
          return genis(y, 500);
        };
        bak("messages: no copy", soz(bos, V).find(saklanmadi) != std::wstring::npos && sonGiden.kopyaBelli);
        bak("messages: the node did not say whether it holds the copy", soz(var, V).find(belirsizdir) != std::wstring::npos && !sonGiden.kopya && !sonGiden.kopyaBelli);
        bak("messages: to the own address: nothing is missing, and nothing is said", soz(var, A) == D(L"Mesaj gönderildi.") && sonGiden.kopya);
      }
      for (const char* k : {"parola", "saat", "uzun", "eski-cuzdan", "kutu-yok", "bitti", "dugum", "kasa", "ag", "ret", "adres", "kayit"})
        for (DWORD kod : {0u, 1u}) bak("messages: refused, for certain", sonuc(("{\"tamam\":false,\"hata\":\"" + std::string(k) + "\"}\n").c_str(), kod, b2) == "1");
      for (const char* c : {"{\"tamam\":false,\"hata\":\"dolu\"}", "{\"tamam\":false,\"hata\":\"bilinmiyor\"}", "{\"tamam\":false,\"hata\":\"yeni\"}", "{\"tamam\":false}", "{}", "{\"tamam\":true}"})
        bak("messages: anything else: not known whether it went", sonuc(c, 1, b2) == "1?");
      bak("messages: a sentence is read as before", sonuc("ERROR: x\n", 1, b2) == "-");
      // messages that stay open, as the room shows them
      {
        bak("open messages: the full address behind a jj1 one", tamAdresi(kendi) == "302a300506032b6570032100" + std::string(64, '0') && tamAdresi(ayse).substr(24, 20) == "08421084210842108421" && tamAdres(tamAdresi(ayse)) && tamAdresi(kendi.substr(0, 61) + "f").empty() && tamAdresi("ayse").empty());
        HANDLE boru = nullptr;
        const std::string biter = std::to_string(simdi + 3000000);
        denemeSaatsiz = true;
        auto acik = [&](bool okur = false) {
          oturumKapat();
          if (boru) CloseHandle(boru);
          CreatePipe(&boru, &moYaz, nullptr, 2 * MO_BORU);
          moYeri = simdikiKasa();
          moNo = 0;
          moSon = GetTickCount64();
          const bool iyi = moSatir("{\"tamam\":true,\"biter\":" + biter + ",\"bosluk\":900000,\"enCok\":4000,\"kutu\":\"yeni\",\"adres\":\"" + std::string(88, 'c') + "\"}", GetTickCount64(), simdi);
          oturumDagit();
          if (!okur) moIsler.clear(); // the reading that begins by itself
          return iyi;
        };
        auto der = [&](std::string s) { // the program answers the last line
          while (!s.empty() && isspace((unsigned char)s.back())) s.pop_back();
          const bool iyi = moSatir("{\"to\":" + std::to_string(moNo) + "," + s.substr(1), GetTickCount64(), simdi);
          oturumDagit();
          return iyi;
        };
        auto gorunur = [](HWND h) { return (GetWindowLongW(h, GWL_STYLE) & WS_VISIBLE) != 0; };
        auto yazi = [] { return gorunen(genis(alanOku(ozCikti), 2000)); };
        mesajSil();
        odaListeSil();
        odaAcikSatir = -1;
        formGec(L"", L"");
        formlar.clear();
        odaDurumYazi.clear();
        SetWindowTextW(ozParola, L"");
        SetWindowTextW(ozAlan[0], genis(kendi).c_str());
        SetWindowTextW(ozAlan[1], L"taslak");
        odaSekmeSec(0);
        odaYenile();
        bak("open messages: none is open: the password is missing", odaEksikYazi == D(L"Kasa parolas\u0131") && odaParolaAcik && gorunur(ozParola) && odaKapatYeri.right == 0);
        bak("open messages: opened", acik() && moAcik(simdikiKasa()));
        bak("open messages: nothing is missing, and no field asks for the password", odaEksikYazi.empty() && !odaParolaAcik && odaAcikForm && !gorunur(ozParola) && gorunur(ozHesap));
        bak("open messages: until when, and the way to end it", odaKapatYeri.right > odaKapatYeri.left && oturumYazi().find(saatDakika(simdi + 3000000)) != std::wstring::npos);
        oturumYenile(false);
        bak("open messages: read without being asked", moIsler.size() == 1 && der(hepsi) && odaSatirlar.size() == 3 && !konusmaAcik() && mesajYeri == moYeri);
        oturumOdada();
        bak("open messages: read already: not a second time when the room is there", moIsler.empty());
        SetWindowTextW(ozAlan[1], L"taslak");
        oturumYenile(true);
        der(okuma({kayit("90", "gelen", A, ayse, "", 9000, "eski"), kayit("91", "gelen", V, veli, "", 50, "en yeni"), kayit("92", "gelen", A, ayse, "", 1, "imzasiz", false)}));
        bak("open messages: a notice leads to the newest one that was not read", mesajAcikKim() == V && kutuOkunduMu("z91") && !kutuOkunduMu("z90") && alanOku(ozAlan[1]).empty() && formlar[{0, L""}].metin == L"taslak");
        {
          odaSatirAc(-1);
          const std::string yeni = okuma({kayit("94", "gelen", A, ayse, "", 1, "yeni"), kayit("91", "gelen", V, veli, "", 50, "en yeni")});
          oturumYenile(true);
          SetWindowTextW(ozAlan[1], L"");
          for (wchar_t c : {L'a', L'b'}) SendMessageW(ozAlan[1], WM_CHAR, c, 0);
          der(yeni);
          bak("open messages: whoever has begun to write is not led away from it", !konusmaAcik() && odaForm.empty() && alanOku(ozAlan[1]) == "ab" && !kutuOkunduMu("z94"));
          SetWindowTextW(ozAlan[1], L"taslak");
          for (int i = 0; i < (int)odaSatirlar.size(); i++)
            if (odaSatirlar[i].adres == genis(veli)) {
              odaSatirAc(i);
              break;
            }
        }
        denemeArkada = true;
        const size_t vardi1 = konusma.size();
        oturumYenile(false);
        der(okuma({kayit("91", "gelen", V, veli, "", 50, "en yeni"), kayit("93", "gelen", V, veli, "", 1, "arkadayken")}));
        oturumOnde();
        const bool gorulmedi = konusma.size() == vardi1 + 1 && !kutuOkunduMu("z93");
        denemeArkada = false;
        oturumOnde();
        bak("open messages: what comes while the user is in another program is read when he is back", gorulmedi && kutuOkunduMu("z93"));
        // sending
        DWORD kod = 0;
        std::string y;
        bool belirsiz = false;
        denemeBeklerken = [&] {
          der("{\"tamam\":true,\"zaman\":" + std::to_string(simdi) + "}");
          der("{\"kopya\":true,\"id\":\"0123456789abcdef\"}");
        };
        std::string c = oturumIsi({"msg-send", kendi, "taslak"}, kod, simdikiKasa());
        bak("open messages: sent without a password, to the full address", !kod && mesajSonucu(c, kod, y, &belirsiz) && !kod && !belirsiz && sonGiden.kopya && sonGiden.id == "0123456789abcdef" && sonGiden.zaman == simdi && sonGiden.alici == tamAdresi(kendi));
        denemeBeklerken = [&] {
          der("{\"tamam\":true,\"zaman\":" + std::to_string(simdi) + "}");
          moKapat(MO_SUSTU);
          oturumDagit();
        };
        c = oturumIsi({"msg-send", kendi, "taslak"}, kod, simdikiKasa());
        bak("open messages: it has gone, and of its copy nothing is known", mesajSonucu(c, kod, y, &belirsiz) && !kod && !belirsiz && !sonGiden.kopya && !sonGiden.kopyaBelli && genis(y, 500).find(D(L"Kopyasının saklanıp saklanmadığı bilinmiyor.")) != std::wstring::npos);
        for (const bool belli : {true, false}) {
          acik();
          denemeBeklerken = [&] {
            der("{\"tamam\":true,\"zaman\":" + std::to_string(simdi) + "}");
            der(std::string("{\"kopya\":false") + (belli ? "}" : ",\"id\":\"0123456789abcdef\"}"));
          };
          c = oturumIsi({"msg-send", kendi, "taslak"}, kod, simdikiKasa());
          bak("open messages: no copy, or not known whether there is one", mesajSonucu(c, kod, y, &belirsiz) && !kod && !sonGiden.kopya && sonGiden.kopyaBelli == belli);
        }
        acik();
        denemeBeklerken = [&] { oturumKapat(); };
        c = oturumIsi({"msg-send", kendi, std::string(4001, 'x')}, kod, simdikiKasa());
        bak("open messages: a text that is too long is not given to the program, and that is said", kod == 1 && c.find("\"uzun\"") != std::string::npos && moIsler.empty() && moVar());
        c = oturumIsi({"msg-send", "ayse", "taslak"}, kod, simdikiKasa());
        bak("open messages: nor one to an address that is none", kod == 1 && c.find("\"adres\"") != std::string::npos && moIsler.empty() && moVar());
        for (const char* k : {"uzun", "dolu"}) {
          acik();
          denemeBeklerken = [&] { der("{\"hata\":\"" + std::string(k) + "\"}"); };
          belirsiz = false;
          c = oturumIsi({"msg-send", kendi, "taslak"}, kod, simdikiKasa());
          bak("open messages: refused, or not known", mesajSonucu(c, kod, y, &belirsiz) && kod == 1 && belirsiz == !strcmp(k, "dolu") && moVar());
        }
        // a recipient whose program knows no session
        acik();
        denemeBeklerken = [&] { der("{\"hata\":\"eski-cuzdan\"}"); };
        c = oturumIsi({"msg-send", kendi, "taslak"}, kod, simdikiKasa());
        bak("open messages: a recipient with an old program: the password is asked for, for that one", kod == 1 && moVar() && odaParolaAcik && gorunur(ozParola) && !oturumVar(simdikiKasa()) && odaEksikBul() == D(L"Kasa parolas\u0131"));
        SetWindowTextW(ozAlan[0], genis(ayse).c_str());
        bak("open messages: and not for another one", !odaParolaAcik && !gorunur(ozParola) && oturumVar(simdikiKasa()));
        SetWindowTextW(ozAlan[0], genis(kendi).c_str());
        bak("open messages: and again for that one", odaParolaAcik && !oturumVar(simdikiKasa()));
        acik();
        bak("open messages: the next time it is tried anew", !odaParolaAcik && oturumVar(simdikiKasa()));
        // what only the password reads
        oturumKapat();
        SetWindowTextW(ozParola, L"yar\u0131m");
        acik();
        bak("open messages: half a password does not stay in the field that goes", !GetWindowTextLengthW(ozParola));
        {
          std::string k;
          const std::string eski = kayit("70", "gelen", V, veli, "", 500000, "eski anahtarla"), yeni = kayit("71", "gelen", A, ayse, "", 10, "yeni");
          for (const bool hepsiOkundu : {true, false}) {
            mesajTamSil();
            mesajOku(okuma({eski, kayit("72", "gelen", A, ayse, "", 400, "ikisinde de")}, hepsiOkundu ? ",\"son\":true" : ",\"son\":true,\"dahaVar\":true"), mesajTam, k);
            mesajTamYeri = simdikiKasa();
            mesajTamVar = true;
            odaDurumYazi.clear();
            oturumYenile(false);
            der(okuma({kayit("72", "gelen", A, ayse, "", 400, "ikisinde de"), yeni}, ",\"son\":true,\"dahaVar\":true,\"eskiAnahtar\":true"));
            bak("open messages: what was read with the password stays in the list, each once", mesajlar.l.size() == 3 && odaSatirlar.size() == 2);
            bak("open messages: and that there is more is said only if that reading said so", (mesajUyari().find(D(L"Her şey okunamadı; daha fazla mesaj olabilir.")) == std::wstring::npos) == hepsiOkundu);
          }
          odaDurumYazi.clear();
          oturumKapat();
          bak("open messages: it goes with the others", !mesajTamVar && mesajTam.l.empty() && mesajlar.l.empty());
        }
        mesajListeKur(hepsi, simdikiKasa());
        odaDurumYazi.clear();
        moHaberler.clear();
        {
          MoHaber h;
          h.olan = MO_KAPANDI;
          h.neden = MO_ACILMADI;
          h.kod = "saat";
          moSoyle(h);
        }
        oturumDagit();
        bak("open messages: they cannot be kept open: what was read stays, and why", mesajVar && odaSatirlar.size() == 3 && odaDurumYazi == mesajNeden("saat") + L" " + D(L"Mesajlar açık tutulamıyor; her seferinde parola gerekir."));
        {
          const std::wstring soz = odaDurumYazi;
          odaSatirAc(0);
          const bool orada = satirVar(odaDurumYazi, soz);
          odaSatirAc(-1);
          bak("open messages: and that belongs to no form", orada && satirVar(odaDurumYazi, soz) && std::none_of(formlar.begin(), formlar.end(), [&](const auto& f) { return satirVar(f.second.soz, soz); }));
        }
        {
          const int sira = oturumSira;
          oturumParola = "abc";
          oturumAyrildi();
          bak("open messages: the user leaves the computer: also what stands there without them goes", !mesajVar && odaSatirlar.empty() && yazi().find(D(L"Bilgisayardan ayr\u0131ld\u0131n.")) == 0);
          bak("open messages: and the password of a reading behind the room", oturumParola.empty());
          bak("open messages: a reading that ends after that is not shown and opens nothing; a message has gone all the same", !oturumArdindan(true, sira, hepsi, 0, "abc", simdikiKasa()) && !moVar() && !mesajTamVar && oturumArdindan(false, sira, "{\"tamam\":true}", 0, "abc", simdikiKasa()) && oturumParola.empty() && !oturumArka);
          odaDurumYazi.clear();
        }
        // the form beside the conversation
        {
          acik();
          odaSekmeSec(0);
          SetWindowTextW(ozAlan[0], L"");
          SetWindowTextW(ozAlan[1], L"");
          const std::string yok = okuma({k1, k3}, ",\"son\":true,\"gidenEksik\":true");
          oturumYenile(false);
          der(yok);
          odaSatirAc(0);
          const bool bagli = konusmaAdresi();
          odaSatirAc(-1);
          SetWindowTextW(ozAlan[0], L"meh");
          oturumYenile(false);
          der(yok);
          const std::wstring e = D(L"Gönderdiklerinin bir kısmı ya da tamamı okunamadı.");
          bak("open messages: a reading that nobody asked for leaves a recipient that is being typed, and says nothing twice", bagli && !konusmaAcik() && alanOku(ozAlan[0]) == "meh" && mesajUyari() == e && odaDurumYazi.find(e) == std::wstring::npos);
          SetWindowTextW(ozAlan[0], L"");
          odaSatirAc(0);
          const bool yine = konusmaAdresi();
          oturumKapat();
          bak("open messages: they are closed: the address that only the conversation had put there goes with them", yine && !mesajVar && alanOku(ozAlan[0]).empty() && odaForm.empty() && odaSatirlar.empty());
          // each text stays with its person
          acik();
          oturumYenile(false);
          der(hepsi);
          SetWindowTextW(ozAlan[0], L"mehmet.jj");
          SetWindowTextW(ozAlan[1], L"listeninki");
          int s = -1, d = -1; // two people that can be answered
          for (int i = 0; i < (int)odaSatirlar.size(); i++)
            if (!odaSatirlar[i].adres.empty()) (s < 0 ? s : d) = i;
          odaSatirAc(d);
          const std::wstring bir = odaForm;
          SetWindowTextW(ozAlan[1], L"birincisine");
          odaSatirAc(-1);
          odaSatirAc(s);
          const std::wstring iki = odaForm;
          SetWindowTextW(ozAlan[1], L"ikincisine");
          oturumYenile(false);
          der(hepsi);
          bak("open messages: read again while two texts wait: the open one stands there", bir != iki && !bir.empty() && !iki.empty() && odaForm == iki && alanOku(ozAlan[1]) == "ikincisine" && formlar[{0, bir}].metin == L"birincisine");
          oturumKapat();
          bak("open messages: closed: nothing that was read stays, the texts that were not sent do, each with its person", !mesajVar && odaSatirlar.size() == 2 && konusmaAcik() && konusma.empty() && odaForm == iki && alanOku(ozAlan[0]) == dar(iki) && alanOku(ozAlan[1]) == "ikincisine" && satirVar(mesajUyari(), D(L"Mesajlar kapandı, burada artık görünmüyor. Yeniden okumak için kasa parolanı yaz.")) && odaDurumYazi.empty());
          SetWindowTextW(ozAlan[1], L"");
          odaSatirAc(-1);
          bak("open messages: and that of the list with its own", alanOku(ozAlan[0]) == "mehmet.jj" && alanOku(ozAlan[1]) == "listeninki" && odaSatirlar.size() == 1 && odaSatirlar[0].adres == bir && odaSatirlar[0].taslak);
          const bool kapali = satirVar(mesajUyari(), D(L"Mesajlar kapandı, burada artık görünmüyor. Yeniden okumak için kasa parolanı yaz.")) && odaDurumYazi.empty();
          SetWindowTextW(ozHesap, L"2");
          bak("open messages: that they were closed is said beside each form, and not of another account, whose box was never read", kapali && odaSatirlar.empty() && mesajBosNeden.empty() && alanOku(ozAlan[0]).empty() && alanOku(ozAlan[1]).empty() && gorunur(ozCikti) && yazi().find(D(L"Mesajlar kapandı, burada artık görünmüyor. Yeniden okumak için kasa parolanı yaz.")) == std::wstring::npos && yazi().find(odaBosSoz()) != std::wstring::npos);
          SetWindowTextW(ozHesap, L"0");
          acik();
          oturumYenile(false);
          der(hepsi);
          const bool okundu = mesajVar && mesajBosNeden.empty() && mesajUyari().find(D(L"Mesajlar kapandı, burada artık görünmüyor. Yeniden okumak için kasa parolanı yaz.")) == std::wstring::npos;
          oturumKapat();
          bak("open messages: read again: that they were closed is not said any more, until they are", okundu && satirVar(mesajUyari(), D(L"Mesajlar kapandı, burada artık görünmüyor. Yeniden okumak için kasa parolanı yaz.")));
          acik();
          oturumYenile(false);
          der(hepsi);
          bak("open messages: and is forgotten with the reading", mesajVar && mesajBosNeden.empty());
          oturumKapat();
          acik();
          oturumEskiKime = dar(bir);
          odaSatirAc(0);
          const bool sorar = odaParolaAcik;
          SetWindowTextW(ozAlan[1], L"");
          odaSatirAc(-1);
          bak("open messages: the password is asked for beside the one who needs it, and not in the list", sorar && !odaParolaAcik);
          oturumEskiKime.clear();
          formlar.clear();
          moIsler.clear();
          oturumKapat();
          mesajSatirlari();
          mesajBosGoster();
          odaDurumYazi.clear();
          SetWindowTextW(ozAlan[0], genis(kendi).c_str());
          SetWindowTextW(ozAlan[1], L"taslak");
        }
        { // a text that was sent: the whole memory is looked through
          const char* const nasil[] = {"they are closed", "the user leaves the computer", "their process is silent", "they end before the word about the copy", "another room is opened while it is on its way", "the room is closed"};
          auto bekle1 = [](int ms) {
            MSG m;
            for (int i = 0; i < ms / 10; i++, Sleep(10))
              while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) DispatchMessageW(&m);
          };
          auto cevapli1 = [](bool c) {
            std::lock_guard<std::mutex> k(agKilit);
            agCevapli = c;
          };
          for (int son = 0; son < 6; son++)
            for (const int boy : {18, 5}) {
            acik();
            oturumYenile(false);
            der(hepsi);
            odaSatirAc(0);
            SetWindowTextW(ozAlan[1], L"");
            Iz iz;
            izYaz(ozAlan[1], izYazi(iz, boy));
            const bool gorur = !izBul(iz).empty(); // it stands in the field
            odaYenile();
            denemeBeklerken = [&] {
              der("{\"tamam\":true,\"zaman\":" + std::to_string(simdi) + "}");
              if (son == 3) {
                moKapat(MO_SUSTU);
                oturumDagit();
                return;
              }
              if (son == 4) ozellikAc(0);
              der("{\"kopya\":true,\"id\":\"0123456789abcd0" + std::to_string(son) + "\"}");
            };
            cevapli1(true);
            parolaYer = simdikiKasa();
            const auto enCok0 = std::exchange(mesajEnCok, 4000); // set by a trial before
            moEnCok = 4000;
            const size_t once = odaKalan.size();
            ozCalistir(0);
            cevapli1(false);
            denemeBeklerken = nullptr;
            mesajEnCok = enCok0;
            const bool gitti = son == 4 ? odaKalan.size() == once + 1 : (son == 3 ? alanOku(ozAlan[1]) == "taslak" : !GetWindowTextLengthW(ozAlan[1])) && /* the row went, and the form of the list has its own text, which was not sent */ odaDurumYazi.find(D(L"Mesaj gönderildi.")) != std::wstring::npos;
            if (son == 3)
              bak("open messages: and it does not stand in the list as a draft", std::none_of(odaSatirlar.begin(), odaSatirlar.end(), [&](const OdaSatir& r) { return r.taslak && r.metin.size() == (size_t)boy && r.metin[1] >= 0xA000; }));
            if (son == 0) oturumKapat();
            if (son == 1) ayrilisBak(WM_WTSSESSION_CHANGE, WTS_SESSION_LOCK);
            if (son == 2) {
              moKapat(MO_SUSTU);
              oturumDagit();
            }
            if (son == 5) odaKapat();
            bekle1(son < 4 ? 300 : 3000);
            const std::string bulunan = izBul(iz);
            bak((std::string("open messages: a text that was sent is held nowhere by the program when ") + nasil[son] + ", " + std::to_string(boy) + " letters" + (izCizim(bulunan) ? "" : ": " + bulunan)).c_str(), gorur && gitti && izCizim(bulunan));
            if (son < 4) continue;
            odaKalan.clear();
            ozellikAc(1);
            for (int i = 0; i < 100 && !(odaHazir && odaYaziBitti); i++) bekle1(100);
          }
          for (int i = 0; i < 2; i++) SetWindowTextW(ozAlan[i], i ? L"taslak" : genis(kendi).c_str());
        }
        // it ends while a message is on its way
        acik();
        oturumYenile(false);
        der(hepsi);
        odaSatirAc(0);
        odaIsler[1].clear();
        isVer(1, "msg-send", 0, {genis(kendi), L"giden metin", L""});
        isBit(1, "msg-send", 0, L"");
        belirsiz = false;
        denemeBeklerken = [&] {
          moKapat(MO_AYRILDI);
          oturumDagit();
        };
        c = oturumIsi({"msg-send", kendi, "taslak"}, kod, simdikiKasa());
        bak("open messages: the user leaves the computer while one is sent: not known", mesajSonucu(c, kod, y, &belirsiz) && kod == 1 && belirsiz && !moVar());
        bak("open messages: and everything that was read is gone from the room, and why", !mesajVar && mesajlar.l.empty() && odaSatirlar.empty() && !konusmaAcik() && gorunur(ozCikti) && yazi().find(D(L"Bilgisayardan ayr\u0131ld\u0131n.")) == 0 && yazi().find(L"selam") == std::wstring::npos);
        bak("open messages: nor does a text of it stay with the jobs", odaIsler[1].size() == 1 && odaIsler[1][0].alan[1].empty());
        bak("open messages: what was not sent stays, and the password is asked for", alanOku(ozAlan[1]) == "taslak" && !alanOku(ozAlan[0]).empty() && odaParolaAcik && gorunur(ozParola) && odaKapatYeri.right == 0);
        odaIsler[1].clear();
        c = oturumIsi({"msg-send", kendi, "taslak"}, kod, simdikiKasa());
        belirsiz = false;
        bak("open messages: closed, and no password: not sent, for certain", mesajSonucu(c, kod, y, &belirsiz) && kod == 1 && !belirsiz);
        // it has read, and ends before the button hears of it
        acik();
        denemeBeklerken = [&] {
          der(hepsi);
          ayrilisBak(WM_WTSSESSION_CHANGE, WTS_SESSION_LOCK);
        };
        c = oturumIsi({"msg-read"}, kod, simdikiKasa());
        bak("open messages: read, and the computer is locked before it is shown: nothing of it comes back", kod == 1 && c.find("\"bitti\"") != std::string::npos && c.find("selam") == std::string::npos && !moVar());
        // the button, and another account
        acik();
        oturumYenile(false);
        der(hepsi);
        SendMessageW(ozPencere, WM_LBUTTONDOWN, 0, MAKELPARAM((odaKapatYeri.left + odaKapatYeri.right) / 2, (odaKapatYeri.top + odaKapatYeri.bottom) / 2));
        bak("open messages: ended with a click", !moVar() && odaSatirlar.empty() && odaParolaAcik);
        acik();
        KasaYeri birinci = simdikiKasa();
        birinci.hesap = 1;
        denemeBeklerken = [&] { oturumKapat(); };
        c = oturumIsi({"msg-send", kendi, "taslak"}, kod, birinci);
        denemeBeklerken = nullptr;
        bak("open messages: nothing of another account goes through the open one", kod == 1 && c.find("bitti") != std::string::npos && moIsler.empty() && moVar());
        SetWindowTextW(ozHesap, L"1");
        bak("open messages: another account is chosen: those of the first one end at once", !moVar());
        oturumDagit();
        SetWindowTextW(ozAlan[0], genis(kendi).c_str());
        SetWindowTextW(ozAlan[1], L"taslak");
        odaEksikBak(); // a field of several lines does not say by itself that its text was set
        bak("open messages: another account needs its password", odaParolaAcik && odaEksikYazi == D(L"Kasa parolas\u0131") && mesajBosNeden.empty());
        for (int i = 0; i < 2; i++) SetWindowTextW(ozAlan[i], L"");
        SetWindowTextW(ozHesap, L"0");
        { // the room owes a reading, and says that it reads only while it does
          const KasaYeri burada = simdikiKasa();
          const std::wstring okunuyor = D(L"Okunuyor\u2026"), olmadi = D(L"Yeni mesajlar okunamadı.");
          const std::wstring yine = D(L"Yeniden denemek için \"Mesajları oku\"ya bas."), birazdan = D(L"Mesajların birazdan okunacak.");
          auto olmaz = [&] { return der("{\"hata\":\"dugum\"}"); };
          auto sonra = [&] { oturumBorcBak(GetTickCount64() + OTURUM_ARA + 1); };
          const bool ag1 = agVar;
          agVar = true;
          acik(true);
          bak("owed: the messages were opened: it reads by itself, and says so", oturumOkuyor() && moIsler.size() == 1 && yazi() == okunuyor);
          olmaz();
          const bool neden = !oturumOkuyor() && yazi() == gorunen(L"HATA: " + mesajNeden("dugum"));
          oturumBorcBak(GetTickCount64());
          const bool bekler = !oturumOkuyor();
          sonra();
          bak("owed: a reading that has failed: why, and a while later it is tried again", neden && bekler && oturumOkuyor());
          der(hepsi);
          bak("owed: then they stand there, and nothing is owed", odaSatirlar.size() == 3 && !oturumBorc && mesajUyari().find(olmadi) == std::wstring::npos);
          oturumYenile(true);
          bool sessiz = true;
          for (int i = 1; i <= OTURUM_DENEME; i++) {
            sessiz = sessiz && oturumOkuyor() && !satirVar(mesajUyari(), olmadi + L" " + mesajNeden("dugum"));
            olmaz();
            sonra();
          }
          bak("owed: it fails while messages stand there: tried a few times, then it is said above them, and they stay", sessiz && !oturumOkuyor() && !oturumBorc && !oturumYeniye && satirVar(mesajUyari(), olmadi + L" " + mesajNeden("dugum") + L" " + yine) && odaSatirlar.size() == 3);
          oturumYenile(false);
          der(hepsi);
          bak("owed: and not any more after one that succeeds", mesajUyari().find(olmadi) == std::wstring::npos);
          oturumYenile(false);
          for (int i = 1; i < OTURUM_DENEME; i++) {
            olmaz();
            sonra();
          }
          const bool henuz = oturumOkuyor() && mesajUyari().find(olmadi) == std::wstring::npos;
          for (int i = 0; i < 3; i++) oturumHaber();
          bak("owed: notices while it reads: one more reading for all of them, and not beside the one that runs", moIsler.size() == 1 && oturumBorc);
          olmaz();
          bak("owed: a notice does not set back how often it has failed: the reason is said", henuz && satirVar(mesajUyari(), olmadi + L" " + mesajNeden("dugum") + L" " + yine));
          // nothing was ever read, and the last try has failed
          const bool cevap1 = agCevapli.exchange(true); // else a silent node is said
          acik(true);
          for (int i = 1; i <= OTURUM_DENEME; i++) {
            olmaz();
            sonra();
          }
          bak("owed: nothing is tried any more: the room says so, and does not promise a reading", !oturumBorc && !oturumOkuyor() && yazi() == gorunen(L"HATA: " + mesajNeden("dugum") + L" " + yine) && odaBosSoz() != birazdan && !*konusmaBosSozu());
          oturumBorc = true;
          bak("owed: it is promised when it is owed", odaBosSoz() == birazdan);
          agCevapli = cevap1;
          denemeBeklerken = [&] { der(hepsi); };
          oturumIsi({"msg-read"}, kod, simdikiKasa());
          const bool odendi = kod == 0 && !oturumBorc;
          denemeBeklerken = [&] {
            oturumYenile(false); // the room was left and opened again
            der(hepsi);
          };
          oturumIsi({"msg-read"}, kod, simdikiKasa());
          bak("owed: a reading that was asked for pays what was owed before it, and nothing that came after", odendi && kod == 0 && oturumBorc);
          oturumBorcSil();
          acik();
          moHazir = false;
          oturumYenile(true);
          const bool durur = !oturumOkuyor() && oturumYeniye;
          moHazir = true;
          oturumSaat(GetTickCount64());
          bak("owed: a notice while they are being opened: read as soon as they are, and it still leads there", durur && oturumOkuyor() && oturumYeniye);
          odaSonuyor = true;
          der(hepsi);
          odaSonuyor = false;
          const bool atildi = !mesajVar && oturumBorc;
          oturumSaat(GetTickCount64());
          bak("owed: a reading that was thrown away comes again", atildi && oturumOkuyor());
          // the node is silent
          std::string ag0;
          bool var0, cevap0 = agCevapli;
          {
            std::lock_guard<std::mutex> k(agKilit);
            ag0 = agAgi;
            var0 = agAgiVar;
          }
          auto ag = [](const std::string& ad, bool var, bool cevap) {
            std::lock_guard<std::mutex> k(agKilit);
            agAgi = ad;
            agAgiVar = var;
            agCevapli = cevap;
          };
          ag("attack-test-1", true, true);
          parolaYer = simdikiKasa();
          acik();
          oturumYenile(false);
          ag("", false, false);
          der(hepsi);
          bak("owed: the node falls silent while it reads: what was read is shown", moVar() && mesajVar && odaSatirlar.size() == 3);
          mesajSil();
          mesajSatirlari();
          oturumYenile(false);
          mesajBosGoster();
          bak("owed: nothing is read from a silent node, and nobody says so", moVar() && oturumBorc && !oturumOkuyor() && yazi() != okunuyor);
          ag("attack-test-1", true, true);
          oturumSaat(GetTickCount64());
          bak("owed: it answers again: then it reads", moVar() && oturumOkuyor());
          ag("", false, false);
          SetWindowTextW(ozHesap, L"1");
          const bool bitti = !moVar();
          SetWindowTextW(ozHesap, L"0");
          oturumDagit();
          bak("one account: another one is chosen while the node is silent: they end, and nothing says that it reads", bitti && !moVar() && yazi() != okunuyor);
          ag(ag0, var0, cevap0);
          parolaYer = simdikiKasa();
          agVar = ag1;
          bak("one account: as before", simdikiKasa() == burada);
        }
        { // one wallet
          const std::wstring kasa = denemeKasa;
          wchar_t gecici[MAX_PATH] = L"";
          GetTempPathW(MAX_PATH, gecici);
          denemeKasa = std::wstring(gecici) + L"jj-other-wallet-" + std::to_wstring(GetCurrentProcessId()) + L".json";
          auto cuzdan = [&](char c) {
            if (FILE* d = _wfopen(denemeKasa.c_str(), L"wb")) {
              fprintf(d, "{\"adresler\":[\"%s\"]}", std::string(88, c).c_str());
              fclose(d);
            }
          };
          cuzdan('c');
          parolaYer = simdikiKasa();
          acik();
          denemeBeklerken = [&] { der("{\"hata\":\"uzun\"}"); };
          c = oturumIsi({"msg-send", kendi, "taslak"}, kod, simdikiKasa());
          const bool gider = moVar() && c.find("uzun") != std::string::npos;
          cuzdan('d');
          c = oturumIsi({"msg-send", kendi, "taslak"}, kod, simdikiKasa());
          bak("one wallet: another one stands in the file: nothing goes out from the old one", gider && kod == 1 && c.find("\"bitti\"") != std::string::npos && !moVar() && mesajNeden("bitti").find(oturumNeden(MO_YER)) == 0);
          acik();
          bak("one wallet: opened again: no reason of an earlier end is left", mesajBittiNeden.empty());
          kasaPenceresiAc();
          kasaBittiGoster(L"tamam");
          DestroyWindow(kasaPencere);
          bak("one wallet: a wallet was made: they end", !moVar());
          DeleteFileW(denemeKasa.c_str());
          denemeKasa = kasa;
          parolaYer = simdikiKasa();
        }
        { // what waits behind the room
          auto arka = [&] {
            oturumArkaBirak();
            oturumArka = std::make_shared<OturumArka>();
            oturumArka->girdi = "abc";
            oturumParola = "abc";
            oturumParolaYeri = simdikiKasa();
            return oturumArka;
          };
          auto gitti = [](const std::shared_ptr<OturumArka>& a) { return !oturumArka && a->birakildi && oturumParola.empty() && a.use_count() == 1; };
          oturumKapat();
          std::shared_ptr<OturumArka> a = arka();
          oturumOnce(true);
          bak("behind the room: a reading with the password overtakes it: nothing of it stays", gitti(a));
          a = arka();
          oturumAyrildi();
          bak("behind the room: the computer is left", gitti(a));
          acik();
          a = arka();
          oturumKapat();
          bak("behind the room: they are closed", gitti(a));
          a = arka();
          SetWindowTextW(ozHesap, L"1");
          bak("behind the room: another account is chosen", gitti(a));
          SetWindowTextW(ozHesap, L"0");
          auto geriGel = [] { // the room does not go in a trial
            KillTimer(sahne, ODA_SAAT);
            odaSonuyor = false;
            odaHazir = true;
            EnableWindow(ozPencere, TRUE);
          };
          a = arka();
          odaSondur();
          const bool hemen = gitti(a);
          geriGel();
          bak("behind the room: the user leaves: at once, not when the room has faded out", hemen);
          odaDurumYazi.clear();
          DWORD son = 0;
          std::atomic<bool> birak{false};
          std::string cikti = "x";
          const ULONGLONG bas = GetTickCount64();
          std::thread t([&] {
            isVazgec = &birak;
            cikti = calistirIs(Komut({sistemKlasoru() + L"\\ping.exe", L"-n", L"30", L"127.0.0.1"}), "", son);
          });
          Sleep(1500);
          birak = true;
          t.join();
          bak("behind the room: its program is ended, and nothing that it said comes back", son == 998 && cikti.empty() && GetTickCount64() - bas < 15000);
          { // the one in front
            const std::wstring once = denemeCuzdan;
            wchar_t gecici[MAX_PATH] = L"";
            GetTempPathW(MAX_PATH, gecici);
            denemeCuzdan = std::wstring(gecici) + L"jj-slow-wallet-" + std::to_wstring(GetCurrentProcessId()) + L".cmd";
            if (FILE* d = _wfopen(denemeCuzdan.c_str(), L"wb")) {
              fprintf(d, "@ping.exe -n %%JJ_SLOW%% 127.0.0.1 >nul\r\n");
              fclose(d);
            }
            auto surer = [&](const std::vector<std::string>& is, const wchar_t* sn, std::function<void()> arada) {
              SetEnvironmentVariableW(L"JJ_SLOW", sn);
              const ULONGLONG t0 = GetTickCount64();
              denemeBeklerken = std::move(arada);
              belirsiz = false;
              c = cuzdanKomutu(is, "abc", kod, "", simdikiKasa(), odaYeri(), &belirsiz);
              denemeBeklerken = nullptr;
              return GetTickCount64() - t0;
            };
            auto kilit = [] { ayrilisBak(WM_WTSSESSION_CHANGE, WTS_SESSION_LOCK); };
            const bool kilitli = surer({"msg-read"}, L"30", kilit) < 15000 && kod == 1 && c.find("\"bitti\"") != std::string::npos;
            bak("in front: the computer is locked while it reads with the password: its program is ended", kilitli);
            const bool cikti1 = surer({"msg-read"}, L"30", [] {
              odaNo++;
              odaSondur();
            }) < 15000 && kod == 1 && c.find("\"bitti\"") != std::string::npos;
            geriGel();
            bak("in front: the room is left while it reads with the password: its program is ended", cikti1);
            bak("in front: a sending is not ended by that", surer({"msg-send", kendi, "taslak"}, L"4", kilit) > 2000 && belirsiz && !isVazgec);
            DeleteFileW(denemeCuzdan.c_str());
            denemeCuzdan = once;
            SetEnvironmentVariableW(L"JJ_SLOW", nullptr);
            odaDurumYazi.clear();
          }
          KasaYeri adsiz = simdikiKasa();
          adsiz.belli = true;
          adsiz.ag.clear();
          adsiz.kapi = 1;
          for (const bool okur : {true, false}) {
            denemeBeklerken = [] { ayrilisBak(WM_WTSSESSION_CHANGE, WTS_SESSION_LOCK); };
            belirsiz = false;
            c = cuzdanKomutu(okur ? std::vector<std::string>{"msg-read"} : std::vector<std::string>{"msg-send", kendi, "taslak"}, "abc", kod, "", adsiz, odaYeri(), &belirsiz);
            bak("the computer is left while the chain is asked: nothing begins", kod == 1 && !belirsiz && !moVar() && genis(c, 500).find(okur ? L"bitti" : oturumNeden(MO_AYRILDI)) != std::wstring::npos);
          }
          denemeBeklerken = nullptr;
          odaDurumYazi.clear();
        }
        { // while they are open the list only grows
          const std::string bir = kayit("90", "gelen", A, ayse, "", 9000, "bir"), iki = kayit("91", "gelen", V, veli, "", 50, "iki");
          acik();
          mesajTamSil();
          mesajTamYeri = simdikiKasa();
          mesajTamVar = true;
          oturumYenile(false);
          der(okuma({bir, iki}, ",\"son\":true,\"dahaVar\":true,\"eskiAnahtar\":true"));
          oturumYenile(false);
          der(okuma({bir}, ",\"son\":true,\"dahaVar\":true,\"eskiAnahtar\":true"));
          bak("grows: a reading that was cut short takes nothing away", mesajlar.l.size() == 2 && odaSatirlar.size() == 2);
          odaKutuBasa();
          der(okuma({bir}, ",\"son\":true,\"dahaVar\":true,\"eskiAnahtar\":true"));
          bak("grows: nor does a notice that is clicked", mesajlar.l.size() == 2);
          mesajTamSil();
          oturumYenile(false);
          der(okuma({bir}, ",\"son\":true,\"dahaVar\":true,\"eskiAnahtar\":true"));
          bak("grows: also without what the password has read", mesajlar.l.size() == 2);
          mesajTamYeri = simdikiKasa();
          mesajTamVar = true;
          sonGiden = {A, "", simdi - 70, false};
          mesajEkle(ayse, "giden", simdikiKasa());
          const bool gonderildi = mesajlar.l.size() == 3 && mesajTam.l.size() == 3 && mesajlar.l.back().id[0] == '?';
          oturumYenile(false);
          der(okuma({bir, kayit("93", "giden", A, ayse, "", 70, "giden")}));
          bak("grows: what was sent stands there once when its copy comes", gonderildi && mesajlar.l.size() == 3 && std::none_of(mesajlar.l.begin(), mesajlar.l.end(), [](const Mesaj& x) { return x.id[0] == '?'; }));
          { // the place in the list: more people than fit
            std::string l = "{\"mesajlar\":[";
            const std::string kim = "def012345678", harf = "qry9x8gf2tvd";
            for (int i = 0; i < 12; i++) l += kayit(std::to_string(700 + i).c_str(), "gelen", std::string(88, kim[i]), adresYap(harf[i]), "", 5000 + i * 1000, "biri") + ",";
            acik();
            oturumYenile(false);
            der(l.substr(0, l.size() - 1) + "],\"son\":true}");
            odaSatirAc(-1);
            odaListeBas = 2;
            const std::wstring orada = odaSatirlar.size() > 2 ? odaSatirlar[2].adres : L"";
            oturumYenile(false);
            der(l + kayit("99", "gelen", V, veli, "", 1, "yeni biri") + "],\"son\":true}");
            bak("grows: somebody new writes: the list stands where it stood", odaSatirlar.size() == 13 && odaListeBas == 3 && odaSatirlar[3].adres == orada);
            odaListeBas = 0;
          }
          // who reads something older stays there
          std::string cok = "{\"mesajlar\":[";
          for (int i = 0; i < 60; i++) cok += (i ? "," : "") + kayit(std::to_string(1000 + i).c_str(), "gelen", A, ayse, "", 100000 - i * 1000, "satir " + std::to_string(i));
          acik();
          oturumYenile(false);
          der(cok + "],\"son\":true}");
          odaSatirAc(0);
          odaYenile();
          auto ustteki = [] {
            const KonusmaYeri y = konusmaYeriAl();
            return y.id + " " + std::to_string(y.ust);
          };
          konusmaTeker(120 * 8);
          odaYenile();
          const std::string once = ustteki();
          oturumYenile(false);
          der(cok + "," + kayit("2000", "gelen", A, ayse, "", 1, "en yeni") + "],\"son\":true}");
          odaYenile();
          bak("grows: whoever reads an older part of a conversation stays there when something new comes", once != " 0" && konusmaKay > 0 && ustteki() == once && mesajlar.l.size() == 61);
          oturumOnde();
          const bool okunmadi = !kutuOkunduMu("z2000") && konusmaYeni;
          oturumYenile(false);
          der(cok + "," + kayit("2000", "gelen", A, ayse, "", 1, "en yeni") + "],\"son\":true}");
          const bool durur = konusmaKay > 0 && konusmaYeni;
          konusmaTeker(-120 * 100);
          bak("grows: what came below that part is not read until it is seen, and the foot says that it is there", okunmadi && durur && !konusmaKay && !konusmaYeni && kutuOkunduMu("z2000"));
          oturumYenile(false);
          der(cok + "," + kayit("2001", "gelen", A, ayse, "", 0, "daha yeni") + "],\"son\":true}");
          bak("grows: and at the newest end the newest is seen", konusmaKay == 0 && mesajlar.l.size() == 62 && kutuOkunduMu("z2001"));
          odaSatirAc(-1);
          { // the room is not open, and a notice is clicked while the messages are being opened
            acik();
            moHazir = false;
            DestroyWindow(ozPencere);
            odaKutuIste = 1;
            ac(1);
            const bool ister = oturumYeniye;
            moHazir = true;
            oturumSaat(GetTickCount64());
            der(okuma({bir, kayit("95", "gelen", V, veli, "", 0, "haberli")}));
            bak("owed: a notice that opens the room meanwhile leads to its message", ister && mesajAcikKim() == V);
            odaSatirAc(-1);
            odaSekmeSec(0);
          }
        }
        denemeSaatsiz = false;
        std::set<std::wstring> sozler;
        for (int n = MO_AYRILDI; n < MO_ACILMADI; n++) sozler.insert(oturumNeden(n));
        bak("open messages: a sentence for each reason", sozler.size() == MO_ACILMADI - MO_AYRILDI && !sozler.count(L"") && !*oturumNeden(MO_ISTEK));
        oturumKapat();
        moYaz = nullptr;
        if (boru) CloseHandle(boru);
        moHaberler.clear();
        odaIsler[1].clear();
        SetWindowTextW(ozParola, L"abc"); // as it stood before
      }
      // everything goes with the room
      odaListeKur("msg-read", hepsi, yer);
      {
        const bool vardi = mesajVar && !mesajlar.l.empty();
        mesajBosNeden = L"x";
        DestroyWindow(ozPencere);
        bak("messages: the room is left: nothing that was read is kept", vardi && !mesajVar && mesajlar.l.empty() && mesajKisi.empty() && odaSatirlar.empty() && kutuOdada.empty() && mesajBosNeden.empty());
        ac(1);
      }
      mesajSil();
      odaListeSil();
      odaAcikSatir = -1;
      odaDurumYazi.clear();
      {
        const std::wstring once = genisMetin(alanOku(ozCikti));
        SetWindowTextW(ozCikti, L"HATA: x");
        SendMessageW(ozPencere, WM_APP + 2, 0, 0);
        const bool kaldi = alanOku(ozCikti) == "HATA: x";
        odaBosYaz();
        SendMessageW(ozPencere, WM_APP + 2, 0, 0);
        bak("messages: the room is there after the answer: the answer stays", kaldi && alanOku(ozCikti) == dar(odaBosSoz()));
        SetWindowTextW(ozCikti, once.c_str());
        odaDurumYazi.clear();
      }
      {
        std::lock_guard<std::mutex> kl(kutuKilit);
        okunanlar.swap(kutuOkunan[0]);
        kutuBilinen[0].clear();
      }
      SetWindowTextW(ozAlan[0], genis(kendi).c_str());
      SetWindowTextW(ozAlan[1], L"yeni");
      SetWindowTextW(ozParola, L"abc");
      odaYenile();
    }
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
      { // of a password, of the words asked back and of the 24 words nothing is left in the memory: not in the field, not in a freed piece, not when the window is gone
        auto bekle = [] {
          MSG m;
          for (const ULONGLONG son = GetTickCount64() + 60; GetTickCount64() < son; Sleep(5))
            while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) TranslateMessage(&m), DispatchMessageW(&m);
        };
        Iz iz[5];
        auto yaz = [&](HWND h, int n, bool yazarak = true) {
          const Silinen<std::wstring> y = izYazi(iz[n], 16);
          if (yazarak) izYaz(h, y);
          else SetWindowTextW(h, y.c_str());
          RedrawWindow(h, nullptr, nullptr, RDW_INVALIDATE | RDW_UPDATENOW);
          return GetWindowTextLengthW(h) == 16;
        };
        auto yok = [&](const std::string& ad, bool durdu, int n) {
          bekle();
          std::string s;
          for (int i = 0; i < n; i++)
            if (const std::string b = izBul(iz[i]); !b.empty()) s += (s.empty() ? "" : " | ") + b;
          bak(("wiped: " + ad + (s.empty() ? "" : ": " + s)).c_str(), durdu && s.empty());
        };
        // with dots: Windows keeps such letters unreadable by itself. Nothing is done here for it; this says so if it is ever different
        auto noktali = [&](const std::string& ad, HWND h, void (*bosalt)(), void (*kapat)()) {
          if (!h) return bak(("wiped: " + ad + " is there").c_str(), false);
          for (const bool yazarak : {true, false}) {
            const bool durdu = yaz(h, 0, yazarak);
            yok(ad + (yazarak ? ", typed" : ", set") + ", with dots, while it stands there", durdu, 1);
            bosalt();
            yok(ad + (yazarak ? ", typed" : ", set") + ", with dots, emptied", durdu && !GetWindowTextLengthW(h), 1);
          }
          const bool durdu = yaz(h, 0);
          kapat();
          yok(ad + ", with dots, its window gone", durdu, 1);
        };
        noktali("the password of a room", ozParola, [] { alanBosalt(ozParola); }, [] { alanBosalt(ozParola); });
        takasAc();
        takasKur(TG_ILANLAR);
        noktali("the password of the swap desk", takasA[0], [] { alanBosalt(takasA[0]); }, [] { DestroyWindow(takasPencere); });
        kapiSiradaki = KapiIstek{};
        kapiSiradaki.no = "1";
        kapiSiradaki.tur = "imzala";
        kapiPenceresiAc();
        kapiSoylendi = true;
        noktali("the password for a site", kapiParola, [] { SetWindowTextW(kapiParola, L""); }, [] { DestroyWindow(kapiPencere); });
        const std::wstring kasa0 = std::exchange(denemeKasa, std::wstring(L"C:\\no\\such\\wallet.json"));
        kasaPenceresiAc();
        kasaAdim(3);
        noktali("a new password", kP1, [] { alanIzsiz(kP1); }, [] { DestroyWindow(kasaPencere); });
        // readable: the new password with "show what I typed", and the three words asked back
        auto gorunur = [&] {
          if (!kasaPencere) kasaPenceresiAc();
          kasaAdim(3);
          bool durdu = yaz(kP1, 0);
          kasaNokta(false);
          durdu &= yaz(kP2, 1);
          bekle();
          return durdu && !izBul(iz[0]).empty() && !izBul(iz[1]).empty();
        };
        bool durdu = gorunur();
        ayrilisBak(WM_WTSSESSION_CHANGE, WTS_SESSION_LOCK);
        yok("a new password that was shown, the computer is locked", durdu && !GetWindowTextLengthW(kP1) && !GetWindowTextLengthW(kP2), 2);
        durdu = gorunur();
        kasaBittiGoster(L"deneme");
        yok("a new password that was shown, the wallet is made", durdu && !GetWindowTextLengthW(kP1) && !GetWindowTextLengthW(kP2), 2);
        durdu = gorunur();
        DestroyWindow(kasaPencere);
        yok("a new password that was shown, its window gone", durdu, 2);
        for (const bool kapanir : {false, true}) {
          if (!kasaPencere) kasaPenceresiAc();
          kasaAdim(2);
          durdu = true;
          for (int i = 0; i < 3; i++) durdu &= yaz(kS[i], i);
          bekle();
          for (int i = 0; i < 3; i++) durdu &= !izBul(iz[i]).empty();
          if (kapanir) DestroyWindow(kasaPencere);
          else kasaAdim(3);
          yok(std::string("the words asked back, ") + (kapanir ? "their window gone" : "the next step"), durdu && (kapanir || !GetWindowTextLengthW(kS[0])), 3);
        }
        for (const bool kapanir : {false, true}) {
          if (!kasaPencere) kasaPenceresiAc();
          { // three of the 24 words, the first, one in the middle and the last. They are of plain letters, as the real ones
            kasaKelime.clear();
            kasaKelime.reserve(400);
            int n = 0;
            for (int i = 0; i < 24; i++) {
              if (i) kasaKelime += ' ';
              const size_t bas = kasaKelime.size();
              const bool izli = i == 0 || i == 11 || i == 23;
              for (int k = 0; k < 8; k++) kasaKelime += izli ? (char)('a' + (int)rast(0, 25.9f)) : "abandons"[k];
              if (!izli) continue;
              iz[n] = Iz{};
              for (int k = 1; k < 8; k++) {
                const BYTE b = (BYTE)(kasaKelime[bas + k] ^ 0x55);
                iz[n].dar.push_back(b);
                iz[n].genis.push_back(b), iz[n].genis.push_back(0x55);
              }
              n++;
            }
          }
          kasaAdim(1);
          RedrawWindow(kasaPencere, nullptr, nullptr, RDW_INVALIDATE | RDW_UPDATENOW | RDW_ALLCHILDREN);
          durdu = kasaAdimi == 1;
          for (int i = 0; i < 3; i++) durdu &= !izBul(iz[i]).empty();
          kasaAdim(3); // until the wallet is made they are held
          if (kapanir) DestroyWindow(kasaPencere);
          else kasaBittiGoster(L"deneme");
          yok(std::string("the 24 words after they were shown, ") + (kapanir ? "their window gone" : "the wallet is made"), durdu, 3);
        }
        denemeKasa = kasa0;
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
      {
        auto yerler = [] {
          std::vector<std::array<int, 5>> y;
          for (HWND c = GetWindow(kasaPencere, GW_CHILD); c; c = GetWindow(c, GW_HWNDNEXT)) {
            RECT r;
            GetWindowRect(c, &r);
            MapWindowPoints(nullptr, kasaPencere, (POINT*)&r, 2);
            y.push_back({(GetWindowLongW(c, GWL_STYLE) & WS_VISIBLE) != 0, (int)r.left, (int)r.top, (int)r.right, (int)r.bottom});
          }
          return y;
        };
        auto ekran = [](const RECT& e) {
          denemeEkran = e;
          SendMessageW(kasaPencere, WM_DISPLAYCHANGE, 32, 0);
        };
        const RECT buyuk{0, 0, 1920, 1080}, kucuk{0, 0, 1366, 768};
        const int d0 = denemeDpi;
        denemeDpi = 144;
        std::string olmaz;
        for (int n : {0, 2, 3, 4}) { // the same place, whether the step comes first or the screen
          ekran(kucuk);
          kasaAdim(n);
          const auto taze = yerler();
          ekran(buyuk);
          const bool baska = yerler() != taze;
          kasaAdim(n);
          ekran(kucuk);
          RECT r;
          GetWindowRect(kasaPencere, &r);
          if (!baska || yerler() != taze || r.top < 0 || r.bottom > 768) olmaz += " " + std::to_string(n);
        }
        denemeDpi = d0;
        denemeEkran = RECT{0, 0, 0, 0};
        SendMessageW(kasaPencere, WM_DISPLAYCHANGE, 32, 0);
        kasaAdim(3);
        bak(("the making of a wallet, a smaller screen: it stands there whole at each step" + olmaz).c_str(), olmaz.empty());
      }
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
      bak("both there: how to read them", soz(true, ben) == D(L"Mesajlarını görmek için Konuşmalar'a geç ve kasa parolanı yaz."));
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
      std::vector<std::string> bekleyen; // refusals because an earlier payment waits, and a result with what is said of one below it
      {
        const std::string w = "the payment of 21.000.000,00000000 JJ to jj1" + std::string(59, 'w') + ", signed 28.12.2026 09:01";
        const std::string gitti = "\r\nsent: 21.000.000,00000000 JJ -> jj1wwwwwww…wwwwww  (fee 0,10 JJ)  (processed in the next block)\r\n";
        for (const char* s : {"the same payment waits already: ", "you have made the same payment before, and it has not gone: ", "the same payment waits behind an earlier one: ", "another transaction waits in place of the same payment: ", "the same payment may not go: ",
                              "the same payment may have been paid: ", "not known what became of the same payment: ", "another run of this wallet has just sent the same: ", "this node does not say what became of ", "UNREADABLE FILE: "})
          bekleyen.push_back(turkceCikti("send", "ERROR: " + (s + w) + ". x To hand over the earlier one: send-again 0a1b2c3d. x\r\n", 1));
        bekleyen.push_back(turkceCikti("send", "ERROR: this node is behind: x: send-again 0a1b2c3d\r\n", 1));
        for (const char* s : {"NOT TAKEN: ", "NO CLEAR ANSWER: ", "ANOTHER ONE WAITS IN PLACE OF: ", "MAY NOT GO: ", "NOT KNOWN WHAT BECAME OF: ", "SEEN EARLIER: "}) bekleyen.push_back(turkceCikti("send-again", "ERROR: " + (s + w) + ". x\r\n", 1));
        for (const char* s : {"TOO OLD TO GO BY ITSELF: ", "GIVEN UP FOR A NEWER ONE: ", "REFUSED FOR NOW: ", "ANOTHER ONE WAITS IN PLACE OF: ", "MAY NOT GO: ", "NOT KNOWN WHAT BECAME OF: "}) bekleyen.push_back(turkceCikti("send", s + w + ". x" + gitti, 0));
      }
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
      bool sigar = true, kisaSigar = true, sonucSigar = true, ustSigar = true, etiketSigar = true, acikSigar = true;
      std::string ayakOlmaz, satirOlmaz, listeOlmaz;
      std::string olmaz, sonucOlmaz, uyariOlmaz;
      for (int oda : {2, 1}) {
        if (oda == 1) ac(1);
        for (const auto& e : {std::array<int, 3>{1920, 1080, 96}, {1920, 1080, 144}, {2560, 1440, 144}, {3840, 2160, 192}, {1366, 768, 96}, {1366, 768, 120}, {1366, 768, 144}, {1024, 768, 96}}) {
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
          if (oda == 1) { // as it is drawn after a reading with all that can be missing
            const RECT c0 = odaCiktiYeri;
            odaCiktiYeri = RECT{ow(154), ow(448), ow(154) + ow(600), penH - ow(112)};
            formlar[{7, L""}].metin = L"x";
            mesajVar = true;
            mesajlar = MesajOkuma{};
            mesajlar.dahaVar = mesajlar.gidenEksik = true;
            mesajlar.kutu = "yok";
            for (const char* n : {"surec", "saat", "dugum", "ag", ""})
              if (const std::wstring s = std::wstring(D(L"Yeni mesajlar okunamadı.")) + L" " + mesajNeden(n) + L" " + D(L"Yeniden denemek için \"Mesajları oku\"ya bas."); s.size() > mesajOkunmadi.size()) mesajOkunmadi = s;
            Mesaj ms;
            ms.id = "1", ms.kisi = std::string(88, 'a'), ms.jj = kendi, ms.metin = L"x", ms.imza = true;
            mesajlar.l.push_back(ms);
            mesajSatirlari();
            odaDurumYazi = genisMetin(gonderiSozu("", true)) + L"\n" + kutuSozu("yok") + L"\n" + yerKoy(D(L"Bu yazı {1} ile yazılmıştı; oda o hesaba geçti."), hesapSoz(77)) + L"\n" + isHaberYazi(3); // as formGec puts it together
            g.MeasureString(gorunen(odaAltYazi()).c_str(), -1, &f, Gdiplus::RectF(0, 0, y.Width, 5000), &o);
            const std::wstring alt = odaAltYazi();
            if (std::count(alt.begin(), alt.end(), L'\n') < 3 || o.Height > y.Height + 1) uyariOlmaz += " " + std::to_string(e[0]) + "@" + std::to_string(e[2]) + " " + std::to_string((int)o.Height) + ">" + std::to_string((int)y.Height);
            {
              const int ust = odaListeUst();
              if (ust <= odaCiktiYeri.top || ust + ow(104) + ow(30) > odaCiktiYeri.bottom) uyariOlmaz += " liste " + std::to_string(e[0]) + "@" + std::to_string(e[2]) + " " + std::to_string(ust) + ">" + std::to_string((int)odaCiktiYeri.bottom);
            }
            odaAcikSatir = 0; // no more than is drawn: the image of the room does not have this size
            konusma.clear();
            konusmaKay = konusmaBoy = 0;
            konusmaKalan = 1;
            konusmaOlc(konusmaEkran());
            konusmaCiz(g);
            if (konusmaAlt - konusmaUst < 3 * oyazi(16)) uyariOlmaz += " konusma " + std::to_string(e[0]) + "@" + std::to_string(e[2]) + " " + std::to_string(konusmaAlt - konusmaUst);
            konusma.clear();
            mesajSil();
            mesajVar = false;
            odaListeSil();
            odaAcikSatir = -1;
            formlar.clear();
            odaCiktiYeri = c0;
            odaDurumYazi = kimeBag.soz;
          }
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
          etiketSigar &= odaParolaYeri.left + aralikliBoy(g, buyukHarf(odaParolaEtiketi(g, fe)), fe, ow(16) / 10.f) <= odaHesapYeri.left;
          if (odaParolaAcik) {
            Gdiplus::Font fn(&aile, (float)oyazi(14), Gdiplus::FontStyleRegular, Gdiplus::UnitPixel);
            const Gdiplus::RectF yer = odaParolaAlti();
            if (yer.Height < fn.GetHeight(&g) || yer.GetBottom() > odaAnaYeri.top) satirOlmaz += " " + std::to_string(e[0]) + "@" + std::to_string(e[2]) + " " + std::to_string((int)yer.Height) + "|" + std::to_string((int)yer.GetBottom()) + ">" + std::to_string(odaAnaYeri.top);
          }
          for (int dpi : {e[2], e[0] == 1024 ? 144 : e[2]}) { // the smallest screen with large letters too
            denemeDpi = dpi;
            Gdiplus::Font f17(&aile, (float)oyazi(17), Gdiplus::FontStyleRegular, Gdiplus::UnitPixel), f15(&aile, (float)oyazi(15), Gdiplus::FontStyleRegular, Gdiplus::UnitPixel), f13(&aile, (float)oyazi(13), Gdiplus::FontStyleRegular, Gdiplus::UnitPixel);
            if (odaSatirOlcu(0).boy < f17.GetHeight(&g)) listeOlmaz += " 0:" + std::to_string(e[0]) + "@" + std::to_string(dpi);
            for (int tur : {1, 2, 3}) {
              const SatirOlcu s = odaSatirOlcu(tur);
              if (tur < 3 && (s.basB < f13.GetHeight(&g) || s.bas + s.basB > (tur == 1 ? s.metin : s.konu))) listeOlmaz += " " + std::to_string(tur) + "top:" + std::to_string(e[0]) + "@" + std::to_string(dpi);
              if (s.metinB < (tur == 3 ? f13 : f15).GetHeight(&g) || s.metin + s.metinB > s.boy || (tur > 1 && (s.konuB < f17.GetHeight(&g) || s.konu + s.konuB > s.metin)))
                listeOlmaz += " " + std::to_string(tur) + ":" + std::to_string(e[0]) + "@" + std::to_string(dpi);
            }
            denemeDpi = e[2];
          }
          {
            Gdiplus::Font fy(&aile, (float)oyazi(14), Gdiplus::FontStyleRegular, Gdiplus::UnitPixel), fs(&aile, (float)oyazi(13), Gdiplus::FontStyleRegular, Gdiplus::UnitPixel);
            moBosluk = 900000;
            const AcikSoz acikSoz = odaAcikSozu(g, fy);
            moBosluk = 0;
            acikSigar &= acikSoz.sigar && acikSoz.yer.GetTop() >= odaAlanYeri[oda].bottom && acikSoz.yer.GetBottom() <= odaParolaYeri.bottom + ow(15);
            Gdiplus::SolidBrush bir(Gdiplus::Color(255, 255, 255, 255));
            const RECT c0 = odaCiktiYeri;
            odaCiktiYeri = RECT{ow(154), ow(448), ow(154) + ow(600), penH - ow(112)};
            for (const auto& s : {std::array<const wchar_t*, 2>{D(L"Daha eskisi için tekerlekle kaydır"), D(L"Daha eskisi için kaydır")}, {D(L"devamı var   \u00B7   tekerlekle kaydır"), D(L"devamı var")}, {D(L"Aşağıda yeni mesaj var"), D(L"Yeni mesaj var")}}) {
              odaAyakCiz(g, fy, fs, bir, bir, true, s[0], s[1], D(L"devamı var"));
              Gdiplus::RectF a, b;
              g.MeasureString(D(L"\u2039  Listeye dön"), -1, &fy, Gdiplus::PointF(0, 0), &a);
              g.MeasureString(D(L"Cevap yaz  \u203A"), -1, &fy, Gdiplus::PointF(0, 0), &b);
              const bool ayak = odaCiktiYeri.left + a.Width <= odaCevapYeri.left && odaAyakSoz.right > odaAyakSoz.left && odaCevapYeri.left + ow(4) + b.Width <= odaAyakSoz.left;
              if (!ayak) ayakOlmaz += " " + std::to_string(e[0]) + "@" + std::to_string(e[2]) + " " + std::to_string((int)(odaCiktiYeri.left + a.Width)) + "|" + std::to_string(odaCevapYeri.left) + "+" + std::to_string((int)b.Width) + "|" + std::to_string(odaAyakSoz.left) + "-" + std::to_string(odaAyakSoz.right) + "/" + std::to_string(odaCiktiYeri.right);
            }
            odaCiktiYeri = c0;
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
      bak(("a result and all that is said with it stand below the button, and what the reading left out above the rows and above a conversation, with place for them" + uyariOlmaz).c_str(), uyariOlmaz.empty());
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
            if (oda == 0) { // the offer beside the button
              yineKoy({{"0a1b2c3d", bekleyen[1], {}, true, false}}, {});
              const std::wstring once = std::exchange(odaDurumYazi, genisMetin(bekleyen[1]));
              odaYineYerles();
              const RECT& b = odaYineYeri;
              if (IsRectEmpty(&b) || b.left < odaAnaYeri.right + ow(10) || b.right > penW - ow(154) || b.top != odaAnaYeri.top || b.bottom > (int)y.Y) sonucOlmaz += " offer:" + std::to_string(e[0]) + "@" + std::to_string(e[2]) + " " + std::to_string(b.right);
              odaDurumYazi = once;
              odaYineYerles();
            }
            if (oda == 0)
              for (size_t n = 0; n < bekleyen.size(); n++) {
                Gdiplus::RectF b;
                g.MeasureString(odaSozu(bekleyen[n], 1).c_str(), -1, &f, Gdiplus::RectF(0, 0, y.Width, 5000), &b);
                if (b.Height > y.Height + 1) sonucOlmaz += " waits" + std::to_string(n) + ":" + std::to_string(e[0]) + "@" + std::to_string(e[2]) + " " + std::to_string((int)b.Height) + ">" + std::to_string((int)y.Height);
              }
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
      bak("the labels of the password and the account stand beside each other", etiketSigar);
      bak(("the line below the password is as high as its letters, and ends above the button" + satirOlmaz).c_str(), satirOlmaz.empty());
      bak(("the lines of a list are as high as their letters, and stand below each other" + listeOlmaz).c_str(), listeOlmaz.empty());
      bak(("below an open message the way back, the answer and the wheel stand beside each other" + ayakOlmaz).c_str(), ayakOlmaz.empty());
      bak("that the messages are open stands in place of the password to its end", acikSigar);
      ac(2);
    }
    // the purchase of a name: no button lies over a line that is drawn, and all of it is inside the room. Every step, and every way it can end; screens and scales
    {
      ac(3);
      const int w0 = penW, h0 = penH, a0 = odaSekmeAlt;
      const float s0 = penS;
      const std::vector<uint32_t> temel0 = odaTemel;
      uint32_t* const px0 = odaPx;
      std::vector<uint32_t> tuval;
      const std::string uzun = "a-name-of-thirty-two-letters-abc";
      auto cuzdanSozu = [](const std::string& c, DWORD kod) { return odaSozu(turkceCikti("name-register", c, kod), kod); };
      struct Sayfa {
        const char* ne;
        int hal;
        IsimYol yol;
        std::wstring soz;
      };
      auto yolu_ = [](int adim, int blok, int en, bool uzar) {
        IsimYol y;
        y.adim = adim, y.blok = blok, y.blokEn = en, y.uzar = y.tek = uzar;
        return y;
      };
      auto bekleyen = [&](int ne) {
        IsimYol y = yolu_(2, 1, 3, false);
        y.bekler = ne, y.beklerAn = GetTickCount64();
        return y;
      };
      IsimYol kalanli = yolu_(2, 0, 0, false), kilitli = yolu_(3, 3, 3, false);
      kalanli.kalan = 2, kilitli.kilitli = true;
      const std::string uzak = "ERROR: cannot reach node: http://127.0.0.1:1";
      const std::vector<Sayfa> sayfalar = {
          {"begins", 1, yolu_(0, 0, 0, false), L""},
          {"sent", 1, yolu_(1, 0, 3, false), L""},
          {"waits", 1, yolu_(2, 1, 3, false), L""},
          {"told", 1, yolu_(3, 3, 3, false), L""},
          {"written", 1, yolu_(4, 3, 3, false), yerKoy(D(L"Cüzdandan haber var: {1} odası."), OZELLIK[0].baslik)},
          {"extended", 1, yolu_(4, 0, 0, true), L""},
          {"yours", 2, yolu_(4, 3, 3, false), genis(isimSonSozu(IS_SENIN, uzun) + isimEskisi("the deposit of 500,00 JJ of the earlier purchase of " + uzun + ".jj is burned: its commitment in block 123456 is too old\r\n"))},
          {"longer", 2, yolu_(4, 0, 0, true), genis(isimSonSozu(IS_UZADI, uzun))},
          {"not longer yet", 2, yolu_(4, 0, 0, true), genis(isimSonSozu(IS_UZAMADI, uzun))},
          {"somebody else", 2, yolu_(4, 3, 3, false), genis(isimSonSozu(IS_BASKASI, uzun))},
          {"somebody else, no answer", 2, yolu_(3, 3, 3, false), genis(isimSonSozu(IS_BASKASI, uzun, true) + isimEskisi("the deposit of 500,00 JJ of the earlier purchase of " + uzun + ".jj is burned: its commitment in block 123456 is too old\r\n"))},
          {"nobody", 2, yolu_(4, 3, 3, false), genis(isimSonSozu(IS_YOK, uzun, true))},
          {"no answer", 2, yolu_(3, 3, 3, false), genis(isimSonSozu(IS_BILINMIYOR, uzun, true))},
          {"not known whose", 2, yolu_(3, 3, 3, false), genis(isimSonSozu(IS_GITTI, uzun, true))},
          {"asked again", 1, bekleyen(1), L""},
          {"opening", 1, bekleyen(2), L""},
          {"goes on", 1, kalanli, L""},
          {"locked", 2, kilitli, genis(isimKesikSozu(turkceCikti("name-register", uzak, 1), uzak, kilitli))},
          {"locked, no word", 2, kilitli, genis(isimKesikSozu(turkceCikti("name-register", "", 1), "", kilitli))},
          {"not locked", 0, yolu_(3, 0, 0, false), genis(isimKesikSozu(turkceCikti("name-register", uzak, 1), uzak, yolu_(3, 0, 0, false)))},
          {"cut off", 2, yolu_(2, 1, 3, false), cuzdanSozu("ERROR: the second step of the earlier purchase of " + uzun + ".jj was sent, and what became of it is too far back to be seen; if it never got into a block, its deposit of 500,00 JJ is burned. No new deposit was locked. To lock a new one and buy the name: x", 1)},
          {"refused", 0, yolu_(0, 0, 0, false), cuzdanSozu("ERROR: the deposit of 500,00 JJ of the earlier purchase of " + uzun + ".jj is burned: its commitment in block 123456 is too old. No new deposit was locked. To lock a new one and buy the name: x", 1)}};
      std::string ustunde, disarida;
      int bakilan = 0;
      for (const Sayfa& s : sayfalar)
        for (const auto& e : {std::array<int, 3>{1920, 1080, 96}, {1920, 1080, 144}, {2560, 1440, 144}, {3840, 2160, 192}, {1366, 768, 96}, {1366, 768, 120}, {1366, 768, 144}}) {
          tuval.assign((size_t)e[0] * e[1], 0);
          odaPx = tuval.data();
          penW = e[0];
          penH = e[1];
          denemeDpi = e[2];
          penS = std::clamp(std::min(penW / 1920.f, penH / 1080.f), 0.5f, 2.4f);
          odaSekmeAlt = ow(300) + ow(56);
          odaTemel.assign(tuval.size(), 0);
          isimSayfa = {};
          SetWindowTextW(ozAlan[0], genis(uzun).c_str());
          isimSayfa.hal = s.hal, isimSayfa.ad = uzun, isimSayfa.yer = parolaYeriYazi(), isimSayfa.soz = s.soz;
          {
            std::lock_guard<std::mutex> kl(isimKilit);
            isimYol = s.yol;
          }
          odaDurumYazi = s.soz;
          odaYerlesim();
          std::vector<Cizilen> l;
          cizilenler = &l;
          odaStatikCiz();
          cizilenler = nullptr;
          for (const RECT& r : kenarYazilari()) l.push_back({Gdiplus::RectF((float)r.left, (float)r.top, (float)(r.right - r.left), (float)(r.bottom - r.top)), L"edge"});
          const std::string nerede = std::string(" [") + s.ne + " " + std::to_string(e[0]) + "@" + std::to_string(e[2]) + ": ";
          std::vector<RECT> dugmeler = {{penW - ow(334), ow(54), penW - ow(154), ow(98)}, {penW - ow(154) - ow(894), odaSekmeAlt - ow(56), penW - ow(154), odaSekmeAlt - ow(12)}}; // the way out · the tabs
          if (GetWindowLongW(ozAna, GWL_STYLE) & WS_VISIBLE) {
            RECT r;
            GetWindowRect(ozAna, &r);
            MapWindowPoints(nullptr, ozPencere, (POINT*)&r, 2);
            dugmeler.push_back(r);
          }
          bool sozVar = false;
          for (const Cizilen& c : l) {
            bakilan++;
            sozVar |= !s.soz.empty() && c.yazi.find(gorunen(s.soz)) != std::wstring::npos;
            const Gdiplus::RectF& r = c.r;
            if (c.yazi.find(L'{') != std::wstring::npos) disarida += nerede + dar(c.yazi).substr(0, 40) + " is not filled in]";
            if (r.X < 0 || r.Y < 0 || r.GetRight() > penW + 1 || r.GetBottom() > penH + 1) disarida += nerede + dar(c.yazi).substr(0, 40) + "]";
            for (const RECT& d : dugmeler)
              if (r.X < d.right && r.GetRight() > d.left && r.Y < d.bottom && r.GetBottom() > d.top) ustunde += nerede + dar(c.yazi).substr(0, 40) + "]";
          }
          for (const RECT& d : dugmeler)
            if (d.left < 0 || d.top < 0 || d.right > penW || d.bottom > penH) disarida += nerede + "a button]";
          if (l.size() < 5 || (!s.soz.empty() && !sozVar) || (dugmeler.size() == 3) != (s.hal != 1)) disarida += nerede + "not drawn]";
        }
      penW = w0;
      penH = h0;
      penS = s0;
      odaSekmeAlt = a0;
      denemeDpi = 0;
      odaTemel = temel0;
      odaPx = px0; // before anything is written into a field: that draws the room
      isimSayfa = {};
      isimYolBasla(false);
      odaDurumYazi.clear();
      SetWindowTextW(ozAlan[0], L"");
      odaYerlesim();
      odaYenile();
      bak(("the purchase of a name: no button lies over a line, on any page" + ustunde.substr(0, 600)).c_str(), bakilan > 500 && ustunde.empty());
      bak(("and every line and button is inside the room, with nothing left to fill in" + disarida.substr(0, 600)).c_str(), disarida.empty());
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
