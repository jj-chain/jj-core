"""picture_trials.py <jjnet.exe> --mouse --language tr|en: the finished file as its user meets it, with a real node, a real wallet, the mouse and the keyboard.

picture/clicks.py opens every window once; here they are used. The node and the picture are two programs, as when the node was started by hand; the chain is a
throwaway one on a free port, its coins are worth nothing. Tried are: the picture beside a node it did not start; the 14 tabs of the four rooms, each main button that
needs something first without it; mining and its settings; the desk for swaps with its 3 tabs, and an offer placed and taken back; a wallet from 24 words and one from new words; a
message that comes in while no room is open; a name bought while its room is open and after it was left, and closing meanwhile; money and a message to a name; a site from a folder;
another program in front of a room; a notice of Windows and the click on it; one that has to wait for a film or for the curtain of a room, one that is lost with "Do not disturb" on, one behind which a room stands, and one closed with its X; the icon beside the clock, clicked with the mouse; closing while a payment is on its way; an offer that
somebody takes, up to the no; from one network to another and back; closing by the menu and by the icon, with a node of the picture's own and without; starting with Windows.
After every step the program must still run and answer, and what a job should have done is read where it was done: from the node, the list in the room, the clipboard, the page as a
browser gets it. The wallet's program is ended once in the middle of its work, to see that the picture logs it. Sentences that are drawn are looked for in the memory of the
program, letter by letter, and then on the screen, by Windows' own reader of pictures.
Written down and never red: what is left of the desktop beside an open room, and what becomes of a notice when a room is opened just after it.
Not tried here: a swap after the yes, which needs the other chain; a click on a notice in the list of Windows, a question or a warning of the desk as a notice, a locked computer (picture/self_test.h tries the rules for them); that the 24 words of a new wallet can be seen, since their window is kept out of every photo; the box
for the account, "Answer", "Back to the list" and the wheel in a room; the icon's lines for size, place, log and the state of the network. The program uses
the language, Windows the number format of the other one: a number that is read or written by what Windows says stands out.
It uses the mouse, the profile, the number format, the Run entry, "Do not disturb" and the place of the program's icon of whoever is signed in, and puts back what it finds. So it runs only on a computer that GitHub lends
for one job. Exit code 0: all of it went well.
"""
import array
import ctypes
import ctypes.wintypes as w
import difflib
import http.server
import json
import math
import os
import pathlib
import random
import re
import shutil
import socket
import subprocess
import sys
import threading
import time
import traceback
import unicodedata
import urllib.error
import urllib.request
import winreg

if (os.environ.get('GITHUB_ACTIONS'), os.environ.get('RUNNER_ENVIRONMENT')) != ('true', 'github-hosted'):
    sys.exit('only on a computer that GitHub lends for one job: it takes the mouse, the profile and settings of Windows')
sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent.parent / 'picture'))
import clicks as c  # noqa: E402  (it reads the same command line)

assert c.mouse and not c.check_build, 'the finished file, with --mouse'
language = sys.argv[sys.argv.index('--language') + 1]
assert language in ('tr', 'en')
profile = ctypes.create_unicode_buffer(260)
assert not ctypes.windll.shell32.SHGetFolderPathW(None, 0x28, None, 0, profile)  # asked as the program asks: it does not go by USERPROFILE
home, RUN = pathlib.Path(profile.value) / 'JJ', r'Software\Microsoft\Windows\CurrentVersion\Run'
assert os.path.samefile(profile.value, os.environ['USERPROFILE']), 'two profiles'
if home.exists() and any(x.name != 'yasayan-resim.ini' for x in home.iterdir()):
    sys.exit(f'{home} is in use: not on this computer')
desktop = ctypes.create_unicode_buffer(260)
assert not ctypes.windll.shell32.SHGetFolderPathW(None, 0x8010, None, 0, desktop)  # CSIDL_DESKTOPDIRECTORY, made if it is not there
site_folder = pathlib.Path(desktop.value) / 'jj-trial-site'
if site_folder.exists():
    sys.exit(f'{site_folder} is there already: this trial would remove it')
NET, SECOND, PASSWORD, NO_WINDOW = f'room-test-{language}', f'next-test-{language}', 'trial pass 1', 0x08000000
user, work = c.user, pathlib.Path(os.path.realpath(c.work))
c.work = work
os.environ['LOCALAPPDATA'] = str(work / 'state')
(work / 'JJ program').mkdir()  # a path with a space, as most have
exe = c.exe = pathlib.Path(shutil.copy(c.exe, work / 'JJ program' / 'jjnet.exe'))
log, ini = exe.with_name('jj-gunluk.txt'), home / 'yasayan-resim.ini'
ini_before = ini.read_bytes() if ini.exists() else None

user.SendMessageTimeoutW.argtypes = [w.HWND, w.UINT, w.WPARAM, w.LPARAM, w.UINT, w.UINT, ctypes.c_void_p]
user.GetMenuStringW.argtypes = [w.HMENU, w.UINT, w.LPWSTR, ctypes.c_int, w.UINT]
user.GetMenuItemRect.argtypes = [w.HWND, w.HMENU, w.UINT, ctypes.c_void_p]
user.GetMenuItemCount.argtypes = [w.HMENU]
user.IsWindowEnabled.argtypes = user.IsWindowVisible.argtypes = user.IsWindow.argtypes = [w.HWND]
user.IsChild.argtypes = [w.HWND, w.HWND]
user.GetWindowLongPtrW.argtypes, user.GetWindowLongPtrW.restype = [w.HWND, ctypes.c_int], ctypes.c_ssize_t
user.FindWindowExW.argtypes, user.FindWindowExW.restype = [w.HWND, w.HWND, w.LPCWSTR, w.LPCWSTR], w.HWND
user.SendInput.argtypes = [w.UINT, ctypes.c_void_p, ctypes.c_int]
EACH = ctypes.WINFUNCTYPE(w.BOOL, w.HWND, w.LPARAM)
user.EnumChildWindows.argtypes = [w.HWND, EACH, w.LPARAM]
user.GetClipboardData.argtypes, user.GetClipboardData.restype = [w.UINT], w.HANDLE
c.kernel.GlobalLock.argtypes, c.kernel.GlobalLock.restype, c.kernel.GlobalUnlock.argtypes = [w.HANDLE], ctypes.c_void_p, [w.HANDLE]
user.GetForegroundWindow.restype = user.GetShellWindow.restype = w.HWND
c.kernel.OpenProcess.argtypes, c.kernel.OpenProcess.restype = [w.DWORD, w.BOOL, w.DWORD], w.HANDLE
c.kernel.QueryFullProcessImageNameW.argtypes = [w.HANDLE, w.DWORD, w.LPWSTR, ctypes.c_void_p]
c.kernel.TerminateProcess.argtypes = [w.HANDLE, w.UINT]
c.kernel.CloseHandle.argtypes = [w.HANDLE]
c.kernel.VirtualAllocEx.argtypes, c.kernel.VirtualAllocEx.restype = [w.HANDLE, ctypes.c_void_p, ctypes.c_size_t, w.DWORD, w.DWORD], ctypes.c_void_p
c.kernel.WriteProcessMemory.argtypes = [w.HANDLE, ctypes.c_void_p, ctypes.c_void_p, ctypes.c_size_t, ctypes.c_void_p]
c.kernel.VirtualQueryEx.argtypes, c.kernel.VirtualQueryEx.restype = [w.HANDLE, ctypes.c_void_p, ctypes.c_void_p, ctypes.c_size_t], ctypes.c_size_t
c.kernel.ReadProcessMemory.argtypes = [w.HANDLE, ctypes.c_void_p, ctypes.c_void_p, ctypes.c_size_t, ctypes.c_void_p]
text_of = ctypes.WinDLL('user32').SendMessageW
text_of.argtypes, text_of.restype = [w.HWND, w.UINT, w.WPARAM, ctypes.c_void_p], ctypes.c_ssize_t

# what stands in the windows: confirm.h, jobs.h, network_window.h, swaps.h, tray.h, wallet.h
FIELD, PASS, TAB, MAIN, SETTING, LEAVE = 201, 210, 220, 230, 240, 2
STATE_OK, STATE_NET, YES_NO, YES_DO, YES_FIELD = 451, 454, 501, 502, 503
KEEP_NODE, STOP_NODE, NOT_NOW = 471, 472, 473
SWAP = dict(offers=601, swaps=602, new=603, main=604, hide=605, desk=606, back=607, way=608, coin=609, a1=612, a2=613, a3=614)
WALLET = dict(choose=101, p1=102, p2=103, show=104, main=105, cancel=106, word=107)
OFFER, ICON = 640, 600
ROOM, WALLET_WINDOW, YES, CLOSING, DESK, DIALOG = 'JJOda', 'JJKasa', 'JJOnay', 'JJKapanis', 'JJTakas', '#32770'
TITLES = {'tr': ['Kehribar', 'Turkuaz', 'Yeşil', 'Menekşe'], 'en': ['Amber', 'Turquoise', 'Green', 'Violet']}[language]


def watch(minutes=38):
    """a program that takes no message any more also stops this one, inside of Windows: that is red too, and not for the runner's time limit to find"""
    begun = time.time()
    while time.time() - watch.last < 400 and time.time() - begun < minutes * 60:  # less than its step or job has (windows.yml): cut off there, the screens and the logs of this run would be lost
        time.sleep(5)
    try:
        if time.time() - begun >= minutes * 60:
            c.said(False, f'it is done within {minutes} minutes', f'the time is over in "{trial.now}"')
        else:
            c.said(False, 'something goes on', f'nothing for 400 s in "{trial.now}": a window of the program takes no messages')
        shot()
    finally:  # nothing above may keep it: this is the only way out
        try:
            tidy()
        finally:
            os._exit(1)


def said(*all_, _said=c.said):
    watch.last = time.time()
    return _said(*all_)


c.said, watch.last = said, time.time()


class Red(Exception):
    """the rest of this trial needs what just went wrong"""


class Anew(Exception):
    """a known defect left something that only a new picture takes away: not red, but the rest of this trial is not done"""


def wait(good, seconds):
    """as clicks.py's until, for what is no matter of the program"""
    end = time.time() + seconds
    while not (x := good()) and time.time() < end:
        time.sleep(0.1)
    return x


# ---- looking
def text(h):
    b = ctypes.create_unicode_buffer(300)
    text_of(h, 0xD, 300, b)
    return b.value


def written():
    return log.read_text(encoding='utf-8', errors='replace') if log.exists() else ''


def inside(p):
    """what the parts of its windows say: beside a red trial it tells what the program answered"""
    out = []

    def one(h, _):
        asked = user.GetDlgCtrlID(h) - WALLET['word'] in (0, 1, 2)  # words of a new wallet
        if user.IsWindowVisible(h) and (t := text(h).strip()) and not asked and not user.GetWindowLongPtrW(h, -16) & 0x20:  # ES_PASSWORD
            out.append(t)
        return True
    for h in c.windows(p.pid).values():
        user.EnumChildWindows(h, EACH(one), 0)
    return ' | '.join(out)[-900:]


def shots():
    """what stands here is uploaded when a trial was red"""
    out = pathlib.Path(os.environ['RUNNER_TEMP']) / 'shots'
    out.mkdir(exist_ok=True)
    return out


def shot(n=[0]):
    n[0] += 1
    out = shots()
    try:
        subprocess.run(['powershell', '-NoProfile', '-Command', 'Add-Type -A System.Windows.Forms,System.Drawing;$s=[Windows.Forms.Screen]::PrimaryScreen.Bounds;$b=New-Object Drawing.Bitmap $s.Width,$s.Height;'
                        f"[Drawing.Graphics]::FromImage($b).CopyFromScreen(0,0,0,0,$b.Size);$b.Save('{out / f'{language}-{n[0]}.png'}')"], capture_output=True, timeout=60)
    except (OSError, subprocess.SubprocessError) as e:  # a picture less; what is red stays red for its own reason
        print('    no picture of the screen:', repr(e)[:200], flush=True)


def reader(o):
    """the part of a room that shows an answer or an opened record. It is hidden while the list has lines: after an error, or with nothing in the list, it stands there"""
    out = []

    def one(h, _):
        if user.GetWindowLongPtrW(h, -16) & 0x804 == 0x804:  # ES_READONLY, ES_MULTILINE
            out.append(h)
        return True
    user.EnumChildWindows(o, EACH(one), 0)
    assert len(out) == 1, f'{len(out)} parts of the room look like the one for answers'
    return out[0]


def lines_there(o):
    return not user.IsWindowVisible(reader(o))


def list_has_lines(p, o, what):
    step(p, what, lambda: lines_there(o), 90)


class REGION(ctypes.Structure):
    _fields_ = [('at', ctypes.c_size_t), ('whole', ctypes.c_size_t), ('first', w.DWORD), ('gap', w.DWORD), ('size', ctypes.c_size_t), ('state', w.DWORD), ('protect', w.DWORD), ('kind', w.DWORD), ('gap2', w.DWORD)]


HEAP, VARIABLES = 0x20000, 0x1000000  # MEM_PRIVATE, MEM_IMAGE


def memory(p, kind):
    """(address, bytes) of what the program can write to. What it draws is in no window's text, and a photo of the screen would have to be read"""
    at, r = 0, REGION()
    while c.kernel.VirtualQueryEx(p.process, at, ctypes.byref(r), ctypes.sizeof(r)):
        if r.state == 0x1000 and r.kind == kind and r.protect in (4, 8) and r.size <= 1 << 26:  # committed, writable
            b, n = ctypes.create_string_buffer(r.size), ctypes.c_size_t()
            if c.kernel.ReadProcessMemory(p.process, r.at, b, r.size, ctypes.byref(n)):
                yield r.at, b.raw[:n.value]
        at = r.at + r.size


def says(p, what, *parts):
    """a sentence that is drawn: the program has put it together, with at most a mark such as "ERROR: " between its parts, and it can be read on the screen"""
    whole = re.compile(b'.{0,40}?'.join(re.escape(x.encode('utf-16-le')) for x in parts), re.S)
    step(p, what, lambda: any(whole.search(b) for _, b in memory(p, HEAP)) or time.sleep(0.5), 60)
    seen = []
    step(p, '  and it can be read on the screen', lambda: readable(' '.join(parts), seen) or time.sleep(0.5), 20)


# Windows' own reader of pictures, on the screen made larger in three ways: small letters that are read wrong in one are often read right in another
READER = r'''param([int]$x, [int]$y, [int]$w, [int]$h, $file, [int]$turned)
[Console]::OutputEncoding = [Text.Encoding]::UTF8
$ErrorActionPreference = 'Stop'
Add-Type -A System.Drawing, System.Runtime.WindowsRuntime
$a = New-Object Drawing.Bitmap $w, $h
[Drawing.Graphics]::FromImage($a).CopyFromScreen($x, $y, 0, 0, $a.Size)
$null = [Windows.Media.Ocr.OcrEngine, Windows.Foundation, ContentType = WindowsRuntime], [Windows.Graphics.Imaging.BitmapDecoder, Windows.Foundation, ContentType = WindowsRuntime], [Windows.Storage.StorageFile, Windows.Storage, ContentType = WindowsRuntime]
$task = ([WindowsRuntimeSystemExtensions].GetMethods() | ? { $_.Name -eq 'AsTask' -and $_.GetParameters().Count -eq 1 -and $_.GetParameters()[0].ParameterType.Name -eq 'IAsyncOperation`1' })[0]
function Wait-For($o, $type) { $t = $task.MakeGenericMethod($type).Invoke($null, @($o)); $null = $t.Wait(20000); $t.Result }
$l = @([Windows.Media.Ocr.OcrEngine]::AvailableRecognizerLanguages)
if (!$l) { 'no reader'; exit }
foreach ($k in 2, 3, 4) {
  $b = New-Object Drawing.Bitmap ($w * $k), ($h * $k)
  $g = [Drawing.Graphics]::FromImage($b)
  $g.InterpolationMode = 'HighQualityBicubic'
  $c = New-Object Drawing.Imaging.ImageAttributes
  if ($turned) {
    $m = New-Object Drawing.Imaging.ColorMatrix
    foreach ($i in 0, 1, 2) { foreach ($j in 0, 1, 2) { $m."Matrix$i$j" = [single](-(0.299, 0.587, 0.114)[$i]) } }
    $m.Matrix40 = $m.Matrix41 = $m.Matrix42 = [single]1
    $c.SetColorMatrix($m)
  }
  $g.DrawImage($a, (New-Object Drawing.Rectangle 0, 0, $b.Width, $b.Height), 0, 0, $a.Width, $a.Height, 'Pixel', $c)
  $b.Save($file)
  $f = Wait-For ([Windows.Storage.StorageFile]::GetFileFromPathAsync($file)) ([Windows.Storage.StorageFile])
  $s = Wait-For ($f.OpenAsync('Read')) ([Windows.Storage.Streams.IRandomAccessStream])
  $d = Wait-For ([Windows.Graphics.Imaging.BitmapDecoder]::CreateAsync($s)) ([Windows.Graphics.Imaging.BitmapDecoder])
  $p = Wait-For ($d.GetSoftwareBitmapAsync()) ([Windows.Graphics.Imaging.SoftwareBitmap])
  $t = Wait-For ([Windows.Media.Ocr.OcrEngine]::TryCreateFromLanguage($l[0]).RecognizeAsync($p)) ([Windows.Media.Ocr.OcrResult])
  $s.Dispose()
  "read $($l[0].LanguageTag) $k"
  $t.Lines | % { $_.Text }
}
'''


def on_screen(x=0, y=0, width=None, height=None, turned=False):
    """what can be read in this part of the screen, once for each size. turned: in grey, with light and dark the other way round. The photo goes at once: it is not for the report"""
    script, photo = work / 'reader.ps1', work / 'reader.png'
    script.write_text(READER, encoding='utf-8-sig')
    try:
        r = subprocess.run(['powershell', '-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', str(script), *map(str, (x, y, width or user.GetSystemMetrics(0), height or user.GetSystemMetrics(1), photo, int(turned)))],
                           capture_output=True, timeout=60, creationflags=NO_WINDOW)
    finally:
        photo.unlink(missing_ok=True)
    out = re.split(r'(?m)^read \S+ \d\r?$', r.stdout.decode('utf-8', 'replace'))
    assert len(out) == 4, f'the screen cannot be read: {out[0]} {r.stderr.decode(errors="replace")[-600:]}'  # then none of this was tried, and that is no green
    return [' | '.join(x.split('\r\n')).strip(' |') for x in out[1:]]


def plain(t):
    """letters and digits alone, without their marks, and one for those that look the same to a reader who does not know the language: the runners' knows English only, and
    reads "için kayıt" as "isin kaytt", "trial-two" as "trial-üo" and "şu" as ";u". On both sides the same"""
    t = ''.join(x for x in unicodedata.normalize('NFKD', t.lower().replace('ı', 'i')) if not unicodedata.combining(x))
    t = re.sub('[^a-z0-9]', '', t.replace(';', 's').replace('tw', 'u'))
    return t.translate(str.maketrans('l1tcg5', 'iiisss'))


def alike(sentence, reading):
    """0 to 1: how much of it stands there. Each of its lines in one piece: between two lines the reader can put what stands beside them. That it is this sentence and no
    other, to the letter, the memory of the program has shown"""
    all_ = plain(reading)
    return min(max(difflib.SequenceMatcher(None, s, all_[i:i + len(s)], False).ratio() for i in range(0, max(1, len(all_) - len(s) + 1))) for s in map(plain, sentence.split('\n')) if s)


def readable(sentence, seen):
    of = [(alike(sentence, x), x) for x in on_screen()]
    if max(of)[0] < 0.85:  # it left out a whole address that stood there in light letters on dark, at each size and every time, and read it in dark letters on light
        of += [(alike(sentence, x), x) for x in on_screen(turned=True)]
    best = max(of)
    print('    read:', ', '.join(f'{n:.2f}' for n, _ in of), '' if best[0] >= 0.85 or best[0] in seen else best[1][-900:], flush=True)
    seen.append(best[0])
    return best[0] >= 0.85


def clipboard():
    if not user.OpenClipboard(None):
        return ''
    try:
        d = user.GetClipboardData(13)  # CF_UNICODETEXT
        at = d and c.kernel.GlobalLock(d)
        if not at:
            return ''
        t = ctypes.wstring_at(at)
        c.kernel.GlobalUnlock(d)
        return t
    finally:
        user.CloseClipboard()


def empty_clipboard():
    if user.OpenClipboard(None):
        user.EmptyClipboard()
        user.CloseClipboard()


def step(p, what, good, seconds=20):
    """good() must become true while the program runs"""
    x = c.until(p, good, seconds)
    ended = p.ended()
    if not c.said(bool(x) and ended is None, what, f'ended with {ended:#x}' if ended is not None else f'not within {seconds} s; windows: '
                  + ', '.join(f'{k} "{text(h)}"' for k, h in c.windows(p.pid).items()) + '; its log: ' + ' / '.join(written().splitlines()[-6:])):
        print('    it says:', inside(p) if ended is None else '', flush=True)
        shot()
        raise Red
    return x


def by_block(p, node, what, good, blocks=30, seconds=90):
    """what a block brings. Red only when so many blocks have come without it and the time is over too: a slow chain is no fault, and one that stands still is said to stand still"""
    before, begun = node.height(), time.time()
    c.until(p, lambda: good() or (node.height() >= before + blocks and time.time() - begun > seconds), 360)  # less than what watch() takes for a standstill
    print(f'    {node.height() - before} blocks came in {time.time() - begun:.0f} s', flush=True)
    return step(p, what, good, 1)


def main_window(p):
    """also while it is hidden: an open room takes the place of the picture"""
    h, pid = None, w.DWORD()
    while h := user.FindWindowExW(None, h, c.main, None):
        user.GetWindowThreadProcessId(h, ctypes.byref(pid))
        if pid.value == p.pid:
            return h


def answers(p, what):
    """it did not end, and its windows take messages"""
    h = main_window(p)
    assert h, 'the program has no main window'
    out, t = ctypes.c_size_t(), time.time()
    step(p, what, lambda: user.SendMessageTimeoutW(h, 0, 0, 0, 2, 10000, ctypes.byref(out)), 10)
    if time.time() - t > 2:
        print(f'    it answered after {time.time() - t:.0f} s', flush=True)


def window(p, name, seconds=20):
    return step(p, f'  {name} is there', lambda: c.windows(p.pid).get(name), seconds)


