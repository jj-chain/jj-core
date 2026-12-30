// ---------------------------------------------------------------- the clipboard. A text is put there by a process of its own, this same file, and never by the picture: Windows keeps the piece of memory in which a text
// was handed over, in the process that did it, for as long as the text stands on the clipboard, and then gives it back as it is. Nobody but Windows may write to it, so a message that was clicked would still
// be in the memory of the picture after the messages were closed.
// The text goes through a pipe that only the new process has: a command line, and an environment too, can be read by others. A copied message is marked, and goes from the clipboard when the messages close (panoSaat in talk.h)
static const wchar_t* panoSozu() { return L"--to-clipboard"; }
static const DWORD PANO_SURE = 1000, PANO_EN_COK = 4 << 20; // the process is ended after so long, whatever holds it up; and more letters than any text here has
static GUID panoIzi{};                                       // of every message that this run of the program copies; made with the first one
static int panoOda = 0;                                      // it was copied in a field of this room (odaNo), and goes when the room is left. 0: a message of the conversation, which goes when the messages close
static bool panoDurur = false;                               // one of them may stand there. True before it is tried: a copy that is said to have failed can still have arrived
#ifdef JJ_DENETIM
static bool kosucu();                                              // passage.h
static const wchar_t* panoSonu() { return L"--ended-on-the-way"; } // a trial: the text stands there, and the process is ended before it can say so
static bool denemePano = false;
#endif
static UINT panoBicimi() { return RegisterClipboardFormatW(L"JJ message"); }
static bool panoYaz(HANDLE h, const void* p, DWORD n) {
  DWORD k = 0;
  return WriteFile(h, p, n, &k, nullptr) && k == n;
}
static bool panoBitti(HANDLE h, DWORD sure) { // waits for the other process, and meanwhile answers what is sent to the windows of this thread. If a field of the picture had copied something, Windows tells it that the clipboard is emptied and lets the other process wait for the answer
  for (const ULONGLONG son = GetTickCount64() + sure;;) {
    MSG m;
    PeekMessageW(&m, nullptr, 0, 0, PM_NOREMOVE | PM_QS_SENDMESSAGE); // only what is sent: no key, no click, no clock
    const ULONGLONG n = GetTickCount64();
    if (n >= son) return WaitForSingleObject(h, 0) == WAIT_OBJECT_0;
    const DWORD r = MsgWaitForMultipleObjects(1, &h, FALSE, (DWORD)(son - n), QS_SENDMESSAGE);
    if (r != WAIT_OBJECT_0 + 1) return r == WAIT_OBJECT_0;
  }
}
static bool panoyaKoy(const std::wstring& y, bool mesaj = false) { // false: it does not stand there
  const DWORD boy = (DWORD)(y.size() * sizeof(wchar_t));
  if (mesaj && panoIzi == GUID{} && FAILED(CoCreateGuid(&panoIzi))) panoIzi = GUID{};
  const GUID iz = mesaj ? panoIzi : GUID{};
  HANDLE oku = nullptr, yaz = nullptr;
  if (y.empty() || y.size() > PANO_EN_COK || (mesaj && iz == GUID{}) || !CreatePipe(&oku, &yaz, nullptr, boy + 4096)) return false; // as large as the text: writing does not wait for the other side
  std::vector<std::wstring> k = resimKomutu();
#ifdef JJ_DENETIM
  if (denemePano) k.push_back(panoSonu());
#endif
  k.push_back(panoSozu());
  PROCESS_INFORMATION pi{};
  if (mesaj) panoDurur = true;
  const bool acildi = surecAc(k, false, oku, nullptr, nullptr, 0, pi);
  CloseHandle(oku);
  const bool verildi = acildi && panoYaz(yaz, &iz, sizeof iz) && panoYaz(yaz, y.data(), boy); // straight from the place where it stands: there is no copy of it to wipe
  if (acildi && !verildi) TerminateProcess(pi.hProcess, 1);                                    // half a text does not go there
  CloseHandle(yaz);
  if (!acildi) {
    kayit("pano: baslatilamadi (hata %lu)", GetLastError());
    return false;
  }
  DWORD kod = 1;
  if (panoBitti(pi.hProcess, 5 * PANO_SURE)) GetExitCodeProcess(pi.hProcess, &kod); // Windows can be slow to start it. From here on "y" may be gone
  else {
    TerminateProcess(pi.hProcess, 1);
    panoBitti(pi.hProcess, PANO_SURE); // so that nothing arrives after this
  }
  CloseHandle(pi.hThread);
  CloseHandle(pi.hProcess);
  if (!verildi || kod) {
    kayit("pano: olmadi, %lu", kod);
    return false;
  }
  panoDurur = mesaj;
  return true;
}
static bool panoBirak() { // the message goes from the clipboard if it is still the one that stands there, and nothing else does. false: another program holds the clipboard, or the computer is locked
  if (!panoDurur) return true;
  if (!OpenClipboard(nullptr)) return false;
  bool bizim = false;
  if (const HANDLE b = GetClipboardData(panoBicimi())) { // only the mark: the text itself would come into this memory
    if (const void* p = GlobalSize(b) >= sizeof panoIzi ? GlobalLock(b) : nullptr) {
      bizim = !memcmp(p, &panoIzi, sizeof panoIzi);
      GlobalUnlock(b);
    }
  }
  const bool oldu = !bizim || EmptyClipboard();
  CloseClipboard();
  if (oldu) panoDurur = false;
  return oldu;
}
// ---- the other side, before anything of the picture begins
static bool panoAnneBiz() { // started by this same file. By hand, or by another program, it does nothing
  auto yol = [](DWORD no) {
    std::wstring y(32768, 0);
    DWORD n = (DWORD)y.size();
    const HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, no);
    if (!h || !QueryFullProcessImageNameW(h, 0, &y[0], &n)) n = 0;
    if (h) CloseHandle(h);
    y.resize(n);
    return y;
  };
  DWORD anne = 0;
  const HANDLE l = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
  PROCESSENTRY32W e{};
  e.dwSize = sizeof e;
  if (l == INVALID_HANDLE_VALUE) return false;
  for (BOOL v = Process32FirstW(l, &e); v && !anne; v = Process32NextW(l, &e))
    if (e.th32ProcessID == GetCurrentProcessId()) anne = e.th32ParentProcessID;
  CloseHandle(l);
  const std::wstring ben = yol(GetCurrentProcessId());
  return anne && !ben.empty() && !_wcsicmp(yol(anne).c_str(), ben.c_str());
}
static bool panoKoy(HWND h, UINT bicim, const void* p, size_t n) { // from here on it belongs to Windows
  const HGLOBAL b = GlobalAlloc(GMEM_MOVEABLE | GMEM_ZEROINIT, n);
  if (!h || !b) return false;
  memcpy(GlobalLock(b), p, n);
  GlobalUnlock(b);
  return bicim && SetClipboardData(bicim, b);
}
static int panoIsi() { // -1: this process is not here for that. It takes one text, and ends: its memory goes with it
  int n = 0;
  LPWSTR* const a = CommandLineToArgvW(GetCommandLineW(), &n);
  const bool bu = a && n > 1 && !wcscmp(a[n - 1], panoSozu());
#ifdef JJ_DENETIM
  const bool yarida = bu && n > 2 && !wcscmp(a[n - 2], panoSonu());
#endif
  LocalFree(a);
  if (!bu) return -1;
  const HANDLE gir = GetStdHandle(STD_INPUT_HANDLE);
  if (GetFileType(gir) != FILE_TYPE_PIPE || !panoAnneBiz()) return 2;
#ifdef JJ_DENETIM
  const std::wstring yer = masaAdi();
  if ((yer.empty() || !_wcsnicmp(yer.c_str(), L"WinSta0", 7)) && !kosucu()) return 4; // a trial never writes to the clipboard of the user, whatever started this
#endif
  std::thread([] {
    Sleep(PANO_SURE);
    TerminateProcess(GetCurrentProcess(), 3);
  }).detach();
  GUID iz{};
  std::string s;
  char t[4096];
  for (DWORD k = 0; ReadFile(gir, t, sizeof t, &k, nullptr) && k;) {
    s.append(t, k);
    if (s.size() > sizeof iz + PANO_EN_COK * sizeof(wchar_t)) return 1;
  }
  if (s.size() <= sizeof iz || s.size() % sizeof(wchar_t)) return 1;
  memcpy(&iz, s.data(), sizeof iz);
  s.append(sizeof(wchar_t), 0);
  const HWND h = CreateWindowExW(0, L"STATIC", L"", 0, 0, 0, 0, 0, HWND_MESSAGE, nullptr, nullptr, nullptr); // without a window of its own nothing can be put there
  for (int i = 0; !OpenClipboard(h); i++) { // another program holds it for a moment
    if (i == 5) return 1;
    Sleep(20);
  }
  bool oldu = EmptyClipboard() != 0;
  if (oldu && !(iz == GUID{})) { // a message: Windows keeps it out of the history of the clipboard and sends it to no other device (Microsoft, "Clipboard Formats"). Before the text: whoever watches the clipboard sees all of it at once
    const DWORD hayir = 0;
    for (const wchar_t* ad : {L"ExcludeClipboardContentFromMonitorProcessing", L"CanIncludeInClipboardHistory", L"CanUploadToCloudClipboard"}) oldu = oldu && panoKoy(h, RegisterClipboardFormatW(ad), &hayir, sizeof hayir);
    oldu = oldu && panoKoy(h, panoBicimi(), &iz, sizeof iz);
  }
  oldu = oldu && panoKoy(h, CF_UNICODETEXT, s.data() + sizeof iz, s.size() - sizeof iz);
  if (!oldu) EmptyClipboard(); // no message without its marks
  CloseClipboard();
#ifdef JJ_DENETIM
  if (yarida) TerminateProcess(GetCurrentProcess(), 3);
#endif
  return oldu ? 0 : 1;
}