def gone(p, name, seconds=20):
    closed = lambda: name not in c.windows(p.pid)  # noqa: E731
    try:
        step(p, f'  {name} is closed', closed, seconds)
    except Red:
        in_the_way(p, None, closed)
        raise


def file_of(pid):
    """the name of a program's file, also of one of Windows itself"""
    process = c.kernel.OpenProcess(0x1000, False, pid)  # PROCESS_QUERY_LIMITED_INFORMATION
    if not process:
        return f'error {ctypes.get_last_error()}'
    try:
        b, n = ctypes.create_unicode_buffer(600), w.DWORD(600)
        return b.value.rpartition('\\')[2] if c.kernel.QueryFullProcessImageNameW(process, 0, b, ctypes.byref(n)) else f'error {ctypes.get_last_error()}'
    finally:
        c.kernel.CloseHandle(process)


def whose(h):
    """a window as a report names it: its class, title and place, and the program that it belongs to"""
    if not h:
        return 'nothing'
    b, pid, r = ctypes.create_unicode_buffer(80), w.DWORD(), w.RECT()
    user.GetClassNameW(h, b, 80)
    user.GetWindowThreadProcessId(h, ctypes.byref(pid))
    user.GetWindowRect(h, ctypes.byref(r))
    return f'{b.value} "{text(h)}" of {file_of(pid.value)} {pid.value} at {r.left},{r.top},{r.right},{r.bottom}'


def in_the_way(p, d, good):
    """after a red step, for the report alone: what lies over the part d that could not be pressed, who has the keyboard, and whether it is good after all while the mouse
    moves. Windows does not count the time of a notice while nobody uses the computer, and a trial that only waits looks like that"""
    if p.ended() is not None:
        return
    if d:
        print(f'    at the middle of what was to be pressed lies {whose(user.GetAncestor(user.WindowFromPoint(w.POINT(*middle(d))), 2))}; it is {"enabled" if user.IsWindowEnabled(d) else "grey"}', flush=True)
    print(f'    the program is {p.pid}; the keyboard is with {whose(user.GetForegroundWindow())}; windows of Windows: {[whose(h) for h, _ in core_windows()]}', flush=True)
    begun = time.time()
    while not (well := good()) and time.time() - begun < 30:
        user.mouse_event(1, 2 if int(time.time() * 4) % 2 else -2, 0, 0, None)  # MOUSEEVENTF_MOVE
        time.sleep(0.25)
    print(f'    with a mouse that moves: {f"good after {time.time() - begun:.0f} s" if well else "not within 30 s"}; windows of Windows: {[t for _, t in core_windows()]}', flush=True)


# ---- mouse and keyboard
def middle(h):
    r = w.RECT()
    user.GetWindowRect(h, ctypes.byref(r))
    return (r.left + r.right) // 2, (r.top + r.bottom) // 2


def press_at(x, y):
    user.SetCursorPos(x, y)
    time.sleep(0.15)
    press_here()


def press_here():
    for flag in (2, 4):
        user.mouse_event(flag, 0, 0, 0, None)
        time.sleep(0.05)
    time.sleep(0.15)


def pressable(h, no):
    """to be asked again and again: a part of a window, once it can be pressed. Seen, not grey, nothing lies above it, and it stands still (a new sentence in a room moves
    what is below it)"""
    stood = [None, 0]

    def ready():
        d = user.GetDlgItem(h, no)
        if not (d and user.IsWindowVisible(d) and user.IsWindowEnabled(d) and user.WindowFromPoint(w.POINT(*middle(d))) == d):
            return stood.__setitem__(0, None)
        if stood[0] != (at := middle(d)):
            stood[:] = at, time.time()
        return time.time() - stood[1] > 0.35 and d
    return ready


def control(p, h, no, what='', seconds=30):
    ready = pressable(h, no)
    try:
        return step(p, f'  {what or no} can be pressed', ready, seconds)
    except Red:
        in_the_way(p, user.GetDlgItem(h, no), ready)
        raise


def press(p, h, no, what='', seconds=30):
    press_at(*middle(control(p, h, no, what, seconds)))


def press_until(p, h, no, what, done):
    """for a button beside which the wallet's program can still work: the picture takes no click then. It is pressed again, but only while its effect has not come"""
    control(p, h, no, what)
    for _ in range(5):
        ready = pressable(h, no)
        d = c.until(p, lambda: done() or ready(), 10)
        if done():
            return
        if d:
            press_at(*middle(d))
        if c.until(p, done, 4):
            return


class INPUT(ctypes.Structure):  # the keyboard's part of it, with the size of the whole (40)
    _fields_ = [('type', w.DWORD), ('gap', w.DWORD), ('vk', w.WORD), ('scan', w.WORD), ('flags', w.DWORD), ('time', w.DWORD), ('gap2', w.DWORD), ('more', ctypes.c_size_t), ('rest', ctypes.c_byte * 8)]


def key(vk=0, letter=0):
    for up in (0, 2):
        i = INPUT(type=1, vk=vk, scan=letter, flags=up | (4 if letter else 0))
        assert user.SendInput(1, ctypes.byref(i), ctypes.sizeof(i)) == 1, ctypes.get_last_error()
        time.sleep(0.006)


def write(t):
    for x in t:
        key(0x0D) if x == '\n' else key(letter=ord(x))


def fill(p, h, no, t, what=''):
    d = control(p, h, no, what)
    press_at(*middle(d))
    user.SendMessageW(d, 0xB1, 0, -1)  # what stands in it is replaced
    write(t) if t else key(0x2E)
    step(p, f'  {what or no} takes what is typed', lambda: text_of(d, 0xE, 0, None) == len(t.replace('\n', '\r\n')))


def dialog(p):
    """a window of Windows itself: what is typed goes to whoever is in front"""
    window(p, DIALOG)
    step(p, '  and in front', lambda: user.GetForegroundWindow() == c.windows(p.pid).get(DIALOG))


class LINE(ctypes.Structure):  # TVITEMW
    _fields_ = [('mask', w.UINT), ('item', ctypes.c_void_p), ('state', w.UINT), ('of_state', w.UINT), ('text', ctypes.c_void_p), ('longest', ctypes.c_int), ('image', ctypes.c_int),
                ('image_selected', ctypes.c_int), ('children', ctypes.c_int), ('more', ctypes.c_ssize_t)]


def chosen_folder(p, tree):
    """what is selected in Windows' list of folders. It is another program's list: question and answer lie in the memory of that one"""
    at, n = c.kernel.VirtualAllocEx(p.process, None, 4096, 0x3000, 4), ctypes.c_size_t()  # small, and gone with the program
    q, b = LINE(mask=1, item=text_of(tree, 0x110A, 9, 0), text=at + 1024, longest=260), ctypes.create_unicode_buffer(261)  # TVM_GETNEXTITEM, TVGN_CARET
    if not at or not q.item or not c.kernel.WriteProcessMemory(p.process, at, ctypes.byref(q), ctypes.sizeof(q), ctypes.byref(n)) or not text_of(tree, 0x113E, 0, at):  # TVM_GETITEMW
        return None
    c.kernel.ReadProcessMemory(p.process, at, ctypes.byref(q), ctypes.sizeof(q), ctypes.byref(n))
    c.kernel.ReadProcessMemory(p.process, q.text, b, 520, ctypes.byref(n))
    return b.value


def choose_folder(p, name):
    """down the list, as with the keyboard, until the folder is the selected one: whatever else would be published if Enter came at another line. Then Enter, which is the
    dialog's OK. The dialog takes over what is selected only when the keys have rested for a moment: if that was at a line that is no folder ("Libraries"), OK stays grey for
    0.4 s at the folder too, and an Enter in that time is lost. So it is pressed once OK can be used"""
    trees, d = [], c.windows(p.pid)[DIALOG]

    def one(h, _):
        b = ctypes.create_unicode_buffer(50)
        user.GetClassNameW(h, b, 50)
        if b.value == 'SysTreeView32':
            trees.append(h)
        return True
    user.EnumChildWindows(d, EACH(one), 0)
    c.said(len(trees) == 1, '  the dialog has a list of folders', f'{len(trees)}')
    press_at(*middle(trees[0]))
    key(0x24)  # Home
    time.sleep(0.5)
    passed = []
    while (x := chosen_folder(p, trees[0])) != name and len(passed) < 100:
        passed.append(x)
        key(0x28)
        time.sleep(0.1)
    if not c.said(x == name, '  the folder is selected in it', f'{passed[:40]}'):
        raise Red
    grey, begun = not user.IsWindowEnabled(user.GetDlgItem(d, 1)), time.time()
    control(p, d, 1, 'OK of the dialog')
    print(f'    pressed: Enter, with "{chosen_folder(p, trees[0])}" selected after {len(passed)} others, {time.time() - begun:.1f} s after it was; OK was {"grey" if grey else "ready"} then', flush=True)
    key(0x0D)
    try:
        gone(p, DIALOG)
    except Red:
        print(f'    selected: "{chosen_folder(p, trees[0])}"; OK can be used: {bool(user.IsWindowEnabled(user.GetDlgItem(d, 1)))}; the dialog is in front: {user.GetForegroundWindow() == d}', flush=True)
        raise


def alt_tab():
    for vk, up in ((0x12, 0), (0x09, 0), (0x09, 2), (0x12, 2)):
        i = INPUT(type=1, vk=vk, flags=up)
        assert user.SendInput(1, ctypes.byref(i), ctypes.sizeof(i)) == 1, ctypes.get_last_error()
        time.sleep(0.15)


# ---- node and wallet
def free_port(given=set()):
    """above the ports that the setup gives to users, below those that Windows gives to connections; a node opens its sites ten ports higher"""
    while True:
        port = random.randrange(10100, 30000)  # not 10080, for its sites neither: browsers refuse it
        if port in given or port + 10 in given:
            continue
        with socket.socket() as a, socket.socket() as b:
            try:
                a.bind(('127.0.0.1', port))
                b.bind(('127.0.0.1', port + 10))
            except OSError:
                continue
        given.update((port, port + 10))
        return port


def ask(port, path, body=None):
    try:
        return json.loads(urllib.request.urlopen(f'http://127.0.0.1:{port}{path}', body and json.dumps(body).encode(), timeout=5).read())
    except (OSError, ValueError):
        return {}


def jjnet(*command, record=None, good=True):
    more = {'JJ_INPUT': 'json'} if record is not None else {}
    r = subprocess.run([str(exe), *map(str, command)], input=json.dumps(record).encode() if record is not None else None, stdin=None if record is not None else subprocess.DEVNULL, capture_output=True,
                       timeout=120, creationflags=NO_WINDOW, env={**os.environ, **more})
    assert not good or r.returncode == 0, (command, r.returncode, r.stderr[-500:])
    return r.stdout.decode()


nodes, own_nodes = [], []  # the programs of the nodes that the trials started; folder and port of those that the picture started
raw = {}  # a jj1 address, as the picture shows and takes it: the same as the node keeps it


class Node:
    def __init__(self, folder, port, *options):
        self.folder, self.port = folder, port
        self.out = open(work / f'node-{port}.txt', 'ab')
        self.p = subprocess.Popen([str(exe), 'node', '--port', str(port), '--data', str(folder), '--name', 'trial', '--discovery', '0', '--rate', '4000', *options], stdout=self.out, stderr=self.out,
                                  stdin=subprocess.DEVNULL, creationflags=NO_WINDOW | c.IDLE)
        nodes.append(self.p)
        end = time.time() + 90
        while not self.status():
            assert self.p.poll() is None and time.time() < end, f'the node: {self.p.poll()} {(work / f"node-{port}.txt").read_text(errors="replace")[-1500:]}'
            time.sleep(0.3)

    def status(self):
        return ask(self.port, '/status')

    def height(self):
        return self.status().get('yukseklik', 0)

    def miner(self):
        """threads, and only while the computer is idle: said only to who can read the node's key"""
        m = ask(self.port, '/miner', {'anahtar': (self.folder / 'kapi-anahtari.txt').read_text().strip()}).get('miner') or {}
        return m.get('threads'), m.get('onlyIdle')

    def mines(self, on, reward=None):
        """without blocks nothing that waits for one can end. reward: for whom from now on"""
        ask(self.port, '/mine', {'anahtar': (self.folder / 'kapi-anahtari.txt').read_text().strip(), 'on': on, 'reward': reward})
        assert wait(lambda: (x := self.status()).get('mining') is on and (reward is None or x.get('odul') == raw[reward]), 20), f'the node mines, and for whom, as it was told: {on}, {reward}'

    def found_by(self, address):
        """how many blocks of the chain"""
        n, at, height = 0, self.status()['tepe'], 0
        while height != 1:
            b = ask(self.port, '/block/' + at)
            assert b, f'the node does not give the block below {height}'
            n, at, height = n + (b['kazan'] == raw[address]), b['onceki'], b['yukseklik']
        return n

    def offers(self):
        return [x['offer'] for x in ask(self.port, '/offers').get('offers', []) if x['offer']['jj']]

    def has(self, address):
        return ask(self.port, '/balance/' + raw[address]).get('bakiye', 0)

    def stop(self):
        self.p.kill()
        self.p.wait()


# ---- the picture
opened = []


def picture(*options, line=None):
    p = c.run(line or [str(exe), 'picture', *map(str, options)])
    opened.append(p)
    step(p, 'the picture opens', lambda: c.windows(p.pid).get(c.main))
    time.sleep(1.5)
    return p


def is_ours(process):
    b, n = ctypes.create_unicode_buffer(1000), w.DWORD(1000)
    return bool(c.kernel.QueryFullProcessImageNameW(process, 0, b, ctypes.byref(n))) and os.path.normcase(os.path.realpath(b.value)) == os.path.normcase(exe)


def next_picture(old):
    """the one that the picture starts for another network: it is found by its window, and runs the copy of the program that only this trial has"""
    pid, end = w.DWORD(), time.time() + 60
    while time.time() < end:
        h = None
        while h := user.FindWindowExW(None, h, c.main, None):
            user.GetWindowThreadProcessId(h, ctypes.byref(pid))
            if pid.value != old.pid:
                p = c.PROCESS()
                p.pid, p.process = pid.value, c.kernel.OpenProcess(0x1FFFFF, False, pid.value)
                assert p.process, ctypes.get_last_error()
                if not is_ours(p.process):
                    c.kernel.CloseHandle(p.process)
                    continue
                opened.append(p)
                step(p, 'the picture for the other network opens', lambda: c.windows(p.pid).get(c.main))
                time.sleep(1.5)
                return p
        time.sleep(0.2)
    c.said(False, 'the picture for the other network opens', 'there is no second one')
    shot()
    raise Red


def body(p):
    return step(p, '  the picture is there', lambda: c.windows(p.pid).get(c.main))


def clicked(p, click, name, times=3):
    """the picture is made of pixels that move, and a click between them goes to the desktop: whoever sees that clicks again"""
    for _ in range(times):
        click()
        if h := c.until(p, lambda: c.windows(p.pid).get(name), 4):
            return h
        at, of = w.POINT(), ctypes.create_unicode_buffer(80)
        user.GetCursorPos(ctypes.byref(at))
        under, h = user.WindowFromPoint(at), main_window(p)
        user.GetClassNameW(under, of, 80)
        print(f'    no {name} yet. Under the mouse at {at.x},{at.y}: {of.value} "{text(under) if under else ""}"; the picture is '
              + ('gone' if not h else f'{"seen" if user.IsWindowVisible(h) else "hidden"}, {"enabled" if user.IsWindowEnabled(h) else "disabled"}'), flush=True)
    return window(p, name, 1)


def menu(p):
    """the menu of the right button: its window's handle for Windows, and its lines"""
    return lines_of(clicked(p, lambda: c.click(body(p), True, True), c.MENU))


def lines_of(at):
    m = user.SendMessageW(at, 0x1E1, 0, 0)
    lines, b = [], ctypes.create_unicode_buffer(300)
    for i in range(user.GetMenuItemCount(m)):
        user.GetMenuStringW(m, i, b, 300, 0x400)
        lines.append(b.value)
    return m, lines


def choose(m, i):
    """a line of an open menu, once nothing lies over it: a click on a notice that is just going would not reach the menu"""
    r, name = w.RECT(), ctypes.create_unicode_buffer(80)
    assert user.GetMenuItemRect(None, m, i, ctypes.byref(r)), ctypes.get_last_error()
    at = (r.left + r.right) // 2, (r.top + r.bottom) // 2

    def free():
        name.value = ''
        user.GetClassNameW(user.WindowFromPoint(w.POINT(*at)), name, 80)
        return name.value == c.MENU
    begun = time.time()
    if not wait(free, 10):
        c.said(False, 'a line of the menu can be pressed', f'over it lies {whose(user.GetAncestor(user.WindowFromPoint(w.POINT(*at)), 2))}')
        shot()
        raise Red
    if time.time() - begun > 0.1:
        print(f'    the line of the menu was free after {time.time() - begun:.1f} s', flush=True)
    press_at(*at)


def icon(p):
    time.sleep(0.5)
    if 'JJTepsi' not in c.windows(p.pid):
        c.icon(c.LEFT)(body(p))
    return window(p, 'JJTepsi')


def point_of(h, n):
    """a pixel of a line of this colour that takes the mouse now"""
    width, height = user.GetSystemMetrics(0), user.GetSystemMetrics(1)
    for r in range(int(70 * height / c.units()) + 8, height // 2 - 4):
        for a in (12, 25, 38, 51, 64, 77):
            x, y = width // 2 + int(r * math.cos(math.radians(90 * n + a))), height // 2 + int(r * math.sin(math.radians(90 * n + a)))
            if user.WindowFromPoint(w.POINT(x, y)) == h:
                return x, y


def room(p, n):
    """the mouse on a line of this colour: its room, by its title"""
    h = body(p)
    c.place(h, True)
    point = lambda: point_of(h, n)  # noqa: E731

    def click():
        for _ in range(20):
            at = c.until(p, lambda: ROOM in c.windows(p.pid) or point(), 10)
            if at in (None, True):  # no point of it, or the room of the click before has come after all
                return
            user.SetCursorPos(*at)
            time.sleep(0.15)
            if user.WindowFromPoint(w.POINT(*at)) == h:  # the pixel is still there
                return press_here()
    return arrived(p, clicked(p, click, ROOM, 6), n)


def arrived(p, o, n):
    step(p, f'the room of {TITLES[n]} opens', lambda: text(o).startswith(TITLES[n]))
    control(p, o, MAIN, 'its main button')
    time.sleep(1.2)
    # the room of messages opens at the inbox as long as one is unread
    tab.at = 1 if n == 1 and text(user.GetDlgItem(o, MAIN)) == {'tr': 'Mesajları oku', 'en': 'Read messages'}[language] else 0
    return o


def leave(p, o):
    press(p, o, LEAVE, 'the way out')
    gone(p, ROOM)
    answers(p, '  and the picture goes on')


def tab(p, o, n, name):
    """each tab has its own words on the main button. The room takes no click while the wallet's program works for it: then it is pressed again"""
    words = lambda: text(user.GetDlgItem(o, MAIN))  # noqa: E731
    before = words()
    for _ in range(5):
        press(p, o, TAB + n, f'the tab {name}')
        if tab.at == n or c.until(p, lambda: words() != before, 4):
            break
    c.said(tab.at == n or words() != before, f'the tab {name} is open', words())
    tab.at = n
    time.sleep(0.6)


def main_button(p, o, name):
    press(p, o, MAIN, f'the main button of {name}')
    answers(p, f'the main button of {name}')


def ended(p, what, seconds=30):
    code = p.ended(seconds * 1000)
    c.said(code == 0, what, f'still runs after {seconds} s; windows: {list(c.windows(p.pid))}' if code is None else f'ended with {code:#x}')
    if code is None:
        shot()
        p.stop()


def agree(p, o, typed, yes=True, wrong=None):
    """the last check before something is sent: the button is grey until the same is typed again"""
    h = window(p, YES, 60)
    if wrong:
        fill(p, h, YES_FIELD, wrong, 'the field with another text')
        time.sleep(1.3)
        c.said(not user.IsWindowEnabled(user.GetDlgItem(h, YES_DO)), f'  "{wrong}" is no yes')
    fill(p, h, YES_FIELD, typed, 'the field of the last check')
    control(p, h, YES_DO, 'the yes')
    press(p, h, YES_DO if yes else YES_NO, 'the yes' if yes else 'the no')
    gone(p, YES)


# ---- the trials
def language_of_the_program():
    """in its own window, as a user changes it. What Windows itself says about its language is that of the runner's image"""
    p = picture('--ag', free_port())
    line, wanted = ICON + 13, {'tr': 'Türkçe', 'en': 'English'}[language]
    t = icon(p)
    if not text(control(p, t, line)).endswith(wanted):
        press(p, t, line, 'the line for the language')
        time.sleep(1)
    step(p, f'the program speaks {wanted}', lambda: text(user.GetDlgItem(icon(p), line)).endswith(wanted))
    press(p, icon(p), ICON + 9, 'close')
    ended(p, 'closed by the icon, without a node')


def a_new_wallet(p, words, keystore):
    """from the amber room of a network without a wallet: new words, and going back; then the words of a file: one is missing, which is said and makes no wallet, then all 24"""
    o = room(p, 0)
    press(p, o, MAIN, 'make a wallet')
    k = window(p, WALLET_WINDOW)
    press(p, k, WALLET['main'], 'a new wallet')
    time.sleep(2)
    press(p, k, WALLET['main'], 'written down')
    for i in range(3):
        fill(p, k, WALLET['word'] + i, 'wrong', f'word {i + 1}')
    press(p, k, WALLET['main'], 'go on')
    answers(p, 'three wrong words')
    press(p, k, WALLET['cancel'], 'back to the words')
    time.sleep(0.5)
    press(p, k, WALLET['cancel'], 'give up')
    gone(p, WALLET_WINDOW)
    c.said(not keystore.exists(), 'and no wallet was made')
    press(p, o, MAIN, 'make a wallet')
    k = window(p, WALLET_WINDOW)
    press(p, k, WALLET['choose'], 'I have 24 words')
    time.sleep(0.5)
    short = words.with_name('short.txt')
    short.write_text(words.read_text().strip().rsplit(' ', 1)[0])

    def file(f):
        press(p, k, WALLET['choose'], 'choose a file')
        dialog(p)
        time.sleep(1.5)
        write(str(f) + '\n')
        gone(p, DIALOG)
        fill(p, k, WALLET['p1'], PASSWORD, 'the password')
        fill(p, k, WALLET['p2'], PASSWORD, 'the password again')
    file(short)
    press(p, k, WALLET['main'], 'make the wallet')
    says(p, 'a file with 23 words is refused, and the window has the reason', *{'tr': ('Cüzdan kurulamadı. ', 'Dosyada 24 kelimeden az var.'), 'en': ('The wallet could not be set up. ', 'The file holds fewer than 24 words.')}[language])
    c.said(not keystore.exists(), 'and no wallet was made')
    file(words)
    press(p, k, WALLET['show'], 'show it')
    press(p, k, WALLET['show'], 'hide it')
    press(p, k, WALLET['main'], 'make the wallet')
    step(p, 'the wallet of the 24 words is made', keystore.exists, 60)
    press_until(p, k, WALLET['main'], 'done', lambda: WALLET_WINDOW not in c.windows(p.pid))
    gone(p, WALLET_WINDOW)
    leave(p, o)


def three_asked(p):
    """{address: three numbers} for all places among the program's variables that could be the three words it asks for: the numbers go up, and there are 24 words"""
    out = {}
    for at, b in memory(p, VARIABLES):
        a = array.array('i', b[:len(b) // 4 * 4])
        for i in range(len(a) - 2):
            if 0 <= a[i] < a[i + 1] < a[i + 2] < 24:
                out[at + 4 * i] = tuple(a[i:i + 3])
    return out


def wallet_of_new_words(p, keystore, network):
    """to its end. The 24 words are drawn and kept out of every photo of the screen: they, and which three are asked for, are read in the memory of the program, which is ours.
    What a user can read, this does not show. The three that are typed stand in plain fields: they are not printed, but the photo of a red step can show them. The wallet is
    thrown away, on a network that ends with this trial"""
    list_ = set((pathlib.Path(__file__).resolve().parent.parent / 'assets' / 'bip39-english.txt').read_text().split())

    def words():
        found = {x.decode() for _, b in memory(p, HEAP) for x in re.findall(rb'(?<![a-z])(?:[a-z]{3,8} ){23}[a-z]{3,8}(?![a-z])', b)}
        return {x for x in found if list_.issuperset(x.split())}
    o = room(p, 0)
    press(p, o, MAIN, 'make a wallet')
    k = window(p, WALLET_WINDOW)
    before = words()
    press(p, k, WALLET['main'], 'a new wallet')
    new = step(p, 'the program has 24 new words', lambda: words() - before, 30)
    c.said(len(new) == 1, 'and no others', f'{len(new)}')
    word = new.pop().split()
    seen, same = [], set()
    while len(seen) < 8 and not (len(seen) >= 4 and len(same) == 1):  # it asks for three others each time: only their place changes with every look
        if seen:
            press(p, k, WALLET['cancel'], 'back to the words')
            time.sleep(0.5)
        press(p, k, WALLET['main'], 'written down')
        control(p, k, WALLET['word'], 'the first of the three words')
        seen.append(three_asked(p))
        # each of the three has changed: a number that always stands the same beside them would make a second place, one step before or after the right one
        same = {seen[-1][x] for x in seen[-1] if all(x in s for s in seen) and all(len({s[x][i] for s in seen}) > 1 for i in range(3))}
    if not c.said(len(same) == 1, 'it is known which words are asked for', f'{len(same)} answers after {len(seen)} looks'):
        raise Red
    for i, n in enumerate(same.pop()):
        fill(p, k, WALLET['word'] + i, word[n], f'word {i + 1} of the three')
    press(p, k, WALLET['main'], 'go on')
    fill(p, k, WALLET['p1'], PASSWORD, 'the password')
    fill(p, k, WALLET['p2'], PASSWORD, 'the password again')
    c.said(not keystore.exists(), 'until here no wallet was made')
    press(p, k, WALLET['main'], 'make the wallet')
    step(p, 'the wallet of the new words is made', keystore.exists, 60)
    step(p, 'and its program ended well', lambda: re.search(rf'(?:kurulum|set up) \((?:yeni|new)\), (?:ag|network) {network}: (?:oldu|done)', written()), 60)
    press_until(p, k, WALLET['main'], 'done', lambda: WALLET_WINDOW not in c.windows(p.pid))
    gone(p, WALLET_WINDOW)
    file, aside = work / 'new-words.txt', work / 'new-words.json'
    file.write_text(' '.join(word))
    jjnet(record={'parola': PASSWORD, 'kalan': ['restore'], 'sec': {'file': str(file), 'keystore': str(aside), 'network': network}})
    c.said(json.loads(aside.read_text())['adresler'][0] == json.loads(keystore.read_text())['adresler'][0], 'the words that were shown give the same wallet again')
    leave(p, o)


class ICON_OF(ctypes.Structure):  # NOTIFYICONDATAW
    _fields_ = [('size', w.DWORD), ('window', w.HWND), ('no', w.UINT), ('changes', w.UINT), ('message', w.UINT), ('icon', w.HICON), ('tip', w.WCHAR * 128), ('state', w.DWORD), ('of_state', w.DWORD),
                ('info', w.WCHAR * 256), ('version', w.UINT), ('title', w.WCHAR * 64), ('flags', w.DWORD), ('guid', ctypes.c_byte * 16), ('large', w.HICON)]


def beside_a_node(p, node, address, watched):
    """what the picture says about a node that it did not start is what the node says"""
    step(p, 'it hears the node', lambda: re.search(rf'(?:kapi|port) {node.port}\b', written()))
    # a change of an icon that changes nothing is taken only if there is one of this window with this number. For the place of one among the hidden ones Windows Server 2022 gives none
    icon_is = lambda no: ctypes.windll.shell32.Shell_NotifyIconW(1, ctypes.byref(ICON_OF(ctypes.sizeof(ICON_OF), main_window(p), no)))  # noqa: E731  NIM_MODIFY
    step(p, 'Windows has its icon', lambda: icon_is(1))
    c.said(not icon_is(2), 'and says no for one that is not there')

    # not the address that this node mines for: the picture need not say anything there about blocks that are its own. The whole sentence has to come, since other lines name the other computer too
    def by_the_node():
        """asked anew for each look: the block that the node was searching when its reward went to another address may still be one for this one"""
        found, holds = node.found_by(watched), node.has(watched)
        whole_part, rest = divmod(holds, 10 ** 8)
        sum_ = f'{whole_part:,}.{rest // 10 ** 6:02} JJ'
        if language == 'tr':
            sum_ = sum_.translate({ord(','): '.', ord('.'): ','})
        return found, holds, {'tr': rf'Öbür bilgisayar bugüne kadar {found} blok buldu, ödülü {re.escape(sum_)}\. Bugün \d+ blok\. Cüzdanında şimdi {re.escape(sum_)} var\.',
                              'en': rf'The other computer has found {found} blocks so far, rewards {re.escape(sum_)}\. Today: \d+ blocks\. Its wallet now holds {re.escape(sum_)}\.'}[language]
    found, holds, row = by_the_node()
    c.said(found > 0 and holds > 0, 'the watched address has found blocks', f'{found} {holds}')

    def said_now():
        nonlocal row
        row = by_the_node()[2]
        before = node.height()
        m, lines = menu(p)
        after = node.height()
        key(0x1B)
        gone(p, c.MENU)
        n = re.match(r'(\d+)', lines[0])
        whole = '\n'.join(lines)
        seen[:] = f'{before}..{after}', *lines[:8]
        good = n and before - 3 <= int(n[1]) <= after and NET in whole and address[:12] in whole and any(re.fullmatch(row, x) for x in lines)
        return good or time.sleep(1)
    seen = []
    try:
        step(p, 'height, network, reward address and the watched address stand in the menu', said_now, 60)
    except Red:
        print('    the menu:', ' | '.join(seen), flush=True)
        print('    looked for:', row, flush=True)
        raise
    before = node.height()
    step(p, 'blocks go on, and so does the picture', lambda: node.height() >= before + 5, 60)
    s = clicked(p, lambda: c.click(body(p), False, True), c.NETWORK)
    press(p, s, STATE_NET, 'choose a network')
    window(p, c.MENU)
    key(0x1B)
    gone(p, c.MENU)
    press(p, s, STATE_OK, 'ok')
    gone(p, c.NETWORK)


def line_of_the_list(o, down, right=80):
    """the lines are drawn, they are no windows: a click so far below the beginning of the list, and right of it"""
    r = w.RECT()
    user.GetWindowRect(o, ctypes.byref(r))
    s = min((r.right - r.left) / 1920, (r.bottom - r.top) / 1080)
    press_at(r.left + int((154 + right) * s), r.top + int((448 + down) * s))


def copies(p, o, what, lines, address):
    """a click on one of these lines copies this address. The picture takes no click while the wallet's program works for it, so it is clicked again"""
    c.said(clipboard() != address, '  the address is not in the clipboard yet')
    for _ in range(5):
        for down in lines:
            line_of_the_list(o, down)
            if c.until(p, lambda: clipboard() == address, 3 / len(lines)):
                break
        else:
            continue
        break
    step(p, what, lambda: clipboard() == address, 5)


def amber(p, node, mine, other):
    o = room(p, 0)
    main_button(p, o, 'send, with nothing typed')
    # the decimal mark is that of the language, whatever Windows has; what could be read in two ways is refused
    amount, unclear = {'tr': ('1,5', '1.500'), 'en': ('1.5', '1,5')}[language]

    def send(a):
        fill(p, o, FIELD, other, 'recipient')
        fill(p, o, FIELD + 1, a, 'amount')
        fill(p, o, PASS, PASSWORD, 'password')
        press(p, o, MAIN, 'send')
    send(unclear)
    time.sleep(5)
    if c.windows(p.pid).get(YES):
        c.said(False, f'"{unclear}" is refused as an amount', 'it was taken')
        press(p, c.windows(p.pid)[YES], YES_NO, 'the no')
        gone(p, YES)
    else:
        c.said(True, f'"{unclear}" is refused as an amount')
    answers(p, 'an amount that is refused')
    send(amount)
    agree(p, o, amount, yes=False, wrong='1')
    time.sleep(3)
    c.said(node.has(other) == 0, 'after a no nothing is sent', f'{node.has(other)}')
    send(amount)
    agree(p, o, amount)
    by_block(p, node, f'after a yes {amount} JJ are at the recipient', lambda: node.has(other) == 150000000)
    for n, name in ((1, 'balance'), (2, 'history')):
        tab(p, o, n, name)
        main_button(p, o, name)
        if name == 'balance':
            list_has_lines(p, o, 'the balance has lines')
            copies(p, o, 'a click on the first account copies its address', [20], mine)
        else:  # the lines of the balance stand there until those of the history come. The recipient is in no line of the balance; which line has the payment is not certain
            copies(p, o, 'the history has the payment: a click on it copies the address of the recipient', [41, 123, 205, 287], other)
        answers(p, f'the lines of the {name}')
    tab(p, o, 3, 'mining')
    mines = lambda: node.status().get('mining')  # noqa: E731
    c.said(mines() is True, 'the node mines', f'{mines()}')
    time.sleep(13)  # the picture looks for the folders of its nodes every twelve seconds: from there it has the key
    stop, start, yes = {'tr': ('Kazmayı durdur', 'Kazmaya başla', 'Evet, başla'), 'en': ('Stop mining', 'Start mining', 'Yes, start')}[language]

    def says(t):
        step(p, f'the button says "{t}"', lambda: text(user.GetDlgItem(o, MAIN)) == t)
    says(stop)
    press(p, o, MAIN, stop)
    step(p, 'the node stops mining', lambda: mines() is False)
    says(start)
    press(p, o, MAIN, start)
    says(yes)
    time.sleep(2)
    c.said(mines() is False, 'the first press only says what will happen')
    press(p, o, MAIN, yes)
    step(p, 'the node mines again', lambda: mines() is True)
    if c.until(p, lambda: user.IsWindowVisible(user.GetDlgItem(o, SETTING)), 5):
        cores, (threads, idle) = os.cpu_count(), node.miner()
        c.said(cores > 1 and threads and idle is False, 'the node says how it mines', f'{cores} cores, {node.miner()}')
        for n in (1, 0, 0, 1, 2, 2):
            press(p, o, SETTING + n, f'setting {n}')
            threads, idle = min(max(threads + (-1, 1, 0)[n], 1), cores), idle != (n == 2)
            step(p, f'the node mines with {threads} threads{", only while the computer is idle" if idle else ""}', lambda: node.miner() == (threads, idle))
        answers(p, 'the settings of mining')
    else:
        c.said(False, 'the settings of mining are there')
    tab(p, o, 4, 'swaps')
    press_until(p, o, MAIN, 'the desk', lambda: DESK in c.windows(p.pid))
    swaps(p, node, mine)
    leave(p, o)


def swaps(p, node, mine):
    t = window(p, DESK)
    for x in ('swaps', 'offers', 'new'):
        press(p, t, SWAP[x], f'{x} of the desk')
        time.sleep(0.5)
    for x in ('way', 'coin', 'coin', 'way'):
        press(p, t, SWAP[x], f'{x} of an offer')
    press(p, t, SWAP['main'], 'an offer with nothing typed')
    answers(p, 'an offer with nothing typed')
    fill(p, t, SWAP['a1'], '1', 'JJ of the offer')
    fill(p, t, SWAP['a2'], '10', 'the other coins of the offer')
    press(p, t, SWAP['back'], 'back')
    press(p, t, SWAP['main'], 'open the desk, without the password')
    answers(p, 'the desk without the password')
    fill(p, t, SWAP['a1'], PASSWORD, 'the password of the desk')
    press(p, t, SWAP['main'], 'open the desk')
    control(p, t, SWAP['desk'], 'close the desk', 90)
    press(p, t, SWAP['hide'], 'hide')
    gone(p, DESK)
    press(p, c.windows(p.pid)[ROOM], MAIN, 'the desk')
    t = window(p, DESK)
    press(p, t, SWAP['desk'], 'close the desk')
    control(p, t, SWAP['a1'], 'the password again')
    press(p, t, SWAP['new'], 'new of the desk')
    for x, y in (('a1', '2'), ('a2', '10'), ('a3', PASSWORD)):
        fill(p, t, SWAP[x], y, f'{x} of the offer')
    c.said(not node.offers(), 'there is no offer yet')
    press(p, t, SWAP['main'], 'place the offer')
    step(p, 'the node has the offer', node.offers, 90)
    offer = node.offers()[0]
    c.said((offer['maker'], offer['jj'], offer['sells']) == (raw[mine], 200000000, True), 'it is what was typed', f'{offer}')
    press(p, t, OFFER, 'our offer in the list', 60)
    fill(p, t, SWAP['a3'], PASSWORD, 'the password for taking it back')
    press(p, t, SWAP['main'], 'take it back')
    step(p, 'the offer is gone', lambda: node.status() and not node.offers(), 90)
    step(p, 'from the list too', lambda: not user.GetDlgItem(t, OFFER) and user.GetDlgItem(t, SWAP['offers']), 60)
    press(p, t, SWAP['hide'], 'close the window')
    gone(p, DESK)


def password(p, o):
    """typed where it is asked for: not in the room of messages while they are open"""
    if user.IsWindowVisible(user.GetDlgItem(o, PASS)):
        fill(p, o, PASS, PASSWORD, 'password')


def stays_open(p, o):
    step(p, 'the messages stay open: no password is asked for any more', lambda: not user.IsWindowVisible(user.GetDlgItem(o, PASS)), 90)
    p.stays_open = True  # another picture has nothing open


def still_open(p, o, what):
    c.said(not user.IsWindowVisible(user.GetDlgItem(o, PASS)), f'the messages are still open: {what}')


def read_box(p, o):
    tab(p, o, 1, 'inbox')
    d = user.GetDlgItem(o, PASS)
    if not user.IsWindowVisible(d):  # the messages are open. The room takes no click until they are read
        done = lambda: written().count({'tr': 'mesajlar yeniden okundu', 'en': 'messages stay open: read again'}[language])  # noqa: E731
        before = done()
        press(p, o, MAIN, 'read')
        step(p, 'the open messages are read again', lambda: done() > before, 90)
        return answers(p, 'the inbox')
    password(p, o)
    press(p, o, MAIN, 'read')
    step(p, 'the inbox is read, and the password is gone from its field', lambda: text_of(d, 0xE, 0, None) == 0, 90)
    answers(p, 'the inbox')


def opened_letter(p, o, what):
    """the first line of the list is the newest"""
    line_of_the_list(o, 22)
    step(p, 'opened, it is what was sent', lambda: user.IsWindowVisible(reader(o)) and text(reader(o)).replace('\r\n', '\n') == what)
    answers(p, 'opening it')


def talk_end(o):
    """how far down, for line_of_the_list, the texts of a conversation go: on a screen of 4:3 much further than on a wide one, and when there are many the newest stands there"""
    r = w.RECT()
    user.GetWindowRect(o, ctypes.byref(r))
    return int((r.bottom - r.top) / min((r.right - r.left) / 1920, (r.bottom - r.top) / 1080)) - 604


def texts_of(p, o, right):
    """the texts of the open conversation on one side, from the top: a click on one copies it, and between two there is a gap where a click copies nothing"""
    def copied(down):
        empty_clipboard()
        line_of_the_list(o, down, right)
        c.until(p, clipboard, 0.2)
        return clipboard()
    seen, last, down = [''], 0, 78
    while (down := down + 10) < talk_end(o):
        t = copied(down)
        if not t and seen[-1]:  # a gap, or an answer that came late: in the middle of a text that would make two of it
            t = copied(down)
        new = t != seen[-1]
        if new:
            seen.append(t)
        if t:
            last = down
            down += 30 * new  # a text of one line is about 70 high: still inside of it, and the gap below it is not passed over
        elif last and down - last > 300:
            break  # below the last one
    return [t for t in seen if t]


def stands_once(p, o, what, t):
    """a text stands in the open conversation, whoever wrote it, and only there"""
    def times():
        seen[:] = texts_of(p, o, 40) + texts_of(p, o, 560)
        return seen.count(t) == 1
    seen = []
    if not c.said(times() or times(), what, str(seen)):
        raise Red


def back_to_list(p, o):
    for _ in range(5):  # a click while the wallet's program works for the room is lost
        line_of_the_list(o, talk_end(o) + 26)
        if c.until(p, lambda: not text(user.GetDlgItem(o, FIELD)), 4):
            break
    step(p, 'back in the list the form is not that of the conversation', lambda: not text(user.GetDlgItem(o, FIELD)))


def opened_talk(p, o, who, what):
    """a person in the list of messages is clicked: the form beside the conversation becomes the answer, and the text is drawn"""
    line_of_the_list(o, 22)
    step(p, 'opened, the form is the answer to that person', lambda: text(user.GetDlgItem(o, FIELD)) == who)
    says(p, 'and what was written stands there', what)
    empty_clipboard()
    c.said(any(line_of_the_list(o, down, right) or c.until(p, lambda: clipboard() == what, 0.3) for right in (40, 560) for down in range(88, talk_end(o), 30)), 'a click on it copies it', clipboard())
    answers(p, 'opening it')


def letters(p, node, n, mine, count, fields):
    """messages (1) and mail (2): the box is read first, so that the network knows it; then something is sent to oneself and read"""
    o = room(p, n)
    main_button(p, o, 'write, with nothing typed')

    tab(p, o, 1, 'inbox')
    main_button(p, o, 'the inbox, without the password')
    read_box(p, o)
    if n == 1:
        stays_open(p, o)
    before = node.status()[count]
    # the picture counts every eight seconds, and what it has not counted when the box is read stays unread
    counted = lambda: len(re.findall({1: r'(?:okunmamis|inbox:) [1-9]', 2: r'(?:okunmamis|inbox:) .*, [1-9]\d* (?:unread )?mail'}[n], written()))  # noqa: E731
    counts = counted()
    tab(p, o, 0, 'write')
    for i, t in enumerate([mine, *fields]):
        fill(p, o, FIELD + i, t, f'field {i + 1}')
    if n == 1:
        still_open(p, o, 'the message goes without the password')
    password(p, o)
    press(p, o, MAIN, 'send')
    step(p, 'the node has it', lambda: node.status().get(count, 0) > before, 90)
    answers(p, 'after sending')
    step(p, 'the picture has counted it', lambda: counted() > counts, 60)
    read_box(p, o)
    if n == 1:  # the conversation of the one who was written to has opened by itself
        c.said(text(user.GetDlgItem(o, FIELD)) == mine and not text(user.GetDlgItem(o, FIELD + 1)), 'the conversation is open, with an empty form')
        back_to_list(p, o)
    list_has_lines(p, o, 'something stands in the inbox')
    if n == 1:
        opened_talk(p, o, mine, fields[-1])
    else:
        opened_letter(p, o, fields[-1])
    leave(p, o)


def address_of(sender):
    return jjnet(record={'parola': '', 'kalan': ['address', '0'], 'sec': {'keystore': str(sender)}}).strip()


def room_processes():
    """what stays open of the wallet program, on this whole computer"""
    return [x['ProcessId'] for x in processes() if 'msg-room-process' in (x['CommandLine'] or '')]


def comes_in(p, node, mine, sender):
    """a message of somebody else while no room is open: the window of the icon counts it, leads to it, and counts it no more when it was read"""
    line = ICON + 21
    count = lambda: text(user.GetDlgItem(icon(p), line)).partition('\t')[2]  # noqa: E731
    step(p, 'nothing is unread', lambda: not count(), 60)
    from_outside(sender, node, mine, 'from outside')
    step(p, 'one message is unread', lambda: count() == {'tr': '1 yeni', 'en': '1 new'}[language], 60)
    press(p, icon(p), line, 'the line for messages')
    o = arrived(p, window(p, ROOM), 1)
    if getattr(p, 'stays_open', False):
        still_open(p, o, 'the room reads by itself')  # a notice would lead to whoever wrote, the icon to the list
    else:  # the trial that opened them was red, and this picture was started after it
        read_box(p, o)
        stays_open(p, o)
    list_has_lines(p, o, 'it stands in the list')
    opened_talk(p, o, address_of(sender), 'from outside')
    fill(p, o, FIELD + 1, 'a draft', 'a draft for that person')
    back_to_list(p, o)
    line_of_the_list(o, 126)
    step(p, 'the next person has a form of their own', lambda: text(user.GetDlgItem(o, FIELD)) == mine and not text(user.GetDlgItem(o, FIELD + 1)))
    back_to_list(p, o)
    line_of_the_list(o, 22)
    step(p, 'and the draft still stands where it was written', lambda: text(user.GetDlgItem(o, FIELD)) == address_of(sender) and text(user.GetDlgItem(o, FIELD + 1)) == 'a draft')
    box = {'parola': PASSWORD, 'kalan': ['msg-read'], 'sec': {'keystore': str(sender), 'node': f'http://127.0.0.1:{node.port}', 'as': 'lines'}}
    jjnet(record=box)  # the network knows the mailbox of the other one
    still_open(p, o, 'the draft goes without the password')
    press(p, o, MAIN, 'send')  # the draft itself, as it has waited
    step(p, 'it has gone, and the form is still the answer to that person', lambda: not text(user.GetDlgItem(o, FIELD + 1)) and text(user.GetDlgItem(o, FIELD)) == address_of(sender), 90)
    c.said('a draft' in jjnet(record=box), 'the other one can read it')
    stands_once(p, o, 'what was sent stands in the conversation at once', 'a draft')
    read_box(p, o)
    stands_once(p, o, 'read again: its copy is there, and it stands there once', 'a draft')
    back_to_list(p, o)
    still_open(p, o, 'before they are closed')
    c.said(room_processes(), 'a process of the wallet program holds them open')
    line_of_the_list(o, -24, 580)
    step(p, 'they are closed with a click: the password is asked for', lambda: user.IsWindowVisible(user.GetDlgItem(o, PASS)))
    step(p, 'and that process is gone', lambda: not room_processes(), 30)
    c.said(not lines_there(o), 'and nothing that was read stands there')
    leave(p, o)
    step(p, 'nothing is unread any more', lambda: not count(), 60)
    if 'JJTepsi' in c.windows(p.pid):  # count() opened it; while it is open the program gives no notice, and the next trial waits for one
        user.PostMessageW(c.windows(p.pid)['JJTepsi'], 0x10, 0, 0)
        gone(p, 'JJTepsi')  # on Windows 11 and Server 2025 the next trial opens Windows' list of notices, which closes it as well: there it was never seen


def from_outside(sender, node, to, t):
    jjnet(record={'parola': PASSWORD, 'kalan': ['msg-send', to, t], 'sec': {'keystore': str(sender), 'node': f'http://127.0.0.1:{node.port}'}})


def core_windows():
    """windows of Windows itself that are drawn by apps, such as its notices: (window, title)"""
    out, h, cloaked = [], None, w.DWORD()
    while h := user.FindWindowExW(None, h, 'Windows.UI.Core.CoreWindow', None):
        ctypes.windll.dwmapi.DwmGetWindowAttribute(w.HWND(h), 14, ctypes.byref(cloaked), 4)  # DWMWA_CLOAKED: there, but not on the screen
        if user.IsWindowVisible(h) and not cloaked.value:
            out.append((h, text(h)))
    return out


NOTICE = 'New notification', 'Yeni bildirim'  # the title of a notice's window
NOT_TRIED = []  # what this computer cannot show, with its reason: said at the end, whatever the rest came to
OWN = """Add-Type -A System.Windows.Forms, System.Drawing
$i = New-Object Windows.Forms.NotifyIcon; $i.Icon = [Drawing.SystemIcons]::Information; $i.Visible = $true
$i.ShowBalloonTip(5000, 'trial', 'A notice of the trial itself', 'None')
$end = (Get-Date).AddSeconds(SECONDS); while ((Get-Date) -lt $end) { [Windows.Forms.Application]::DoEvents(); Start-Sleep -Milliseconds 100 }
$i.Dispose()"""


def notices_there():
    """the notices that are to be seen. After one was taken back its window can go on being there with nothing in it (Server 2022): on three photos of a red trial no notice stood on the screen"""
    out, r = [], w.RECT()
    for h, title in core_windows():
        user.GetWindowRect(h, ctypes.byref(r))
        if title in NOTICE and min(min(r.right, user.GetSystemMetrics(0)) - max(r.left, 0), min(r.bottom, user.GetSystemMetrics(1)) - max(r.top, 0)) >= 50:
            out.append(h)
    return out


def stands():
    """whether a notice of the program stands on the screen: by its window, or by what can be read where notices are. Asked twice, for a window alone has been wrong"""
    windows = [h for h, t in core_windows() if t in NOTICE]
    if not windows:
        return False
    sentence = {'tr': 'Yeni mesaj var.', 'en': 'There is a new message.'}[language]
    width, height = user.GetSystemMetrics(0), user.GetSystemMetrics(1)
    seen = bool(notices_there())
    read = max(alike(sentence, x) for x in on_screen(width - 396, height - 250, 396, 250)) >= 0.85  # right of the lines of the menu, one of which begins with the same words
    print(f'    a window for notices: {[whose(h) for h in windows]}; {"big enough to be seen" if seen else "too small to be seen"}, and its sentence can {"" if read else "NOT "}be read', flush=True)
    if seen != read:
        shot()
    return seen or read


def notices_on_the_screen(sentence, others):
    for h, title in core_windows():
        r = w.RECT()
        user.GetWindowRect(h, ctypes.byref(r))
        x, y = max(r.left, 0), max(r.top, 0)
        width, height = min(r.right, user.GetSystemMetrics(0)) - x, min(r.bottom, user.GetSystemMetrics(1)) - y
        if title not in NOTICE or min(width, height) < 50:
            continue
        readings = on_screen(x, y, width, height)
        if max(alike(sentence, x) for x in readings) >= 0.85:
            return h
        others.append(readings[0])


def together(*keys):
    """held down one after the other, let go in reverse"""
    for up, all_ in ((0, keys), (2, keys[::-1])):
        for vk in all_:
            user.keybd_event(vk, 0, up, 0)
            time.sleep(0.05)


def list_of_notices():
    """opens Windows' list of notices, and waits until it is there"""
    before = {h for h, _ in core_windows()}
    together(0x5B, 0x4E if sys.getwindowsversion().build >= 22000 else 0x41)  # Windows and N; before Windows 11 it is A
    came = wait(lambda: (now := {h for h, _ in core_windows()}) - before or user.GetForegroundWindow() in now, 15)
    if not came:
        print('    the list of notices was not seen to open within 15 s', flush=True)
    time.sleep(1.5)  # it slides in


def do_not_disturb(wanted):
    """its switch in the list of notices, which has the keyboard when the list opens; Windows 11 and Server 2025 only. What it was: on, off, or None if the list could not be read"""
    def look():
        read = on_screen()
        if max(alike('Do not disturb is on', x) for x in read) >= 0.85:  # Windows itself speaks English on the runners
            return 'on'
        return 'off' if max(alike('Notifications', x) for x in read) >= 0.85 else None  # the heading of the list, without that sentence
    list_of_notices()
    was = wait(look, 30)
    if was == 'off':  # the sentence may come after the heading
        time.sleep(1)
        was = look() or was
    now = was
    if was and was != wanted:
        key(0x20)
        now = wait(lambda: (x := look()) != was and x, 10) or was
    print(f'    do not disturb was {was or "NOT FOUND: the list of notices could not be read"}, now {now or "not known"}', flush=True)
    shot()
    key(0x1B)
    time.sleep(1.5)
    do_not_disturb.now = now
    return was


def surely_disturb(wanted):
    """the switch can be missed: once more then"""
    return any(do_not_disturb(wanted) and do_not_disturb.now == wanted for _ in range(2))


def holds_nothing_back(p):
    """nothing of an earlier trial is in the way of a notice. The program itself waits until its room has gone (waits_until_it_is_seen); one of the trial does not"""
    first = windows_state()
    step(p, 'Windows holds no notice back', lambda: windows_state() in (5, 6), 20)
    print(f'    Windows said {first} at first, now {windows_state()} (2, 3: something fills the screen, 5: nothing is held back, 6: the first hour of a new user; Server 2022 shows notices then too)', flush=True)
    time.sleep(2)


def windows_state():
    state = ctypes.c_int()
    ctypes.windll.shell32.SHQueryUserNotificationState(ctypes.byref(state))
    return state.value


def shows_notices(p):
    """whether this Windows shows any notice: one of the trial's own must come, otherwise nothing is known about those of the program. On a new computer Windows 11 and Server 2025
    have "Do not disturb" on by themselves; it is turned off as a user does it, and on again at the end (tidy)"""
    new, others = sys.getwindowsversion().build >= 22000, []
    seen, what = lambda: notices_on_the_screen('A notice of the trial itself', others), 'this Windows shows notices: one of the trial itself is seen'
    for last in (False, True):  # the switch may have been missed the first time
        if new and do_not_disturb('off') == 'on':
            shows_notices.was_on = True
        holds_nothing_back(p)
        own = subprocess.Popen(['powershell', '-NoProfile', '-Command', OWN.replace('SECONDS', '25')], creationflags=NO_WINDOW)
        try:
            if not new:
                step(p, what, seen, 24)
            elif c.until(p, seen, 24):
                c.said(True, what)
            else:
                answers(p, 'no notice was seen')
                c.said(own.poll() is None, 'and the trial had given one to Windows', f'its program ended with {own.poll()}')
                state = windows_state()
                print(f'    not seen; Windows says {state}; others: {others[:5]}; windows of Windows: {core_windows()}', flush=True)
                shot()
                if not last:
                    continue
                NOT_TRIED.append(f'the notices of the program: this Windows shows none, not even one of the trial itself, asked for twice (state {state})')
                if not c.said(not others and state in (5, 6), 'and nothing of this computer is in the way of it', f'Windows says {state}; other notices: {others[:5]}'):
                    raise Red
                return False
        finally:
            own.kill()
        step(p, 'and it goes', lambda: not seen(), 40)
        return True


shows_notices.was_on = False


def press_the_notice(p, h, again, sentence):
    """reading it took a second or more. If it has gone meanwhile, the message is read and another one sent"""
    if h not in notices_there():
        print('    the notice had gone before the click: once more', flush=True)
        o = room(p, 1)
        read_box(p, o)
        leave(p, o)
        again()
        h = step(p, f'Windows shows "{sentence}" once more', lambda: notices_on_the_screen(sentence, []), 90)
    press_at(*middle(h))


def notice(p, node, mine, sender):
    """what Windows shows beside the clock, and a click on it: the room of the message opens"""
    sentence, others = {'tr': 'Yeni mesaj var.', 'en': 'There is a new message.'}[language], []
    if not shows_notices(p):
        return
    send = lambda: from_outside(sender, node, mine, 'with a notice')  # noqa: E731
    send()
    try:
        h = step(p, f'Windows shows "{sentence}"', lambda: notices_on_the_screen(sentence, others), 90)
    except Red:
        print('    other notices:', others[:5], '; windows of Windows:', core_windows(), flush=True)
        raise
    press_the_notice(p, h, send, sentence)
    o = arrived(p, window(p, ROOM), 1)
    read_box(p, o)
    opened_talk(p, o, address_of(sender), 'with a notice')
    leave(p, o)


class NAMED(ctypes.Structure):  # NOTIFYICONIDENTIFIER
    _fields_ = [('size', w.DWORD), ('window', w.HWND), ('no', w.UINT), ('guid', ctypes.c_byte * 16)]


class BUTTON(ctypes.Structure):  # TBBUTTON
    _fields_ = [('image', ctypes.c_int), ('command', ctypes.c_int), ('state', ctypes.c_ubyte), ('style', ctypes.c_ubyte), ('gap', ctypes.c_ubyte * 6), ('data', ctypes.c_size_t), ('text', ctypes.c_ssize_t)]


promoted = {}  # what taken_out() changed: the entry, and its value before


def put_among_the_hidden():
    for name, before in promoted.items():
        with winreg.OpenKey(winreg.HKEY_CURRENT_USER, rf'Control Panel\NotifyIconSettings\{name}', 0, winreg.KEY_WRITE) as k:
            if before is None:
                winreg.DeleteValue(k, 'IsPromoted')
            else:
                winreg.SetValueEx(k, 'IsPromoted', 0, winreg.REG_DWORD, before)


def taken_out():
    """Windows 11 and Server 2025 keep, for each program, whether its icon lies among the hidden ones. As a user takes it out of there"""
    n = 0
    try:
        with winreg.OpenKey(winreg.HKEY_CURRENT_USER, r'Control Panel\NotifyIconSettings') as all_:
            for i in range(winreg.QueryInfoKey(all_)[0]):
                with winreg.OpenKey(all_, winreg.EnumKey(all_, i), 0, winreg.KEY_READ | winreg.KEY_WRITE) as k:
                    try:
                        ours = winreg.QueryValueEx(k, 'ExecutablePath')[0].lower().endswith(r'\jj program\jjnet.exe')
                    except OSError:
                        continue
                    if ours:
                        try:
                            before = winreg.QueryValueEx(k, 'IsPromoted')[0]
                        except OSError:
                            before = None
                        promoted.setdefault(winreg.EnumKey(all_, i), before)
                        winreg.SetValueEx(k, 'IsPromoted', 0, winreg.REG_DWORD, 1)
                        n += 1
    except FileNotFoundError:
        pass
    return n


def in_toolbar(bar, of):
    """before Windows 11 the icons are buttons of a toolbar, in the memory of the taskbar: the place of ours, on the screen"""
    pid, n = w.DWORD(), ctypes.c_size_t()
    user.GetWindowThreadProcessId(bar, ctypes.byref(pid))
    process = c.kernel.OpenProcess(0x38, False, pid.value)  # to work with its memory
    assert process, ctypes.get_last_error()
    at = c.kernel.VirtualAllocEx(process, None, 4096, 0x3000, 4)
    try:
        for i in range(text_of(bar, 0x418, 0, 0)):  # TB_BUTTONCOUNT
            b, whose, r = BUTTON(), (ctypes.c_size_t * 2)(), w.RECT()
            text_of(bar, 0x417, i, at)  # TB_GETBUTTON
            c.kernel.ReadProcessMemory(process, at, ctypes.byref(b), ctypes.sizeof(b), ctypes.byref(n))
            c.kernel.ReadProcessMemory(process, b.data, ctypes.byref(whose), 16, ctypes.byref(n))
            if (whose[0], whose[1] & 0xffffffff) != (of, 1) or b.state & 8:  # hidden
                continue
            text_of(bar, 0x41D, i, at)  # TB_GETITEMRECT
            c.kernel.ReadProcessMemory(process, at, ctypes.byref(r), ctypes.sizeof(r), ctypes.byref(n))
            corner = w.POINT(0, 0)
            user.ClientToScreen(w.HWND(bar), ctypes.byref(corner))
            return corner.x + (r.left + r.right) // 2, corner.y + (r.top + r.bottom) // 2
    finally:
        c.kernel.VirtualFreeEx(w.HANDLE(process), ctypes.c_void_p(at), ctypes.c_size_t(0), 0x8000)
        c.kernel.CloseHandle(process)


def bars(of):
    out = []

    def one(h, _):
        b = ctypes.create_unicode_buffer(50)
        user.GetClassNameW(h, b, 50)
        if b.value == 'ToolbarWindow32':
            out.append(h)
        return True
    if of:
        user.EnumChildWindows(of, EACH(one), 0)
    return out


def on_the_taskbar(p):
    """where the icon can be clicked; opens the hidden ones if it lies there"""
    main, r, tray = main_window(p), w.RECT(), user.FindWindowExW(None, None, 'Shell_TrayWnd', None)
    if at := next(filter(None, (in_toolbar(x, main) for x in bars(tray))), None):
        return at
    if hidden := user.FindWindowExW(None, None, 'NotifyIconOverflowWindow', None):
        if any(in_toolbar(x, main) for x in bars(hidden)):
            if not user.IsWindowVisible(hidden):
                more = user.FindWindowExW(user.FindWindowExW(tray, None, 'TrayNotifyWnd', None), None, 'Button', None)
                press_at(*middle(more))
                time.sleep(1)
            return next(filter(None, (in_toolbar(x, main) for x in bars(hidden))), None) if user.IsWindowVisible(hidden) else None
    what = NAMED(ctypes.sizeof(NAMED), main, 1)
    if ctypes.windll.shell32.Shell_NotifyIconGetRect(ctypes.byref(what), ctypes.byref(r)) == 0 and r.right > r.left:
        return (r.left + r.right) // 2, (r.top + r.bottom) // 2


def click_the_icon(p, right=False):
    """a notice that comes or goes moves the icon: it is clicked where it has stood still, and once more if nothing opened and it stands somewhere else by then"""
    for _ in range(2):
        at = step(p, 'the icon has a place', lambda: on_the_taskbar(p), 30)
        for _ in range(5):
            user.SetCursorPos(*at)
            time.sleep(0.4)
            if (now := on_the_taskbar(p)) == at:
                break
            print(f'    the icon was at {at}, now at {now}', flush=True)
            at = now or at
        under = ctypes.create_unicode_buffer(80)
        user.GetClassNameW(user.GetAncestor(user.WindowFromPoint(w.POINT(*at)), 2), under, 80)
        print(f'    at {at}, in {under.value}', flush=True)
        for flag in ((8, 16) if right else (2, 4)):
            user.mouse_event(flag, 0, 0, 0, None)
            time.sleep(0.05)
        if c.until(p, lambda: {'JJTepsi', c.MENU, ROOM} & set(c.windows(p.pid)), 4) or on_the_taskbar(p) == at:
            return


def while_it_is_open(p, node, mine, sender):
    """a message that comes while the window of the icon is open: its row says so, and no notice lies over the window. The notice comes when it is closed"""
    if NOT_TRIED:  # this Windows shows none
        return
    there = notices_there
    step(p, 'no notice is on the screen', lambda: not there(), 40)
    click_the_icon(p)
    t = window(p, 'JJTepsi')
    row = lambda: text(user.GetDlgItem(t, ICON + 21)).partition('\t')[2]  # noqa: E731
    before, came, said_, begun = row(), [], [], time.time()
    from_outside(sender, node, mine, 'while it is open')

    def look():  # ten seconds longer than the row needs: the program looks after its notices every five
        if there() and not came:
            came.append(round(time.time() - begun, 1))
            shot()
        if row() != before and not said_:
            said_.append(time.time())
        return said_ and time.time() - said_[0] > 10
    step(p, 'the row for messages says it, and the window stays open', look, 90)
    print(f'    the row: "{before}", then "{row()}" after {said_[0] - begun:.1f} s; its log: {" / ".join(written().splitlines()[-6:])}', flush=True)
    c.said(not came, 'no notice comes while the window is open', f'one came after {came} s')
    key(0x1B)
    gone(p, 'JJTepsi')
    if came:
        raise Red  # it is taken off the screen before the next trial
    sentence, others = {'tr': 'Yeni mesaj var.', 'en': 'There is a new message.'}[language], []
    try:
        h = step(p, f'when it is closed Windows shows "{sentence}"', lambda: notices_on_the_screen(sentence, others), 40)
    finally:
        print('    other notices:', others[:5], '; its log:', ' / '.join(written().splitlines()[-6:]), flush=True)
    press_the_notice(p, h, lambda: from_outside(sender, node, mine, 'while it is open'), sentence)  # it leads to the room as one that comes at once does; how long it stands there otherwise is up to Windows
    o = arrived(p, window(p, ROOM), 1)
    c.said(bool(c.until(p, lambda: not there(), 5)), 'and the notice that was clicked is gone')
    read_box(p, o)
    opened_talk(p, o, address_of(sender), 'while it is open')
    leave(p, o)


def beside_a_notice(p, node, mine, sender, name, age=0):
    """who opens the menu or the window of the icon while a notice of the program stands there: the program takes the notice back, nothing covers a row, the keyboard is there"""
    if NOT_TRIED:  # this Windows shows none
        return
    there = notices_there

    def comes():
        step(p, 'no notice is on the screen', lambda: not there(), 40)
        holds_nothing_back(p)
        from_outside(sender, node, mine, name)
        step(p, 'a notice has come', there, 90)
        now = time.time()
        print(f'    {[whose(h) for h in there()]}; the keyboard is with {whose(user.GetForegroundWindow())}', flush=True)
        time.sleep(age)
        return now

    def read(o):
        read_box(p, o)
        leave(p, o)
    came, by_hand = comes(), True
    if name == c.MENU:
        menu_watched(p)
    else:
        click_the_icon(p)
        step(p, 'the click on the icon opens a window', lambda: {name, ROOM} & set(c.windows(p.pid)))
        if ROOM in c.windows(p.pid):
            # Server 2022 gives the program a click on the icon as one on its notice, while that stands there. A click on a notice opens the room that it names: that is right
            c.said(sys.getwindowsversion().build < 22000, 'only a Windows before 11 takes a click on the icon for one on the notice')
            o = arrived(p, window(p, ROOM), 1)
            c.said(bool(c.until(p, lambda: not there(), 5)), 'and the notice that was clicked is gone')
            read(o)
            came, by_hand = comes(), False
            icon(p)  # once more, with the message that Windows sends for a click on the icon alone
        t = window(p, name)
    opened_, clock = time.time(), time.strftime('%H:%M:%S')
    back = c.said(bool(c.until(p, lambda: not there(), 2)), 'the program takes its notice back', f'it is there 2 s after {name} opened, {opened_ - came:.1f} s after it had come')
    print(f'    {name} opened at {clock}, looked at until {time.time() - opened_:.1f} s later; its log: {" / ".join(written().splitlines()[-8:])}', flush=True)
    print(f'    {opened_ - came:.1f} s after the notice came; the program is {p.pid}, the keyboard is with {whose(user.GetForegroundWindow())}', flush=True)
    if name != c.MENU:
        c.said('\t' in text(user.GetDlgItem(t, ICON + 21)), 'the row for messages says that there is one', text(user.GetDlgItem(t, ICON + 21)))
        control(p, t, ICON + 9, 'close')
    if by_hand or user.GetForegroundWindow() == t:
        key(0x1B)
    else:
        print('    Windows gave the keyboard to another window, for this was no real click: closed without Esc', flush=True)
        user.PostMessageW(t, 0x10, 0, 0)
    gone(p, name)
    if not back:
        raise Red  # it is taken off the screen before the next trial
    read(room(p, 1))


def unread_said():
    """how many times the program has written that something is unread: right after it asked its other thread for the notice"""
    return len(re.findall(r'(?:kutu: okunmamis|inbox:) [1-9]', written()))


class MOUSE(ctypes.Structure):  # INPUT, with the mouse's part of it
    _fields_ = [('type', w.DWORD), ('gap', w.DWORD), ('x', w.LONG), ('y', w.LONG), ('data', w.DWORD), ('flags', w.DWORD), ('time', w.DWORD), ('gap2', w.DWORD), ('more', ctypes.c_size_t)]


def menus_said():
    """how many times the program has written that it opens the menu on the picture. It does so before anything else"""
    return len(re.findall(r'(?:menu acildi: resimde|menu opened: on the picture)', written()))


def right_click(p, h, when):
    """on a pixel of the picture, at this moment. They move, so it is looked at until right before the click: (the moment, whether the picture was under the mouse before and after it, how many menus
    the program had written down before it). Press and release go in one call: nothing comes between them"""
    at = c.place(h, True)
    user.SetCursorPos(*at)
    on_it = lambda: user.WindowFromPoint(w.POINT(*at)) == h  # noqa: E731
    while (left := when - time.time()) > 0.002:
        if not on_it():
            at = c.place(h, True)
            user.SetCursorPos(*at)
        time.sleep(min(0.01, max(0.001, left / 2)))
    if not on_it():
        at = c.place(h, True)
        user.SetCursorPos(*at)
    both = (MOUSE * 2)(MOUSE(flags=0x8), MOUSE(flags=0x10))  # MOUSEEVENTF_RIGHTDOWN, MOUSEEVENTF_RIGHTUP
    menus, before, clock = menus_said(), on_it(), time.time()
    assert user.SendInput(2, ctypes.byref(both), ctypes.sizeof(MOUSE)) == 2, ctypes.get_last_error()
    return clock, before and on_it(), menus


def menu_beside(p, clock, hit, menus, lost=[]):
    """the 5 s after such a click, and 4 s more once the menu is there: (seconds until it was there or None, [(seconds, whether a notice stands there)] at each change). The program has written that
    it opens the menu, and there is none: red. It has not: the click never came to it, although the picture was under the mouse (2 of 80 on Server 2022, as a notice came; where they went is not known).
    That is said, and whoever asked tries again; the third in a row is red. The picture was not under the mouse: None too"""
    at = w.POINT()
    user.GetCursorPos(ctypes.byref(at))
    under = lambda: f'under the mouse lies {whose(user.GetAncestor(user.WindowFromPoint(at), 2))}, the keyboard is with {whose(user.GetForegroundWindow())}'  # noqa: E731
    opened_, seen, first = None, [], under()
    while (now := time.time() - clock) < (5 if opened_ is None else opened_ + 4):
        if opened_ is None and c.MENU in c.windows(p.pid):
            opened_ = round(now, 3)
        is_ = bool(notices_there())
        if not seen or seen[-1][1] != is_:
            seen.append((round(now, 3), is_))
        time.sleep(0.01)
    if opened_ is None:
        its_log = f'its log: {" / ".join(written().splitlines()[-6:])}'
        if menus_said() > menus:
            c.said(False, 'a right click on the picture opens the menu', f'the program has opened it, and there is none within 5 s; {its_log}')
            shot()
            raise Red
        if hit:
            lost.append(clock)
            print(f'::warning title=a lost click::a right click on the picture has not come to the program, {len(lost)} in a row. Right after it: {first}. 5 s later: {under()}; {its_log}', flush=True)
            shot()
            if len(lost) == 3:
                c.said(False, 'a right click on the picture comes to the program', 'three in a row did not')
                raise Red
        else:
            print('    the pixel had gone from under the mouse: this one does not count', flush=True)
        esc_held()  # what the desktop has opened instead
        return opened_, seen
    lost.clear()
    if not c.said(menus_said() > menus, '  and the program has written that it opens it', f'its log: {" / ".join(written().splitlines()[-6:])}'):
        raise Red  # a click that is lost could not be told from a menu that does not open
    return opened_, seen


def shown_and_taken_back(lines):
    """what the program wrote about its notice: (ms until Windows said that it is shown, ms until it was taken back), None for what did not happen"""
    shown = re.findall(r'Windows (?:dedi 0, |said 0, after )(\d+) ms', lines)
    back = re.findall(r'(?:geri alindi: |taken back: after )(\d+) ms', lines)
    return int(shown[-1]) if shown else None, int(back[-1]) if back else None


def as_the_notice_comes(p, node, mine, sender, moments=(0.15, 0.3, 0.6, 0, 0, 0)):
    """the menu is opened while Windows is still putting the notice there, and a little later. None may stay beside the open menu.
    There is one known defect, which is counted and not red: a notice that is taken back within about 0.06 s of being shown can stay (Server 2025, 2 of 4 runs, and there a new icon did not help). Which round
    that is, the program's own log says, not the moment that was wanted. They can all be strict again when the program takes a notice back only once it is really on the screen"""
    if NOT_TRIED:  # this Windows shows none
        return
    known, strict = [], []  # for each menu that opened: whether the notice stood beside it

    def once(after):
        """one message and one menu; False if it does not count"""
        step(p, 'no notice is on the screen', lambda: not notices_there(), 40)
        h, before, begun, failed = body(p), unread_said(), len(written()), []
        at = c.place(h, True)
        user.SetCursorPos(*at)

        def send():
            try:
                from_outside(sender, node, mine, f'early {after}')
            except BaseException as e:  # noqa: B036  said below, by the thread that counts
                failed.append(repr(e))
        sends = threading.Thread(target=send, daemon=True)
        sends.start()
        end, looked = time.time() + 90, time.time()
        while unread_said() == before and time.time() < end and not failed and p.ended() is None:
            if time.time() - looked > 0.1:  # the pixel under the mouse moves on
                looked = time.time()
                if user.WindowFromPoint(w.POINT(*at)) != h:
                    at = c.place(h, True)
                    user.SetCursorPos(*at)
            time.sleep(0.002)
        if not c.said(unread_said() > before, f'the message is there, the menu {after} s after it', '; '.join(failed)):
            raise Red
        t = time.time()
        clock, *how = right_click(p, h, t + after)
        opened_, seen = menu_beside(p, clock, *how)
        lines = ' / '.join(written()[begun:].splitlines())
        shown, back = shown_and_taken_back(lines)
        print(f'    clicked {clock - t:.3f} s after the message, the menu was open {opened_} s later; a notice was there: {seen}; its log: {lines}', flush=True)
        counts = is_known = False
        if opened_ is not None:
            stood = stands()
            counts = shown is not None or stood  # the menu can be there before the program has asked for the notice: then none comes, and nothing was tried
            is_known = shown is None or (back is not None and back - shown < 100)
            if not counts:
                print('    Windows showed no notice in this round: it does not count', flush=True)
            elif is_known:
                known.append(stood)
                print(f'    a round of the known defect: shown after {shown} ms, taken back after {back} ms', flush=True)
                if stood:
                    print(f'::warning title=known defect::a notice that was shown after {shown} ms and taken back after {back} ms stays beside the menu', flush=True)
            else:
                strict.append(stood)
                if not c.said(not stood, f'no notice stays beside the menu that opened {after} s after the message', f'shown after {shown} ms, taken back after {back} ms; the program wrote: {lines}'):
                    shot()
            esc_held()
            gone(p, c.MENU)
        sends.join(30)
        if not clear_the_screen() and is_known and counts:
            raise Anew('a notice of the known defect could not be taken off the screen: the rest of "the menu as the notice comes" is left out, and the picture is started anew')
        o = room(p, 1)  # read: only then the next message is said again
        read_box(p, o)
        leave(p, o)
        return counts
    try:
        for after in moments:
            if not any(once(after) for _ in range(3)):
                c.said(False, f'the menu {after} s after the message was tried', 'three times the click missed the picture or was lost, or Windows showed no notice')
                raise Red
    finally:
        print(f'KNOWN {sum(known)} of {len(known)} menus that took the notice back within 0.1 s of its coming had it beside them', flush=True)
        print(f'    {sum(strict)} of {len(strict)} later menus had it beside them', flush=True)
    if not c.said(strict, 'at least one of the menus was no round of the known defect') or any(strict):
        raise Red


EARLY = r'''import ctypes, sys, time
from ctypes import wintypes as w
user, shell, kernel = ctypes.WinDLL('user32'), ctypes.WinDLL('shell32'), ctypes.WinDLL('kernel32')
PROC = ctypes.WINFUNCTYPE(ctypes.c_ssize_t, w.HWND, w.UINT, w.WPARAM, w.LPARAM)
class CLASS(ctypes.Structure):
    _fields_ = [('style', w.UINT), ('proc', PROC), ('a', ctypes.c_int), ('b', ctypes.c_int), ('instance', w.HINSTANCE), ('icon', w.HICON), ('cursor', w.HANDLE), ('back', w.HBRUSH), ('menu', w.LPCWSTR), ('name', w.LPCWSTR)]
class ICON(ctypes.Structure):  # NOTIFYICONDATAW
    _fields_ = [('size', w.DWORD), ('window', w.HWND), ('id', w.UINT), ('flags', w.UINT), ('message', w.UINT), ('icon', w.HICON), ('tip', w.WCHAR * 128), ('state', w.DWORD), ('mask', w.DWORD),
                ('info', w.WCHAR * 256), ('version', w.UINT), ('title', w.WCHAR * 64), ('infoflags', w.DWORD), ('guid', ctypes.c_byte * 16), ('balloon', w.HICON)]
user.DefWindowProcW.argtypes, user.DefWindowProcW.restype = [w.HWND, w.UINT, w.WPARAM, w.LPARAM], ctypes.c_ssize_t
user.CreateWindowExW.argtypes, user.CreateWindowExW.restype = [w.DWORD, w.LPCWSTR, w.LPCWSTR, w.DWORD] + [ctypes.c_int] * 4 + [w.HWND, w.HMENU, w.HINSTANCE, w.LPVOID], w.HWND
user.LoadIconW.argtypes, user.LoadIconW.restype = [w.HINSTANCE, w.LPVOID], w.HICON
kernel.GetModuleHandleW.argtypes, kernel.GetModuleHandleW.restype = [w.LPCWSTR], w.HMODULE
shell.Shell_NotifyIconW.argtypes = [w.DWORD, ctypes.POINTER(ICON)]
begun, said = time.perf_counter(), []
ms = lambda: round((time.perf_counter() - begun) * 1000)
def proc(h, m, a, b):
    if m == 0x8001 and b & 0xFFFF in (0x402, 0x403, 0x404, 0x405):  # NIN_BALLOONSHOW, HIDE, TIMEOUT, USERCLICK
        said.append((ms(), {0x402: 'shown', 0x403: 'gone', 0x404: 'time over', 0x405: 'clicked'}[b & 0xFFFF]))
    return user.DefWindowProcW(h, m, a, b)
c = CLASS(proc=PROC(proc), instance=kernel.GetModuleHandleW(None), name='EarlyTakeBack')
user.RegisterClassW(ctypes.byref(c))
h = user.CreateWindowExW(0, 'EarlyTakeBack', '', 0, 0, 0, 0, 0, None, None, c.instance, None)
i = ICON(size=ctypes.sizeof(ICON), window=h, id=1, flags=7, message=0x8001, icon=user.LoadIconW(None, 32516), tip='early')
def wait(seconds, until=lambda: False):
    m, end = w.MSG(), time.perf_counter() + seconds
    while time.perf_counter() < end and not until():
        while user.PeekMessageW(ctypes.byref(m), None, 0, 0, 1):
            user.DispatchMessageW(ctypes.byref(m))
        time.sleep(0.001)
def give(t):
    i.flags, i.title, i.info, i.infoflags = 0x10, 'trial' if t else '', t, 1  # NIF_INFO; no words: taken back
    print(ms(), 'given' if t else 'taken back', repr(t), bool(shell.Shell_NotifyIconW(1, ctypes.byref(i))), flush=True)
def there():
    out, x, name, cloaked, r = False, None, ctypes.create_unicode_buffer(80), w.DWORD(), w.RECT()
    while x := user.FindWindowExW(None, x, 'Windows.UI.Core.CoreWindow', None):
        ctypes.windll.dwmapi.DwmGetWindowAttribute(w.HWND(x), 14, ctypes.byref(cloaked), 4)
        user.GetWindowTextW(x, name, 80)
        user.GetWindowRect(x, ctypes.byref(r))
        out = out or name.value in ('New notification', 'Yeni bildirim') and bool(user.IsWindowVisible(x)) and not cloaked.value and min(r.bottom, user.GetSystemMetrics(1)) - max(r.top, 0) >= 50 and min(r.right, user.GetSystemMetrics(0)) - max(r.left, 0) >= 50
    return out
user.FindWindowExW.argtypes, user.FindWindowExW.restype = [w.HWND, w.HWND, w.LPCWSTR, w.LPCWSTR], w.HWND
user.GetWindowTextW.argtypes, user.GetWindowRect.argtypes, user.IsWindowVisible.argtypes = [w.HWND, w.LPWSTR, ctypes.c_int], [w.HWND, ctypes.POINTER(w.RECT)], [w.HWND]
way, late = sys.argv[1], int(sys.argv[2])
shell.Shell_NotifyIconW(0, ctypes.byref(i))
i.version = 0
wait(0.3)
give('the first')
wait(late / 1000)
if 'empty' in way:
    give('')
if 'next' in way:
    give('the second')
    wait(4, there)  # once it can be seen it is taken back as the program does it
    print(ms(), 'seen' if there() else 'not seen', flush=True)
    wait(1)
    give('')
last, seen, end = ms(), [], time.perf_counter() + 9  # one that is let be stands as long as nobody touches the mouse: the way "nothing" shows for how long here
while time.perf_counter() < end:
    wait(0.02)
    if not seen or seen[-1][1] != there():
        seen.append((ms() - last, there()))
print('said', said)
print('after the last taking back', seen)
print('STAYS' if seen[-1][1] else 'gone')
shell.Shell_NotifyIconW(2, ctypes.byref(i))
'''


def early_take_back(p, times=2):
    """what Windows does with a notice that is taken back before it can be seen, and with the next one. No program of ours has a part in it, and nothing here is red"""
    if NOT_TRIED:  # this Windows shows none
        return
    script, table = work / 'early.py', {}
    script.write_text(EARLY, encoding='utf-8')
    for way in ('nothing', 'empty', 'empty, next', 'next'):
        for late in (0, 5, 10, 15, 30, 50) if way != 'nothing' else (0,):
            for _ in range(times):
                clear_the_screen()
                wait(lambda: not notices_there(), 20)
                out = subprocess.run([sys.executable, str(script), way, str(late)], capture_output=True, text=True, timeout=60, creationflags=NO_WINDOW)
                how = out.stdout.split('\n')[-2].strip() if out.returncode == 0 else 'broken'
                table.setdefault((way, late), []).append(how)
                print(f'    {way}, {late} ms: {" / ".join(out.stdout.splitlines())} {out.stderr[-600:]}', flush=True)
                if how == 'STAYS':
                    shot()
    clear_the_screen()
    for way in ('nothing', 'empty', 'empty, next', 'next'):
        row = {late: x for (v, late), x in table.items() if v == way}
        print(f'::notice title=taken back early ({way})::' + '; '.join(f'after {late} ms: {sum(y == "STAYS" for y in x)} of {sum(y != "broken" for y in x)} stay' for late, x in row.items()), flush=True)


WINDOW = """import tkinter as t
r = t.Tk(); r.title('a window of this trial'); r.configure(bg='black'); SHAPE; r.mainloop()"""
SHAPES = dict(film="r.attributes('-fullscreen', True); r.attributes('-topmost', True)", small="r.geometry('240x90+20+20')", pinned="r.title('a window above the others'); r.geometry('240x90+20+200'); r.attributes('-topmost', True)")
PARTS = """Add-Type -A UIAutomationClient, UIAutomationTypes
$e = [Windows.Automation.AutomationElement]::FromHandle([IntPtr]HANDLE)
$e.FindAll('Descendants', [Windows.Automation.Condition]::TrueCondition) | % { $c = $_.Current; $r = $c.BoundingRectangle; "$($c.ControlType.ProgrammaticName)|$($c.AutomationId)|$($c.Name)|$($r.X),$($r.Y),$($r.Width),$($r.Height)" }"""


def parts(h):
    """[(kind, its own name, what it says, its middle)] of what stands in a window of Windows, as a reader of the screen is told it"""
    out = []
    for l in subprocess.run(['powershell', '-NoProfile', '-Command', PARTS.replace('HANDLE', str(h))], capture_output=True, text=True, errors='replace', timeout=60, creationflags=NO_WINDOW).stdout.splitlines():
        kind, id_, name, at = l.rsplit('|', 3) if l.count('|') >= 3 else ('', '', '', '')
        try:
            x, y, width, height = map(float, at.split(','))
            out.append((kind, id_, name, (int(x + width / 2), int(y + height / 2))))
        except (ValueError, OverflowError):  # it has no place
            pass
    return out


user.GetDC.argtypes, user.GetDC.restype, user.ReleaseDC.argtypes = [w.HWND], w.HDC, [w.HWND, w.HDC]
ctypes.windll.gdi32.GetPixel.argtypes, ctypes.windll.gdi32.GetPixel.restype = [w.HDC, ctypes.c_int, ctypes.c_int], w.DWORD


def colours():
    """the screen at 400 points"""
    dc = user.GetDC(None)
    try:
        width, height = user.GetSystemMetrics(0), user.GetSystemMetrics(1)
        return [ctypes.windll.gdi32.GetPixel(dc, width * (2 * x + 1) // 40, height * (2 * y + 1) // 40) for y in range(20) for x in range(20)]
    finally:
        user.ReleaseDC(None, dc)


def covered(p):
    """what the program goes by: its curtain is there, and in front is nothing, the taskbar or the desktop, what else their program shows (a folder is not meant), one that stays above all others, or a window of the picture"""
    front, shell, pid, name = user.GetForegroundWindow(), w.DWORD(), w.DWORD(), ctypes.create_unicode_buffer(80)
    if not user.FindWindowW('JJSahne', None):
        return False
    if not front:
        return True
    user.GetWindowThreadProcessId(user.GetShellWindow(), ctypes.byref(shell))
    user.GetWindowThreadProcessId(front, ctypes.byref(pid))
    user.GetClassNameW(front, name, 80)
    if user.GetWindowLongPtrW(front, -20) & 8:  # GWL_EXSTYLE, WS_EX_TOPMOST
        return True
    return pid.value == p.pid or name.value in ('Progman', 'WorkerW', 'Shell_TrayWnd', 'Shell_SecondaryTrayWnd') or pid.value == shell.value and name.value not in ('CabinetWClass', 'ExploreWClass')


def out_of_sight(p, o, way):
    """an open room, and a user who wants to see the desktop. What comes of it is written down and is not red: there is no rule for it yet"""
    before, same = user.GetForegroundWindow(), lambda: sum(a == b for a, b in zip(colours(), out_of_sight.desktop))  # noqa: E731
    open_ = same()
    if way == 'the taskbar':
        tray = parts(user.FindWindowW('Shell_TrayWnd', None))
        ours = [x for x in tray if 'Button' in x[0] and x[2].lower().startswith(text(o)[:8].lower())]  # not the icon: its name begins otherwise
        print(f'    in the taskbar: {ours or [x[2] for x in tray]}', flush=True)
        if not ours:
            print('::warning title=not tried::an open room and the taskbar: no button of the room was found there', flush=True)
            return False
        press_at(*ours[0][3])
    else:
        together(0x5B, dict(D=0x44, M=0x4D)[way[-1]])
    time.sleep(2.5)
    curtain, now = user.FindWindowW('JJSahne', None), same()
    # an open room hides the picture, which was there when the desktop was looked at: some points cannot be the same
    ends = 'the desktop can be seen' if now > open_ + 200 else 'the curtain covers the desktop' if now <= open_ + 60 else 'not clear'
    middle_ = user.GetAncestor(user.WindowFromPoint(w.POINT(user.GetSystemMetrics(0) // 2, user.GetSystemMetrics(1) // 2)), 2)
    print(f'::notice title=an open room and {way}::{ends}: of 400 points {now} are as on the desktop without a room, with the room open {open_} were. The room is {"minimised" if user.IsIconic(o) else "not minimised"} and {"visible" if user.IsWindowVisible(o) else "hidden"}, '
          f'its curtain {"is there" if curtain and user.IsWindowVisible(curtain) else "is not there"}; in front {whose(before)} before, now {whose(user.GetForegroundWindow())}; in the middle of the screen the mouse would reach {whose(middle_)}', flush=True)
    shot()
    return True


def back_in_sight(p, o):
    for _ in range(3):
        if user.IsIconic(o):
            user.ShowWindowAsync(o, 9)
            time.sleep(1)
        if user.GetForegroundWindow() == o:
            break
        alt_tab()
        time.sleep(1)
    return c.until(p, lambda: user.GetForegroundWindow() == o and not user.IsIconic(o), 5)


def waits_until_it_is_seen(p, node, mine, sender):
    """Windows ends a notice after some hundredths of a second when a room or a film fills the screen, and says that it was shown. The program waits, or gives it again; and one that the user has closed does not come back"""
    if NOT_TRIED:  # this Windows shows none
        return
    new, open_ = sys.getwindowsversion().build >= 22000, []

    def window_of(shape):
        open_.append(subprocess.Popen([sys.executable, '-c', WINDOW.replace('SHAPE', SHAPES[shape])], creationflags=NO_WINDOW))
        h = step(p, f'another program has a window ({shape})', lambda: user.FindWindowW(None, 'a window above the others' if shape == 'pinned' else 'a window of this trial'), 30)
        time.sleep(1)
        press_at(*middle(h))
        if not c.until(p, lambda: user.GetForegroundWindow() == h, 3):
            alt_tab()
        step(p, 'it is in front', lambda: user.GetForegroundWindow() == h)
        return h

    def close_it():
        while open_:
            open_[-1].kill()
            open_.pop().wait()

    def message(t):
        """where the log stood before it came"""
        step(p, 'no notice is on the screen', lambda: not notices_there(), 40)
        begun, before = len(written()), unread_said()
        from_outside(sender, node, mine, t)
        step(p, f'a message has come: {t}', lambda: unread_said() > before, 90)
        return begun

    def shown(begun):
        return len(re.findall('Windows (?:dedi|said) 0', written()[begun:]))

    def unseen(begun):
        return len(re.findall('gorulmeden bitti|before anybody saw it', written()[begun:]))

    def none_for(seconds, begun, what):
        came = c.until(p, lambda: shown(begun) or notices_there(), seconds)
        c.said(not came, f'{what}: no notice for {seconds} s', f'Windows showed {shown(begun)}; {" / ".join(written()[begun:].splitlines()[-6:])}')

    def it_stands(begun, what):
        def three_seconds():
            if not notices_there():
                return False
            time.sleep(3)
            return bool(notices_there())
        step(p, f'{what}: the notice comes, and stands there', three_seconds, 15)
        print(f'    Windows showed {shown(begun)}, of which {unseen(begun)} ended before anybody could see them', flush=True)

    def read():
        o = room(p, 1)
        read_box(p, o)
        leave(p, o)
    try:
        out_of_sight.desktop = colours()
        # a film
        window_of('film')
        begun = message('during a film')
        none_for(8, begun, 'a film fills the screen')
        close_it()
        it_stands(begun, 'the film is over')
        c.said(not unseen(begun), 'and that at the first time', str(unseen(begun)))
        read()
        # another room is open and minimised: its curtain is there, and the taskbar is in front. Then it is closed
        o = room(p, 0)
        user.PostMessageW(o, 0x112, 0xF020, 0)  # WM_SYSCOMMAND, SC_MINIMIZE
        if c.until(p, lambda: user.IsIconic(o) and covered(p), 5):
            begun = message('under the curtain')
            step(p, 'the program knows that the curtain would end its notice', lambda: re.search('bildirim bekliyor: oda 1|a notice waits: a room 1', written()[begun:]))
            none_for(5, begun, 'under the curtain of a room')
            user.PostMessageW(o, 0x112, 0xF120, 0)  # SC_RESTORE; and closed before the room itself can say it
            user.PostMessageW(o, 0x10, 0, 0)  # WM_CLOSE
            early, late, closing = False, False, time.time()
            drawn = 0  # so long the curtain took to go: 0.85 s, or nothing if the room was not in front by then
            while time.time() < closing + 10 and not late:
                late = bool(shown(begun))  # first the log, then the curtain
                if user.FindWindowW('JJSahne', None):
                    early, drawn = early or late, time.time() - closing
                time.sleep(0.01)
            gone(p, ROOM)
            if late and not early and drawn < 0.8:
                print(f'::warning title=not tried::a notice while a room closes: the curtain went at once, after {drawn:.2f} s', flush=True)
                it_stands(begun, 'the room has closed')
            elif late:
                c.said(not early, 'the room closes: Windows is given the notice only when the curtain has gone')
                it_stands(begun, 'the room has closed')
                c.said(not unseen(begun), 'and that at the first time', str(unseen(begun)))
            else:
                print(f'::warning title=not tried::a notice while a room closes: the room said it itself. {" / ".join(written()[begun:].splitlines()[-4:])}', flush=True)
        else:
            print(f'::warning title=not tried::a notice under the curtain: the room was {"" if user.IsIconic(o) else "not "}minimised, in front {whose(user.GetForegroundWindow())}', flush=True)
            back_in_sight(p, o)
            leave(p, o)
        read()
        # that room is behind a window of another program that stays above all others
        h = window_of('pinned')
        o = room(p, 0)
        for _ in range(3):
            if user.GetAncestor(user.WindowFromPoint(w.POINT(*middle(h))), 2) == h:  # a click goes only where this window can be seen, not into the room
                press_at(*middle(h))
            else:
                alt_tab()
            if c.until(p, lambda: user.GetForegroundWindow() == h, 3):
                break
        step(p, 'a window that stays above all others is in front of the room', lambda: user.GetForegroundWindow() == h)
        begun = message('while the room is behind')
        none_for(8, begun, 'the room is behind a window that stays above all others')
        close_it()
        step(p, 'that window is closed, and the room is in front', lambda: back_in_sight(p, o))
        step(p, 'so the room says it, with a card', lambda: user.IsWindowVisible(user.FindWindowW('OdaKart', {'tr': 'Yeni mesaj. Mesaj', 'en': 'New message. Messages'}[language])), 5)
        c.said(not shown(begun), 'and no notice of Windows comes', str(shown(begun)))
        leave(p, o)
        read()
        # behind a plain one
        window_of('small')
        o = room(p, 0)
        alt_tab()

        def another():  # on Server 2025 Alt+Tab brought the runner's own window once, which an earlier trial had minimised: another program as well
            f = user.GetForegroundWindow()
            return f and not covered(p)
        step(p, 'a plain window of another program is in front of the room', another)
        print(f'    in front is {whose(user.GetForegroundWindow())}', flush=True)
        begun = message('while the room is behind a plain one')
        it_stands(begun, 'the room is behind another program')
        c.said(not unseen(begun), 'and that at the first time', str(unseen(begun)))
        close_it()
        step(p, 'the room is in front again', lambda: back_in_sight(p, o))
        leave(p, o)
        read()

        def closed(o):  # however it stands
            user.PostMessageW(o, 0x10, 0, 0)  # WM_CLOSE
            gone(p, ROOM)
        # the desktop with an open room: remarks, none of them red
        for way in ('the taskbar', 'Windows and M', 'Windows and D'):
            o = room(p, 0)
            if out_of_sight(p, o, way):
                begun, waits = message(f'after {way}'), covered(p)
                front = whose(user.GetForegroundWindow())
                came = c.until(p, lambda: shown(begun), 6)
                print(f'::notice title=a notice after {way}::by its rule the program {"waits" if waits else "gives it"}, and it {"was given" if came else "was not given"} within 6 s, {unseen(begun)} times unseen; in front {front}', flush=True)
            if way[-1] == 'D':  # all windows back, the picture too
                together(0x5B, 0x44)
                time.sleep(1.5)
            closed(o)
            read()
        # a room is opened just after the notice has come: remarks
        rounds, missed = [100, 300, 1000], set()
        for ms in rounds:
            begun, h = message(f'a room {ms} ms later'), body(p)
            c.place(h, True)
            if not c.until(p, notices_there, 20):
                print(f'::warning title=not tried::a room {ms} ms after a notice: none came', flush=True)
                read()
                continue
            came, seen_for, curtain, at = time.time(), None, None, None
            while time.time() < came + ms / 1000 or (not at and time.time() < came + ms / 1000 + 2):  # the pixels move: aimed at until the click
                if at := point_of(h, 0):
                    user.SetCursorPos(*at)
                time.sleep(0.005)
            for flag in (2, 4):
                user.mouse_event(flag, 0, 0, 0, None)
            while time.time() < came + 6 and (curtain is None or seen_for is None) and not (curtain is None and time.time() > came + 4):
                if curtain is None and user.FindWindowW('JJSahne', None):
                    curtain = time.time() - came
                if seen_for is None and not notices_there():
                    seen_for = time.time() - came
                time.sleep(0.005)
            if curtain is None:
                print(f'::warning title=not tried::a room {ms} ms after a notice: the click missed the picture{", the second time" if ms in missed else ": once more, at the end"}', flush=True)
                if ms not in missed:
                    missed.add(ms)
                    rounds.append(ms)
                read()  # it takes the notice along: nobody has seen to it, and it can stand there for as long as the mouse lies still
                continue
            o = arrived(p, window(p, ROOM), 0)
            print(f'::notice title=a room {ms} ms after a notice::its curtain came {curtain * 1000:.0f} ms after the notice was seen; the notice was there for {"more than 6 s" if seen_for is None else f"{seen_for * 1000:.0f} ms"}; the program: {" / ".join(re.findall("(?:Windows dedi|Windows said) .*", written()[begun:]))}; counted as unseen: {unseen(begun)}', flush=True)
            before = shown(begun)
            leave(p, o)
            print(f'    after the room was left it {"came again" if c.until(p, lambda: shown(begun) > before, 10) else "did not come again within 10 s"}; {" / ".join(written()[begun:].splitlines()[-6:])}', flush=True)
            read()
        if new:  # nothing tells the program that Windows is not to disturb: the notice is lost, and owed
            on = False
            try:
                if on := surely_disturb('on'):
                    begun = message('do not disturb')
                    step(p, 'Windows has ended the notice before anybody could see it, and the program knows', lambda: unseen(begun), 20)
            finally:
                off = surely_disturb('off')
            step(p, 'do not disturb is off again', lambda: off, 1)  # what follows needs notices
            if on:
                if shown(begun) <= unseen(begun):  # not yet given again by the clock, after 30 s
                    menu_once(p)
                it_stands(begun, 'the user is back and has opened the menu')
                read()
            else:
                print('::warning title=not tried::a notice with do not disturb: it could not be switched on, twice', flush=True)
        # closed with its X
        parts(user.FindWindowW('Shell_TrayWnd', None))  # the first time takes seconds, and a notice lives for five
        for n in range(3):
            begun = message(f'closed by hand {n}')
            h = step(p, 'its notice is there', notices_there, 20)[0]
            cross = [at for kind, id_, name, at in parts(h) if 'Button' in kind and ('dismiss' in id_.lower() or any(x in name.lower() for x in ('close', 'dismiss', 'move this')))]
            if cross and h in notices_there():
                break
            print(f'    the notice had gone before its X was found: {cross}', flush=True)
            read()
        else:
            print('::warning title=not tried::the X of a notice was not found in time, three times', flush=True)
            return
        press_at(*cross[0])
        step(p, 'a click on its X: it goes', lambda: not notices_there(), 5)
        time.sleep(33)  # one that is owed comes after 30 s
        c.said(shown(begun) == 1 and not unseen(begun), 'and it does not come again', f'shown {shown(begun)}, unseen {unseen(begun)}: {" / ".join(written()[begun:].splitlines()[-6:])}')
        read()
    finally:
        close_it()


def keyboard_with_a_notice(p, click=False):
    """a notice of another program stands there and has the keyboard, given to it with Windows' own keys (Windows, Shift and V); then a right click on the picture. Esc closes the menu,
    and so does a click beside it"""
    if NOT_TRIED:  # this Windows shows none
        return
    there = notices_there
    step(p, 'no notice is on the screen', lambda: not there(), 40)
    holds_nothing_back(p)
    own = subprocess.Popen(['powershell', '-NoProfile', '-Command', OWN.replace('SECONDS', '60')], creationflags=NO_WINDOW)
    try:
        step(p, 'a notice of the trial itself has come', there, 24)
        with Keyboard() as k:
            together(0x5B, 0x10, 0x56)
            c.until(p, lambda: user.GetForegroundWindow() in there(), 3)
        print(f'    the keys were pressed; the keyboard at each change: {k.seen}; notices: {[whose(h) for h in there()]}', flush=True)
        if click:
            menu_watched(p)
            at = user.GetSystemMetrics(0) - 40, 40  # the empty desktop: not the menu, the picture or the notice, which would do something of their own
            print(f'    a click beside the menu, on {whose(user.GetAncestor(user.WindowFromPoint(w.POINT(*at)), 2))}', flush=True)
            has = user.GetForegroundWindow() in there()
            press_at(*at)
            gone(p, c.MENU)
        else:
            menu_once(p, True)
            has = menu_watched.by_a_notice
        if not has:  # then this was only the menu as in every other trial
            print('::warning title=not tried::the menu while a notice has the keyboard: once the menu was open the notice did not have it', flush=True)
        c.said(True, f'{"a click beside it" if click else "Esc"} closes the menu, {"although a notice had the keyboard" if has else "but no notice had the keyboard"}')
    finally:
        own.kill()
        own.wait(10)
    if there():
        clear_the_screen()


def the_icon(p):
    """the icon itself, with the mouse: Windows gives the click to the program"""
    print(f'    taken out of the hidden ones: {taken_out()}', flush=True)
    time.sleep(2)
    for right, name in ((False, 'JJTepsi'), (True, c.MENU)):
        click_the_icon(p, right)
        window(p, name)
        c.said(True, f'a click with the {"right" if right else "left"} button on the icon')
        time.sleep(0.5)
        key(0x1B)
        gone(p, name)
    answers(p, 'the icon was clicked')


NAME, MEANWHILE = 'trial-name', 'trial-two'
sent_on = []  # the names that a trial has handed over


def owner(node, name):
    return ask(node.port, '/name/' + name).get('sahip')


# what stands on the page of a purchase while it goes on: its steps, each in the words for "still to come", "at work" or "done", and below the one that is at work how far it is
WAITS, PASSES, WRITES = {'tr': (('Ön kayıt gönderildi', 'Bir bloğa girmesi bekleniyor', 'İsim ağa açıklanıyor', 'Ağ ismi sana yazıyor'),
                                ('Ön kayıt gönderildi', '{} / 3 blok geçti, ismin bu sırada gizli', 'İsim ağa açıklanıyor', 'Ağ ismi sana yazıyor'),
                                ('Ön kayıt gönderildi', 'Ağ ön kaydı bekletti', 'İsim ağa açıklandı', 'Bir sonraki blokta görünür')),
                         'en': (('First step sent', 'Waiting for it to get into a block', 'The name is told to the network', 'The network writes the name to you'),
                                ('First step sent', '{} of 3 blocks have passed; your name stays hidden meanwhile', 'The name is told to the network', 'The network writes the name to you'),
                                ('First step sent', 'The first step has waited long enough', 'The name was told to the network', 'It shows with the next block'))}[language]


def step_stands(p, what, name, lines):
    """the page of a purchase, as it can be read on the screen. Its lines are drawn anew all the time and are in the memory only for that moment, so that is not looked at. The node mines nothing meanwhile: it stands still"""
    whole, seen = '\n'.join(({'tr': '{} alınıyor', 'en': 'Buying {}'}[language].format(name + '.jj'), *lines)), []
    step(p, what, lambda: readable(whole, seen) or time.sleep(0.5), 60)


def says_blocks(passed):
    """how many blocks have passed, by the digit alone: for the reader of whole sentences 0 of 3 and 1 of 3 are as good as the same. It stands still meanwhile"""
    wanted, read = {'tr': r'(\d)\s*/\s*3\s*bl', 'en': r'(\d)\s*of\s*3\s*bl'}[language], []
    for turned in (False, True):
        read += [n for x in on_screen(turned=turned) for n in re.findall(wanted, x)]
        if str(passed) in read:
            break
    if not read:
        print(f'::warning title=not tried::that the page counts {passed} of 3 blocks: no reading of the screen has that digit', flush=True)
        return
    c.said(str(passed) in read, f'and it says {passed} of 3', f'{read}')


def one_block(node, most=1):
    """lets the node find a block, and stops it again. It can find more before it hears that: how many came"""
    before = node.height()
    node.mines(True)
    try:
        assert wait(lambda: node.height() >= before + most, 90), 'the node finds no block'
    finally:
        node.mines(False)
    return node.height() - before


def buy_step_by_step(p, o, node, name):
    """every step that waits for the network is held there until it was read: the node mines only from one to the next. The two others, sending the first step and telling the name, wait for nothing; they are seen as done in the next one"""
    node.mines(False)
    try:
        buy(p, o, name)
        step_stands(p, 'the first step is sent, and waits for a block', name, WAITS)
        passed = one_block(node)
        if passed < 3:  # with the third the name is told
            step_stands(p, 'some of the blocks have passed', name, [x.format(passed) for x in PASSES])
            says_blocks(passed)
            one_block(node, 3 - passed)
        else:
            print(f'::warning title=not tried::the page of a purchase while its blocks pass: {passed} came at once, and the waiting was over before it could be read', flush=True)
        if owner(node, name):
            print('::warning title=not tried::the page of a purchase while the name is told: it was in a block before that could be read', flush=True)
        else:
            step_stands(p, 'the name is told, and waits for the next block', name, WRITES)
            c.said(not owner(node, name) and purchases(0) == 0, 'until then it is not ours, and the purchase goes on', f'{owner(node, name)}, {purchases(0)}')
    finally:
        node.mines(True)


def buy(p, o, name):
    fill(p, o, FIELD, name, 'name')
    fill(p, o, PASS, PASSWORD, 'password')
    press(p, o, MAIN, 'take the name')
    agree(p, o, name)


def purchases(code):
    """how many have ended with it"""
    return len(re.findall(rf'(?:isim alma bitti, kod|registering a name ended, code) {code}\b', written()))


def bought(p, node, name, count):
    by_block(p, node, f'{name} is ours', lambda: owner(node, name), 60, 180)
    step(p, 'and the program that bought it ended well', lambda: purchases(0) == count, 60)


def told(p, name):
    says(p, 'the room says so', {'tr': f'{name}.jj artık senin. Bir yıl boyunca cüzdanının, mesajının, mailinin ve sayfanın adresi bu. Birkaç blok sonra kesinleşir.',
                                 'en': f'{name}.jj is yours now. For one year it is the address of your wallet, your messages, your mail and your page. That is final after a few blocks.'}[language])


def bought_meanwhile(p, node, mine):
    """a purchase that goes on after its room was left. The node mines nothing until the question before closing was seen: otherwise the purchase could be over before it"""
    o = room(p, 3)
    node.mines(False)
    try:
        buy(p, o, MEANWHILE)
        leave(p, o)
        for again in (False, True):
            press(p, icon(p), ICON + 9, 'close')
            k = window(p, CLOSING)
            control(p, k, NOT_NOW, 'wait for it')
            if not again:
                c.said(re.search(r'(?:is suruyor|work under way) \(1\)', written()), 'closing asks because of the purchase', written()[-300:])
                press(p, k, NOT_NOW, 'wait for it')
                gone(p, CLOSING)
                answers(p, 'it goes on')
        c.said(not owner(node, MEANWHILE), 'the name is not bought yet')
        height = node.height()
        shown = lambda: len(re.findall(r'(?:bildirim: Windows dedi|notice: Windows said) 0\b', written()))
        before = shown()
        node.mines(True)
        step(p, 'a block comes', lambda: node.height() > height, 60)
        stands = CLOSING in c.windows(p.pid)  # first the window, then the log: the purchase needs some blocks more
        c.said(stands and purchases(0) == 1, 'the question stands as long as the purchase goes on', f'{stands}, {purchases(0)} purchases have ended')
    finally:
        node.mines(True)
    bought(p, node, MEANWHILE, 2)
    gone(p, CLOSING, 60)  # the question has no reason any more
    answers(p, 'and the picture is still there')
    c.said(owner(node, MEANWHILE) == raw[mine], 'the name belongs to who bought it', f'{owner(node, MEANWHILE)}')
    if not NOT_TRIED:
        step(p, 'a notice about it has come', lambda: shown() > before, 90)  # by the log: whether Windows has taken it away again by now is not asked
        print(f'    on the screen: {[whose(h) for h in notices_there()]}', flush=True)
    o = room(p, 3)
    told(p, MEANWHILE)
    if not NOT_TRIED:  # taken back as the room opened. One that stays lies over the window of the icon in every trial after this one (Server 2022, five runs)
        step(p, 'the notice about it has gone', lambda: not notices_there(), 8)
    press(p, o, MAIN, 'OK')
    control(p, o, FIELD, 'the field for a name, there again')
    list_has_lines(p, o, 'its list has lines')
    since = len(written())
    leave(p, o)
    if not NOT_TRIED:  # a room fills the screen, and Windows may have held it back until now
        time.sleep(6)
        others, sentence = [], {'tr': f'Cüzdandan haber var: {TITLES[3]} odası.', 'en': f'News from the wallet: the {TITLES[3]} room.'}[language]
        there = notices_on_the_screen(sentence, others)
        c.said(there is None, 'and it does not stand there when the room was left', f'{there and whose(there)}')
        after = re.split(r'(?:bildirim: Windows dedi|notice: Windows said) 0\b', written()[since:])
        c.said(len(after) == 1 or re.search('bildirim geri alindi|notice taken back', after[-1]), 'one that came up after that was taken back', after[-1][-600:])
        print(f'    {len(after) - 1} came up after it; other notices there: {others}', flush=True)
        print('    its log: ' + ' / '.join([x for x in written().splitlines() if re.search('bildirim|notice|tray icon', x)][-6:]), flush=True)


BROKEN = 42


def breaks_down(p, node):
    """the program of the wallet ends in the middle of its work, by us, with a code that it never gives itself: the picture has to log it, otherwise the search at the end
    would find nothing whatever happens. The node mines nothing, so the purchase is the one program that is there to stay"""
    o = room(p, 3)
    node.mines(False)
    try:
        buy(p, o, 'trial-three')
        step_stands(p, 'its first step is sent', 'trial-three', WAITS)

        def ours():
            return {x['ProcessId'] for x in processes() if x['ParentProcessId'] == p.pid and x['ExecutablePath'] and os.path.normcase(os.path.realpath(x['ExecutablePath'])) == os.path.normcase(exe)}

        def stays():
            first = ours()
            time.sleep(3)
            return first & ours()
        found = step(p, 'the purchase has a program', stays, 60)
        c.said(len(found) == 1, 'and only one', f'{len(found)}')
        for pid in found:
            h = c.kernel.OpenProcess(0x1001, False, pid)  # PROCESS_TERMINATE, PROCESS_QUERY_LIMITED_INFORMATION
            assert h and is_ours(h) and c.kernel.TerminateProcess(h, BROKEN), ctypes.get_last_error()
            c.kernel.CloseHandle(h)
        step(p, 'the log says that it did not end by itself', lambda: re.search(rf'(?:kendi bitmedi, cikis kodu|did not end by itself, exit code) 0x{BROKEN:08x}\b', written()))
        step(p, 'and that the purchase ended so', lambda: purchases(BROKEN) == 1)
        answers(p, 'after that')
        says(p, 'the room says that the deposit is locked, and how the purchase is finished', {
            'tr': 'İsim için ayırdığın depozito kilitli duruyor. Aynı ismi yeniden al: ikinci bir depozito olmadan biter.',
            'en': 'The deposit you set aside for the name is locked. Register the same name again: it is finished without a second deposit.'}[language])
        c.said(not owner(node, 'trial-three'), 'the name is not bought')
    finally:
        node.mines(True)
    # and so it is: with the same name, the password, and no other question. Left as it was, every picture after this one would say at its start that a purchase was cut off
    ended_well = purchases(0)
    press(p, o, MAIN, 'OK')
    fill(p, o, FIELD, 'trial-three', 'name')
    step(p, 'the button goes on with the purchase', lambda: text(user.GetDlgItem(o, MAIN)) == {'tr': 'Kaldığı yerden sürdür', 'en': 'Continue the purchase'}[language], 60)
    fill(p, o, PASS, PASSWORD, 'password')
    press(p, o, MAIN, 'go on')
    by_block(p, node, 'trial-three is ours', lambda: owner(node, 'trial-three'), 60, 180)
    step(p, 'and the program that finished it ended well', lambda: purchases(0) == ended_well + 1, 60)
    told(p, 'trial-three')
    press(p, o, MAIN, 'OK')
    control(p, o, FIELD, 'the field for a name, there again')
    leave(p, o)


def own_form(p, o):
    """the form of the list. While the messages are open the room can have led to the newest one that is not read"""
    tab(p, o, 0, 'write')
    if user.GetWindowLongW(user.GetDlgItem(o, FIELD), -16) & 0x800:  # GWL_STYLE, ES_READONLY
        back_to_list(p, o)


def to_a_name(p, node, mine, other):
    """money to a name that somebody else has by now; a message to one of our own: the first press shows whose it is and sends nothing"""
    o = room(p, 0)
    before = node.has(other)
    if not c.said(owner(node, NAME) == raw[other], 'the name was handed over before', 'the hand-over was sent in "violet", but the name is at: ' + str(owner(node, NAME)) if NAME in sent_on
                  else 'not tried: the trial "violet" ended before it handed the name over. What is red there is the reason'):
        raise Red
    fill(p, o, FIELD, NAME, 'recipient')
    fill(p, o, FIELD + 1, '2', 'amount')
    fill(p, o, PASS, PASSWORD, 'password')
    press(p, o, MAIN, 'send')
    agree(p, o, '2')
    by_block(p, node, 'the JJ are at who has the name', lambda: node.has(other) == before + 200000000)
    leave(p, o)
    o, count = room(p, 1), lambda: node.status().get('zarf')
    before = count()
    own_form(p, o)
    for i, t in enumerate((MEANWHILE, 'to a name')):
        fill(p, o, FIELD + i, t, f'field {i + 1}')
    password(p, o)
    press(p, o, MAIN, 'send')
    says(p, 'it shows whose name that is', {'tr': f'{MEANWHILE} şu adres:\n', 'en': f'{MEANWHILE} is this address:\n'}[language] + mine)
    step(p, 'and asks for the password again', lambda: text_of(user.GetDlgItem(o, PASS), 0xE, 0, None) == 0)
    time.sleep(4)
    c.said(count() == before, 'nothing was sent yet', f'{before} {count()}')
    password(p, o)
    press(p, o, MAIN, 'send')
    step(p, 'the node has it', lambda: (count() or 0) > before, 90)
    read_box(p, o)
    list_has_lines(p, o, 'something stands in the inbox')
    opened_talk(p, o, mine, 'to a name')
    c.said(count() == before + 1, 'exactly one message was sent', f'{before} {count()}')
    leave(p, o)


def behind(p):
    """another program comes in front of an open room, by Alt+Tab, and the room again: what was typed is there, and typing goes on where it was"""
    title = 'the other program of this trial'
    program = subprocess.Popen([sys.executable, '-c', f'import tkinter as t; r = t.Tk(); r.title({title!r}); r.geometry("240x90+20+20"); r.mainloop()'], creationflags=NO_WINDOW)
    front = lambda h: user.GetForegroundWindow() == h  # noqa: E731
    try:
        h = step(p, 'another program has a window', lambda: user.FindWindowW(None, title), 30)
        time.sleep(1)
        press_at(*middle(h))
        step(p, 'it is in front', lambda: front(h))
        o = room(p, 0)
        fill(p, o, FIELD, 'abc', 'recipient')
        c.said(front(o), 'the room is in front')
        alt_tab()
        step(p, 'Alt+Tab: the other program is in front, and is seen', lambda: front(h) and user.GetAncestor(user.WindowFromPoint(w.POINT(*middle(h))), 2) == h)
        answers(p, 'from behind')
        time.sleep(2)
        c.said(front(h), 'it stays in front')
        alt_tab()
        step(p, 'Alt+Tab: the room is in front', lambda: front(o) and user.GetAncestor(user.WindowFromPoint(w.POINT(*middle(h))), 2) != h)
        time.sleep(0.5)
        write('def')
        step(p, 'typing goes on in the field', lambda: text(user.GetDlgItem(o, FIELD)) == 'abcdef')
        leave(p, o)
    finally:
        program.kill()
        program.wait()


SITE = '<!doctype html><meta charset="utf-8"><link rel="stylesheet" href="look/style.css"><title>klasör ığüşöç</title><p>out of a folder'
STYLE = 'p { color: teal }'
def violet(p, node, mine, other):
    o = room(p, 3)
    name = NAME
    main_button(p, o, 'a name, with nothing typed')
    c.said(not lines_there(o), 'there is no name yet')
    buy_step_by_step(p, o, node, name)
    bought(p, node, name, 1)
    first = owner(node, name)
    told(p, name)
    list_has_lines(p, o, 'the name comes into the list by itself')
    press(p, o, MAIN, 'OK')
    control(p, o, FIELD, 'the field for a name, there again')
    by_name, by_address = (f'{x}.localhost:{node.port + 10}' for x in (f'{name}.jj', mine))
    # a folder is a site, with the number of its files; a page that was typed (None) is called a page
    online = lambda files: says(p, 'and the program that published it ended well', {  # noqa: E731
        'tr': 'Sayfan yayında. Adresi: ' if files is None else f'Siten yayında ({files} dosya, ',
        'en': 'Your page is online. Its address: ' if files is None else f'Your site is online ({files} file{"s" * (files != 1)}, '}[language])
    tab(p, o, 2, 'folder')
    main_button(p, o, 'a folder, without the password')
    (site_folder / 'look').mkdir(parents=True)
    (site_folder / 'index.html').write_text(SITE, encoding='utf-8')
    (site_folder / 'look' / 'style.css').write_text(STYLE)
    for chosen in (False, True):
        fill(p, o, PASS, PASSWORD, 'password')
        press(p, o, MAIN, 'choose a folder')
        dialog(p)
        time.sleep(3)
        if chosen:  # what lies on the desktop is in the list as it opens
            choose_folder(p, site_folder.name)
        else:
            key(0x1B)
            gone(p, DIALOG)
            time.sleep(3)
            c.said(not ask(node.port, '/sites'), 'no folder chosen: nothing is published')
        answers(p, 'a folder chosen' if chosen else 'no folder chosen')
    step(p, 'under the name stands the site of the folder', lambda: page(node, by_name) == SITE, 90)
    c.said(page(node, by_name, 'look/style.css') == STYLE, 'with the file in the folder in it', page(node, by_name, 'look/style.css')[:300])
    online(2)
    tab(p, o, 1, 'page')
    main_button(p, o, 'a page, with nothing typed')
    fill(p, o, FIELD + 1, 'Deneme ığüşöç', 'title')
    fill(p, o, FIELD + 2, 'first line\nsecond line', 'text')
    fill(p, o, PASS, PASSWORD, 'password')
    press(p, o, MAIN, 'publish')
    typed = lambda site: all(x in page(node, site) for x in ('Deneme ığüşöç', 'second line'))  # noqa: E731
    step(p, 'under the name stands what was typed', lambda: typed(by_name), 90)
    online(None)
    answers(p, 'after publishing')
    c.said(typed(by_address), 'under the address too', page(node, by_address)[:300])
    tab(p, o, 3, 'open my site')
    fill(p, o, FIELD, name, 'name')
    opens(p, o, by_name)
    tab(p, o, 4, 'hand over')
    main_button(p, o, 'handing over, with nothing typed')
    fill(p, o, FIELD, name, 'name')
    fill(p, o, FIELD + 1, other, 'new owner')
    fill(p, o, PASS, PASSWORD, 'password')
    press(p, o, MAIN, 'hand over')
    agree(p, o, name)
    sent_on.append(name)
    by_block(p, node, 'the name has another owner', lambda: owner(node, name) not in (None, first))
    c.said(typed(by_address) and not typed(by_name), 'the page stays with its address and does not go with the name', page(node, by_name)[:300])
    tab(p, o, 3, 'open my site')
    fill(p, o, FIELD, '', 'name')
    opens(p, o, by_address)
    leave(p, o)


def page(node, site, path=''):
    """what a browser gets that opens this address"""
    try:
        return urllib.request.urlopen(urllib.request.Request(f'http://127.0.0.1:{node.port + 10}/{path}', headers={'Host': site}), timeout=10).read().decode()
    except urllib.error.HTTPError as e:  # "no page yet" is said with 404
        return e.read().decode(errors='replace')
    except OSError as e:
        return repr(e)


BROWSERS = 'msedge.exe', 'chrome.exe', 'firefox.exe', 'iexplore.exe'


def processes():
    """a list that could not be read is no empty one: whoever asks whether something is gone would hear yes"""
    for _ in range(3):
        r = subprocess.run(['powershell', '-NoProfile', '-Command', "[Console]::OutputEncoding=[Text.Encoding]::UTF8;ConvertTo-Json -Compress @(Get-CimInstance Win32_Process | "
                            'select ProcessId,ParentProcessId,Name,ExecutablePath,CommandLine)'], capture_output=True, timeout=60, creationflags=NO_WINDOW)
        found = json.loads(r.stdout or b'[]') if not r.returncode else []
        if any(x['ProcessId'] == os.getpid() for x in found):
            return found
        time.sleep(1)
    raise RuntimeError(f'the list of processes could not be read: {r.returncode}, {len(found)} of them, {r.stderr[-300:]}')


def programs():
    """{number of the process: its name and command line}"""
    return {x['ProcessId']: f'{x["Name"]} {x["CommandLine"] or ""}' for x in processes()}


def opens(p, o, site):
    """the button of the tab "open my site": a browser with this address"""
    before = programs()
    new = lambda: {k: v for k, v in programs().items() if k not in before}  # noqa: E731
    try:
        main_button(p, o, 'open my site')
        try:
            step(p, f'a browser opens {site[:20]}', lambda: any(site in x and x.lower().startswith(BROWSERS) for x in new().values()), 60)
        except Red:
            c.said(False, '  what started instead', ' / '.join(x[:160] for x in new().values()))
            raise
        time.sleep(3)
    finally:
        for x in [k for k, v in new().items() if v.lower().startswith(BROWSERS)]:  # only what was opened here
            subprocess.run(['taskkill', '/f', '/t', '/pid', str(x)], capture_output=True)


def setting(name, value, part='ag'):
    ctypes.windll.kernel32.WritePrivateProfileStringW(part, name, value, str(ini))


def as_setup_makes_it(name, rules):
    """a folder whose node the picture starts without a question, because the list of the setup has it: its path and port"""
    own, port = home / name, free_port()
    own_nodes.append((own, port))
    own.mkdir()
    (own / 'rules.json').write_text(rules)
    (own / 'join.json').write_text(json.dumps({'fromGenesis': True, 'node': {'port': str(port), 'discovery': '0', 'mine': '0', 'name': name}}))
    about = json.loads(jjnet('folder', '--data', own))
    known = work / 'state' / 'JJ' / 'folders.json'
    known.parent.mkdir(parents=True, exist_ok=True)
    all_ = json.loads(known.read_text()) if known.exists() else {}
    known.write_text(json.dumps({**all_, '\\\\?\\' + os.path.realpath(own): {'by': 'setup', 'at': str(own), 'digest': about['digest']}}))
    return own, port


def change_network(p, name, off):
    """in the window about the network. off: its node does not run yet. The picture ends, and another one opens"""
    s, line = clicked(p, lambda: c.click(body(p), False, True), c.NETWORK), None
    for _ in range(5):
        press(p, s, STATE_NET, 'choose a network')
        m, lines = lines_of(window(p, c.MENU))
        line = next((i for i, x in enumerate(lines) if x.startswith(name) and off == any(y in x for y in ('kapalı, seçince açılır', 'off, starts when chosen'))), None)
        if line is not None:
            break
        key(0x1B)
        gone(p, c.MENU)
        time.sleep(6)  # it looks for networks every twelve seconds
    if not c.said(line is not None, f'{name} can be chosen', ' | '.join(lines)):
        raise Red
    choose(m, line)
    q = next_picture(p)
    ended(p, 'the picture of the network before closes')
    step(q, f'it hears {name}', lambda: name in '\n'.join(menu_once(q)), 60)
    return q


def another_network(node):
    """from one network to another, whose node starts with it and which has no wallet yet, and back"""
    own, port = as_setup_makes_it('second', (node.folder / 'rules.json').read_text().replace(NET, SECOND))
    join = node.folder / 'join.json'  # the port of the first one too: the picture finds a node on another port than the usual ones by its folder
    record = json.loads(join.read_text()) if join.exists() else {}
    record.setdefault('node', {})['port'] = str(node.port)
    join.write_text(json.dumps(record))
    runs = lambda: bool(ask(port, '/status'))  # noqa: E731
    p = picture('--ag', node.port)
    try:
        step(p, 'it hears the node', lambda: NET in '\n'.join(menu_once(p)), 60)
        p = change_network(p, SECOND, True)
        c.said(ask(port, '/rules').get('network') == SECOND, 'its node runs')
        c.said(bool(node.status()), 'the node before goes on: somebody else started it')
        wallet_of_new_words(p, home / 'cuzdanlar' / f'{SECOND}.json', SECOND)
        p = change_network(p, NET, False)
        c.said(not runs(), 'the node that the picture had started has stopped')
        press(p, icon(p), ICON + 9, 'close')
        ended(p, 'closed by the icon')
    finally:
        if runs():
            jjnet('stop', '--data', own, '--port', port, good=False)
        setting('baslattigim', None)


def closing(node, keystore):
    """by the menu and by the icon. A node that somebody else started is left alone; about its own the picture asks"""
    p = picture('--ag', node.port)
    step(p, 'it hears the node', lambda: node.port and NET in '\n'.join(menu_once(p)), 60)
    m, lines = menu(p)
    choose(m, len(lines) - 1)
    ended(p, 'closed by the menu, beside a node that is not its own')
    c.said(bool(node.status()), 'and that node goes on')
    p = picture('--ag', free_port())
    m, lines = menu(p)
    c.said(lines[-1] == {'tr': 'Kapat', 'en': 'Close'}[language], 'the last line of the menu closes', lines[-1])
    choose(m, len(lines) - 1)
    ended(p, 'closed by the menu, without a node')

    # a folder as the setup makes it: the picture starts its node and asks about it at the end
    own, port = as_setup_makes_it('own', (node.folder / 'rules.json').read_text())
    setting('kapi', str(port))
    setting('baslattigim', str(own))
    runs = lambda: bool(ask(port, '/status'))  # noqa: E731

    def open_with_own():
        p = picture()
        step(p, 'its own node runs', runs, 90)
        time.sleep(16)  # and it knows that this is the one (the list is read every twelve seconds)
        return p

    def ask_by(p, way):
        if way == 'the menu':
            m, lines = menu(p)
            choose(m, len(lines) - 1)
        else:
            press(p, icon(p), ICON + 9, 'close')
        return window(p, CLOSING)
    try:
        p = open_with_own()
        for way in ('the menu', 'the icon'):
            press(p, ask_by(p, way), NOT_NOW, 'not now')
            gone(p, CLOSING)
            answers(p, f'{way}, not now: it goes on')
        press(p, ask_by(p, 'the menu'), KEEP_NODE, 'the node stays')
        ended(p, 'closed by the menu, its own node stays')
        time.sleep(2)
        c.said(runs(), 'and the node goes on')
        p = open_with_own()
        press(p, ask_by(p, 'the icon'), STOP_NODE, 'the node stops too')
        ended(p, 'closed by the icon, its own node stops', 60)
        c.said(c.until(p, lambda: True, 0) is None and not runs(), 'and the node has stopped')
    finally:
        if runs():
            jjnet('stop', '--data', own, '--port', port, good=False)
        setting('baslattigim', None)


def closing_beside_a_notice(node, mine, sender):
    """a program that ends while its notice stands there takes it along. On Server 2025 it stayed, over the menu of every program that came after, and none of them could take it away"""
    if NOT_TRIED:  # this Windows shows none
        return
    for n, age in enumerate((None, None, 0, 0, 0.3, 2)):  # None: the program has only just given it to Windows, and it is not on the screen yet
        p = picture('--ag', node.port)
        step(p, 'no notice is on the screen', lambda: not notices_there(), 40)
        holds_nothing_back(p)
        before = unread_said()
        from_outside(sender, node, mine, f'and then it closes {n}')
        if age is None:
            end = time.time() + 90
            while unread_said() == before and time.time() < end:
                time.sleep(0.005)
            c.said(unread_said() > before, 'the program has asked for a notice')
        else:
            step(p, 'a notice has come', notices_there, 90)
            time.sleep(age)
        there = bool(notices_there())
        user.PostMessageW(main_window(p), 0x10, 0, 0)  # WM_CLOSE, as taskkill sends it: the menu and the window of the icon would take the notice back before
        ended(p, 'told to close as the notice was given' if age is None else f'told to close {age} s after the notice came')
        print(f'    a notice was on the screen when it was told: {there}; its log: {" / ".join(written().splitlines()[-5:])}', flush=True)
        c.said(wait(lambda: not notices_there(), 1) and not wait(notices_there, 2), 'and its notice has gone with it', f'windows of Windows: {core_windows()}')
        if notices_there():
            shot()
            clear_the_screen()


class Gate:
    """stands before a node and passes on what comes. A transaction waits here until `go`, as beside a node that takes long; the wallet gives it a minute"""
    def __init__(self, node):
        self.node, self.held, self.go = node, threading.Event(), threading.Event()
        self.door = socket.create_server(('127.0.0.1', 0))
        self.port = self.door.getsockname()[1]
        threading.Thread(target=self.take, daemon=True).start()

    def take(self):
        while True:
            try:
                a, _ = self.door.accept()
            except OSError:  # closed
                return
            threading.Thread(target=self.one, args=(a,), daemon=True).start()

    def one(self, a):
        def on(of, to):
            try:
                while x := of.recv(65536):
                    to.sendall(x)
                to.shutdown(socket.SHUT_WR)
            except OSError:
                pass
        try:
            with a, socket.create_connection(('127.0.0.1', self.node)) as b:
                first = a.recv(65536)
                if first.startswith(b'POST /tx '):
                    self.held.set()
                    self.go.wait(50)
                b.sendall(first)
                there = threading.Thread(target=on, args=(a, b), daemon=True)
                there.start()
                on(b, a)
                there.join(5)
        except OSError:
            pass


def result_said(p, to, amount, fee):
    """nobody has seen how the payment ended, for its room was left: the program says it before it closes. It names this payment, and how it ended"""
    h = window(p, '#32770')
    t = text(user.GetDlgItem(h, 0xFFFF))  # the text of a message box
    head = {'tr': 'Bıraktığın işin sonucu:', 'en': 'How the work you left ended:'}[language]
    line = {'tr': 'Gönderildi: {} JJ, alıcı {}. Ağ ücreti {} JJ. Bir sonraki blokta işlenir.', 'en': 'Sent: {} JJ to {}. Network fee {} JJ. It is processed in the next block.'}[language]
    parts = re.fullmatch(re.escape(head) + r'\s+' + re.escape(line).replace(r'\{\}', '{}').format(re.escape(amount), r'(\w+)(?:\.\.\.|…)(\w+)', re.escape(fee)), t.strip())
    c.said(parts and to.startswith(parts[1]) and to.endswith(parts[2]) and len(parts[1]) > 7 and len(parts[2]) > 5, 'it says how the payment ended: this amount, to this address', f'{t!r}, to {to}')
    seen = []
    step(p, '  and it can be read on the screen', lambda: readable(t.replace('\r', '').replace('\n\n', '\n'), seen) or time.sleep(0.5), 20)
    press(p, h, 2, 'OK')  # a box with OK alone gives it the number of "cancel"


def closing_while_paying(node, other):
    """the payment has left the wallet and the node has not answered: closing asks first, and the question goes when the answer has come"""
    gate = Gate(node.port)
    p = picture('--ag', gate.port)
    try:
        step(p, 'it hears the node', lambda: NET in '\n'.join(menu_once(p)), 60)
        o, before = room(p, 0), node.has(other)
        fill(p, o, FIELD, other, 'recipient')
        fill(p, o, FIELD + 1, '1', 'amount')
        fill(p, o, PASS, PASSWORD, 'password')
        press(p, o, MAIN, 'send')
        agree(p, o, '1')
        step(p, 'the payment is on its way', gate.held.is_set, 30)
        begun = time.time()
        leave(p, o)
        press(p, icon(p), ICON + 9, 'close')
        k = window(p, CLOSING)
        c.said(re.search(r'(?:is suruyor|work under way) \(2\)', written()), 'closing asks because of the payment', written()[-300:])
        press(p, k, NOT_NOW, 'wait for it')
        gone(p, CLOSING)
        answers(p, 'it goes on')
        press(p, icon(p), ICON + 9, 'close')
        control(p, window(p, CLOSING), NOT_NOW, 'wait for it')
        c.said(node.has(other) == before and time.time() - begun < 45, 'and all that before the node had the payment', f'{node.has(other) - before}, {time.time() - begun:.0f} s')
        gate.go.set()
        gone(p, CLOSING, 60)  # the question has no reason any more
        by_block(p, node, 'the payment arrives', lambda: node.has(other) == before + 100000000)
        answers(p, 'and the picture is still there')
        press(p, icon(p), ICON + 9, 'close')
        result_said(p, other, *{'tr': ('1,00', '0,001'), 'en': ('1.00', '0.001')}[language])  # as its language writes them, not as this Windows does
        ended(p, 'after that it closes, and asks nothing')
    finally:
        gate.go.set()
        gate.door.close()


class COIN(http.server.BaseHTTPRequestHandler):
    """a node of the other chain, as far as it is asked before anything is locked: which network it is"""
    def do_POST(self):
        asked = json.loads(self.rfile.read(int(self.headers['content-length'])))['method']
        answer = json.dumps({'jsonrpc': '2.0', 'id': 1, 'result': {'data': 'TestAlbatross'}} if asked == 'getNetworkId' else {'jsonrpc': '2.0', 'id': 1, 'error': {'code': -1}}).encode()
        self.send_response(200)
        self.send_header('content-length', str(len(answer)))
        self.end_headers()
        self.wfile.write(answer)

    def log_message(self, *_):
        pass


def offer_taken(node, mine, other, sender):
    """an offer of the picture for JJ, taken by another wallet while the desk is hidden: the desk asks, and after a no the other one hears of it. A yes needs the other chain itself"""
    coin = http.server.ThreadingHTTPServer(('127.0.0.1', 0), COIN)
    threading.Thread(target=coin.serve_forever, daemon=True).start()
    p, taker, heard = picture('--ag', node.port), None, work / 'taker.txt'
    try:
        step(p, 'it hears the node', lambda: NET in '\n'.join(menu_once(p)), 60)
        node.mines(True, other)  # who takes the offer has to have the JJ
        by_block(p, node, 'the other wallet has JJ', lambda: node.has(other) >= 300000000)
        node.mines(True, mine)
        o = room(p, 0)
        tab(p, o, 4, 'swaps')
        press_until(p, o, MAIN, 'the desk', lambda: DESK in c.windows(p.pid))
        t = window(p, DESK)
        press(p, t, SWAP['new'], 'new of the desk')
        press(p, t, SWAP['way'], 'the other way')
        for x, y in (('a1', '2'), ('a2', '10'), ('a3', PASSWORD)):
            fill(p, t, SWAP[x], y, f'{x} of the offer')
        press(p, t, SWAP['main'], 'place the offer')
        offer = step(p, 'the node has the offer', node.offers, 90)[0]
        c.said((offer['maker'], offer['jj'], offer['sells']) == (raw[mine], 200000000, False), 'it wants JJ', f'{offer}')
        control(p, t, SWAP['a1'], 'the password of the desk')
        fill(p, t, SWAP['a1'], PASSWORD, 'the password of the desk')
        press(p, t, SWAP['main'], 'open the desk')
        control(p, t, SWAP['desk'], 'close the desk', 90)
        press(p, t, SWAP['hide'], 'hide')
        gone(p, DESK)
        with open(heard, 'wb') as f:
            taker = subprocess.Popen([str(exe), 'offer-take', mine, '--keystore', str(sender), '--node', f'http://127.0.0.1:{node.port}', '--nimiq', f'http://127.0.0.1:{coin.server_port}/'],
                                     stdin=subprocess.PIPE, stdout=f, stderr=f, creationflags=NO_WINDOW, env={k: v for k, v in os.environ.items() if k != 'JJ_INPUT'})
        taker.stdin.write(f'{PASSWORD}\nyes\n'.encode())
        taker.stdin.flush()
        said_ = lambda: heard.read_text(encoding='utf-8', errors='replace')  # noqa: E731
        try:
            step(p, 'the desk has heard that somebody takes it', lambda: re.search(r'(?:karar bekliyor|waits for a decision) \(ask-seller\)', written()), 120)
        except Red:
            print('    who takes it:', said_()[-900:], flush=True)
            raise
        press(p, c.windows(p.pid)[ROOM], MAIN, 'the desk')
        t = window(p, DESK)
        press(p, t, SWAP['swaps'], 'the swaps')
        press(p, t, OFFER, 'the question')
        control(p, t, SWAP['a1'], 'the field for the amount')
        yes = user.GetDlgItem(t, SWAP['main'])
        c.said(yes and not user.IsWindowEnabled(yes), 'without the amount there is no yes', f'the button is {yes}')
        fill(p, t, SWAP['a1'], '2', 'the JJ that come in')  # asked is what is given: the 10 of the other coin
        time.sleep(0.5)
        c.said(not user.IsWindowEnabled(yes), 'nor with the amount that comes in')
        fill(p, t, SWAP['a1'], '10', 'the amount that is given')
        step(p, 'with the amount that is given there is one', lambda: user.IsWindowEnabled(yes))
        press(p, t, SWAP['desk'], 'no')
        step(p, 'the wallet has taken the no', lambda: re.search(r'(?:takas: cevap evet|swap: answer yes)', written()), 60)
        step(p, 'who wanted it hears that', lambda: 'has declined' in said_() and taker.poll() == 0, 90)
        answers(p, 'after the no')
        press(p, t, SWAP['desk'], 'close the desk')
        control(p, t, SWAP['a1'], 'the password again')
        press(p, t, SWAP['hide'], 'close the window')
        gone(p, DESK)
        leave(p, c.windows(p.pid)[ROOM])
        press(p, icon(p), ICON + 9, 'close')
        ended(p, 'nothing is locked, so it closes')
    finally:
        if taker and taker.poll() is None:
            taker.kill()
        coin.shutdown()
        node.mines(True, mine)  # the last: it can be red


class Keyboard:
    """who has the keyboard, from one moment to the next, while something is done: (seconds, window) at each change. So it is seen whether the program had it at all, or lost it"""
    def __enter__(self):
        self.begun, self.ends, self.seen, last = time.time(), threading.Event(), [], [None]

        def look():
            while not self.ends.is_set():
                if (h := user.GetForegroundWindow()) != last[0] or not self.seen:
                    last[0] = h
                    self.seen.append((round(time.time() - self.begun, 3), whose(h)))
                time.sleep(0.003)
        self.looks = threading.Thread(target=look, daemon=True)
        self.looks.start()
        return self

    def __exit__(self, *_):
        self.ends.set()
        self.looks.join(5)


def esc_held():
    """Esc as a finger presses it, about a tenth of a second: a program that has to ask whether the key is down can miss a shorter one, and that would say nothing about a user"""
    user.keybd_event(0x1B, 0, 0, 0)
    begun = time.perf_counter()
    time.sleep(0.1)
    user.keybd_event(0x1B, 0, 2, 0)
    return f'Esc was held for {(time.perf_counter() - begun) * 1000:.0f} ms'


def menu_watched(p):
    """the menu, and who had the keyboard: right before the click, once the menu is seen, and at each change between. Said when it is not as it should be or a notice stands there"""
    notices = [whose(h) for h in notices_there()]
    with Keyboard() as k:
        before = whose(user.GetForegroundWindow())
        lines = menu(p)[1]  # a real click with the right button (clicks.py, click with --mouse)
        there, now, menu_watched.by_a_notice = round(time.time() - k.begun, 3), whose(user.GetForegroundWindow()), user.GetForegroundWindow() in notices_there()
    if notices or f' {p.pid} at ' not in now:
        print(f'    a real right click; the program is {p.pid}; notices: {notices}; the keyboard before: {before}; once the menu was seen, after {there} s: {now}; at each change: {k.seen}', flush=True)
    return lines


def off_the_notice(p):
    """a notice that comes while no other window is open gets the keyboard, and Windows gives it to no program then: one that is taken back can stay. A user has clicked somewhere before; here it is a click
    on the empty desktop. What the menu does while a notice has the keyboard is tried by keyboard_with_a_notice"""
    if user.GetForegroundWindow() not in notices_there():
        return
    at = user.GetSystemMetrics(0) - 40, 40
    under = whose(user.GetAncestor(user.WindowFromPoint(w.POINT(*at)), 2))
    press_at(*at)
    c.until(p, lambda: user.GetForegroundWindow() not in notices_there(), 3)
    print(f'    a notice had the keyboard; after a click on {under} it is with {whose(user.GetForegroundWindow())}', flush=True)


def menu_once(p, tell=False):
    if not tell:
        off_the_notice(p)
    lines = menu_watched(p)
    held = esc_held()
    try:
        gone(p, c.MENU)
    except Red:
        again = esc_held()
        time.sleep(1)
        print(f'    {held}; once more: {again}, and the menu is {"still there" if c.MENU in c.windows(p.pid) else "closed"}', flush=True)
        raise
    if tell:
        print(f'    {held}', flush=True)
    return lines


def run_entry():
    try:
        with winreg.OpenKey(winreg.HKEY_CURRENT_USER, RUN) as k:
            return winreg.QueryValueEx(k, 'JJ')
    except FileNotFoundError:
        return None


def put_entry(entry):
    """the Run entry as run_entry() reads it"""
    with winreg.OpenKey(winreg.HKEY_CURRENT_USER, RUN, 0, winreg.KEY_SET_VALUE) as k:
        if entry:
            winreg.SetValueEx(k, 'JJ', 0, entry[1], entry[0])
        elif run_entry():
            winreg.DeleteValue(k, 'JJ')


def with_windows(node):
    """switched on, read back, started by exactly the command that Windows would run, switched off"""
    setting('kapi', str(node.port))
    found = run_entry()
    put_entry(None)
    try:
        p = picture()
        sways = lambda: user.GetWindowLongPtrW(user.GetDlgItem(icon(p), ICON + 7), -21)  # noqa: E731  (tray.h: 6 on, 5 off)
        at_first = sways()
        press(p, icon(p), ICON + 7, 'swaying')  # a setting that is kept, and saves the place
        step(p, 'its line in the window of the icon has changed', lambda: {at_first, sways()} == {5, 6})
        press(p, icon(p), ICON + 10, 'start with Windows')
        step(p, 'Windows has the entry', run_entry)
        line, kind = run_entry()
        c.said(kind == winreg.REG_SZ and line == f'"{exe}" picture', 'the entry is this program and nothing else', f'{kind} {line}')
        windows_own_notice(p)

        def looks():
            r = w.RECT()
            user.GetWindowRect(body(p), ctypes.byref(r))
            t = icon(p)
            kinds = [user.GetWindowLongPtrW(user.GetDlgItem(t, ICON + n), -21) for n in (2, 7, 10)]
            return (r.left, r.top, r.right, r.bottom), kinds, [text(user.GetDlgItem(t, ICON + n)) for n in (4, 9, 10, 13)]
        step(p, 'it hears the node', lambda: NET in '\n'.join(menu_once(p)), 60)
        before = looks()
        press(p, icon(p), ICON + 9, 'close')
        ended(p, 'closed by the icon')
        p = picture(line=line)
        step(p, 'started by that command it hears the same node', lambda: NET in '\n'.join(menu_once(p)), 60)
        after = looks()
        c.said(before == after, 'and looks the same', f'{before} {after}')
        press(p, icon(p), ICON + 10, 'start with Windows')
        step(p, 'the entry is gone', lambda: run_entry() is None)
        press(p, icon(p), ICON + 9, 'close')
        ended(p, 'closed by the icon')
    finally:
        put_entry(found)


entry_before = run_entry()


def trial(what, f, *args):
    t, trial.now = time.time(), what
    print(f'--- {what}', flush=True)
    try:
        f(*args)
        return True
    except Red:
        pass
    except Anew as e:
        print(f'::warning title=known defect::{e}', flush=True)
    except (Exception, SystemExit):  # the trial itself broke, or the mouse found nothing (clicks.py): red too
        c.said(False, what, traceback.format_exc()[-1500:])
        shot()
    finally:
        print(f'    {time.time() - t:.0f} s', flush=True)


def how_often(p, node, mine, sender, times=3):
    """the menu opened half a second after a notice has come, again and again: beside how many of them the notice stays. With twenty it was 7 on Server 2022 before the program looked after it, and none since"""
    if NOT_TRIED:  # this Windows shows none
        return
    stayed, late = [], []

    def once(n):
        step(p, 'no notice is on the screen', lambda: not notices_there(), 40)
        user.SetCursorPos(*c.place(body(p), True))
        begun = len(written())
        from_outside(sender, node, mine, f'number {n}')
        step(p, f'notice {n} has come', notices_there, 90)
        came = time.time()
        clock, *how = right_click(p, body(p), came + 0.5)
        opened_, seen = menu_beside(p, clock, *how)
        if opened_ is not None:
            at_two = [is_ for t, is_ in seen if t <= opened_ + 2][-1]
            if at_two:
                stayed.append(n)
            if stands():
                late.append(n)
            if at_two or n in late:
                shot()
            print(f'    {n}: clicked {clock - came:.2f} s after the notice, the menu was open {opened_} s later; a notice was there: {seen}; after 2 s: {"IT STANDS THERE" if at_two else "gone"}; '
                  f'its log: {" / ".join(written()[begun:].splitlines())}', flush=True)
            esc_held()
            gone(p, c.MENU)
        clear_the_screen()
        o = room(p, 1)  # read: only then the next message is said again
        read_box(p, o)
        leave(p, o)
        return opened_ is not None
    for n in range(1, times + 1):
        if not any(once(n) for _ in range(3)):
            c.said(False, f'menu {n} was opened', 'three times the click missed the picture or was lost')
            raise Red
    if not c.said(not stayed and not late, 'no notice stays beside the menu', f'of {times}, after 2 s: {stayed}; after 4 s, by its window or on the screen: {late}'):
        raise Red


FIRST = 'the menu beside the first notice of a new picture'  # one message was unread before: in this state a notice once stayed (Server 2022)


def rooms(node, words, keystore, mine, other, sender, watched):
    """one picture for all of it, while blocks come: what an earlier window leaves behind meets the next one"""
    p = picture('--ag', node.port, '--izle-adres', watched)
    try:
        went = trial('beside a node', beside_a_node, p, node, mine, watched)
        for what, f, *more in (('a new wallet', a_new_wallet, words, keystore), ('amber', amber, node, mine, other), ('turquoise', letters, node, 1, mine, 'zarf', ['hello ğüş']),
                               ('green', letters, node, 2, mine, 'mailSayisi', ['subject', 'one\ntwo']), ('a message comes in', comes_in, node, mine, sender),
                               ('a notice of Windows', notice, node, mine, sender), ('a notice that is taken back early', early_take_back), ('the icon itself', the_icon),
                               ('the menu beside a notice', beside_a_notice, node, mine, sender, c.MENU), ('the menu beside a notice that stands there for 2 s', beside_a_notice, node, mine, sender, c.MENU, 2),
                               ('the window of the icon beside a notice', beside_a_notice, node, mine, sender, 'JJTepsi'), ('a message while the window of the icon is open', while_it_is_open, node, mine, sender),
                               ('the menu as the notice comes', as_the_notice_comes, node, mine, sender), (FIRST, beside_a_notice, node, mine, sender, c.MENU),
                               ('the menu beside three notices', how_often, node, mine, sender),
                               ('the menu while a notice has the keyboard', keyboard_with_a_notice), ('a click beside that menu', keyboard_with_a_notice, True),
                               ('a notice waits until it is seen', waits_until_it_is_seen, node, mine, sender),
                               ('violet', violet, node, mine, other),
                               ('a name is bought meanwhile', bought_meanwhile, node, mine),
                               ('a purchase breaks down', breaks_down, node), ('to a name', to_a_name, node, mine, other), ('behind another program', behind)):
            if not went:  # what a red one left open is not in the way of the next
                p.stop()
                clear_the_screen()
                p = picture('--ag', node.port, '--izle-adres', watched)
            if what == FIRST and not NOT_TRIED:
                before = unread_said()
                from_outside(sender, node, mine, 'left unread')
                c.said(bool(c.until(p, lambda: unread_said() > before, 90)), 'a message is left unread, and the picture is started anew')
                time.sleep(2)
                p.stop()
                clear_the_screen()
                p = picture('--ag', node.port, '--izle-adres', watched)
            went = trial(what, f, p, *more)
        if went:
            press(p, icon(p), ICON + 9, 'close')
            ended(p, 'after all rooms it closes as at first')
    except Red:
        pass
    finally:
        p.stop()


def windows_own_notice(p):
    """Windows says by itself that a program will start with it, some seconds later, over the menu. That one is not the program's: it is taken away. One of the program stays"""
    others = []
    if not c.until(p, notices_there, 40 if sys.getwindowsversion().build < 22000 else 5):  # Server 2022 took more than 10 s; on 2025 it was not seen
        print('    Windows said nothing about it', flush=True)
    elif notices_on_the_screen('jjnet is now configured to run when you log in.', others):
        clear_the_screen()
    else:
        print('    another notice, left where it is:', others, flush=True)


def clear_the_screen():
    """a notice of a program that a red trial left goes on standing there, over the windows of the next one. As a user takes it away: the list of notices, opened and closed. True: none is there"""
    if not notices_there():
        return True
    for n in range(1, 4):
        list_of_notices()
        key(0x1B)
        time.sleep(1)
        gone_ = wait(lambda: not notices_there(), 5)
        print('    a notice was on the screen;', 'it is gone' if gone_ else f'it is still there after {n} of 3 tries', flush=True)
        if gone_:
            return True
    return False


def close_all():
    """a red trial leaves its programs open"""
    for p in opened:
        if p.ended() is None:
            p.stop()


def windows_says(command):
    return subprocess.run(['powershell', '-NoProfile', '-Command', command], capture_output=True, text=True, errors='replace', timeout=120, creationflags=NO_WINDOW).stdout.strip()


culture_before = windows_says('(Get-Culture).Name')
assert culture_before, 'Windows does not say its number format: it could not be put back'


def kept():
    """what the nodes and the picture wrote. The keys and the keystores beside it stay where they are"""
    return [*work.glob('node-*.txt'), *exe.parent.glob('jj-gunluk*.txt'), *(home.glob('*/dugum.txt') if home.exists() else [])]


def nothing_swallowed():
    """errors that nobody sees: caught by the program, said by the wallet's program and not understood, or of a node that went on"""
    odd = re.compile('beklenmeyen hata|unexpected error|cuzdan: .*taninmayan |wallet: .*unknown |program cevap vermedi|program did not answer|program kendi bitmedi|did not end by itself|cikti bitti, ama|its output has ended|dugum durmadi|node did not stop|panicked at|isim alma bitti, kod [1-9]|registering a name ended, code [1-9]')
    ended_by_us = re.compile(rf'exit code 0x{BROKEN:08x}|cikis kodu 0x{BROKEN:08x}|(?:isim alma bitti, kod|registering a name ended, code) {BROKEN}$')  # breaks_down
    lines = [f'{f.name}: {x}' for f in kept() for x in f.read_text(encoding='utf-8', errors='replace').splitlines() if odd.search(x) and not ended_by_us.search(x)]
    c.said(not lines, 'no error was swallowed', ' / '.join(lines[:8]))


def tidy():
    """on every way out: nothing runs on, what a red run leaves is kept, and Windows has its settings back"""
    def leftovers():
        """a picture that came too late to be found, the wallet's program of one that was ended: whatever runs this trial's own copy"""
        for _ in range(3):
            left = [x for x in processes() if x['ExecutablePath'] and os.path.normcase(os.path.realpath(x['ExecutablePath'])) == os.path.normcase(exe)]
            for x in left:
                subprocess.run(['taskkill', '/f', '/pid', str(x['ProcessId'])], capture_output=True, creationflags=NO_WINDOW)
            if not left:
                return
            time.sleep(1)
        print('    still runs:', [x['ProcessId'] for x in left], flush=True)

    def remove(folder):
        shutil.rmtree(folder, ignore_errors=True)
        if folder.exists():
            print('    not removed:', folder, [str(x.relative_to(folder)) for x in folder.rglob('*')][:20], flush=True)
    def keep():
        if c.bad:
            for f in kept():
                shutil.copy(f, shots() / f'{language}-{f.parent.name}-{f.name}'.replace(' ', '-'))

    def back():
        remove(home)
        if ini_before is not None:
            home.mkdir(exist_ok=True)
            ini.write_bytes(ini_before)
    def culture():
        windows_says(f'Set-Culture {culture_before}')
        assert (now := windows_says('(Get-Culture).Name')) == culture_before, f'the number format is {now}, it was {culture_before}'
    for f in (close_all, lambda: [x.kill() for x in nodes], lambda: [jjnet('stop', '--data', d, '--port', n, good=False) for d, n in own_nodes if ask(n, '/status')], leftovers, keep,
              put_among_the_hidden, lambda: shows_notices.was_on and do_not_disturb('on'), lambda: put_entry(entry_before), culture, back, lambda: remove(site_folder), lambda: remove(work)):
        try:
            f()
        except Exception as e:
            print('    not tidied:', repr(e)[:300], flush=True)


def all_trials():
    threading.Thread(target=watch, daemon=True).start()
    windows_says(f"Set-Culture {({'tr': 'en-US', 'en': 'tr-TR'})[language]}")
    mark = windows_says('(Get-Culture).NumberFormat.NumberDecimalSeparator')
    c.said(mark == {'tr': '.', 'en': ','}[language], 'Windows has the number format of the other language', mark)
    trial('the language', language_of_the_program)
    close_all()
    trial('every click', c.clicks)

    def somebody(who):
        """24 words in a file, and the first address of the wallet that they make"""
        words, aside = work / f'{who}.txt', work / f'{who}.json'
        words.write_text(jjnet(record={'parola': '', 'kalan': ['words'], 'sec': {}}))
        jjnet(record={'parola': PASSWORD, 'kalan': ['restore'], 'sec': {'file': str(words), 'keystore': str(aside), 'network': NET}})
        address = jjnet(record={'parola': '', 'kalan': ['address', '0'], 'sec': {'keystore': str(aside)}}).strip()
        raw[address] = json.loads(aside.read_text())['adresler'][0]
        return words, address, aside
    (words, mine, _), (_, other, sender), (_, watched, _) = somebody('words'), somebody('recipient'), somebody('watched')  # three wallets: in no list of the first one does another address stand by itself. The last one found the first blocks and is watched
    folder, keystore = home / 'by-hand', home / 'cuzdanlar' / f'{NET}.json'
    folder.mkdir(parents=True)
    rules = dict(network=NET, timedHeight=1, blockTime=1000, window=20, initialWork=256, scoreHeight=1, feeHeight=1, networkSigHeight=1, strictBlockHeight=1, transferHeight=1, nameCommitHeight=1, swapHeight=1, blockLimitHeight=1, p2pEncryption='require')
    (folder / 'rules.json').write_text(json.dumps(rules))
    node = Node(folder, free_port(), '--reward', watched)
    try:
        end = time.time() + 90
        while node.height() < 5:
            assert time.time() < end, 'the node finds no blocks'
            time.sleep(0.3)
        node.mines(True, mine)
        for what, f, *more in (('the rooms', rooms, words, keystore, mine, other, sender, watched), ('another network', another_network), ('closing', closing, keystore), ('closing beside a notice', closing_beside_a_notice, mine, sender),
                              ('closing during a payment', closing_while_paying, other), ('an offer is taken', offer_taken, mine, other, sender), ('start with Windows', with_windows)):
            went = trial(what, f, node, *more)
            close_all()
            if not went:
                clear_the_screen()
        c.said(node.p.poll() is None, 'the node ran all the time', f'{node.p.poll()}')
    finally:
        node.stop()


if __name__ == '__main__':
    begun = time.time()
    try:
        trial('all', all_trials)
        trial('what was logged', nothing_swallowed)
    finally:
        tidy()
    for x in NOT_TRIED:
        print(f'::warning title=not tried::{x}', flush=True)
    print(f'all went well in {time.time() - begun:.0f} s' if not c.bad else f'{c.bad} did not')
    sys.exit(bool(c.bad))
