"""attacks.py <check build of jjnet.exe> [names of attacks]: a node that means harm, tried against the program from outside.

The build needs JJ_PICTURE_CHECK=1 (see README.md); options.py is for the other one, that users get. Everything runs in a temporary folder, at idle priority and
off the screen, against a node of its own. Exit code 0: every attack came to nothing.
"""
import ctypes
import hashlib
import http.server
import json
import os
import pathlib
import re
import shutil
import subprocess
import sys
import tempfile
import threading
import time

if '--help' in sys.argv[1:] or len(sys.argv) < 2:
    print(__doc__.splitlines()[0])
    sys.exit(0 if '--help' in sys.argv[1:] else 2)

IDLE, NET = 0x40, 'attack-test-1'
ctypes.windll.kernel32.SetErrorMode(3)  # a program that cannot start ends, instead of asking on the screen; its children inherit this
exe = pathlib.Path(sys.argv[1]).resolve()
if exe.is_file() and '--ag-klasor\0'.encode('utf-16-le') not in exe.read_bytes():  # an ordinary build knows none of the trial options: it would open on the screen, and its setup in the browser
    sys.exit('only a check build of jjnet.exe: JJ_PICTURE_CHECK=1 cargo build --release makes one')
work = pathlib.Path(tempfile.mkdtemp(prefix='jj-attacks-'))
os.environ['LOCALAPPDATA'] = str(work / 'state')  # the list of the user's own folders (src/own_folders.rs) is not touched
bad = 0


def end_with_this_script():
    """Whatever is started here, and what that starts, ends when this script does, also when somebody stops it"""
    k = ctypes.WinDLL('kernel32', use_last_error=True)
    k.CreateJobObjectW.restype = k.GetCurrentProcess.restype = ctypes.c_void_p
    job = k.CreateJobObjectW(None, None)
    limits = (ctypes.c_uint32 * 36)()  # JOBOBJECT_EXTENDED_LIMIT_INFORMATION, 144 bytes; LimitFlags stand at byte 16
    limits[4] = 0x2000  # kill on close: Windows closes the handle when this script ends
    k.SetInformationJobObject.argtypes = [ctypes.c_void_p, ctypes.c_int, ctypes.c_void_p, ctypes.c_uint32]
    k.AssignProcessToJobObject.argtypes = [ctypes.c_void_p, ctypes.c_void_p]
    assert ctypes.sizeof(ctypes.c_void_p) == 8 and k.SetInformationJobObject(job, 9, limits, 144) and k.AssignProcessToJobObject(job, k.GetCurrentProcess()), ctypes.get_last_error()


end_with_this_script()


def check(what, good, more=''):
    global bad
    bad += not good
    print('ok ' if good else 'BAD', what, '' if good else more, flush=True)


class Node:
    """answers(path, body) gives an object, or takes the request over and gives None"""

    def __init__(self, answers):
        self.asked, node = [], self

        class Handler(http.server.BaseHTTPRequestHandler):
            def do_GET(self):
                body = self.rfile.read(int(self.headers.get('content-length') or 0)).decode()
                node.asked.append((self.path, body))
                try:
                    a = answers(self, self.path, body)
                    if a is not None:
                        a = a if isinstance(a, bytes) else json.dumps(a).encode()
                        self.send_response(200)
                        self.send_header('content-length', str(len(a)))
                        self.end_headers()
                        self.wfile.write(a)
                except OSError:
                    pass  # the picture went away: what it should do

            do_POST = do_GET

            def log_message(self, *_):
                pass

        self.server = http.server.ThreadingHTTPServer(('127.0.0.1', 0), Handler)
        self.server.daemon_threads = True
        self.port = self.server.server_address[1]
        threading.Thread(target=self.server.serve_forever, daemon=True).start()


def status(**more):
    return {'yukseklik': 41, 'tepe': 'aa', 'ad': 'x', 'version': '0.2.0', 'kural': {'network': NET}, 'arz': 5, 'mining': False, 'esSayisi': 1, 'sonZaman': 1, 'agSaati': 2, **more}


def picture(port, *options, seconds=60, goes=False):
    """(exit code or 'hangs', what it wrote down). goes: another one is open already, and this one is meant to go"""
    log = work / 'log.txt'
    log.unlink(missing_ok=True)
    p = subprocess.Popen([str(exe), 'picture', '--ag', str(port), '--ag-klasor', str(work), '--gunluk', str(log), *map(str, options)], creationflags=IDLE)
    picture.process = p
    try:
        code = p.wait(seconds)
    except subprocess.TimeoutExpired:
        p.kill()
        code = 'hangs'
    said, what = log.read_text(encoding='utf-8', errors='replace') if log.exists() else '', ' '.join(map(str, options))[:80]
    if code == 'hangs' or code == 101 or not 0 <= code < 256:  # what a trial looks for can stand in the log before the picture broke down
        check(f'the picture ends by itself ({what})', False, str(code))
    if '--takas-tam' in options and not said and not goes:  # another check build is open: this one ended at once, and did nothing that a trial could object to
        check(f'the picture opened at all ({what})', False, str(code))
    nothing_unexpected(said, what)
    return code, said


def nothing_unexpected(said, what):
    """an exception in a window is caught and written down, and the picture goes on"""
    lines = [x for x in said.splitlines() if ('beklenmeyen hata' in x or 'unexpected error' in x) and not x.endswith(': test: on purpose')]  # self_test.h
    if lines:
        check(f'nothing unexpected happened inside ({what})', False, str(lines[:3]))


def wallet(*command, **record):
    r = {'parola': 'attack-pass-1', 'kalan': list(command), 'sec': {'keystore': str(work / 'k.json'), 'network': NET}, **record}
    return subprocess.run([str(exe)], input=json.dumps(r).encode(), capture_output=True, creationflags=IDLE, timeout=120, env={**os.environ, 'JJ_INPUT': 'json', 'JJ_DATA': str(work)})


class Hidden:
    """the whole picture on a desktop of its own, which nobody sees, driven by the messages that Windows sends for keys and clicks (as clicks.py does)"""
    user, kernel, desk = ctypes.WinDLL('user32', use_last_error=True), ctypes.WinDLL('kernel32', use_last_error=True), None
    ICON, AGAIN, ROOM, TO_PORT = 0x8007, 0x8009, 0x8003, 0x800A  # the messages of the main window (window.h); the last two only in a check build
    KEY, CHAR, DOWN, MOVE, UP, RIGHT_UP, COMMAND = 0x100, 0x102, 0x201, 0x200, 0x202, 0x205, 0x111

    def __init__(self, port, *options, line=None):
        u, P = self.user, ctypes.c_void_p
        if not Hidden.desk:
            u.SetProcessDPIAware()
            u.CreateDesktopW.restype, u.CreateDesktopW.argtypes = P, [ctypes.c_wchar_p, P, P, ctypes.c_ulong, ctypes.c_ulong, P]
            u.SendMessageTimeoutW.argtypes = [P, ctypes.c_uint, P, P, ctypes.c_uint, ctypes.c_uint, P]
            u.PostMessageW.argtypes, u.GetWindowThreadProcessId.argtypes = [P, ctypes.c_uint, P, P], [P, P]
            u.GetDlgItem.argtypes, u.GetDlgItem.restype, u.GetClassNameW.argtypes = [P, ctypes.c_int], P, [P, ctypes.c_wchar_p, ctypes.c_int]
            u.IsWindowEnabled.argtypes = [P]
            u.IsWindowVisible.argtypes, u.GetMenuItemCount.argtypes, u.GetMenuItemID.argtypes = [P], [P], [P, ctypes.c_int]
            Hidden.each = ctypes.WINFUNCTYPE(ctypes.c_int, P, P)
            u.EnumDesktopWindows.argtypes = [P, Hidden.each, P]
            Hidden.desk = u.CreateDesktopW('jj-attacks', None, None, 0, 0x10000000, None)
            Hidden.other = u.CreateDesktopW('jj-attacks-2', None, None, 0, 0x10000000, None)
            assert Hidden.desk and Hidden.other, ctypes.get_last_error()
        self.log, self.ends = work / 'log.txt', False  # ends: this trial lets the picture end by itself
        self.log.unlink(missing_ok=True)
        args = [str(exe), 'picture', *(('--ag', str(port)) if port else ()), '--ag-klasor', str(work), '--gunluk', str(self.log), *map(str, options)]
        if line is not None:
            os.environ['JJ_PICTURE_LINE'] = subprocess.list2cmdline([str(exe), *line, *args[2:]])
        try:
            self.process, self.pid = self.start(args)
        finally:
            os.environ.pop('JJ_PICTURE_LINE', None)
        self.main = self.until('JJYasayanResimDeneme')
        if not self.main:
            check('the picture opens on the hidden desktop', False, f'still runs: {self.runs()} {self.said()[-400:]}')

    def start(self, args, desk='jj-attacks'):
        P, info, made = ctypes.c_void_p, (ctypes.c_byte * 104)(), (ctypes.c_byte * 24)()
        name = ctypes.create_unicode_buffer(desk)
        ctypes.c_uint32.from_buffer(info).value, P.from_buffer(info, 16).value = 104, ctypes.addressof(name)
        if not self.kernel.CreateProcessW(None, ctypes.create_unicode_buffer(subprocess.list2cmdline(args)), None, None, False, IDLE, None, str(work), info, made):
            raise ctypes.WinError(ctypes.get_last_error())
        return P.from_buffer(made).value, ctypes.c_uint32.from_buffer(made, 16).value

    def again(self, *options, desk='jj-attacks'):
        """the program is started once more while this picture is open; what the second one wrote down"""
        log = work / 'second.txt'
        log.unlink(missing_ok=True)
        p = ctypes.c_void_p(self.start([str(exe), 'picture', '--ag-klasor', str(work), '--gunluk', str(log), *map(str, options)], desk)[0])
        if self.kernel.WaitForSingleObject(p, 20000):
            self.kernel.TerminateProcess(p, 1)
            check(f'a second start ends by itself {options}', False)
        code = ctypes.c_ulong(99)
        if not self.kernel.GetExitCodeProcess(p, ctypes.byref(code)) or code.value:
            check(f'a second start ends without an error {options}', False, f'{code.value:x}')
        time.sleep(4)
        said = log.read_text(encoding='utf-8', errors='replace') if log.exists() else ''
        nothing_unexpected(said, 'a second start')
        return said

    def __enter__(self):
        time.sleep(1.5)
        return self

    def __exit__(self, *_):
        code = ctypes.c_ulong()
        if not self.runs() and self.kernel.GetExitCodeProcess(ctypes.c_void_p(self.process), ctypes.byref(code)) and not (self.ends and code.value == 0):
            check('the whole picture is still there at the end of its trial', False, f'{code.value:x} {self.said()[-400:]}')
        nothing_unexpected(self.said(), 'the whole picture')
        self.kernel.TerminateProcess(ctypes.c_void_p(self.process), 1)
        self.kernel.WaitForSingleObject(ctypes.c_void_p(self.process), 5000)

    def runs(self):
        return self.kernel.WaitForSingleObject(ctypes.c_void_p(self.process), 0) == 258

    def windows(self):
        out = {}

        def one(h, _):
            who, text = ctypes.c_ulong(), ctypes.create_unicode_buffer(80)
            self.user.GetWindowThreadProcessId(h, ctypes.byref(who))
            self.user.GetClassNameW(h, text, 80)
            if who.value == self.pid and self.user.IsWindowVisible(h):
                out.setdefault(text.value, h)
            return 1

        self.user.EnumDesktopWindows(self.desk, self.each(one), None)
        return out

    def until(self, kind, there=True, seconds=20):
        """the window of this class once it is there; there=False: whether it has gone"""
        end = time.time() + seconds
        while time.time() < end:
            h = self.windows().get(kind)
            if bool(h) == there:
                return h if there else True
            time.sleep(0.1)
        return None

    def post(self, h, message, w=0, l=0):
        self.user.PostMessageW(h, message, w, l)

    def send(self, h, message, w=0, l=0):
        out = ctypes.c_size_t()
        self.user.SendMessageTimeoutW(h, message, w, l, 2, 5000, ctypes.byref(out))
        return out.value

    def item(self, h, n):
        return self.user.GetDlgItem(h, n)

    def click(self, h):
        self.post(h, self.DOWN, 1, 0x50005)
        self.post(h, self.UP, 0, 0x50005)

    def said(self):
        return self.log.read_text(encoding='utf-8', errors='replace') if self.log.exists() else ''


def quiet_node(**more):
    return Node(lambda h, path, body: {'/rules': {'network': NET}, '/status': status(rulesHash='aa', **more)}.get(path, {}))


def settings(section, key):
    import configparser
    c, f = configparser.ConfigParser(strict=False, interpolation=None), work / 'yasayan-resim.ini'
    b = f.read_bytes() if f.exists() else b''
    c.read_string(b.decode('utf-16') if b[:2] == b'\xff\xfe' else b.decode('latin-1'))
    return c.get(section, key, fallback=None)


def the_icon():
    """the icon beside the clock, its window and its menu, and starting with Windows"""
    import winreg
    node, ini = quiet_node(), work / 'yasayan-resim.ini'
    ini.unlink(missing_ok=True)
    ROW, WINDOW, RUN = 600, 'JJTepsi', 'Software\\JJDeneme\\Run'

    def entry():
        try:
            with winreg.OpenKey(winreg.HKEY_CURRENT_USER, RUN) as k:
                return winreg.QueryValueEx(k, 'JJ')[0]
        except OSError:
            return None

    with Hidden(node.port, '--cift-dene', 3000) as p:  # how long a double click may take: a slow computer must not turn it into two clicks
        p.post(p.main, p.ICON, 0, p.UP)
        t = p.until(WINDOW)
        p.send(t, 6)  # the second press on the icon takes the window its place in front (WM_ACTIVATE)
        p.post(p.main, p.ICON, 0, p.UP)
        time.sleep(4)
        check('a double click on the icon opens its window and leaves it open', bool(t) and WINDOW in p.windows())
        p.post(p.main, p.ICON, 0, p.UP)
        check('a click later on closes it', p.until(WINDOW, False, 5))
        p.post(p.main, p.AGAIN)
        check('the program is started again right after that: the window opens', bool(p.until(WINDOW, seconds=3)))
        for _ in range(3):  # an odd number: a window that opens and closes in turn would be away
            p.post(p.main, p.AGAIN)
            time.sleep(1)
        t = p.windows().get(WINDOW)
        check('the program is started three times more: the window stays', bool(t))
        t = t or (p.post(p.main, p.AGAIN), p.until(WINDOW))[1]
        time.sleep(4)
        p.post(t, p.COMMAND, ROW + 13)
        time.sleep(1)
        check('another language: the window of the icon opens again', WINDOW in p.windows())

    ini.unlink(missing_ok=True)
    with Hidden(node.port, '--fare-dene', '20,20') as p:  # the mouse is far from the picture, as it is beside the clock
        for _ in range(6):
            p.post(p.main, p.ICON, 0, p.RIGHT_UP)
            m = p.until('#32768', seconds=5)
            menu = p.send(m, 0x1E1)
            row = next(i for i in range(p.user.GetMenuItemCount(menu)) if p.user.GetMenuItemID(menu, i) == 4)
            p.send(m, 0x1E5, row)
            p.post(m, p.KEY, 0x0D)
            p.until('#32768', False, 5)
            time.sleep(0.7)
        time.sleep(2)
        x, y, size = (int(settings('pencere', k) or -1) for k in ('x', 'y', 'olcek'))
        # without a saved place the picture stands in the middle of the screen
        middle = [p.user.GetSystemMetrics(i) // 2 for i in (0, 1)]
        check('larger, six times from the menu of the icon: it grows where it stands', size > 600 and abs(x - middle[0]) < 60 and abs(y - middle[1]) < 60, f'{x},{y} {middle} {size}')

    ini.unlink(missing_ok=True)
    make_wallet()
    address = wallet('address', '0').stdout.decode().strip()
    node = quiet_node(tepe='a' * 64)
    follows = lambda n: any(x.startswith('/block/') for x, _ in n.asked)  # the blocks are read only for a watched address
    plain = f'{exe} picture'
    f = work / 'zincir-5'
    f.mkdir()
    OTHER, second = 'other-test-1', wallet('address', '1').stdout.decode().strip()
    (f / 'rules.json').write_text(json.dumps({'network': OTHER}))
    digest = about_folder(f)['rulesHash']
    other = Node(lambda h, path, body: {'/rules': {'network': OTHER}, '/status': status(rulesHash=digest, kural={'network': OTHER}, tepe='a' * 64)}.get(path, {}))
    (f / 'join.json').write_text(json.dumps({'node': {'port': str(other.port)}}))
    choose = lambda n: ctypes.windll.kernel32.WritePrivateProfileStringW('ag', 'kapi', str(n), str(ini))  # nothing else in the settings is touched

    def old_entry(port, who):
        with winreg.CreateKey(winreg.HKEY_CURRENT_USER, RUN) as k:  # as an older picture wrote it
            winreg.SetValueEx(k, 'JJ', 0, winreg.REG_SZ, f'"{exe}" picture --ag {port} --izle-adres {who}')

    try:
        old_entry(8, address.upper())
        with Hidden(9):
            time.sleep(1)
        check('what an old entry said goes into the settings before it is replaced', (entry() or '').replace('"', '') == plain and settings('ag', 'kapi') == '8' and settings('izle', 'kapi 8') == '?' + address, f'{entry()} {settings("ag", "kapi")} {settings("izle", "kapi 8")}')
        ini.unlink(missing_ok=True)
        old_entry(9, address)
        with Hidden(node.port, '--izle-adres', address) as p:
            time.sleep(6)
            check('an entry with options becomes the plain one', (entry() or '').replace('"', '') == plain, str(entry()))
            p.post(p.main, p.AGAIN)
            t = p.until(WINDOW)
            p.post(t, p.COMMAND, ROW + 10)
            time.sleep(1.5)
            check('the network of the command line is the one chosen last, and the address is kept for its name', settings('ag', 'kapi') == str(node.port) and settings('izle', NET) == address and settings('izle', f'kapi {node.port}') is None, f'{settings("ag", "kapi")} {settings("izle", NET)} {settings("izle", f"kapi {node.port}")}')
            check('it counted as on: the first press takes it away', entry() is None, str(entry()))
            p.post(t, p.COMMAND, ROW + 10)
            time.sleep(1.5)
            check('start with Windows: the program and nothing else', (entry() or '').replace('"', '') == plain, str(entry()))
            before, p.ends = set(all_pictures()), True
            p.post(p.main, p.TO_PORT, other.port)
            end = time.time() + 20
            while p.runs() and time.time() < end:
                time.sleep(0.2)
            time.sleep(3)
            new = set(all_pictures()) - before
            check('another network: one new picture goes there', not p.runs() and len(new) == 1 and any(x in p.said() for x in (f'ag secimi: kapi {other.port}', f'network choice: port {other.port}')), f'{new} {p.said()[-400:]}')
            check('and the entry stays as it is', (entry() or '').replace('"', '') == plain, str(entry()))
        time.sleep(3)
        for q in all_pictures():
            subprocess.run(['taskkill', '/F', '/PID', str(q)], capture_output=True)
        check('the watched address stays with its network', follows(node) and other.asked and not follows(other), f'{follows(node)} {other.asked[-5:]}')
        time.sleep(1)
        # started as Windows does it, without options: the network chosen last, and the address of that network
        other.asked.clear()
        node.asked.clear()
        with Hidden(0) as p:
            time.sleep(6)
            said = p.said()
        check('without options it goes to the network chosen last', settings('ag', 'kapi') == str(other.port) and not node.asked and any(x == '/status' for x, _ in other.asked) and not follows(other) and any(f'{x} {other.port}' in said for x in ('baglandi, kapi', 'connected, port')), f'{settings("ag", "kapi")} {node.asked[-3:]} {other.asked[-5:]}')
        choose(node.port)
        node.asked.clear()
        with Hidden(0) as p:
            time.sleep(8)
            check('and to the address that was watched there', follows(node), str(node.asked[-5:]))
            # the program is started again with another address, while this picture is open
            node.asked.clear()
            p.again('--izle-adres', second.upper())
            check('another address in capitals reaches the picture that is open', settings('izle', NET) == second and follows(node), f'{settings("izle", NET)} {node.asked[-5:]}')
            said = p.again('--izle-adres', second[:-1] + ('q' if second[-1] != 'q' else 'p'))
            check('one that is no address is refused aloud, and changes nothing', settings('izle', NET) == second and any(x in said for x in ('bir JJ adresi de\u011fil', 'is not a JJ address')), f'{settings("izle", NET)} {said}')
            said = p.again('--ag', other.port, '--izle-adres', address)
            check('one for another network waits for it, and that is said', settings('izle', NET) == second and settings('izle', f'kapi {other.port}') == address and any(x in said for x in ('ba\u015fka bir a\u011f\u0131 g\u00f6steriyor', 'shows another network')), f'{settings("izle", NET)} {said}')
            said = p.again('--ag', other.port, '--izle-adres', second, desk='jj-attacks-2')  # there it does not find the window of this one
            check('a picture that is open and cannot be reached: said, and nothing changes', settings('izle', f'kapi {other.port}') == address and any(x in said for x in ('izlenecek adresi alamad\u0131', 'could not take the address')), said)
            p.again('--izle-adres')
            node.asked.clear()
            time.sleep(4)
            check('without an address behind it: nothing is watched any more', settings('izle', NET) is None and node.asked and not follows(node), f'{settings("izle", NET)} {node.asked[-5:]}')
            p.again('--izle-adres', address)
            p.until(WINDOW, False, 1) or (p.post(p.main, p.ICON, 0, p.UP), p.until(WINDOW, False, 5))
            time.sleep(1)
            p.post(p.main, p.AGAIN)
            t = p.until(WINDOW)
            there = bool(p.item(t, ROW + 15))
            p.post(t, p.COMMAND, ROW + 15)
            time.sleep(3)
            t, _ = p.windows().get(WINDOW), node.asked.clear()
            time.sleep(4)
            check('the row in the window of the icon ends it, and goes', there and settings('izle', NET) is None and bool(t) and not p.item(t, ROW + 15) and node.asked and not follows(node), f'{there} {t} {settings("izle", NET)} {node.asked[-5:]}')
        node.asked.clear()
        with Hidden(0):
            time.sleep(6)
        check('and the next start watches nothing either', node.asked and not follows(node), str(node.asked[-5:]))
    finally:
        for k in (RUN, 'Software\\JJDeneme'):
            try:
                winreg.DeleteKey(winreg.HKEY_CURRENT_USER, k)
            except OSError:
                pass
        shutil.rmtree(f, ignore_errors=True)
        ini.unlink(missing_ok=True)


def all_pictures():
    """the pictures that this trial's program has started itself (a change of the network), by their command line"""
    out = subprocess.run(['powershell', '-NoProfile', '-Command', "Get-CimInstance Win32_Process -Filter \"Name='jjnet.exe'\" | ForEach-Object { \"$($_.ProcessId)|$($_.CommandLine)\" }"], capture_output=True, text=True, creationflags=IDLE).stdout
    return [int(x.split('|')[0]) for x in out.splitlines() if str(work) in x]


def while_it_works():
    """keys and clicks while a job is waited for: what begins nothing is taken, and nothing begins a second job"""
    make_wallet()
    node, jobs = quiet_node(), work / 'jobs.txt'
    slow = wallet_that_says('x', wait=25, slow=('balance',))
    own = ('--kasa-yolu', work / 'k.json', '--cuzdan-programi', slow)
    PASSWORD, MAIN, FIRST = fields('O_PAROLA'), fields('O_SEC'), fields('O_ALAN')
    address, ini = wallet('address', '0').stdout.decode().strip(), work / 'yasayan-resim.ini'

    def reading(p):
        """the room of the wallet, while its first list is read"""
        jobs.unlink(missing_ok=True)
        p.post(p.main, p.ROOM, 0)
        room, end = p.until('JJOda'), time.time() + 15
        while not jobs.exists() and time.time() < end:
            time.sleep(0.1)
        time.sleep(0.5)
        return room

    with Hidden(node.port, *own) as p:
        room = reading(p)
        password = p.item(room, PASSWORD)
        for c in 'abc':
            p.post(password, p.CHAR, ord(c))
        p.click(p.item(room, MAIN))
        time.sleep(1)
        check('a password typed while the room reads its list is there', p.send(password, 0x0E) == 3, str(p.send(password, 0x0E)))
        # and with everything that a payment needs, the button and Enter begin none
        for field, text in ((FIRST, address), (FIRST + 1, '1.5')):
            for c in text:
                p.post(p.item(room, field), p.CHAR, ord(c))
        time.sleep(0.5)
        filled = [p.send(p.item(room, FIRST + i), 0x0E) for i in (0, 1)]
        p.click(p.item(room, MAIN))
        p.post(password, p.KEY, 0x0D)
        time.sleep(2)
        check('nor does a whole payment begin then', filled == [len(address), 3] and jobs.read_text().split() == ['balance'] and 'JJOnay' not in p.windows() and p.send(password, 0x0E) == 3, f'{filled} {jobs.read_text()} {p.windows()}')
        p.post(password, p.KEY, 0x1B)
        gone = p.until('JJOda', False, 6)
        check('Esc leaves the room before the wallet program is done', bool(gone) and p.runs() and jobs.read_text().split() == ['balance'], f'{gone} {jobs.read_text()}')
        time.sleep(1.5)
        p.post(p.main, p.DOWN, 1, 0x100010)
        p.post(p.main, p.UP, 0, 0x100010)
        time.sleep(1)
        check('a click on the picture opens nothing on top of that job', p.runs() and not {'JJOda', 'JJDurum'} & set(p.windows()), str(p.windows()))
    with Hidden(node.port, *own) as p:
        room = reading(p)
        p.click(p.item(room, 2))
        check('the way out of the room is a button that works too', bool(p.until('JJOda', False, 6)) and p.runs(), f'{room} {p.item(room, 2)} {p.runs()} {p.said()[-500:]}')
    # a payment is on its way
    ini.unlink(missing_ok=True)
    paying = ('--kasa-yolu', work / 'k.json', '--cuzdan-programi', wallet_that_says('ERROR: x', wait=25, slow=('send',)), '--onay-dene', 'dogru')
    with Hidden(node.port, *paying) as p:
        p.post(p.main, p.AGAIN)
        icon = p.until('JJTepsi')
        p.post(icon, p.COMMAND, 624)
        desk = p.until('JJTakas')
        room = reading(p)
        time.sleep(3)
        password = p.item(room, PASSWORD)
        for field, text in ((FIRST, address), (FIRST + 1, '1.5'), (PASSWORD, 'attack-pass-1')):
            for c in text:
                p.post(p.item(room, field), p.CHAR, ord(c))
        time.sleep(0.5)
        p.click(p.item(room, MAIN))
        end = time.time() + 20
        while 'send' not in jobs.read_text() and time.time() < end:
            time.sleep(0.1)
        time.sleep(1)
        length = p.send(password, 0x0E)
        for c in 'abc':
            p.post(password, p.CHAR, ord(c))
        p.post(password, p.KEY, 0x0D)
        p.click(p.item(room, MAIN))
        time.sleep(1)
        check('letters do nothing while a payment is sent', p.send(password, 0x0E) == length and jobs.read_text().split().count('send') == 1, f'{length} {jobs.read_text()} {p.said()[-400:]}')
        # with the password in the field, set past the filter for keys, a press that got through would begin a second payment
        text = ctypes.create_unicode_buffer('attack-pass-1')
        p.send(password, 0x0C, 0, ctypes.addressof(text))
        p.post(password, p.KEY, 0x0D)
        p.click(p.item(room, MAIN))
        time.sleep(1.5)
        check('nor do Enter and the button, with everything filled in', p.send(password, 0x0E) == 13 and 'JJOnay' not in p.windows() and jobs.read_text().split().count('send') == 1, f'{p.send(password, 0x0E)} {jobs.read_text()} {p.windows()}')

        def rows():
            """the window of the icon: it goes with every press"""
            p.until('JJTepsi', False, 5)
            p.post(p.main, p.AGAIN)
            h = p.until('JJTepsi')
            time.sleep(1.5)
            return h

        icon = rows()
        off = [bool(p.user.IsWindowEnabled(p.item(icon, 600 + i))) for i in (8, 20, 21, 24, 9, 10)]
        p.click(p.item(icon, 602))
        p.click(p.item(desk, fields('TK_GIZLE')))
        hid = p.until('JJTakas', False, 5)
        check('a setting is taken, and the desk can be hidden', bool(desk) and bool(hid) and settings('pencere', 'ustte') is not None, f'{desk} {hid} {settings("pencere", "ustte")}')
        for i in (8, 21):
            p.post(rows(), p.COMMAND, 600 + i)
            time.sleep(1)
        check('what begins something else cannot be pressed, and opens nothing', off == [False] * 4 + [True, False] and 'JJDurum' not in p.windows() and p.windows().get('JJOda') == room and jobs.read_text().split()[-1] == 'send', f'{off} {p.windows()} {jobs.read_text()}')
    ini.unlink(missing_ok=True)
    # outside the screen, where a place in a message counts as the place of the mouse
    with Hidden(node.port, '--takas-tam', 1, '--takas-dene', 'bekle:2000;mesgul:15000;bekle:20000') as p:
        end = time.time() + 20
        while 'mesgul' not in p.said() and time.time() < end:
            time.sleep(0.1)
        time.sleep(1)
        p.post(p.main, p.DOWN, 1, 0x640064)
        p.post(p.main, p.MOVE, 1, 0x960096)
        p.post(p.main, p.UP, 0, 0x960096)
        time.sleep(1)
        said = p.said()
        check('the picture is moved while a job is waited for', ('tasindi: merkez' in said or 'moved' in said) and 'bekleme bitti' not in said, said[-500:])
    # the setup in the browser goes on as the picture: its own option is not one of the picture's
    asked = quiet_node()
    with Hidden(0, line=('picture', '--setup', '--ag', str(asked.port))) as p:
        time.sleep(4)
        check('the picture opens after its setup, with the options that stand there', p.runs() and any(x == '/status' for x, _ in asked.asked), p.said()[-300:])


def fields(name):
    """the number of a field or button, as the source counts it"""
    import re
    for f in pathlib.Path(__file__).parent.glob('*.h'):
        if m := re.search(r'enum \{([^}]*\b' + name + r'\b[^}]*)\}', f.read_text(encoding='utf-8')):
            n = -1
            for x in m[1].split(','):
                k, _, v = (y.strip() for y in x.partition('='))
                n = int(v) if v else n + 1
                if k == name:
                    return n
    raise SystemExit(f'{name} is not in the source')


def nothing_on_the_screen():
    """a check build never opens on the screen of somebody who uses the computer: no picture, no icon, no notice"""
    ci = os.environ.pop('CI', None)
    try:
        code, log = picture(9, '--dil', 'tr', seconds=20)
    finally:
        if ci is not None:
            os.environ['CI'] = ci
    if ci is not None:
        os.environ.pop('CI')
    try:
        set_up = subprocess.run([str(exe), 'picture', '--setup'], capture_output=True, creationflags=IDLE, timeout=20, env={**os.environ, 'JJ_DATA': str(work / 'none')}).returncode
    except subprocess.TimeoutExpired:
        set_up = 'hangs'
    finally:
        if ci is not None:
            os.environ['CI'] = ci
    check('nor does its setup, in the browser', set_up == 3, set_up)
    out = work / 'no-folder.txt'  # it must not get so far that settings are written: without this, those of the user would be
    alone = subprocess.run([str(exe), 'picture', '--kendini-dene', str(out)], creationflags=IDLE, timeout=60).returncode
    check('its own rules are not tried without a folder of their own', alone == 4 and not out.exists(), alone)
    check('a check build that is just started does not open', code == 3 and 'deneme yapisi bu ekranda acilmaz' in log and 'basladi: ' not in log, f'{code} {log[-300:]}')


def its_own_rules():
    out = work / 'self.txt'
    for language in ('tr', 'en'):  # whatever the language of this computer is
        out.unlink(missing_ok=True)
        code, _ = picture(1, '--dil', language, '--kendini-dene', out, seconds=900)  # about 420 s before the trials that look through the memory; this is for one that hangs
        text = out.read_text(encoding='utf-8', errors='replace') if out.exists() else 'the option does not exist'
        print(next((x for x in text.splitlines() if x.startswith('ok: it took')), 'how long it took is not known'))
        check(f'its own rules ({language})', code == 0 and text.endswith('all ok\n'), f'{code} ' + '\n'.join(x for x in text.splitlines() if not x.startswith('ok')) + ('' if text.endswith('all ok\n') else '\nthe last line it wrote: ' + (text.splitlines() or [''])[-1]))
        # what waited in a room there (akisDene), and the password that was typed beside it
        files = [f for f in work.rglob('*') if f.is_file() and f.suffix != '.exe']  # the program itself holds these marks
        held = [f'{f.name}: {x}' for f in files for x in ('mektup-7f3', 'taslak-7f3', 'parola-7f3') if any(x.encode(c) in f.read_bytes() for c in ('utf-8', 'utf-16-le'))]
        check('and what was typed in a room is in no file', len(files) > 1 and not held, held)


def sites():
    make_wallet()
    key = work / 'key.txt'
    key.write_text('abc123')
    waiting, given = [], []

    def answers(h, path, body):
        if path == '/wallet-requests':
            return ('[' + ','.join(waiting) + ']').encode()
        if path == '/wallet-result':
            given.append(json.loads(body))
            waiting.clear()
            return {'tamam': True}
        return {'network': NET} if path == '/rules' else status() if path == '/status' else {}

    node = Node(answers)
    for what, job, done in [
        ('an honest request is done', '{"is":"imzala","metin":"Login"}', True),
        ('one text shown, another signed', '{"is":"imzala","metin":"Login","metin":"I owe you"}', False),
        ('the same with a key that is written differently', '{"is":"imzala","metin":"Login","\\u006detin":"I owe you"}', False),
        ('login shown, payment done', '{"is":"kimlik","\\u0069s":"imzala","metin":"I owe you"}', False),
        ('an unknown kind', '{"is":"kelimeler"}', False),
    ]:
        given.clear()
        waiting[:] = ['{"no":"n%d","site":"defter.jj","is":%s}' % (time.time_ns(), job)]
        code, _ = picture(node.port, '--kapi-dene', 6, '--kapi-anahtar', key, '--kasa-yolu', work / 'k.json', '--parola-dene', 'attack-pass-1')
        check(what, code == 0 and any('sonuc' in g for g in given) == done, f'{code} {given}')


def make_wallet():
    if not (work / 'k.json').exists():
        assert wallet('create').returncode == 0


def name_record(path, owner=None, end=999):
    """what a node says of a name: free, or whose it is and until which block"""
    name = path.split('/')[2]
    return {'isim': name, 'sahip': 'x', 'adres': owner, 'bitis': end} if owner else {'isim': name, 'bos': True, 'fiyat': 100000000}


def looks_like(address):
    """another address that is one, and differs from this one near its end only"""
    letters = 'qpzry9x8gf2tvdw0s3jn54khce6mua7l'
    data = [letters.index(x) for x in address[3:-6]]
    data[-2] ^= 1
    top = 1
    for v in [3, 3, 0, 10, 10] + data + [0] * 6:
        b, top = top >> 25, (top & 0x1ffffff) << 5 ^ v
        for i, g in enumerate((0x3b6a57b2, 0x26508e6d, 0x1ea119fa, 0x3d4233dd, 0x2a1462b3)):
            top ^= g if b >> i & 1 else 0
    top ^= 0x2bc830a3
    return 'jj1' + ''.join(letters[x] for x in data + [top >> 5 * (5 - i) & 31 for i in range(6)])


# in a wallet program of our own making: prints the lines; one that begins with > is waited for in the log of the picture
SAYS_LINES = f"""def say(lines, wait):
    for l in lines:
        until = time.time() + 40
        while l[0] == '>' and l[1:] not in open({str(work / 'log.txt')!r}, encoding='utf-8', errors='replace').read() and time.time() < until:
            time.sleep(.1)
        if l[0] != '>':
            print(l, flush=True)
            time.sleep(wait)
"""


def with_room(program, address):
    """the text of a stand-in for the wallet program, which then also keeps messages open ("msg-room", PROTOCOL.md): each line that comes is given to the stand-in itself as the short job would be, and what that answers is said again
    in the lines of the open one. It is one process here; that there are two is tried in session()"""
    full = json.loads((work / 'k.json').read_text())['adresler'][0]
    return f"""import io, json, subprocess, sys, time
first = sys.stdin.buffer.raw.readline()
sys.stdin = type('Input', (), {{'buffer': io.BytesIO(first)}})()
opened = json.loads(first)
if opened['kalan'][0] == 'msg-room':
    say = lambda x: print(json.dumps(x), flush=True)
    say({{'tamam': True, 'biter': int(time.time() * 1000) + 3000000, 'bosluk': 900000, 'enCok': 4000, 'kutu': 'yeni', 'adres': 'cd' * 44}})
    for line in iter(sys.__stdin__.buffer.raw.readline, b''):
        q = json.loads(line)
        to = {{'to': q['nr']}}
        if q['is'] == 'burada':
            say({{**to, 'tamam': True}})
            continue
        if q['is'] == 'gonder' and q['kime'] != {full!r}:
            say({{**to, 'hata': 'adres'}})
            continue
        job = ['msg-read'] if q['is'] == 'oku' else ['msg-send', {address!r}, q['metin']]
        done = subprocess.run([sys.executable, __file__], input=json.dumps({{**opened, 'kalan': job}}).encode() + b'\\n', stdout=subprocess.PIPE)
        lines = [json.loads(x) for x in done.stdout.decode('utf-8', 'replace').splitlines() if x.startswith('{{')]
        if q['is'] == 'oku':
            for x in lines or [{{'hata': 'dugum'}}]:
                say({{**to, **x}})
        elif lines and lines[-1]['tamam'] and not done.returncode:
            say({{**to, 'tamam': True, 'zaman': lines[-1]['zaman']}})
            say({{**to, 'kopya': lines[-1]['kopya'], 'id': lines[-1]['id']}})
        elif lines or done.stdout.startswith(b'ERROR'):
            say({{**to, 'hata': lines[-1]['hata'] if lines else 'bilinmiyor' if b'NOT KNOWN' in done.stdout else 'ret'}})
        else:
            sys.exit(3)
    sys.exit()
""" + program


def wallet_that_says(*lines, wait=0, old=False, slow=('gateway-job', 'name-register', 'send'), code=1):
    """a wallet program of our own making: finds every recipient, answers a job with these lines, those in `slow` after `wait` seconds. old: it does not know --expect-network. code: what it ends with; without lines it prints nothing at all"""
    address = wallet('address', '0').stdout.decode().strip()
    py, cmd = work / 'wallet.py', work / 'wallet.cmd'
    py.write_text(with_room(f"""import json, sys, time
record = json.loads(sys.stdin.buffer.read())
job = record['kalan']
if record['sec'].get('expect-network') == '?' and not {old}:
    print('ERROR: --expect-network needs the name of a network')
    sys.exit(1)
elif job[0] in ('resolve', 'address'):
    print({address!r})
else:
    open({str(work / 'sec.txt')!r}, 'a').write(json.dumps(record['sec']) + '\\n')
    open({str(work / 'jobs.txt')!r}, 'a').write(job[0] + '\\n')
    open({str(work / 'whole.txt')!r}, 'a').write(json.dumps(job) + '\\n')
    time.sleep({wait} if job[0] in {slow!r} else 0)
    if {bool(lines)}:
        print({chr(10).join(lines)!r})
    sys.exit({code})
""", address))
    cmd.write_text(f'@"{sys.executable}" "{py}"\n')
    return cmd


SENT = json.dumps({'tamam': True, 'alici': 'ab' * 44, 'zaman': 1800000000000, 'kopya': True, 'id': '0123456789abcdef', 'kutu': 'yeni'})


def requests():
    """what a site can do with the one window it has"""
    make_wallet()
    key = work / 'key.txt'
    key.write_text('abc123')
    listed, given, how = [], [], {}

    def answers(h, path, body):
        name = how.get('name', NET)
        if path == '/wallet-requests':
            turn = len([1 for p, _ in node.asked if p == path])
            if how.get('expires') and turn > 1:
                return []
            if how.get('turns') and turn > 1:  # asked before the job whether the request still waits: takes its time, and is of another network by now
                how['name'] = 'other-test-1'
                time.sleep(2.5)  # the picture waits 4 s for an answer
            return listed[turn % len(listed):] + listed[:turn % len(listed)] if listed else []
        if path == '/wallet-result':
            given.append(json.loads(body))
            return {'tamam': True}
        return {'network': name, 'minFee': 5000000, 'feeHeight': 1} if path == '/rules' else status(rulesHash='aa', kural={'network': name}) if path == '/status' else {}

    node = Node(answers)

    def run(*jobs, wallet=None, sites=None, more=(), own=True, **as_told):
        given.clear()
        node.asked.clear()
        how.clear()
        how.update(as_told)
        for f in ('jobs.txt', 'sec.txt'):
            (work / f).unlink(missing_ok=True)
        listed[:] = [{'no': f'n{time.time_ns()}x{i}', 'site': (sites or ['defter.jj'])[i % len(sites or [1])], 'is': j} for i, j in enumerate(jobs)]
        code, _ = picture(node.port, '--kapi-dene', 8, '--kapi-anahtar', key, *(('--kasa-yolu', work / 'k.json') if own else ()), '--parola-dene', 'attack-pass-1',
                          *(('--cuzdan-programi', wallet) if wallet else ()), *more)
        done = (work / 'jobs.txt').read_text().split() if (work / 'jobs.txt').exists() else []
        return code, list(given), done

    sign = {'is': 'imzala', 'metin': 'Login'}
    for site in ['defter.jj\nmetin: I owe you', 'Defter.jj', 'defter.jj ', 'd\u0435fter.jj', 'a' * 63, '', 'defter.jj\u202e']:
        code, g, _ = run(sign, sites=[site])
        check(f'a site that calls itself {ascii(site)[:30]}', code == 0 and len(g) == 1 and 'red' in g[0], f'{code} {g}')
    for text in ['Login\u200b', 'a\rb', 'a\tb', 'a\ufe0f', '\U000e0041', '\U0001d173', 'a\x00b', 'x' * 30001, '\U0001bca0', 'a\u00a0b', 'a\u3000b', 'pay \u05e9\u05dc']:
        code, g, _ = run({'is': 'imzala', 'metin': text})
        check(f'a text that cannot be shown as it is: {ascii(text)[:20]}', code == 0 and len(g) == 1 and 'red' in g[0], f'{code} {g}')
    code, g, _ = run(sign, sign, sign)
    check('a request that the node goes on listing is answered once', code == 0 and len(g) == 3 and len({x['no'] for x in g}) == 3, f'{code} {g}')

    mail = {'is': 'mail-gonder', 'kime': 'a.jj', 'konu': 'a', 'metin': 'b'}
    lost = wallet_that_says('ERROR: NOT KNOWN: the node did not answer after it was given this.')
    code, g, done = run(mail, wallet=lost)
    check('an answer that was lost: the site hears that it is not known', code == 0 and [x.get('red') for x in g] == ['bilinmiyor'] and len(done) == 1, f'{code} {g} {done}')
    code, g, done = run(mail, wallet=wallet_that_says(code=-1073741819))
    said = (work / 'log.txt').read_text(encoding='utf-8', errors='replace')
    check('a wallet program that crashed: the same, and the log names the job and the code', code == 0 and [x.get('red') for x in g] == ['bilinmiyor'] and len([x for x in said.splitlines() if ': mail-gonder: ' in x and '0xc0000005' in x]) == 1, f'{code} {g} {said[-500:]}')
    code, g, done = run(mail, wallet=wallet_that_says(wait=60), more=('--cuzdan-suresi', 2000))
    check('a wallet program that was stopped at its work: the same', code == 0 and [x.get('red') for x in g] == ['bilinmiyor'] and len(done) == 1, f'{code} {g} {done}')
    code, g, done = run(mail, wallet=wallet_that_says('HATA: all is well', 'x ERROR: wrong password'))
    check('a sentence in the output of the wallet is not taken for ours', code == 0 and [x.get('red') for x in g] == ['bilinmiyor'], f'{code} {g} {done}')

    # the whole way of a payment: the last check opens, the amount is typed, the wallet gets it once
    code, g, done = run({'is': 'ode', 'kime': wallet('address', '0').stdout.decode().strip(), 'miktar': '1.5'}, wallet=lost, sites=['a' * 62], more=('--onay-dene', 'dogru', '--onay-resim', work / 'pay.png'))
    check('a payment whose answer was lost', code == 0 and [x.get('red') for x in g] == ['bilinmiyor'] and len(done) == 1, f'{code} {g} {done}')
    code, g_, done_ = run({'is': 'ode', 'kime': wallet('address', '0').stdout.decode().strip(), 'miktar': '1.5'}, wallet=lost, more=('--onay-dene', 'mesgul'))
    check('a payment while something else waits for a yes: the site hears a plain no', code == 0 and [x.get('red') for x in g_] == ['reddedildi'] and not done_, f'{code} {g_} {done_}')
    code, g_, done_ = run(sign, wallet=work / 'no-such-program.exe')
    said = (work / 'log.txt').read_text(encoding='utf-8', errors='replace')
    check('the wallet program cannot be started for a site: the log names the job', code == 0 and len(g_) == 1 and 'red' in g_[0] and any(' gateway-job: ' in x and any(y in x for y in ('baslatilamadi', 'could not be started')) for x in said.splitlines()), f'{code} {g_} {said[-600:]}')

    # the key Enter in the last check: on "Vazgeç" it goes back, in the field where the amount was typed it is the yes
    for where, sent in (('vazgec', 0), ('alan', 1)):
        code, g, done = run({'is': 'ode', 'kime': wallet('address', '0').stdout.decode().strip(), 'miktar': '1.5'}, wallet=lost, more=('--onay-dene', where))
        check(f'Enter in the last check of a payment ({where})', code == 0 and len(done) == sent and len(g) == 1, f'{code} {g} {done}')

    # the site has been told that its request is over: a yes that comes later does nothing, or the site asks again and it is done twice
    address = wallet('address', '0').stdout.decode().strip()
    pay, typed = {'is': 'ode', 'kime': address, 'miktar': '1.5'}, ('--onay-dene', 'dogru')
    for job in (mail, sign, {'is': 'kimlik'}, {'is': 'mail-oku'}, pay):
        code, g, done = run(job, wallet=lost, more=typed, expires=True)
        check(f"a yes after the request is over ({job['is']})", code == 0 and not done and all('red' in x for x in g), f'{code} {g} {done}')
    # the node names another network after the yes: the job goes to the wallet that was shown, and says which network it is for
    for job in (pay, mail, sign):
        code, g, done = run(job, wallet=lost, more=typed, own=False, turns=True)
        secs = [json.loads(x) for x in (work / 'sec.txt').read_text().splitlines()] if (work / 'sec.txt').exists() else []
        check(f"another network after the yes ({job['is']})", code == 0 and how['name'] != NET and len(secs) == 1 and secs[0].get('expect-network') == NET
              and secs[0]['keystore'].endswith(f'\\cuzdanlar\\{NET}.json'), f'{code} {g} {secs}')
    code, g, done = run(pay, wallet=wallet_that_says(old=True), more=typed)
    check('a wallet program that does not know which network is meant pays nothing', code == 0 and not done and [('red' in x) for x in g] == [True], f'{code} {g} {done}')

    for kind in ('imzala', 'ode', 'mail', 'adres', 'kimlik'):
        code, _ = picture(node.port, '--kapi-pencere-dene', work / 'w.png', '--kapi-pencere-tur', kind)
        check(f'the yes of a window that has just come up does nothing ({kind})', code == 0, str(code))


def the_unnamed_chain():
    """the real chain has no name; a node that calls it a test network must not get that into a window that asks for a yes"""
    make_wallet()
    own = work / 'unnamed.json'
    assert wallet('create', sec={'keystore': str(own)}).returncode == 0
    first = '0000e5f1dcb97ce65520e60dadcf0af6a94874b32ee27874eb182f23b73d1780'
    key = work / 'key.txt'
    key.write_text('abc123')
    waiting, blocks, how, turn = [], [], {'network': '', 'first': 'good'}, work / 'turn-first'
    rules = {'minFee': 100000, 'feeHeight': 1, 'nameCommitHeight': 1, 'transferHeight': 1}

    def answers(h, path, body):
        r = {**rules, **({'network': how['network']} if how['network'] else {})}
        if path.startswith('/name/'):
            return {'bos': True, 'fiyat': 100000000}  # the price of five letters
        if path == '/wallet-requests':
            return waiting
        late = turn.exists()
        if path.startswith(('/block/', '/blocks/')):
            blocks.append(path)
            if late or (how.get('once') and len(blocks) > 1):  # what it says about the first block from the press on; before that it is the real one
                if how['first'] == 'silent':
                    return None
                if how['first'] == 'slow':
                    time.sleep(7)
                if how['first'] == 'other':
                    return {}
        return {'/rules': r, '/status': status(rulesHash='aa', kural=r, testNetwork='x', tepe='bb' if late and how.get('new block') else 'aa'), f'/block/{first}': {'hash': first, 'yukseklik': 1}}.get(path, {})

    node = Node(answers)
    address = wallet('address', '0').stdout.decode().strip()
    lost = wallet_that_says('ERROR: NOT KNOWN: the node did not answer after it was given this.')

    def room(tab, *more, colour=0):
        return picture(node.port, '--ozellik-dene', work / 'w.png', '--renk', colour, '--sekme', tab, '--bekle', 1500, '--ara', 300, '--ana-bas', 1, '--parola-dene', 'attack-pass-1',
                       '--sonuc', work / 'r.txt', '--kasa-yolu', own, '--cuzdan-programi', lost, *more)

    ways = {
        'send': lambda: room(0, '--alan1', address, '--alan2', '1.5', '--onay-dene', 'bos'),
        'buy a name': lambda: room(0, '--alan1', 'abcde', '--onay-dene', 'bos', colour=3),
        'a payment for a site': lambda: picture(node.port, '--kapi-dene', 8, '--kapi-anahtar', key, '--kasa-yolu', own, '--parola-dene', 'attack-pass-1', '--cuzdan-programi', lost, '--onay-dene', 'bos'),
        'a new wallet': lambda: picture(node.port, '--pencere-dene', work / 'w.png', '--kapi-pencere-tur', 'sec'),
        'mine': lambda: room(3),
    }
    for network, right, wrong in [('', ('ilk JJ a\u011f\u0131', 'the first JJ network'), ('para de\u011feri yok', 'no money value')),
                                  ('a-net', ('para de\u011feri yok', 'no money value'), ('ilk JJ a\u011f\u0131', 'the first JJ network'))]:
        how['network'] = network
        for what, way in ways.items():
            waiting[:] = [{'no': f'n{time.time_ns()}', 'site': 'pazar.jj', 'is': {'is': 'ode', 'kime': address, 'miktar': '1.5'}}] if 'site' in what else []
            code, log = way()
            said = [x for x in log.splitlines() if 'ag yazisi:' in x]
            check(f"{what}: the window names the network as it is ({network or 'no name'}, called a test network)", said and all(any(r in x for r in right) and not any(w in x for w in wrong) for x in said),
                  f'{code} {said[:2]} {log[-400:]}')
    # right before a password goes out the node is asked for the first block again: another chain without a name can answer at this port by now
    how['network'], jobs, refused = '', work / 'jobs.txt', ('ya da ba\u015fka bir zincirde', 'is on another chain')

    def fresh(**more):
        for f in (jobs, turn):
            f.unlink(missing_ok=True)
        waiting[:] = []
        blocks[:] = []
        for k in ('once', 'new block'):
            how.pop(k, None)
        how.update(more)

    for says, sent in (('good', 1), ('other', 0), ('silent', 0)):
        fresh(first=says)
        code, log = room(0, '--alan1', address, '--alan2', 'hello', '--don-dene', turn, colour=1)
        times = jobs.read_text().split().count('msg-send') if jobs.exists() else 0
        end = [x for x in log.splitlines() if 'oda durumu: ' in x]
        check(f'a message on the chain without a name, and its first block then: {says}', code == 0 and times == sent and len(end) == 1 and any(x in end[0] for x in refused) == (not sent), f'{code} {times} {end} {log[-700:]}')
    for says, sent in (('good', 1), ('other', 0)):
        fresh(first=says, once=True)
        waiting[:] = [{'no': f'n{time.time_ns()}', 'site': 'pazar.jj', 'is': {'is': 'mail-gonder', 'kime': 'a.jj', 'konu': 'a', 'metin': 'b'}}]
        code, log = picture(node.port, '--kapi-dene', 8, '--kapi-anahtar', key, '--kasa-yolu', own, '--parola-dene', 'attack-pass-1', '--cuzdan-programi', lost)
        times = jobs.read_text().split().count('gateway-job') if jobs.exists() else 0
        check(f'a mail for a site there, and the first block then: {says}', code == 0 and times == sent, f'{code} {times} {log[-700:]}')
    # the room is left while that is asked: nothing goes out for it, and nothing is asked about a fee
    fresh(first='slow')
    code, log = picture(node.port, '--takas-tam', 1, '--takas-dene', f'bekle:1500;resim:{turn};mesaj:{address};birak;sonra;bekle:9000', '--parola-dene', 'attack-pass-1', '--kasa-yolu', own, '--onay-dene', 'dogru', '--ucret-dene', 'kabul', '--cuzdan-programi', lost, seconds=90)
    check('the room is left while the first block is asked for: nothing is sent', code == 0 and 'takas-dene: tamam' in log and turn.exists() and len(blocks) > 1 and 'msg-send' not in (jobs.read_text() if jobs.exists() else ''), f'{code} {blocks} {log[-900:]}')
    # a new block, and the node does not say the first one in time: that is silence, and no other network. What was typed stays
    fresh(first='silent', **{'new block': True})
    code, log = room(0, '--alan1', address, '--alan2', 'hello', '--don-dene', turn, colour=1)
    end = [x for x in log.splitlines() if 'oda durumu: ' in x]
    check('a new block, and no word about the first one: silent, not another network', code == 0 and 'msg-send' not in (jobs.read_text() if jobs.exists() else '') and len(end) == 1 and any(x in end[0] for x in ('cevap vermiyor', 'not answer')) and 'oda parolasi: 13 harf' in log, f'{code} {end} {log[-700:]}')
    fresh()


def a_name_cut_off():
    """the purchase of a name ended halfway: what the wallet program says about it, and what the picture offers then"""
    make_wallet()
    rules = {'network': NET, 'minFee': 100000, 'feeHeight': 1, 'nameCommitHeight': 1, 'transferHeight': 1}
    asked, ours, sent, resolved = [], wallet('address', '0').stdout.decode().strip(), work / 'sent.txt', work / 'resolved.txt'

    def answers(h, path, body):
        if path.startswith('/name/'):
            asked.append(path)
            return name_record(path, ours if sent.exists() else None)
        return {'/rules': rules, '/tip': {'yukseklik': 41, 'tepe': 'aa'}, '/status': status(rulesHash='aa', kural=rules)}.get(path, {})
    node, kept = Node(answers), work / 'name-commits.json'
    deposit = lambda n=100000000: {'coin': 'JJ', 'units': n, 'places': 8}

    def begun(name, state, **more):
        return {'name': name, 'account': 0, 'address': 'jj1x', 'network': NET, 'state': state, 'why': None, 'height': 7, 'wait': 0, 'left': 90, 'deposit': deposit(), 'depositBack': None, 'owner': None, **more}

    def stands_in(names, *says, listed_names=('You have no name yet. Register one: name-register <name>',)):
        """says: (the options that have to be there, the lines, the seconds between them, the code) of name-register; the first one that fits"""
        program = wallet_that_says('ERROR: x')
        py = work / 'wallet.py'
        listed = json.dumps({'type': 'names-unfinished', 'network': NET, 'height': 9, 'names': names})
        py.write_text(py.read_text().replace("record = json", SAYS_LINES + "record = json", 1).replace("elif job[0] in ('resolve', 'address'):", f"""elif job[0] == 'resolve':
    open({str(resolved)!r}, 'a').write(job[1] + '\\n')
    print({ours!r})
elif job[0] == 'address':""", 1).replace("    time.sleep(0 if job[0] in", f"""    if job[0] == 'names-unfinished':
        print({listed!r} if record['sec'].get('as') == 'json' else 'ERROR: x')
        sys.exit(0)
    if job[0] == 'names':
        print({chr(10).join(listed_names)!r})
        sys.exit(0)
    if job[0] == 'name-register':
        for keys, lines, wait, code in {list(says)!r}:
            if all(record['sec'].get(k) is True for k in keys):
                say(lines, wait)
                if not code:
                    open({str(sent)!r}, 'w').close()
                sys.exit(code)
    time.sleep(0 if job[0] in""", 1))
        return program

    def go(steps, program, language='tr', seconds=90, at=node, answer='dogru'):
        for x in ('sec.txt', 'jobs.txt', 'whole.txt', 'sent.txt', 'resolved.txt'):
            (work / x).unlink(missing_ok=True)
        asked.clear()
        code, log = picture(at.port, '--takas-tam', 1, '--takas-dene', steps, '--dil', language, '--parola-dene', 'attack-pass-1', '--kasa-yolu', work / 'k.json', '--onay-dene', answer, '--cuzdan-programi', program, seconds=seconds)
        jobs = [json.loads(x) for x in (work / 'whole.txt').read_text().splitlines()] if (work / 'whole.txt').exists() else []
        how = [json.loads(x) for x in (work / 'sec.txt').read_text().splitlines()] if jobs else []
        return code, log, [(j[1:], {k: v for k, v in s.items() if k in ('finish', 'new-deposit', 'fee-exact', 'deposit')}) for j, s in zip(jobs, how) if j[0] == 'name-register']
    said = lambda log: [x.split('takas-dene: ', 1)[1] for x in log.splitlines() if 'takas-dene: yarim ' in x]
    notices = lambda log: log.count('haber: yarim isim')
    step2 = 'step 2/2: abcde.jj revealed (1,00 JJ burned, processed in the next block). Your page: x'
    kept.write_text('{}')
    try:
        # it can go on: said at the start, a click in the list writes the name, the button says so, and nothing is asked and no deposit allowed
        good = stands_in([begun('abcde', 'ready')], (['finish'], ['resuming the earlier commitment for abcde.jj', step2], .3, 0))
        code, log, bought = go('bekle:4000;yarimsatir:0;yarimbak:xyzab;yarimbak:abcde;yarimbas;isimson:30000;odasoz', good)
        s = said(log)
        check('a purchase that was cut off is said at the start, once', code == 0 and notices(log) == 1, f'{code} {notices(log)} {log[-900:]}')
        check('it stands in the list, and a click writes its name into the form', len(s) == 4 and s[0].startswith('yarim abcde: [Kald') and 'abcde.jj (yar' in s[0] and 'Kalan s\u00fcre: 90 blok' in s[0], str(s))
        check('another name is bought as always, with its price beside it', len(s) == 4 and '[\u0130smi al] [Bir y\u0131l\u0131 1,00 JJ. ' in s[1], str(s))
        check('it goes on without a question and without a new deposit', len(s) == 4 and 'soruldu 0' in s[3] and bought == [(['abcde'], {'finish': True})] and 'isim adimi: 4' in log and any('oda soz: ' in x and 'abcde.jj art\u0131k senin' in x for x in log.splitlines()), f'{s} {bought} {log[-900:]}')
        # a name that is only typed: nobody is asked about it, neither by the picture nor through the wallet program, however long it stands there and whatever block comes
        born = time.time()
        moves = Node(lambda h, path, body: (asked.append(path), name_record(path))[1] if path.startswith('/name/') else {'/rules': rules, '/tip': {'yukseklik': 41, 'tepe': 'aa'}, '/status': status(rulesHash='aa', kural=rules, yukseklik=41 + int(time.time() - born) // 2)}.get(path, {}))
        code, log, bought = go('yarimbak:xyzab;bekle:6000;yarimbak:xyzabc;bekle:3000', stands_in([]), at=moves)
        check('a name that is only typed: neither the node nor the wallet program is asked about it', code == 0 and len(said(log)) == 2 and not asked and not resolved.exists() and not bought, f'{code} {asked} {bought} {log[-900:]}')
        # what the note says of names that need no price
        mine_too = ('abcde.jj  (account 0)  12 days left', 'fghij.jj  (account 2)  12 days left')
        for language, own, other, waits, rule in (('tr', 'Bu isim senin. Bir y\u0131l uzatmak 1,00 JJ.', 'Bu isim zaten senin: Hesap 2.', 'Bu ismin kayd\u0131 g\u00f6nderildi', 'tire ba\u015fta ve sonda olmaz'), ('en', 'This name is yours. Another year costs 1.00 JJ.', 'This name is yours already: ', 'The registration of this name is sent', 'no hyphen at its beginning or end')):
            code, log, _ = go('bekle:4000;yarimbak:abcde;yarimbak:fghij;yarimbak:klmno;yarimbak:abc-;yarimbak:ab_c', stands_in([begun('klmno', 'sent')], listed_names=mine_too), language)
            s = said(log)
            check(f'a name that is ours, of another account, sent already, or none at all: each says so, and no price for a free name ({language})', code == 0 and len(s) == 5 and own in s[0] and other in s[1] and waits in s[2] and rule in s[3] and rule in s[4], f'{code} {s}')
        # sent, or in the list already: nothing was cut off
        code, log, _ = go('bekle:5000;yarimbak:zzzzz', stands_in([begun('klmno', 'sent'), begun('abcde', 'sent')], listed_names=mine_too))
        check('a purchase that the network has was not cut off: nothing is said at the start', code == 0 and 'yarim isimler: 2' in log and not notices(log), f'{code} {log[-900:]}')
        check('and once the name is in the list, no line there says that it is waited for', len(said(log)) == 1 and said(log)[0].count('abcde.jj') == 1 and said(log)[0].count('klmno.jj') == 1, str(said(log)))
        # begun by another account: that is said beside the button and in the question, with the second deposit
        for language, account, second in (('tr', 'Hesap 2', 'bir depozito daha kilitlenir: 1,00 JJ'), ('en', 'ccount 2', 'another deposit is locked: 1.00 JJ')):
            for state in ('ready', 'sent', 'busy'):
                code, log, bought = go('yarimbak:abcde;yarimbas;isimson:30000', stands_in([begun('abcde', state, account=2)], ([], [step2], 0, 0)), language, answer='vazgec')
                s = said(log)
                check(f'another account has begun to buy it ({state}): said before the question and in it, and a no sends nothing ({language})', code == 0 and len(s) == 2 and account in s[0].split('] [')[1] and 'soruldu 1, yeniden 0' in s[1] and account in s[1] and second in s[1] and not bought, f'{code} {s} {bought}')
        # the account is chosen, and nothing else is touched: the button and the note say the same
        code, log, _ = go('yarimbak:abcde;hesapyaz:2;yarimoku;hesapyaz:0;yarimoku', stands_in([begun('abcde', 'ready', account=2)]))
        s = said(log)
        check('the account that began it is chosen: the button and the note both go on with it, and back', code == 0 and len(s) == 3 and [x.split('[')[1][:4] for x in s] == ['\u0130smi', 'Kald', '\u0130smi'] and ['Yar\u0131m kalan al\u0131m\u0131 bitirir' in x for x in s] == [False, True, False], f'{code} {s}')
        # its deposit is burned: nothing can be saved, and that is no news at every start
        code, log, _ = go('bekle:5000;yarimbak:abcde', stands_in([begun('abcde', 'burned')]))
        check('a purchase whose deposit is burned: in the list, and no notice', code == 0 and 'yarim isimler: 1' in log and not notices(log), f'{code} {log[-900:]}')

        def in_turns(*answers_, touch=()):
            """what the wallet program says to one question after the other, the last one from then on; None: it fails. touch: after these the file is written again"""
            program, py, turns = stands_in([], ([], [STEPS_CUT[0], STEPS_CUT[1], 'ERROR: cannot reach node: x'], 0, 1)), work / 'wallet.py', work / 'turns.txt'
            turns.write_text('')
            text = py.read_text()
            begins = text.index("    if job[0] == 'names-unfinished':")
            says = [None if x is None else json.dumps({'type': 'names-unfinished', 'network': NET, 'height': 9, 'names': x}) for x in answers_]
            py.write_text(text[:begins] + f"""    if job[0] == 'names-unfinished':
        open({str(turns)!r}, 'a').write('x')
        n = len(open({str(turns)!r}).read())
        if n in {tuple(touch)!r}:
            open({str(kept)!r}, 'w').write('{{}}')
        answer = {says!r}[min(n, {len(says)}) - 1]
        print(answer or 'ERROR: x')
        sys.exit(not answer)
""" + text[text.index("    if job[0] == 'names':"):])
            return program
        STEPS_CUT = ['step 1/2: commitment for abcde.jj sent (fee 0,001 JJ, deposit 1,00 JJ locked); the name stays hidden until it is 3 blocks deep', 'commitment mined in block 8; waiting for 2 more block(s)...']
        blocks_from = time.time()
        goes_on = Node(lambda h, path, body: name_record(path) if path.startswith('/name/') else {'/rules': rules, '/tip': {'yukseklik': 41, 'tepe': 'aa'}, '/status': status(rulesHash='aa', kural=rules, yukseklik=41 + int(time.time() - blocks_from) // 3)}.get(path, {}))
        # the picture was closed and opened again while the wallet program went on by itself
        for language, note in (('tr', 'ba\u015fka bir pencerede al\u0131yor'), ('en', 'is buying this name in another window')):
            code, log, _ = go('yarimbak:abcde;bekle:2000', in_turns([begun('abcde', 'busy')]), language, at=goes_on)
            s = said(log)
            check(f'another run of this wallet is still at it: not called sent, and not cut off ({language})', code == 0 and len(s) == 1 and note in s[0] and not notices(log), f'{code} {s} {log[-900:]}')
        code, log, _ = go('bekle:16000', in_turns([begun('abcde', 'busy')], [begun('abcde', 'busy')], [begun('abcde', 'ready')], [begun('abcde', 'waiting')], [begun('abcde', 'ready')]), at=goes_on)
        check('that run is cut off later: said then, once', code == 0 and notices(log) == 1 and log.count('yarim isimler: 1') > 3, f'{code} {notices(log)} {log[-900:]}')
        # what another account has begun cannot be read, or the list is an old one: no second deposit without a word
        code, log, bought = go('bekle:3000;yarimbak:abcde;yarimbas;isimson:30000;odasoz', in_turns(None))
        check('it cannot be read what was begun: nothing is asked and nothing is sent, and why', code == 0 and 'soruldu 0' in said(log)[-1] and not bought and 'okunamad' in log.split('oda soz: ')[-1][:160], f'{code} {said(log)} {bought} {log[-900:]}')
        code, log, bought = go('bekle:5000;yarimbak:abcde;yarimbas;isimson:30000', in_turns([], None, [begun('abcde', 'ready', account=2)], touch=(1,)), answer='vazgec')
        check('the file was written after the list was read: it is read again before the question', code == 0 and 'soruldu 1' in said(log)[-1] and 'Hesap 2' in said(log)[-1] and not bought, f'{code} {said(log)} {bought} {log[-900:]}')
        code, log, bought = go('bekle:3000;hesapyaz:1;yarimbak:abcde;hesapyaz:1;yarimbas;isimson:30000;bekle:2500;tamam;hesapyaz:0;yarimbak:abcde;yarimbas;isimson:30000', in_turns([], None, [begun('abcde', 'ready', account=1)]))
        s = said(log)
        check('one account was cut off and another one buys at once: the question says so', code == 0 and 'soruldu 1' in s[-1] and 'Hesap 1' in s[-1], f'{code} {s} {bought} {log[-900:]}')
        # said once: with every block the list is read again and is another one each time, rooms are opened and left, and another network is chosen (it has its own purchase, said once too) and this one again
        began = time.time()
        grows = Node(lambda h, path, body: {'/rules': rules, '/tip': {'yukseklik': 41, 'tepe': 'aa'}, '/status': status(rulesHash='aa', kural=rules, yukseklik=41 + int(time.time() - began) // 3)}.get(path, {}))
        program = stands_in([begun('abcde', 'ready')])
        py, turns = work / 'wallet.py', work / 'turns.txt'
        turns.write_text('')
        whole = json.dumps({'type': 'names-unfinished', 'network': NET, 'height': 9, 'names': [begun('abcde', 'ready')]})
        py.write_text(py.read_text().replace(f"        print({whole!r} if ", f"        open({str(turns)!r}, 'a').write('x')\n        open({str(work / 'every.txt')!r}, 'a').write(json.dumps(record['sec']) + '\\n')\n        print({whole!r}.replace({NET!r}, record['sec']['expect-network']).replace('\"ready\"', '\"waiting\"' if len(open({str(turns)!r}).read()) % 2 else '\"ready\"') if "))
        code, log, _ = go('bekle:9000;oda:3;oda:1;oda:3;bekle:4000', program, at=grows)
        check('it is said once, however often the list is read and whatever room is opened', code == 0 and notices(log) == 1 and log.count('yarim isimler: 1') > 4, f'{code} {notices(log)} {log.count("yarim isimler: 1")} {log[-900:]}')
        (work / 'every.txt').unlink(missing_ok=True)
        # the node itself names it, from its first answer on: the name in the program is written over by the next answer
        first = []

        def names_another(h, path, body):
            if path == '/status' and not first:
                first.append(time.time())
            there = {**rules, 'network': 'other-test-1' if first and 7 <= time.time() - first[0] < 14 else NET}
            return {'/rules': there, '/tip': {'yukseklik': 41, 'tepe': 'aa'}, '/status': status(rulesHash='aa', kural=there, yukseklik=41 + int(time.time() - began) // 3)}.get(path, {})
        code, log, _ = go('bekle:23000', program, at=Node(names_another))
        names = [json.loads(x).get('expect-network') for x in (work / 'every.txt').read_text().splitlines()] if (work / 'every.txt').exists() else []
        check('another network of the same node is chosen and this one again: it is not said a second time', code == 0 and notices(log) == 2 and [x for i, x in enumerate(names) if i == 0 or names[i - 1] != x] == [NET, 'other-test-1', NET], f'{code} {notices(log)} {names} {log[-900:]}')
        # a network in which there is no wallet: nothing is read there, and the notice about the other one goes all the same
        code, log, _ = go(f'bekle:6000;yarimhaber;kasayolu:{work / "none.json"};bekle:3000;yarimhaber', program, at=grows)
        there = re.findall(r'yarim haberi (\d)', log)
        check('a network without a wallet is chosen: the notice about the purchase that was cut off goes', code == 0 and there == ['1', '0'] and log.count('burada cuzdan yok') == 1, f'{code} {there} {log[-900:]}')
        # a question for another name stands there, it is refused, and before that is heard of the purchase that was cut off goes on: the late no says nothing, and the result comes once
        slow = ['resuming the earlier commitment for abcde.jj', 'commitment is 3 blocks deep (block 8)', step2]
        code, log, bought = go('icice:hayir,name-register,xyzab,abcde;bekle:10000;odasoz', stands_in([begun('abcde', 'ready')], (['finish'], slow, 6, 0)))
        middle, end = (log.split(x)[-1].splitlines()[0] if x in log else '' for x in ('oda sonda: ', 'oda soz: '))
        check('a no is heard of while the purchase goes on: nothing is said about it', code == 0 and middle.startswith('\u0130sim al\u0131n\u0131yor.') and log.index('oda sonda: ') < log.index('isim alma bitti'), f'{code} {middle} {log[-900:]}')
        check('and its result comes once', bought == [(['abcde'], {'finish': True})] and log.count('isim alma bitti') == 1 and 'abcde.jj art\u0131k senin' in end and 'Vazge' not in end and 'is haberi: ' not in log, f'{bought} {end} {log[-900:]}')
        # its first deposit may be burned: the question says so and names the amount, and the yes counts for this one run
        burned = 'ERROR: the deposit of 1,00 JJ of the earlier purchase of abcde.jj is burned: its commitment in block 7 is too old. No new deposit was locked. To lock a new one and buy the name: x --new-deposit'
        for language, price in (('tr', '1,00'), ('en', '1.00')):
            code, log, bought = go('yarimbak:abcde;yarimbas;isimson:30000;odasoz', stands_in([begun('abcde', 'burned')], (['new-deposit'], [step2], 0, 0), ([], [burned], 0, 1)), language)
            s = said(log)
            check(f'the first deposit is burned: asked with its amount, and a new one is allowed after the yes ({language})', code == 0 and len(s) == 2 and 'soruldu 1, yeniden 1' in s[1] and s[1].count(price + ' JJ') == 2 and bought == [(['abcde'], {'fee-exact': '0.001', 'new-deposit': True, 'deposit': '1.00'})], f'{code} {s} {bought} {log[-900:]}')
        # the first deposit was not the price: both amounts are named, and what is locked is what was shown. The list knows it, or only the wallet program
        for language, first, price in (('tr', '100,00', '1,00'), ('en', '100.00', '1.00')):
            code, log, bought = go('yarimbak:abcde;yarimbas;isimson:30000', stands_in([begun('abcde', 'burned', deposit=deposit(10000000000))], ([], [step2], 0, 0)), language)
            s = said(log)[-1]
            check(f'both deposits stand in the question, and the new one is the one that was shown ({language})', code == 0 and ' ' + first + ' JJ' in s and ' ' + price + ' JJ' in s and [x[1].get('deposit') for x in bought] == ['1.00'], f'{code} {s} {bought}')
        code, log, bought = go('yarimbak:abcde;yarimbas;isimson:30000;yarimbas;isimson:30000', stands_in([], ([], [burned.replace('1,00', '1.100,50')], 0, 1)))
        check('the same when only the wallet program has said it', code == 0 and len(bought) == 2 and ' 1100,50 JJ' in said(log)[-1] and ' 1,00 JJ' in said(log)[-1], f'{code} {said(log)} {bought}')
        code, log, bought = go('yarimbak:abcde;yarimbas;isimson:30000', stands_in([begun('abcde', 'burned')], ([], [step2], 0, 0)), answer='vazgec')
        check('a no to the new deposit: nothing is sent', code == 0 and 'yeniden 1' in said(log)[-1] and not bought, f'{code} {said(log)} {bought}')
        dear = {**rules, 'minFee': 5000000}
        costs = Node(lambda h, path, body: name_record(path) if path.startswith('/name/') else {'/rules': dear, '/tip': {'yukseklik': 41, 'tepe': 'aa'}, '/status': status(rulesHash='aa', kural=dear)}.get(path, {}))
        code, log, bought = go('yarimbak:abcde;yarimbas;isimson:30000', stands_in([begun('abcde', 'burned'), begun('abcde', 'ready', account=2)], ([], [step2], 0, 0)), at=costs, answer='vazgec')
        s = said(log)[-1]
        check('a high network fee takes neither the warning about the deposit away nor the one about the other account', code == 0 and '0,05 JJ' in s and 'yanm\u0131\u015f olabilir' in s and 'Hesap 2' in s, f'{code} {s}')
        # the list did not know it: the wallet program refuses, and only the next press asks and allows it; the one after that does not
        code, log, bought = go('yarimbak:abcde;yarimbas;isimson:30000;odasoz;yarimbas;isimson:30000;tamam;yarimbak:abcde;yarimbas;isimson:30000', stands_in([], ([], [burned], 0, 1)))
        s = [x for x in said(log) if 'soruldu' in x]
        check('the wallet program says that the deposit is burned: the next question says so, and its yes allows a new one', code == 0 and len(s) == 3 and ['yeniden 1' in x for x in s] == [False, True, True] and [x[1].get('new-deposit') for x in bought] == [None, True, True] and 'yand' in log.split('oda soz: ')[1][:200], f'{code} {s} {bought} {log[-900:]}')
        code, log, bought = go('yarimbak:abcde;yarimbas;isimson:30000;yarimbas;isimson:30000;yarimbas;isimson:30000', stands_in([], (['new-deposit'], ['ERROR: node rejected it: "queue-full"'], 0, 1), ([], [burned], 0, 1)))
        check('and the yes counts for that run alone', code == 0 and [x[1].get('new-deposit') for x in bought] == [None, True, None], f'{code} {bought} {log[-900:]}')
        # to go on was no use: it is bought from the start then, with the question
        code, log, bought = go('yarimbak:abcde;yarimbas;isimson:30000;yarimbak:abcde;yarimbas;isimson:30000', stands_in([begun('abcde', 'unknown', why='blocks')], (['finish'], ['ERROR: the chain has no commitment for abcde.jj that can be finished now; if an older block had it, its deposit of 1,00 JJ is burned. No new deposit was locked. A new purchase: x'], 0, 1), ([], [step2], 0, 0)))
        s = said(log)
        check('it cannot go on: the next press asks for a new deposit', code == 0 and len(s) == 4 and s[2].split('[')[1].startswith('\u0130smi al') and 'yeniden 1' in s[3] and [x[1].get('finish') for x in bought] == [True, None] and bought[1][1].get('new-deposit') is True, f'{code} {s} {bought} {log[-900:]}')
        # a smaller deposit leaves something to pay: the usual question. Of another account: only shown
        code, log, bought = go('yarimbak:abcde;yarimbas;isimson:30000;yarimsatir:1', stands_in([begun('abcde', 'ready', deposit=deposit(10000000)), begun('qwert', 'ready', account=2)], ([], [step2], 0, 0)))
        s = said(log)
        check('a deposit that does not pay for the name: the usual question', code == 0 and len(s) == 3 and 'soruldu 1, yeniden 0' in s[1] and bought == [(['abcde'], {'fee-exact': '0.001', 'deposit': '1.00'})], f'{code} {s} {bought} {log[-900:]}')
        check('a purchase of another account cannot be chosen', len(s) == 3 and 'qwert' in s[2] and 'yarim qwert' not in s[2], str(s))
        # the lines come while the program works, not at its end
        lines = ['step 1/2: commitment for abcde.jj sent (fee 0,001 JJ, deposit 1,00 JJ locked); the name stays hidden until it is 3 blocks deep', 'commitment mined in block 8; waiting for 2 more block(s)...', 'commitment is 3 blocks deep (block 8)', step2]
        code, log, bought = go('yarimbak:abcde;yarimbas;bekle:12000;odasoz;isimson:30000', stands_in([], ([], lines[:2] + ['>oda soz: '] + lines[2:], .3, 0)))  # the wallet program waits for the look into the room, not for a time
        steps = [x.split('isim adimi: ')[1] if 'isim adimi: ' in x else 'end' for x in log.splitlines() if 'isim adimi: ' in x or 'isim alma bitti' in x or 'oda soz: ' in x]
        check('the steps of a purchase are known as they happen', code == 0 and steps == ['1, blok 0 / 3', '2, blok 1 / 3', 'end', '3, blok 3 / 3', '4, blok 3 / 3', 'end'], f'{code} {steps} {log[-900:]}')
        # the wallet program itself understands the question; without the file it is not started
        code, log, _ = go('bekle:5000', exe)
        check('the wallet program itself says what was cut off', code == 0 and 'yarim isimler: 0' in log and 'okunamadi' not in log and not notices(log), f'{code} {log[-900:]}')
        kept.unlink()
        code, log, _ = go('bekle:5000', good)
        check('nothing was ever begun: the wallet program is not asked', code == 0 and 'yarim isimler' not in log and not notices(log), f'{code} {log[-900:]}')
    finally:
        kept.unlink(missing_ok=True)


def a_name_in_four_steps():
    """what the room of the names shows while a name is bought, and how it says what became of it"""
    make_wallet()
    rules = {'network': NET, 'minFee': 100000, 'feeHeight': 1, 'nameCommitHeight': 1, 'transferHeight': 1}
    ours, second, kept, sent = wallet('address', '0').stdout.decode().strip(), wallet('address', '1').stdout.decode().strip(), work / 'name-commits.json', work / 'sent.txt'
    in_list = work / 'in-list.txt'
    theirs, looks = looks_like(ours), []
    check('somebody else is somebody whose address looks like ours', len(theirs) == len(ours) and theirs[:-8] == ours[:-8] and theirs != ours, theirs)
    SENT = 'step 2/2: abcde.jj revealed (1,00 JJ burned, processed in the next block). Your page: x'
    STEPS = ['step 1/2: commitment for abcde.jj sent (fee 0,001 JJ, deposit 1,00 JJ locked); the name stays hidden until it is 3 blocks deep', 'commitment mined in block 8; waiting for 2 more block(s)...', 'commitment is 3 blocks deep (block 8)', SENT]
    SEEN = [y for k, x in enumerate(STEPS) for y in (f'>isim sayfasi: hal 1, adim {k},', x)]  # each line comes when the one before it stands in the room

    def go(steps, lines, owner, code=0, wait=1, after=1, before=(None, 999), ends=(999,), listed=('You have no name yet. Register one: name-register <name>',), unfinished=(), language='tr', options=(), seconds=90, grow=2, handed=False, burst=False, later=()):
        """lines: of name-register, `wait` seconds between them. owner: whom the node names, from the look `after` on that follows the purchase; before: whom until then, and its last block; ends: the last block at one look after the other. listed: the list of names. grow: seconds for a block. handed: the node has the registration, whatever the wallet program ends with. burst: nine blocks come within four seconds when it was handed over. later: the list of names from two blocks after the sixth look on; with () it stays as it is"""
        began = time.time()
        looks.clear()

        def answers(h, path, body):
            tall = 41 + int((time.time() - began) / grow)
            if burst and sent.exists():
                tall += min(9, int((time.time() - sent.stat().st_mtime) * 9 / 4))
            if later and len(looks) >= 6 and tall >= looks[5] + 2:
                in_list.touch()
            if path.startswith('/name/'):
                if not sent.exists():
                    return name_record(path, *before)
                looks.append(tall)
                return name_record(path, owner if len(looks) >= after else before[0], ends[min(len(looks), len(ends)) - 1])
            return {'/rules': rules, '/tip': {'yukseklik': 41, 'tepe': 'aa'}, '/status': status(rulesHash='aa', kural=rules, yukseklik=tall)}.get(path, {})
        node = Node(answers)
        program, py = wallet_that_says('ERROR: x'), work / 'wallet.py'
        waits = json.dumps({'type': 'names-unfinished', 'network': NET, 'height': 9, 'names': list(unfinished)})
        py.write_text(py.read_text().replace("record = json", SAYS_LINES + "record = json", 1).replace("elif job[0] in ('resolve', 'address'):", f"""elif job[0] == 'resolve':  # the real one
    import subprocess
    r = subprocess.run([{str(exe)!r}], input=json.dumps(record).encode(), capture_output=True, creationflags={IDLE})
    print(r.stdout.decode(errors='replace'))
    sys.exit(r.returncode)
elif job[0] == 'address':
    print({{'0': {ours!r}, '1': {second!r}}}[job[1]])
elif False:""", 1).replace("    time.sleep(0 if job[0] in", f"""    if job[0] == 'names-unfinished':
        print({waits!r})
        sys.exit(0)
    if job[0] == 'names':
        print({chr(10).join(later)!r} if __import__('os').path.exists({str(in_list)!r}) else {chr(10).join(listed)!r})
        sys.exit({int(listed[0].startswith('ERROR'))})
    if job[0] == 'name-register':
        say({list(lines)!r}, {wait})
        if {handed} or not {code}:
            open({str(sent)!r}, 'w').close()
        sys.exit({code})
    time.sleep(0 if job[0] in""", 1))
        sent.unlink(missing_ok=True)
        in_list.unlink(missing_ok=True)
        kept.unlink(missing_ok=True)
        if unfinished:
            kept.write_text('{}')
        c, log = picture(node.port, '--takas-tam', 1, '--takas-dene', steps, '--dil', language, '--parola-dene', 'attack-pass-1', '--kasa-yolu', work / 'k.json', '--onay-dene', 'dogru', '--cuzdan-programi', program, *options, seconds=seconds)
        return c, log, [dict(zip(('hal', 'adim', 'bu', 'tek', 'blok', 'en', 'form', 'dugme', 'satir', 'soz'), m)) for m in re.findall(r'isim sayfasi: hal (\d), adim (\d), bu \[([^\]]*)\], tek (\d), blok (\d+)/(\d+), form (\d), dugme \[([^\]]*)\], satir \[([^\]]*)\], soz \[([^\]]*)', log)]
    told = lambda log: [x.split('is haberi: ')[1] for x in log.splitlines() if 'is haberi: ' in x]
    said = {'tr': ('abcde.jj art\u0131k senin. ', 'abcde.jj al\u0131namad\u0131: sen beklerken ba\u015fkas\u0131 ald\u0131. ', 'ama a\u011f bunu daha g\u00f6stermedi. ', 'sat\u0131n al\u0131n\u0131yor', 'Tamam', 'Bir sonraki blokta senin olur'),
            'en': ('abcde.jj is yours now. ', 'abcde.jj was not bought: somebody else took it ', 'but the network has not shown it yet. ', 'being bought', 'OK', 'next block it is yours')}
    lines = {'tr': ['\u00d6n kay\u0131t haz\u0131rlan\u0131yor|', 'A\u011f \u00f6n kayd\u0131 bekletiyor|Bir blo\u011fa girmesi bekleniyor', 'A\u011f \u00f6n kayd\u0131 bekletiyor|1 / 3 blok ge\u00e7ti, ismin bu s\u0131rada gizli', '\u0130sim a\u011fa a\u00e7\u0131klan\u0131yor|', 'A\u011f ismi sana yaz\u0131yor|Bir sonraki blokta g\u00f6r\u00fcn\u00fcr'],
             'en': ['Preparing the first step|', 'The network makes the first step wait|Waiting for it to get into a block', 'The network makes the first step wait|1 of 3 blocks have passed; your name stays hidden meanwhile', 'The name is told to the network|', 'The network writes the name to you|It shows with the next block']}
    ready = {'name': 'abcde', 'account': 0, 'address': 'jj1x', 'network': NET, 'state': 'ready', 'why': None, 'height': 7, 'wait': 0, 'left': 90, 'deposit': {'coin': 'JJ', 'units': 100000000, 'places': 8}, 'depositBack': None, 'owner': None}
    final = {'tr': 'Birka\u00e7 blok sonra kesinle\u015fir.', 'en': 'That is final after a few blocks.'}
    locked, waited = {'tr': 'depozito kilitli duruyor', 'en': 'The deposit you set aside for the name is locked'}, {'tr': 'bekleniyor', 'en': 'wait'}
    try:
        for language in ('tr', 'en'):
            mine, taken, unseen, row, ok, soon = said[language]
            code, log, pages = go('isim:abcde;isimson:40000', SEEN, ours, after=3, wait=.3, language=language)
            on = [p for p in pages if p['hal'] == '1']
            check(f'each step is shown when the wallet program has said it ({language})', code == 0 and [(p['adim'], p['blok'], p['en']) for i, p in enumerate(on) if not i or p != on[i - 1]] == [('0', '0', '0'), ('1', '0', '3'), ('2', '1', '3'), ('3', '3', '3'), ('4', '3', '3')], f'{code} {on} {log[-900:]}')
            drawn = [p['bu'] for i, p in enumerate(on) if not i or p != on[i - 1]]
            check(f'and the line that is drawn is the one that is at work ({language})', drawn == lines[language], str(drawn))
            check(f'in the place of the form, with nothing to press, and in the list ({language})', bool(on) and all(p['form'] == '0' and not p['dugme'] and p['satir'].startswith('abcde.jj ' + row) for p in on) and [int(p['satir'].split()[-1]) for p in on] == sorted(int(p['satir'].split()[-1]) for p in on), str(on))
            end = [p for p in pages if p['hal'] == '2']
            check(f'that it is ours is said when the node names our address, and not before ({language})', len(looks) == 3 and len(end) == 1 and end[0]['soz'].startswith(mine) and final[language] in end[0]['soz'] and end[0]['dugme'] == ok and not any(mine in p['soz'] for p in on) and row not in end[0]['satir'], f'{looks} {pages}')
            code, log, pages = go('isim:abcde;isimson:40000', STEPS, theirs, after=2, wait=0, language=language)
            check(f'somebody else was faster: said so ({language})', code == 0 and pages[-1]['hal'] == '2' and taken in pages[-1]['soz'] and final[language] in pages[-1]['soz'] and mine not in log, f'{code} {pages[-1:]} {log[-900:]}')
            code, log, pages = go('isim:abcde;isimson:40000;bekle:3000', STEPS, None, wait=0, language=language)
            check(f'the node never names an owner: what was sent is said, and that it is not seen ({language})', code == 0 and pages[-1]['hal'] == '2' and unseen in pages[-1]['soz'] and soon not in pages[-1]['soz'] and mine not in log, f'{code} {pages[-1:]} {log[-900:]}')
            check(f'and it was asked with each of five more blocks, once ({language})', len(looks) == 6 and 4 <= looks[-1] - looks[0] <= 6 and len(set(looks)) >= 5, str(looks))  # the picture hears of a block a little after the node has it: two looks can fall into one
            # nine blocks within four seconds, from a node that was ahead: the registration is in none of them, but in the first one after them
            code, log, pages = go('isim:abcde;isimson:40000', STEPS, ours, after=5, wait=0, language=language, burst=True)
            check(f'many blocks at once: it is not given up before the name is there ({language})', code == 0 and len(looks) == 5 and looks[3] - looks[0] >= 5 and pages[-1]['hal'] == '2' and pages[-1]['soz'].startswith(mine) and unseen not in log, f'{code} {looks} {pages[-1:]} {log[-900:]}')
            # it was given up, and then the list on the left has the name: the page does not go on saying that the network has not shown it
            has = ('abcde.jj  (account 0)  365 days left',)
            code, log, pages = go('isim:abcde;isimson:40000;bekle:9000;isimsayfa', STEPS, None, wait=0, language=language, later=has)
            end = [p for p in pages if p['hal'] == '2']
            check(f'the list has the name later: the page says by itself that it is ours ({language})', code == 0 and len(looks) == 6 and unseen in end[0]['soz'] and end[-1]['soz'].startswith(mine) and final[language] in end[-1]['soz'] and unseen not in end[-1]['soz'] and end[-1]['satir'].startswith('abcde.jj ') and end[-1]['dugme'] == ok, f'{code} {looks} {end} {log[-900:]}')
            check(f'and never both at once ({language})', not any(unseen in p['soz'] and p['satir'].startswith('abcde.jj ') for p in end), str(end))
            # the node goes away while the blocks are counted: the deposit is locked, and that is what has to be said
            code, log, pages = go('isim:abcde;isimson:40000', STEPS[:2] + ['ERROR: cannot reach node: http://127.0.0.1:1 (the commitment is kept in x; run name-register abcde --finish again)'], None, code=1, wait=0, language=language)
            check(f'the node is away between the steps: the deposit is locked, and how it goes on ({language})', code == 0 and pages[-1]['hal'] == '2' and locked[language] in pages[-1]['soz'], f'{code} {pages[-1:]} {log[-900:]}')
            # the same at every other end on the way: the bare error right before the registration, and an end without a word
            for what, lines_ in (('the node is away right before the registration', STEPS[:3] + ['ERROR: cannot reach node: http://127.0.0.1:1']), ('the wallet program ends without a word', STEPS[:2])):
                code, log, pages = go('isim:abcde;isimson:40000', lines_, None, code=1, wait=0, language=language)
                check(f'{what}: the deposit is locked, and that is said ({language})', code == 0 and pages[-1]['hal'] == '2' and locked[language] in pages[-1]['soz'] and 'Hareketler' not in pages[-1]['soz'] and 'Transactions' not in pages[-1]['soz'], f'{code} {pages[-1:]} {log[-900:]}')
            # only asked about an earlier purchase, whose deposit may be burned: none is called locked, and the form is there again
            code, log, pages = go('isim:abcde;isimson:40000;isimsayfa', ['asking the chain for the earlier commitment for abcde.jj', 'ERROR: cannot reach node: http://127.0.0.1:1 (the commitment is kept in x; run y again)'], None, code=1, wait=0, language=language)
            check(f'the node is away while the chain is asked: no deposit is called locked ({language})', code == 0 and pages[-1]['hal'] == '0' and pages[-1]['form'] == '1' and locked[language] not in log and {'tr': 'Yeni depozito kilitlenmedi.', 'en': 'No new deposit was locked.'}[language] in pages[-1]['soz'], f'{code} {pages[-1:]} {log[-900:]}')
            code, log, pages = go('isim:abcde;isimson:40000;bekle:3000', ['step 2/2: abcde.jj revealed (1,00 JJ burned)'], ours, wait=0, language=language, unfinished=[{**ready, 'state': 'sent'}], listed=('abcde.jj  (account 0)  365 days left',))
            check(f'it is ours: the list does not say beside it that the network is waited for ({language})', code == 0 and pages[-1]['soz'].startswith(mine) and 'yarim isimler: 1' in log and pages[-1]['satir'].startswith('abcde.jj ') and waited[language] not in pages[-1]['satir'], f'{code} {pages[-1:]} {log[-900:]}')
        mine = said['tr'][0]
        # the registration was handed over and no answer came: the node is asked, as after a success
        lost = STEPS[:3] + ['ERROR: NOT KNOWN: no answer (the commitment is kept in x; run y again)']
        for what, lines_ in (('no answer to the registration', lost), ('no word after it', STEPS[:3])):
            code, log, pages = go('isim:abcde;isimson:40000', lines_, ours, code=1, wait=0, handed=True)
            check(f'{what}, and the name is ours: said', code == 0 and pages[-1]['hal'] == '2' and pages[-1]['soz'].startswith(mine), f'{code} {pages[-1:]} {log[-900:]}')
        code, log, pages = go('isim:abcde;isimson:40000;bekle:3000', lost, None, code=1, wait=0, handed=True)
        check('no answer to the registration, and the node names nobody: not called sent, and the list is to be looked at first', code == 0 and pages[-1]['hal'] == '2' and pages[-1]['soz'].startswith('HATA') and 'bilinmiyor' in pages[-1]['soz'] and pages[-1]['soz'].index('soldaki listeye bak') < pages[-1]['soz'].index('yeniden al') and len(looks) == 6, f'{code} {looks} {pages[-1:]} {log[-900:]}')
        # what the list says later, after every other end that was not seen: no answer, no room open, another year; and not for a line that says nothing new
        has, old = ('abcde.jj  (account 0)  365 days left',), ('abcde.jj  (account 0)  100 days left',)
        code, log, pages = go('isim:abcde;isimson:40000;bekle:9000;isimsayfa', lost, None, code=1, wait=0, handed=True, later=has)
        check('no answer to the registration, and the list has the name later: the page says that it is ours', code == 0 and any('bilinmiyor' in p['soz'] for p in pages) and pages[-1]['hal'] == '2' and pages[-1]['soz'].startswith(mine) and 'bilinmiyor' not in pages[-1]['soz'], f'{code} {pages[-2:]} {log[-900:]}')
        code, log, pages = go('isim:abcde;birak;isimson:40000;bekle:7000;gecoda:3;bekle:3000;isimsayfa', STEPS, None, wait=0, later=has)
        check('it ended with no room open, and the list has the name when the room is opened: it says that it is ours', code == 0 and told(log) == ['3'] and pages[-1]['hal'] == '2' and pages[-1]['soz'].count(mine) == 1 and said['tr'][2] not in pages[-1]['soz'], f'{code} {told(log)} {pages[-1:]} {log[-900:]}')
        renewed = ['abcde.jj extended by one year (1,00 JJ burned; processed in the next block). Your page: x']
        code, log, pages = go('isim:abcde;isimson:40000;bekle:9000;isimsayfa', renewed, ours, wait=0, before=(ours, 400), ends=(400,), listed=old, later=('abcde.jj  (account 0)  465 days left',))
        check('another year that the list shows later: the page says that it is longer', code == 0 and any(said['tr'][2] in p['soz'] for p in pages) and pages[-1]['hal'] == '2' and pages[-1]['soz'].startswith('abcde.jj bir y\u0131l uzad\u0131.'), f'{code} {pages[-2:]} {log[-900:]}')
        code, log, pages = go('isim:abcde;isimson:40000;bekle:9000;isimsayfa', STEPS, None, wait=0, later=('abcde.jj  (account 1)  365 days left',))
        check('the list has it for another account than the one that buys: nothing is called ours', code == 0 and mine not in log and said['tr'][2] in pages[-1]['soz'], f'{code} {pages[-1:]} {log[-900:]}')
        # one that is taken up again and is deep enough: the registration goes out with no word between
        again_ = ['resuming the earlier commitment for abcde.jj', lost[-1]]
        code, log, pages = go('isim:abcde;isimson:40000', again_, ours, code=1, wait=0, after=2, handed=True)
        check('taken up again, no answer, and the name is ours: said', code == 0 and pages[-1]['hal'] == '2' and pages[-1]['soz'].startswith(mine) and [p['adim'] for p in pages if p['hal'] == '1'][-1] == '3', f'{code} {pages} {log[-900:]}')
        code, log, pages = go('isim:abcde;isimson:40000;bekle:3000', again_, None, code=1, wait=0, handed=True)
        check('taken up again, no answer, and the node names nobody: it is the registration that is not known of', code == 0 and pages[-1]['hal'] == '2' and 'kay\u0131t verilirken cevap gelmedi' in pages[-1]['soz'] and 'depozito yanar' in pages[-1]['soz'] and len(looks) == 6, f'{code} {looks} {pages[-1:]} {log[-900:]}')
        # a new deposit after one that burned, and the commitment itself gets no answer: no name was told to anybody
        gone_first = 'the deposit of 100,00 JJ of the earlier purchase of abcde.jj is burned: its commitment in block 7 is too old'
        code, log, pages = go('isim:abcde;isimson:40000;isimsayfa', ['asking the chain for the earlier commitment for abcde.jj', gone_first, lost[-1]], None, code=1, wait=0)
        check('a new deposit, and no answer to the commitment: that is said, with both deposits and the time that is left', code == 0 and pages[-1]['hal'] == '2' and all(x in pages[-1]['soz'] for x in ('\u00f6n kayd\u0131 ald\u0131ktan sonra cevap vermedi', 'ikinci bir depozito kilitlenmez', 'depozito yanar', '100,00 JJ depozito yand\u0131')) and not looks, f'{code} {looks} {pages[-1:]} {log[-900:]}')
        # somebody else has the name, and whether our second step went out is not known: only that one brings the deposit back
        code, log, pages = go('isim:abcde;isimson:40000', lost, theirs, code=1, wait=0, handed=True)
        check('no answer to the registration, and the name is somebody else\'s: how the deposit comes back is said', code == 0 and pages[-1]['hal'] == '2' and said['tr'][1] in pages[-1]['soz'] and 'depozito geri al\u0131n\u0131r' in pages[-1]['soz'] and 'depozito yanar' in pages[-1]['soz'], f'{code} {pages[-1:]} {log[-900:]}')
        code, log, pages = go('isim:abcde;isimson:40000', [gone_first, *STEPS], theirs, wait=0, after=2)
        check('somebody else was faster, and the first deposit did burn: both are said', code == 0 and pages[-1]['hal'] == '2' and said['tr'][1] in pages[-1]['soz'] and '100,00 JJ depozito yand\u0131' in pages[-1]['soz'] and 'depozito geri al\u0131n\u0131r' not in pages[-1]['soz'], f'{code} {pages[-1:]} {log[-900:]}')
        code, log, pages = go('isim:abcde;isimson:40000;isimsayfa', STEPS[:3] + ['ERROR: node rejected it: "queue-full" (the commitment is kept in x; run y again)'], None, code=1, wait=0)
        check('the second step is refused: that the time for it is limited is said', code == 0 and pages[-1]['hal'] == '2' and 'D\u00fc\u011f\u00fcm kabul etmedi' in pages[-1]['soz'] and 'depozito yanar' in pages[-1]['soz'], f'{code} {pages[-1:]} {log[-900:]}')
        # the list after that: our second step is in a block, and the name is somebody else's
        for language, has in (('tr', 'ba\u015fkas\u0131 ald\u0131'), ('en', 'somebody else has it')):
            code, log, pages = go('isim:abcde;isimson:40000;bekle:3000', STEPS, theirs, wait=0, after=2, language=language, unfinished=[{**ready, 'state': 'sent', 'owner': theirs}])
            check(f'the list says of such a name that somebody else has it, and not that the network is waited for ({language})', code == 0 and 'yarim isimler: 1' in log and has in pages[-1]['satir'] and waited[language] not in pages[-1]['satir'], f'{code} {pages[-1:]} {log[-900:]}')
        # the node took the second step, and did not say after that who has the name. No "step 2/2" is said then
        gone_ = 'ERROR: the second step of your purchase of abcde.jj is sent, and it is not known who has the name now: the node does not say it. Look later with names-unfinished'
        silent = {'tr': 'D\u00fc\u011f\u00fcm cevap vermedi; yeniden soruluyor', 'en': 'The node did not answer; it is asked again'}
        for language, whose_, again in (('tr', 'kimde oldu\u011fu bilinmiyor', 'yeniden al'), ('en', 'not known who has the name', 'same name again')):
            code, log, pages = go('isim:abcde;isimson:40000;bekle:3000', STEPS[:3] + ['the node does not answer; it is asked again for 30 seconds', f'>{silent[language]}', gone_], None, code=1, wait=.3, handed=True, language=language)
            on = [p for p in pages if p['hal'] == '1']
            check(f'the wallet program has given up asking: the page does not say any more that it asks again, and the list has no such name ({language})', any(silent[language] in p['bu'] for p in on) and silent[language] not in on[-1]['bu'] and not pages[-1]['satir'].startswith('abcde.jj'), str(pages))
            check(f'the second step is sent and nobody says who has the name: that is said, it is not called ours, and the node was asked ({language})', code == 0 and pages[-1]['hal'] == '2' and whose_ in pages[-1]['soz'] and again in pages[-1]['soz'] and said[language][0] not in log and said[language][5] not in pages[-1]['soz'] and len(looks) == 6 and 'taninmayan satir' not in log and 'unknown line' not in log, f'{code} {looks} {pages[-1:]} {log[-900:]}')
        for what, owner_, begins in (('ours', ours, mine), ('of somebody else', theirs, 'HATA: ' + said['tr'][1])):
            code, log, pages = go('isim:abcde;isimson:40000', ['resuming the earlier commitment for abcde.jj: the chain has it', gone_], owner_, code=1, wait=0, after=2, handed=True)
            check(f'and when the node says it after that, the name is {what}', code == 0 and pages[-1]['hal'] == '2' and pages[-1]['soz'].startswith(begins), f'{code} {pages[-1:]} {log[-900:]}')
        # the wallet program waits for the node, and gives up
        opens = 'ERROR: the node is still opening: http://127.0.0.1:1. Try again later (the commitment is kept in x; run name-register abcde --finish again)'
        code, log, pages = go('isim:abcde;isimson:40000', STEPS[:2] + ['the node does not answer; it is asked again for 30 seconds', '>D\u00fc\u011f\u00fcm cevap vermedi', 'the node is opening; it is asked again for 5 minutes', '>haz\u0131r olmas\u0131 bekleniyor', opens], None, code=1, wait=.3)
        check('the node does not answer and opens then: said in the step, and the deposit is locked in the end', code == 0 and pages[-1]['hal'] == '2' and 'D\u00fc\u011f\u00fcm a\u00e7\u0131l\u0131yor' in pages[-1]['soz'] and locked['tr'] in pages[-1]['soz'] and 'taninmayan satir' not in log, f'{code} {pages} {log[-900:]}')
        code, log, pages = go('isim:abcde;isimson:40000;isimsayfa', ['asking the chain for the earlier commitment for abcde.jj', opens], None, code=1, wait=0)
        check('it is still opening while the chain is asked: no deposit is called locked', code == 0 and pages[-1]['hal'] == '0' and locked['tr'] not in log and 'Yeni depozito kilitlenmedi.' in pages[-1]['soz'], f'{code} {pages[-1:]} {log[-900:]}')
        # the second step of an earlier purchase was sent, and the name is somebody else's: no refusal
        code, log, pages = go('isim:abcde;isimson:40000;isimsayfa', ['asking the chain for the earlier commitment for abcde.jj', 'the second step of your purchase of abcde.jj is sent: your deposit comes back in the next block if the other registration came after your commitment', 'ERROR: abcde.jj belongs to jj1x until block 9; it is free from block 10'], None, code=1, wait=0)
        check('the second step of an earlier purchase was sent for a name that somebody else has: the page stays', code == 0 and pages[-1]['hal'] == '2' and 'ba\u015fkas\u0131n\u0131n' in pages[-1]['soz'], f'{code} {pages[-1:]} {log[-900:]}')
        # a purchase that goes on: how many blocks there are in all is not said
        code, log, pages = go('isim:abcde;isimson:40000', ['resuming the earlier commitment for abcde.jj', '>isim sayfasi: hal 1, adim 1,', STEPS[1], '>isim sayfasi: hal 1, adim 2,', *STEPS[2:]], ours, wait=.3)
        check('a purchase that goes on: the blocks that are still to come are named, and no wrong count', code == 0 and [p['bu'] for p in pages if p['adim'] == '2'][:1] == ['A\u011f \u00f6n kayd\u0131 bekletiyor|Kalan blok: 2. \u0130smin bu s\u0131rada gizli'] and pages[-1]['soz'].startswith(mine), f'{code} {pages} {log[-900:]}')
        # the first deposit did burn: that is said beside the good end
        code, log, pages = go('isim:abcde;isimson:40000', ['the deposit of 100,00 JJ of the earlier purchase of abcde.jj is burned: its commitment in block 7 is too old', *STEPS], ours, wait=0)
        check('bought with a new deposit: that the first one did burn is said too', code == 0 and pages[-1]['hal'] == '2' and pages[-1]['soz'].startswith(mine) and '100,00 JJ depozito yand\u0131' in pages[-1]['soz'], f'{code} {pages[-1:]} {log[-900:]}')
        # it ends while another room is open. It stands there until it was read, whatever room is opened meanwhile, and not after that
        code, log, pages = go('isim:abcde;gecoda:1;isimson:40000;odasoz;gecoda:3;isimsayfa;gecoda:1;gecoda:3;isimsayfa;tamam;gecoda:1;gecoda:3;isimsayfa', STEPS, ours)
        end = [p for p in pages if p['adim'] == '4']
        check('the room was left: the result stands there until it was read, each time once', code == 0 and len(end) == 4 and [p['hal'] for p in end] == ['2', '2', '0', '0'] and [p['soz'].count(mine) for p in end] == [1, 1, 0, 0] and [p['form'] for p in end] == ['0', '0', '1', '1'], f'{code} {end} {log[-1500:]}')
        there = [x for x in log.splitlines() if 'oda soz: ' in x]
        check('the other room says that there is news and where, and not what', not told(log) and len(there) == 1 and 'Men' in there[0] and mine not in there[0] and not any(mine in x for x in log.splitlines() if 'takas-dene: oda 1' in x), f'{told(log)} {there} {log[-900:]}')
        # and with no room open: a notice, and it stands there when the room is opened
        code, log, pages = go('isim:abcde;birak;isimson:40000;gecoda:3;isimsayfa', STEPS, ours, wait=.3)
        check('with no room open: one notice, and the room says it then', code == 0 and told(log) == ['3'] and pages[-1]['hal'] == '2' and pages[-1]['soz'].count(mine) == 1, f'{code} {told(log)} {pages[-1:]} {log[-900:]}')
        # a name that begins like an address, and one that another account buys
        code, log, pages = go('isim:jj1club;isimson:40000', [x.replace('abcde', 'jj1club') for x in STEPS], ours, wait=0)
        check('a name that begins like an address: that it is ours is said', code == 0 and pages[-1]['hal'] == '2' and pages[-1]['soz'].startswith(mine.replace('abcde', 'jj1club')), f'{code} {pages[-1:]} {log[-900:]}')
        for owner, says in ((second, 0), (ours, 1)):
            code, log, pages = go('hesap:1;isim:abcde;isimson:40000', STEPS, owner, wait=0)
            check(f'another account buys: its own address counts, not that of the first ({says})', code == 0 and pages[-1]['hal'] == '2' and said['tr'][says] in pages[-1]['soz'], f'{code} {pages[-1:]} {log[-900:]}')
        # another tab is opened and the first one again
        code, log, pages = go('isim:abcde;isimson:40000;sekme:1;sekme:0;isimsayfa', STEPS, ours, wait=0)
        check('another tab: it stands there again', code == 0 and pages[-1]['hal'] == '2' and pages[-1]['soz'].count(mine) == 1, f'{code} {pages[-1:]} {log[-900:]}')
        # it is cut off after the commitment. When that was read, the form has the name and goes on with it
        code, log, pages = go('isim:abcde;isimson:40000;tamam;yarimbak:abcde', STEPS[:2] + ['ERROR: x'], None, code=1, wait=0, unfinished=[ready])
        check('cut off on the way: said, and the form goes on with it after that', code == 0 and [p['hal'] for p in pages][-2:] == ['2', '0'] and pages[-2]['soz'].startswith('HATA') and pages[-1]['form'] == '1' and 'yarim abcde: [Kald' in log, f'{code} {pages[-2:]} {log[-900:]}')
        # refused before anything was sent: the form stays, as for all other work
        code, log, pages = go('isim:abcde;isimson:40000;isimsayfa', ['ERROR: x'], None, code=1, wait=0)
        check('nothing was sent: the form is there with the reason below it', code == 0 and pages[-1]['hal'] == '0' and pages[-1]['form'] == '1' and pages[-1]['soz'].startswith('HATA'), f'{code} {pages[-1:]} {log[-900:]}')
        # not known whether it went: that is no refusal, and the page stays until it was read
        code, log, pages = go('isim:abcde;isimson:40000;isimsayfa;tamam', ['ERROR: NOT KNOWN: no answer (the commitment is kept in x; run y again)'], None, code=1, wait=0)
        check('not known whether the commitment went: said on the page, and the form comes after that', code == 0 and [p['hal'] for p in pages][-2:] == ['2', '0'] and all(x in pages[-2]['soz'] for x in ('bilinmiyor', 'ikinci bir depozito kilitlenmez', 'depozito yanar')) and 'Hareketler' not in pages[-2]['soz'], f'{code} {pages[-2:]} {log[-900:]}')
        # the thread that buys breaks down: the steps do not stand there for ever
        code, log, pages = go('isim:patlar;isimson:40000;isimsayfa;tamam', STEPS, None)
        check('the work breaks down inside: that is said, and the form comes back', code == 0 and 'isim: test: on purpose' in log and [p['hal'] for p in pages][-2:] == ['2', '0'] and 'beklenmedik' in pages[-2]['soz'] and pages[-1]['form'] == '1', f'{code} {pages[-2:]} {log[-900:]}')
        # our own name gets another year: it was ours before, so that says nothing
        longer = ['abcde.jj extended by one year (1,00 JJ burned; processed in the next block). Your page: x']
        code, log, pages = go('isim:abcde;isimson:40000;bekle:3000', longer, ours, wait=0, before=(ours, 400), ends=(400, 400, 800), listed=('abcde.jj  (account 0)  100 days left',))
        check('our own name: one step, and it is longer when its end has moved on', code == 0 and all(p['tek'] == '1' for p in pages) and pages[-1]['hal'] == '2' and pages[-1]['soz'].startswith('abcde.jj bir y\u0131l uzad\u0131.') and final['tr'] in pages[-1]['soz'], f'{code} {pages} {log[-900:]}')
        check('it was asked until then, and no more', len(looks) == 3, str(looks))
        code, log, pages = go('isim:abcde;isimson:40000;bekle:3000', longer, ours, wait=0, before=(ours, 400), ends=(400,), listed=('abcde.jj  (account 0)  100 days left',))
        check('its end never moves on: that is not called longer', code == 0 and pages[-1]['hal'] == '2' and said['tr'][2] in pages[-1]['soz'] and 'isim: sahibi biziz' not in log and len(looks) == 6, f'{code} {looks} {pages[-1:]} {log[-900:]}')
        # the list in the room knows nothing, or something old: the node is believed
        code, log, pages = go('isim:abcde;isimson:40000;bekle:3000', longer, ours, wait=0, before=(ours, 400), ends=(400, 400, 800), listed=('ERROR: x',))
        check('our own name, and the list could not be read: not called new, and longer only when it is', code == 0 and mine not in log and len(looks) == 3 and pages[-1]['soz'].startswith('abcde.jj bir y\u0131l uzad\u0131.'), f'{code} {looks} {pages[-1:]} {log[-900:]}')
        code, log, pages = go('isim:abcde;isimson:40000;bekle:3000', SEEN[1:], ours, wait=.3, listed=('abcde.jj  (account 0)  1 days left',))
        check('it was ours once and is free now: bought in all its steps, whatever the list says', code == 0 and [p['tek'] for p in pages if p['adim'] in '1234'] and all(p['tek'] == '0' for p in pages if p['adim'] in '1234') and pages[-1]['soz'].startswith(mine), f'{code} {pages} {log[-900:]}')
        # the picture closes while the node is asked: nothing can be lost, so it is not held up, and what was sent is said
        code, log, pages = go('isim:abcde;bekle:4000;kapat;bekle:3000', STEPS, None, wait=0, grow=60)
        last = [x for x in log.splitlines() if 'kapanirken soylendi: ' in x]
        check('closed while the node is asked: no question, and what was sent is said', code == 0 and len(last) == 1 and said['tr'][5] in last[0] and 'once soruluyor' not in log, f'{code} {last} {log[-900:]}')
    finally:
        kept.unlink(missing_ok=True)


def closing():
    """the program is closed, or goes to another network, while something runs"""
    make_wallet()
    rules = {'network': NET, 'minFee': 100000, 'feeHeight': 1, 'nameCommitHeight': 1, 'transferHeight': 1}
    node = Node(lambda h, path, body: {'bos': True, 'fiyat': 100000000} if path.startswith('/name/') else {'/rules': rules, '/status': status(rulesHash='aa', kural=rules)}.get(path, {}))

    def go(steps, *more, seconds=60):
        return picture(node.port, '--takas-tam', 1, '--takas-dene', steps, *more, seconds=seconds)

    asked = 'once soruluyor'
    for wait, steps, times, what in [
            (90, 'isim:abcde;oturum:0;kapat;bekle:700;kapan:473;bekle:700;kapat;bekle:700;kapan:474;cikti', 2, 'closed while a name is bought: asked, stays after a no, closes after a yes'),
            (90, 'isim:abcde;aggec;bekle:700;kapan:473;bekle:700;kapan:0', 1, 'another network while a name is bought: asked, stays after a no'),
            (6, 'isim:abcde;kapat;bekle:9000;kapan:0;kapat;bekle:700;kapan:474;cikti', 2, 'the name is not bought, while the question stands there: the question goes, and what was typed waits again')]:
        code, log = go(steps, '--parola-dene', 'attack-pass-1', '--kasa-yolu', work / 'k.json', '--cuzdan-programi', wallet_that_says('ERROR: x', wait=wait), '--onay-dene', 'dogru', '--dil', 'tr')
        check(what, code == 0 and (log.count(asked) or log.count('asked first')) == times, f'{code} {log[-600:]}')
        check('and no password is missing meanwhile: its steps stand in the place of the form', 'takas-dene: isim, eksik: .' in log and 'isim sayfasi: hal 1' in log and 'eksik: Kasa' not in log, log[-600:])
    # work that runs and a locked swap: two questions, each is asked once, and the yes to the first still counts at the second
    amount = lambda n, coin='JJ', places=8: {'units': n, 'places': places, 'coin': coin}
    desk = work / 'locked.txt'
    desk.write_text(json.dumps({'type': 'state', 'questions': [], 'ended': [], 'offers': [], 'swaps': [
        {'id': 'ab' * 32, 'state': 'coins-locked', 'buysJJ': True, 'until': 9, 'onAgain': {'by': int(time.time() * 1000) + 9000000, 'elseLost': True}, 'jj': amount(500000000), 'other': amount(1000000, 'NIM-test', 5)}]}, separators=(',', ':')) + '\n')
    buying = ('--parola-dene', 'attack-pass-1', '--kasa-yolu', work / 'k.json', '--onay-dene', 'dogru')
    for wish, what in (('kapat', 'closed'), ('aggec', 'another network')):
        code, log = go(f'besle:{desk};isim:abcde;{wish};bekle:700;kapan:474;bekle:700;dugme:{fields("TK_MASA")};cikti', *buying, '--cuzdan-programi', wallet_that_says('ERROR: x', wait=90), seconds=45)
        check(f'{what} while a name is bought and a swap is locked: a yes to each, and it is done', code == 0 and 'takas-dene: tamam' in log and (wish == 'kapat' or any(x in log for x in ('ag secimi: kapi 1', 'network choice: port 1'))), f'{code} {log[-700:]}')
        time.sleep(1)
        for q in all_pictures():
            subprocess.run(['taskkill', '/F', '/PID', str(q)], capture_output=True)
    (work / 'yasayan-resim.ini').unlink(missing_ok=True)
    told = lambda log: [x.split('is haberi: ')[1] for x in log.splitlines() if 'is haberi: ' in x] # the rooms that a notice has named
    # it ends while another room is open, or none: that room says where to look, or a notice does, and the room of the names says it once
    # the purchase waits for that itself, not for a time: for the room to be there, or for it to be left (the log says both)
    def ends_after(line, then=0):
        cmd, py = wallet_that_says('ERROR: x'), work / 'wallet.py'
        py.write_text(py.read_text().replace("    time.sleep(", f"""    until = time.time() + 60
    while job[0] == 'name-register' and {line!r} not in open({str(work / 'log.txt')!r}, errors='replace').read() and time.time() < until:
        time.sleep(.1)
    time.sleep({then} if job[0] == 'name-register' else 0)
    time.sleep(""", 1))
        return cmd

    for where, mark, then, steps, first, notice in [('another room is open', 'oda 1 burada', 0, 'isim:abcde;oda:1;oda:3;oda:3', True, []), ('no room is open', 'oda soz: ', 3, 'isim:abcde;oda:1;bekle:6000;oda:3;oda:3', False, ['3'])]:
        code, log = go(steps, '--parola-dene', 'attack-pass-1', '--kasa-yolu', work / 'k.json', '--cuzdan-programi', ends_after(mark, then), '--onay-dene', 'dogru', seconds=90)
        room = [x for x in log.splitlines() if 'oda soz: ' in x]
        check(f'the name is bought while {where}: its room says how it ended', code == 0 and len(room) == 3 and [not x.endswith('soz: ') for x in room] == [first, True, False] and told(log) == notice, f'{code} {room} {told(log)} {log[-900:]}')
    # the purchase ends one second after the violet room has begun to read its list again, and that reading waits for it. Whether its first visit has read it too depends on the machine: only one that begins after the purchase counts
    reads, late = work / 'reads.txt', wallet_that_says('ERROR: x')
    reads.write_text('')
    py = work / 'wallet.py'
    py.write_text(py.read_text().replace("    time.sleep(", f"""    if job[0] == 'names':
        was = open({str(reads)!r}).read()
        if 'p' in was and 'x' not in was:
            open({str(reads)!r}, 'a').write('x')
            until = time.time() + 60
            while 'e' not in open({str(reads)!r}).read() and time.time() < until:
                time.sleep(.1)
            time.sleep(2)
            open({str(reads)!r}, 'a').write('y')
    until = time.time() + 60
    while job[0] == 'name-register' and 'oda 1 burada' not in open({str(work / 'log.txt')!r}, errors='replace').read() and time.time() < until:
        time.sleep(.1)
    if job[0] == 'name-register':
        open({str(reads)!r}, 'a').write('p')
        while 'x' not in open({str(reads)!r}).read() and time.time() < until:
            time.sleep(.1)
        time.sleep(1)
        open({str(reads)!r}, 'a').write('e')
    time.sleep(""", 1))
    code, log = go('isim:abcde;oda:1;acik:3;bekle:12000;odasoz', *buying, '--cuzdan-programi', late, seconds=90)
    order = reads.read_text()  # p: the purchase waits, x: a reading begins, e: the purchase ends, y: the reading ends
    room = [x for x in log.splitlines() if 'oda soz: ' in x]
    check('the name is bought while its room still reads its list: the result comes after that, and nothing else says it', code == 0 and len(room) == 2 and room[0].endswith('soz: ') and room[1].count('HATA: ') == 1 and not told(log) and order == 'pxey', f'{code} {order} {room} {told(log)} {log[-900:]}')
    code, log = go('acik:3;kilitle:0;isimsonuc:two;bekle:1500;odasoz;odayaz:one;kilitle:1;bekle:1500;odasoz')
    room = [x for x in log.splitlines() if 'oda soz: ' in x]
    check('the name is bought while its room asks something: said after that, and what the other work left there stays', code == 0 and len(room) == 2 and 'two' not in room[0] and 'one' in log.split('oda soz: ')[-1] and 'two' in log.split('oda soz: ')[-1], f'{code} {room} {log[-600:]}')
    code, log = go('acik:3;kilitle:0;isimsonuc:two;bekle:50;birak')
    check('the same, and the room is left before it was said: beside the clock', code == 0 and told(log) == ['3'], f'{code} {told(log)} {log[-600:]}')
    code, log = go('solarken;oda:3;oda:3', seconds=60)
    room, notice = [x for x in log.splitlines() if 'oda soz: ' in x], told(log)
    check('the name is bought while its room fades: said beside the clock, and in the room', code == 0 and notice == ['3'] and [not x.endswith('soz: ') for x in room] == [True, False], f'{code} {notice} {room} {log[-600:]}')
    # the wallet program crashes without a word: the sentence on the screen points to the log, so the log says which job it was and how it ended, and nothing of what the job was about
    code, log = go('isim:abcde;bekle:7000;odasoz', '--parola-dene', 'attack-pass-1', '--kasa-yolu', work / 'k.json', '--cuzdan-programi', wallet_that_says(wait=3, code=-1073741819), '--onay-dene', 'dogru')
    line = [x for x in log.splitlines() if '0xc0000005' in x and ': name' in x]  # the desk reads its lists too
    check('the wallet program crashes without a word: the log names the job and the code', code == 0 and len(line) == 2 and ' names: ' in line[0] and ' name-register: ' in line[1] and not any('abcde' in x for x in line) and any(x in log for x in ("denemeden \u00f6nce Hareketler'e bak", 'look at History before')), f'{code} {line} {log[-600:]}')
    # money that is on its way: the same question, and it can be answered while the window waits for the wallet program. Windows itself is told why it should not end now
    slow, address = wallet_that_says('ERROR: x', wait=50), wallet('address', '0').stdout.decode().strip()
    for language, steps, times, what in [
            ('tr', 'oturum:1;gonder:{};oturum:0;kapat;bekle:700;kapan:473;bekle:700;kapan:0;kapat;bekle:700;enter:474', 2, 'closed while a payment is sent: asked, stays after a no, closes after a yes'),
            ('en', 'gonder:{};aggec;bekle:700;kapan:473;kapat;bekle:700;enter:474', 2, 'another network while a payment is sent: asked')]:
        code, log = go(steps.format(address), '--dil', language, '--parola-dene', 'attack-pass-1', '--kasa-yolu', work / 'k.json', '--cuzdan-programi', slow, '--onay-dene', 'dogru', seconds=40)
        check(what, code == 0 and (log.count(asked) or log.count('asked first')) == times and (work / 'jobs.txt').read_text().split()[-1] == 'send', f'{code} {log[-600:]}')
        check('and no password is missing meanwhile', 'takas-dene: odeme, eksik: .' in log, log[-600:])
    # a message is no money, but it can be cut off too
    slow = wallet_that_says('ERROR: x', wait=50, slow=('msg-send',))
    for language, steps, times, what in [
            ('tr', 'mesaj:{};kapat;bekle:700;kapan:473;bekle:700;kapan:0;kapat;bekle:700;enter:474', 2, 'closed while a message is sent: asked, stays after a no, closes after a yes'),
            ('en', 'mesaj:{};aggec;bekle:700;kapan:473;kapat;bekle:700;enter:474', 2, 'another network while a message is sent: asked')]:
        (work / 'jobs.txt').unlink(missing_ok=True)
        code, log = go(steps.format(address), '--dil', language, '--parola-dene', 'attack-pass-1', '--kasa-yolu', work / 'k.json', '--cuzdan-programi', slow, seconds=40)
        check(what, code == 0 and (log.count('is suruyor (8): ' + asked) or log.count('(8): asked first')) == times and (work / 'jobs.txt').read_text().split()[-1] == 'msg-send', f'{code} {log[-600:]}')
    # the room is left while the payment is sent: beside the clock stands which room says what became of it, and that one says it once
    sending = ('--parola-dene', 'attack-pass-1', '--kasa-yolu', work / 'k.json', '--onay-dene', 'dogru')
    code, log = go(f'gonder:{address};birak;sonra;bekle:500;oda:0;oda:0', *sending, '--cuzdan-programi', wallet_that_says('ERROR: x', wait=7), seconds=90)
    room, notice = [x for x in log.splitlines() if 'oda soz: ' in x], told(log)
    check('the room is left while a payment is sent: a notice, and the room says how it ended when it is opened again', code == 0 and notice == ['0'] and [not x.endswith('soz: ') for x in room] == [True, False], f'{code} {notice} {room} {log[-900:]}')
    # what nobody has read is said when the program closes
    code, log = go(f'gonder:{address};birak;sonra;bekle:500;kapat;cikti', *sending, '--cuzdan-programi', wallet_that_says(f'sent: 1.5 JJ -> {address}  (processed in the next block)', wait=7, code=0), seconds=90)
    last = log.split('kapanirken soylendi: ')
    check('a payment is done after its room was left, and the program closes: a notice, and the sentence is said before the end', code == 0 and told(log) == ['0'] and len(last) == 2 and address in last[1], f'{code} {told(log)} {log[-900:]}')
    # the rules change while the user says yes, and he has left the room before that is seen: he learns that nothing was sent.
    # They change with the second question to the wallet program, the one for the full address: the terms were read before it, and the window opens after it, however fast that goes
    (work / 'jobs.txt').unlink(missing_ok=True)
    def moves(h, path, body):
        if path == '/rules':
            return rules
        if path != '/status':
            return {}
        moved = (work / 'calls.txt').read_text() == 'old?address'
        time.sleep(1.5 if moved else 0)
        return status(rulesHash='bb' if moved else 'aa', kural=rules)
    (work / 'calls.txt').write_text('')
    program = wallet_that_says('ERROR: x')
    py = work / 'wallet.py'
    py.write_text(py.read_text().replace("job = record['kalan']\n", f"job = record['kalan']\nif job[0] == 'resolve': open({str(work / 'calls.txt')!r}, 'a').write('old?' if record['sec'].get('expect-network') == '?' else 'address')\n"))
    code, log = picture(Node(moves).port, '--takas-tam', 1, '--takas-dene', f'reddet:{address};oda:0', '--dil', 'en', '--parola-dene', 'attack-pass-1', '--kasa-yolu', work / 'k.json', '--cuzdan-programi', program, '--onay-dene', 'dogru', seconds=60)
    room = [x for x in log.splitlines() if 'oda soz: ' in x]
    sent = (work / 'jobs.txt').exists() and 'send' in (work / 'jobs.txt').read_text().split()
    check('the payment was refused after the yes and its room is left: said', code == 0 and not sent and told(log) == ['0'] and len(room) == 1 and any(x in room[0] for x in ('onaylarken', 'While you were')), f'{code} sent {sent} {told(log)} {room} {log[-900:]}')
    # a higher fee is asked for after the room was left: no answer can count as a yes to it
    fee = 'ERROR: the node asks for a network fee of 0.05 JJ, the standard minimum is 0.001 JJ; this wallet pays at most 0.01 JJ without asking; add --fee 0.05'
    for step, job, leave, sent in [(*x, *y) for x in (('mesaj', 'msg-send'), ('posta', 'mail-send')) for y in (('bekle:100', 5), ('birak', 1))]:
        (work / 'jobs.txt').unlink(missing_ok=True)
        code, log = go(f'{step}:{address};{leave};sonra;bekle:500', *sending, '--ucret-dene', 'kabul', '--cuzdan-programi', wallet_that_says(fee, wait=8 if leave == 'birak' else 2, slow=(job,)), seconds=90)
        times = (work / 'jobs.txt').read_text().split().count(job)
        check(f'a higher fee is asked for, {leave}: {job} is tried {sent} times', code == 0 and times == sent, f'{code} {times} {log[-900:]}')
    # the room is left while its terms are read: one notice that nothing was sent, and no question
    (work / 'jobs.txt').unlink(missing_ok=True)
    code, log = go(f'okurken:{address};oda:0', *sending, '--cuzdan-programi', wallet_that_says('ERROR: x'))
    room = [x for x in log.splitlines() if 'oda soz: ' in x]
    done = lambda: (work / 'jobs.txt').read_text().split() if (work / 'jobs.txt').exists() else []
    check('the room of a payment is left while its terms are read: said, and nothing is asked or sent', code == 0 and told(log) == ['0'] and 'send' not in done() and not any(x in log for x in ('onay: ', 'approval: ')) and len(room) == 1 and any(x in room[0] for x in ('Vazge\u00e7ildi', 'Cancelled')), f'{code} {told(log)} {room} {done()} {log[-900:]}')
    # another room is opened while the question stands there (to compare the address, say): the question stays, and its yes counts
    names = Node(lambda h, path, body: {'bos': how['free'], 'fiyat': 100000000} if path.startswith('/name/') else {'/rules': rules, '/status': status(rulesHash='aa', kural=rules)}.get(path, {}))
    how = {}
    for job in ('send', 'name-transfer', 'name-register'):
        (work / 'jobs.txt').unlink(missing_ok=True)
        how['free'] = job == 'name-register'
        code, log = picture(names.port, '--takas-tam', 1, '--takas-dene', f'baskaoda:{job},{address}', *sending, '--cuzdan-programi', wallet_that_says('ERROR: x'))
        check(f'another room is open when the question is answered with yes: it is done ({job})', code == 0 and 'simdi oda 1' in log and done().count(job) == 1, f'{code} {done()} {log[-900:]}')
    # and another name is being bought by then: this one is refused, its room is told, and the one that runs is not taken for refused
    (work / 'jobs.txt').unlink(missing_ok=True)
    code, log = picture(names.port, '--takas-tam', 1, '--takas-dene', 'baskaoda:name-register,zaten', *sending, '--dil', 'tr', '--cuzdan-programi', wallet_that_says('ERROR: x'))
    check('a second name gets its yes while the first is being bought, and its room was left: refused, and the first goes on', code == 0 and 'oteki isim suruyor 1, oda soz: HATA: Bir isim zaten al' in log and not done().count('name-register'), f'{code} {done()} {log[-900:]}')
    # or it has ended, and nobody has taken the result yet: a second one would take its place
    code, log = picture(names.port, '--takas-tam', 1, '--takas-dene', 'baskaoda:name-register,bitmis', *sending, '--dil', 'tr', '--cuzdan-programi', wallet_that_says('ERROR: x'))
    check('the same when the first has just ended: refused, and how that one ended is not lost', code == 0 and 'isim suruyor 0, bekleyen 1, oda soz: ' in log and 'Bir isim zaten al' in log and not done().count('name-register'), f'{code} {done()} {log[-900:]}')
    # the same payment once more, and a no: the no says nothing about the first one
    for said, ended, waits, stands in (('sent', 0, 0, False), ('ERROR: NOT KNOWN: x', 1, 1, True)):
        (work / 'jobs.txt').unlink(missing_ok=True)
        code, log = picture(names.port, '--takas-tam', 1, '--takas-dene', f'ode:{address};yine', *sending, '--dil', 'tr', '--cuzdan-programi', wallet_that_says(said, code=ended))
        line = ([x for x in log.splitlines() if 'dene: yine, ' in x] or [''])[-1]
        check(f'a payment that {"may have gone" if ended else "was sent"}, the same once more and a no: ' + ('that it may have gone still stands there' if ended else 'its text does not wait as one that was not sent'),
              code == 0 and done().count('send') == 1 and f'bekler {waits}, soz: Vazge\u00e7ildi' in line and ('|HATA: ' in line and 'bilinmiyor' in line) == stands, f'{code} {done()} {line} {log[-900:]}')
    # and with a yes, but the wallet refuses it: that nobody knows it of the first one stands below that
    program = wallet_that_says('ERROR: NOT KNOWN: x', wait=1)
    py = work / 'wallet.py'
    py.write_text(py.read_text().replace("        print('ERROR: NOT KNOWN: x')", f"        print('ERROR: wrong password' if open({str(work / 'jobs.txt')!r}).read().split().count('send') > 1 else 'ERROR: NOT KNOWN: x')"))
    for steps, what in (('yine:evet;odasoz', ''), ('yine:birak;bekle:3000;oda:0', ', while its room is left')):
        (work / 'jobs.txt').unlink(missing_ok=True)
        code, log = picture(names.port, '--takas-tam', 1, '--takas-dene', f'ode:{address};{steps}', *sending, '--dil', 'tr', '--cuzdan-programi', program, seconds=60)
        end = log.split('oda soz: ')[-1] if 'oda soz: ' in log else ''
        check(f'a payment that may have gone, and the same refused by the wallet{what}: both are said, each once', code == 0 and done().count('send') == 2 and end.count('Parola yanl') == end.count('bilinmiyor') == 1 and end.index('Parola yanl') < end.index('bilinmiyor'), f'{code} {done()} {end} {log[-900:]}')
    # another window waits inside the last check: every question keeps its own answer
    def nested(steps, node=names.port, seconds=90):
        for x in ('jobs.txt', 'whole.txt'):
            (work / x).unlink(missing_ok=True)
        code, log = picture(node, '--takas-tam', 1, '--takas-dene', steps, *sending, '--dil', 'tr', '--cuzdan-programi', wallet_that_says('ERROR: x'), seconds=seconds)
        jobs = [json.loads(x) for x in (work / 'whole.txt').read_text().splitlines()] if (work / 'whole.txt').exists() else []
        return code, log, [x for x in jobs if x[0] in ('send', 'name-register')]
    how['free'] = False
    code, log, jobs = nested(f'icice:hayir,send,{address},{address}')
    check('a payment is refused, another one gets a yes before the first has heard of that: only the second is sent', code == 0 and len(jobs) == 1 and any(x.startswith('2.5') for x in jobs[0]), f'{code} {jobs} {log[-900:]}')
    at_the_end = lambda log: log.split('oda sonda: ')[-1]
    check('and the room does not say afterwards that nothing was sent', at_the_end(log).startswith('HATA: ') and 'Vazge' not in at_the_end(log), log[-900:])
    code, log, jobs = nested(f'icice:evet,send,{address},{address}')
    check('a payment gets a yes while another window waits: closing asks at once, a second one is not begun, and the first is sent once', code == 0 and 'suren is: 2' in log and 'kapanis sorusu 1' in log and 'daha onay bekliyor' in log and len(jobs) == 1 and any(x.startswith('1.5') for x in jobs[0]), f'{code} {jobs} {log[-900:]}')
    how['free'] = True
    code, log, jobs = nested('icice:hayir,name-register,abcde,xyzab')
    check('a name is refused and another one bought before that is heard of: the room says what became of the second', code == 0 and len(jobs) == 1 and 'xyzab' in jobs[0] and at_the_end(log).startswith('HATA: ') and 'Vazge' not in at_the_end(log), f'{code} {jobs} {log[-900:]}')
    code, log, jobs = nested('icice:evet,name-register,abcde,xyzab')
    check('the same with a name: closing asks about the one that got the yes', code == 0 and 'suren is: 1' in log and 'kapanis sorusu 1, isim abcde.jj' in log and len(jobs) == 1 and 'abcde' in jobs[0], f'{code} {jobs} {log[-900:]}')
    # after a no there is nothing to tell, also when its room was left before
    (work / 'jobs.txt').unlink(missing_ok=True)
    code, log = go(f'baskaoda:send,{address};odasoz', *sending[:-1], 'vazgec', '--cuzdan-programi', wallet_that_says('ERROR: x'))
    room = [x for x in log.splitlines() if 'oda soz: ' in x]
    check('another room is open when the question is answered with no: nothing is sent, and nothing said', code == 0 and 'simdi oda 1' in log and 'send' not in done() and told(log) == [] and len(room) == 1 and room[0].endswith('soz: '), f'{code} {told(log)} {room} {done()} {log[-900:]}')
    # the program closes right after the yes, while the node is asked once more
    def slowly(h, path, body):
        if path == '/rules' and (work / 'calls.txt').exists():
            time.sleep(2.5)
        return {'bos': True, 'fiyat': 100000000} if path.startswith('/name/') else {'/rules': rules, '/status': status(rulesHash='aa', kural=rules)}.get(path, {})
    again = Node(slowly)
    for job, what in (('send', address), ('name-register', 'abcde')):
        for x in ('jobs.txt', 'calls.txt'):
            (work / x).unlink(missing_ok=True)
        program = wallet_that_says('ERROR: x')
        py = work / 'wallet.py'
        py.write_text(py.read_text().replace("job = record['kalan']\n", f"job = record['kalan']\nif job[0] == 'resolve': open({str(work / 'calls.txt')!r}, 'a').close()\n"))
        code, log = picture(again.port, '--takas-tam', 1, '--takas-dene', f'evette:{what};bekle:1500', *sending, '--cuzdan-programi', program)
        check(f'closed right after the yes ({job}): asked, and it is still done', code == 0 and (log.count(asked) or log.count('asked first')) == 1 and done().count(job) == 1, f'{code} {done()} {log[-900:]}')
    # and while the room reads its list again after the payment: the sentence is not on the screen yet
    program = wallet_that_says(f'sent: 1.5 JJ -> {address}  (processed in the next block)', wait=2, code=0)
    py = work / 'wallet.py'
    py.write_text(py.read_text().replace("    time.sleep(", f"    if job[0] == 'balance' and 'send' in open({str(work / 'jobs.txt')!r}).read().split(): time.sleep(20)\n    time.sleep(", 1))
    (work / 'jobs.txt').unlink(missing_ok=True)
    code, log = go(f'bitince:{address};cikti', *sending, '--cuzdan-programi', program, seconds=40)
    last = log.split('kapanirken soylendi: ')
    check('closed while the room reads its list again after a payment: the sentence is said before the end', code == 0 and len(last) == 2 and last[1].count(address) == 1 and done().count('send') == 1, f'{code} {done()} {log[-900:]}')
    # a payment that has ended: not done, its text waits, with the sentence; done, it neither waits nor comes back
    for word, end in [('not done', 1), ('done', 0)]:
        program = wallet_that_says('ERROR: z' if end else 'z')
        py = work / 'wallet.py'
        py.write_text(py.read_text()[:-len('sys.exit(1)\n')] + f'sys.exit({end})\n')
        code, log = go(f'ode:{address};gecoda:1;gecoda:0;kapat;bekle:700;kapan:{474 if end else 0}' + (';cikti' if end else ''), '--parola-dene', 'attack-pass-1', '--kasa-yolu', work / 'k.json', '--cuzdan-programi', program, '--onay-dene', 'dogru', '--dil', 'tr')
        back = next((x for x in log.splitlines() if 'takas-dene: oda 0,' in x), '')
        good = (f'[{address}|1.5]' in back and 'soz [HATA: ' in back) if end else 'alanlar [|]' in back
        check(f'a payment that was {word}, from room to room and closed', code == 0 and log.count(asked) == end and good, f'{code} {log.count(asked)} {back} {log[-500:]}')
    # the purchase of a name ends while another room is open
    code, log = go('isim:abcde;gecoda:1;bekle:9000;gecoda:1;gecoda:3;kapat;bekle:700;kapan:474;cikti', '--parola-dene', 'attack-pass-1', '--kasa-yolu', work / 'k.json', '--cuzdan-programi', wallet_that_says('ERROR: z', wait=7), '--onay-dene', 'dogru', '--dil', 'tr')
    said = [x for x in log.splitlines() if 'takas-dene: oda ' in x]
    check('a name that was not bought, while another room is open: that room says so, and it stands in its own', code == 0 and len(said) == 3 and 'haber var' not in said[0] and 'haber var' in said[1] and '[abcde|' in said[2] and 'soz [HATA: ' in said[2], f'{code} {said} {log[-500:]}')
    # and with no room open, or while the fields of its room fade out: one notice, and what waits is asked for once
    for steps, times, what in [('isim:abcde;gecoda:1;cik;bekle:9000;kapat;bekle:700;kapan:474;cikti', 1, 'with no room open'), ('isim:abcde;sonarken;bekle:3000;kapat;cikti', 0, 'while its room fades out')]:
        code, log = go(steps, '--parola-dene', 'attack-pass-1', '--kasa-yolu', work / 'k.json', '--cuzdan-programi', wallet_that_says('ERROR: z', wait=6), '--onay-dene', 'dogru', '--dil', 'tr')
        check(f'a name that was not bought, {what}: one notice, from the room of the names', code == 0 and log.count('is haberi: 3') == log.count('is haberi: ') == 1 and log.count(asked) == times, f'{code} {log.count("is haberi: ")} {log.count(asked)} {log[-900:]}')
    # a name is in the list of its owner only some blocks after the wallet has said that it is done
    began, program = time.time(), wallet_that_says('done', wait=1)
    owner = wallet('address', '0').stdout.decode().strip()
    blocks = Node(lambda h, path, body: name_record(path, owner) if path.startswith('/name/') else {'/rules': rules, '/status': status(rulesHash='aa', kural=rules, yukseklik=41 + int(time.time() - began) // 3)}.get(path, {}))
    py, listed = work / 'wallet.py', work / 'listed.txt'
    listed.write_text('')
    py.write_text((py.read_text()[:-len('sys.exit(1)\n')] + 'sys.exit(0)\n').replace("elif job[0] in ('resolve', 'address'):", f"elif job[0] == 'names':\n    n = len(open({str(listed)!r}).read())\n    open({str(listed)!r}, 'a').write('x')\n    print('abcde.jj  (account 0)' if n > 2 else 'You have no name yet. Type a name, enter your password, register it.')\nelif job[0] in ('resolve', 'address'):"))
    code, log = picture(blocks.port, '--takas-tam', 1, '--takas-dene', 'isim:abcde;bekle:20000', '--parola-dene', 'attack-pass-1', '--kasa-yolu', work / 'k.json', '--cuzdan-programi', program, '--onay-dene', 'dogru', '--dil', 'tr')
    check('a name that was bought comes into the list by itself, and it is not read for ever', code == 0 and log.count('oda listesi yine okundu: 1 satir') == 1 and len(listed.read_text()) == 4, f'{code} {len(listed.read_text())} {log[-700:]}')
    # and one that never comes: opened, after the purchase, and with the next five blocks
    listed.write_text('')
    began = time.time()
    py.write_text(py.read_text().replace('if n > 2 else', 'if n > 99 else'))
    code, log = picture(blocks.port, '--takas-tam', 1, '--takas-dene', 'isim:abcde;bekle:32000', '--parola-dene', 'attack-pass-1', '--kasa-yolu', work / 'k.json', '--cuzdan-programi', program, '--onay-dene', 'dogru', '--dil', 'tr')
    check('a name that never comes into the list is looked for with five blocks and no more', code == 0 and 'yine okundu' not in log and len(listed.read_text()) == 7 and time.time() - began > 28, f'{code} {len(listed.read_text())} {log[-700:]}')
    code, log = go('mesgul:50000;kapat;cikti', seconds=30)
    check('closed while a job is waited for: the program ends, and not only when the job does', code == 0 and 'mesgul' in log and 'bekleme bitti' not in log, f'{code} {log[-600:]}')
    # the picture's own node still opens its chain: it runs, and is asked about like any other
    f, ini = work / 'zincir-6', work / 'yasayan-resim.ini'
    f.mkdir()
    opening = Node(lambda h, path, body: {'hata': 'opening'})
    (f / 'rules.json').write_text(json.dumps({'network': NET}))
    (f / 'join.json').write_text(json.dumps({'node': {'port': str(opening.port)}}))
    ours(f)
    ini.write_text(f'[ag]\nbaslattigim={f}\n', encoding='utf-16')
    code, log = picture(opening.port, '--takas-tam', 1, '--takas-dene', 'bekle:9000;kapat;bekle:700;kapan:472;kapan:473;bekle:500;kapan:0')
    check('closed while its own node still opens: asked, and it cannot be told to stop yet', code == 0 and 'takas-dene: kapan:473' in log and 'takas-dene: kapan 472 donuk' in log and 'takas-dene: tamam' in log, f'{code} {log[-600:]}')
    # a locked swap: another network is asked about, and after the yes it is another network and not the end
    digest = about_folder(f)['rulesHash']
    stays = Node(lambda h, path, body: {'/rules': {'network': NET}, '/status': status(rulesHash=digest)}.get(path, {}))
    (f / 'join.json').write_text(json.dumps({'node': {'port': str(stays.port)}}))
    ours(f)
    (work / 'nodes.json').unlink(missing_ok=True)
    # after the yes the own node does not stop, so the network stays: the desk with its swap must not have been closed for that
    code, log = picture(stays.port, '--takas-tam', 1, '--takas-dene', f'bekle:9000;besle:{desk};agdegis;dugme:{fields("TK_MASA")};masadurur')
    check('the network does not change after all: the desk with its swap is still there', code == 0 and ('ag secimi: dugum durmadi' in log or 'did not stop' in log) and 'takas-dene: tamam' in log, f'{code} {log[-900:]}')
    # it stops, but the node of the other network does not come up: the own one runs again, and stays the one of this picture
    new, program, runs = work / 'zincir-8', work / 'nodes.cmd', work / 'runs.txt'
    new.mkdir()
    (new / 'rules.json').write_text(json.dumps({'network': 'other-test-1'}))
    (new / 'join.json').write_text(json.dumps({'node': {'port': '9'}}))
    for old, up in (('comes back', 1), ('does not', 0)):
        ours(f)
        (new / 'dugum.txt').unlink(missing_ok=True)  # a log makes it look like a node's own folder
        ini.write_text(f'[ag]\nbaslattigim={f}\n', encoding='utf-16')
        runs.unlink(missing_ok=True)
        lives = f'if "%~3"=="{f}" (ping -n 8 127.0.0.1 >nul)' if up else 'ver >nul'
        program.write_text(f'@if "%1"=="folder" ("{exe}" %*) else if "%1"=="folder-yes" ("{exe}" %*) else (>>"{runs}" echo %*\n{lives})\n')
        code, log = picture(stays.port, '--takas-tam', 1, '--takas-dene', f'bekle:6000;agkapali:{new};bekle:500', '--evet-dene', 1, '--cuzdan-programi', program)
        did = [x.split()[0] for x in runs.read_text().splitlines() if x.startswith(('stop', 'node'))] if runs.exists() else []
        check(f'the other node does not start, and the own one {old}: it was started again', code == 0 and did == ['stop', 'node', 'node'] and str(f) in runs.read_text().splitlines()[-1] and settings('ag', 'baslattigim') == str(f) and settings('ag', 'kapi') == str(stays.port)
              and any(f'{x}: {up}' in log for x in ('eski dugum yeniden acildi', 'was started again')), f'{code} {did} {settings("ag", "baslattigim")} {settings("ag", "kapi")} {log[-900:]}')
    ours(f)
    (new / 'dugum.txt').unlink(missing_ok=True)
    ini.write_text(f'[ag]\nbaslattigim={f}\n', encoding='utf-16')
    runs.unlink(missing_ok=True)
    # the question about its folder stands there, and a name is bought meanwhile in the room: asked before the node stops, whichever way that is answered
    terms = {'network': NET, 'minFee': 100000, 'feeHeight': 1, 'nameCommitHeight': 1, 'transferHeight': 1}
    sells = Node(lambda h, path, body: {'bos': True, 'fiyat': 100000000} if path.startswith('/name/') else {'/rules': terms, '/status': status(rulesHash=digest, kural=terms)}.get(path, {}))
    (f / 'join.json').write_text(json.dumps({'node': {'port': str(sells.port)}}))
    for press, does in ((473, []), (474, ['stop', 'node', 'node'])):
        ours(f)
        for x in ('dugum.txt', 'asked.json'):
            (new / x).unlink(missing_ok=True)
        (work / 'nodes.json').unlink(missing_ok=True)
        ini.write_text(f'[ag]\nbaslattigim={f}\n', encoding='utf-16')
        for x in (runs, work / 'jobs.txt'):
            x.unlink(missing_ok=True)
        buys = wallet_that_says('ERROR: x', wait=60)
        program.write_text(f'@if "%1"=="folder" ("{exe}" %*) else if "%1"=="folder-yes" ("{exe}" %*) else if "%1"=="stop" (>>"{runs}" echo %*) else if "%1"=="node" (>>"{runs}" echo %*) else ("{buys}")\n')
        code, log = picture(sells.port, '--takas-tam', 1, '--takas-dene', f'bekle:6000;agsoruda:{new};bekle:700;kapan:{press};bekle:700', '--parola-dene', 'attack-pass-1', '--kasa-yolu', work / 'k.json', '--onay-dene', 'dogru', '--cuzdan-programi', program, seconds=90)
        did = [x.split()[0] for x in runs.read_text().splitlines() if x.startswith(('stop', 'node'))] if runs.exists() else []
        jobs = (work / 'jobs.txt').read_text().split() if (work / 'jobs.txt').exists() else []
        check(f'a name is bought while the question about the folder stands there: asked before the node stops ({press})', code == 0 and 'isim suruyor 1, kapanis sorusu 1' in log and jobs.count('name-register') == 1 and did == does, f'{code} {jobs} {did} {log[-900:]}')
    shutil.rmtree(new, ignore_errors=True)
    ini.unlink()
    shutil.rmtree(f, ignore_errors=True)
    code, log = go(f'besle:{desk};agdegis;dugme:{fields("TK_MASA")};cikti')
    check('another network with a locked swap: asked, and after a yes it goes there', code == 0 and ('ag secimi: kapi 1' in log or 'port 1' in log), f'{code} {log[-600:]}')
    time.sleep(1)
    for q in all_pictures():
        subprocess.run(['taskkill', '/F', '/PID', str(q)], capture_output=True)
    ini.unlink(missing_ok=True)


def a_name_that_moves():
    """whose name it is, the node says: the address is on the screen before the password, and what goes out goes there"""
    make_wallet()
    here, there = (wallet('address', str(n)).stdout.decode().strip() for n in (0, 1))
    node = Node(lambda h, path, body: {'/rules': {'network': NET}, '/status': status(rulesHash='aa')}.get(path, {}))
    program = wallet_that_says('x')
    # the first time it is looked up it is one address, from then on another
    py = work / 'wallet.py'
    text = py.read_text()
    assert repr(here) in text
    seen = work / 'seen.txt'
    text = text.replace(f'    print({here!r})', f"    import os; first = job[0] == 'address' or not os.path.exists({str(seen)!r}); job[0] == 'resolve' and open({str(seen)!r}, 'a').close()\n    print({here!r} if first else {there!r})")
    py.write_text(text)
    for command, colour, fields in [('msg-send', 1, ('ayse', 'hello')), ('mail-send', 2, ('ayse', 'a subject', 'hello'))]:
        for presses in (1, 2):
            for f in (seen, work / 'whole.txt'):
                f.unlink(missing_ok=True)
            more = [x for i, f in enumerate(fields) for x in (f'--alan{i + 1}', f)]
            code, log = picture(node.port, '--ozellik-dene', work / 'w.png', '--renk', colour, '--bekle', 1500, '--ana-bas', presses, '--parola-dene', 'attack-pass-1', '--sonuc', work / 'r.txt',
                                '--kasa-yolu', work / 'k.json', '--cuzdan-programi', program, *more)
            sent = [json.loads(x) for x in (work / 'whole.txt').read_text().splitlines()] if (work / 'whole.txt').exists() else []
            sent = [x for x in sent if x[0] == command]
            check(f'{command} to a name, pressed {presses} times', here in log and (not sent if presses == 1 else [x[1] for x in sent] == [here]), f'{code} {sent} {log[-500:]}')
    # what was sent leaves the form and nothing else does; when it has not gone the text stays
    for command, colour, line, fields in [('msg-send', 1, SENT, (here, 'hello')), ('mail-send', 2, 'mail delivered -> x', (here, 'a subject', 'hello'))]:
        for sent in (True, False):
            program = wallet_that_says(line if sent else 'ERROR: x')
            if sent:
                py.write_text(py.read_text().replace('    sys.exit(1)\n', "    sys.exit(0 if job[0] == 'mail-send' or job[0] == 'msg-send' else 1)\n"))
            more = [x for i, f in enumerate(fields) for x in (f'--alan{i + 1}', f)]
            code, log = picture(node.port, '--ozellik-dene', work / 'w.png', '--renk', colour, '--bekle', 1500, '--ana-bas', 1, '--parola-dene', 'attack-pass-1', '--sonuc', work / 'r.txt',
                                '--kasa-yolu', work / 'k.json', '--cuzdan-programi', program, *more)
            left = [len(fields[0]), *([0] * (len(fields) - 1) if sent else map(len, fields[1:])), 0][:3]
            said = (work / 'r.txt').read_text(encoding='utf-8')
            check(f"{command} {'has gone: its text leaves the form, and the time is said' if sent else 'has not gone: its text stays'}",
                  code == 0 and f'oda alanlari: {left[0]}, {left[1]}, {left[2]} harf' in log and (said[2:3] == ':' and said[:2].isdigit()) == sent, f'{code} {left} {said} {log[-500:]}')
    # the wallet program crashes behind a button: the log names the job and the code, and nothing that was typed
    crash = work / 'crash.cmd'
    crash.write_text('@exit -1073741819\n')
    code, log = picture(node.port, '--ozellik-dene', work / 'w.png', '--renk', 1, '--bekle', 1500, '--ana-bas', 1, '--parola-dene', 'attack-pass-1', '--sonuc', work / 'r.txt',
                        '--kasa-yolu', work / 'k.json', '--cuzdan-programi', crash, '--alan1', here, '--alan2', 'hello')
    line = [x for x in log.splitlines() if '0xc0000005' in x and ': msg-send: ' in x]
    check('a crash of the wallet program is in the log, with its job', code == 0 and len(line) == 1 and 'attack-pass-1' not in log and 'hello' not in line[0] and here not in line[0], f'{code} {log[-500:]}')
    # the wallet needs a while: what stands in the form by then was not sent, neither another text in this room nor the same text in the next one
    program = wallet_that_says(SENT)
    py.write_text(py.read_text().replace('    sys.exit(1)\n', "    __import__('time').sleep(4 if job[0] == 'msg-send' else 0)\n    sys.exit(0 if job[0] == 'msg-send' else 1)\n"))
    for what, more, left in [('another text', ('--arada-yaz', 'the next one'), (62, 12, 0)), ('another room', ('--oda-degis', 1), (0, 5, 0))]:
        code, log = picture(node.port, '--ozellik-dene', work / 'w.png', '--renk', 1, '--bekle', 1500, '--ana-bas', 1, '--parola-dene', 'attack-pass-1', '--sonuc', work / 'r.txt',
                            '--kasa-yolu', work / 'k.json', '--cuzdan-programi', program, '--alan1', here, '--alan2', 'hello', *more)
        said = (work / 'r.txt').read_text(encoding='utf-8')
        check(f'a message has gone and {what} stands there by then: it stays', code == 0 and said[2:3] == ':' and said[:2].isdigit() and f'oda alanlari: {left[0]}, {left[1]}, {left[2]} harf' in log and (what == 'another room' or 'arada: is 1, eksik: ' + chr(10) in log), f'{code} {log[-700:]}')
    code, log = picture(node.port, '--takas-tam', 1, '--takas-dene', 'bekle:1000')
    check('the picture listens to whether its user leaves the computer', code == 0 and 'bekci: oturum dinleniyor' in log, f'{code} {log[-500:]}')
    code, log = picture(node.port, '--takas-tam', 1, '--dinlenmez', 1, '--dil', 'tr', '--takas-dene', 'bekle:5000')
    check('and asks again when Windows refuses at first, and says both', code == 0 and 0 <= log.find('kilitlenmesi dinlenemiyor') < log.find('kilitlenmesi artik dinleniyor'), f'{code} {log[-500:]}')


NOT_COUNTED = ('klas\u00f6rde yazan say\u0131lmaz', 'what the folder says does not count')


def ours(folder, own=True):
    """as if `jjnet setup` had made this folder, or nobody had ever been asked about it"""
    at = work / 'state' / 'JJ' / 'folders.json'
    at.parent.mkdir(parents=True, exist_ok=True)
    if not own:
        (pathlib.Path(folder) / 'dugum.txt').unlink(missing_ok=True)  # the log of an earlier trial
    at.write_text(json.dumps({'\\\\?\\' + os.path.realpath(folder): {'by': 'setup', 'at': str(folder), 'digest': about_folder(folder)['digest']}} if own else {}))


def about_folder(folder):
    return json.loads(subprocess.run([str(exe), 'folder', '--data', str(folder)], capture_output=True, creationflags=IDLE, timeout=120).stdout)


class Pipes:
    """pipes of this computer with these names, and which of them somebody has opened"""
    def __init__(self, *names):
        import ctypes
        self.k = ctypes.WinDLL('kernel32', use_last_error=True)
        self.error = ctypes.get_last_error
        self.k.CreateNamedPipeW.restype = self.k.CreateFileW.restype = ctypes.c_void_p
        self.k.ConnectNamedPipe.argtypes = [ctypes.c_void_p, ctypes.c_void_p]
        # 3: both ways · 1: does not wait
        self.pipes = {n: self.k.CreateNamedPipeW('\\\\.\\pipe\\' + n, 3, 1, 8, 512, 512, 0, None) for n in names}
        assert all(p not in (None, ctypes.c_void_p(-1).value) for p in self.pipes.values()), self.error()
        assert not self.by()
        open('\\\\localhost\\pipe\\' + names[-1], 'rb').close()  # it does notice
        assert self.by() == [names[-1]], self.by()
        self.k.DisconnectNamedPipe.argtypes = [ctypes.c_void_p]
        self.k.DisconnectNamedPipe(self.pipes[names[-1]])
        assert not self.by()

    def by(self):
        # 536: still waits for the first one
        return [n for n, p in self.pipes.items() if self.k.ConnectNamedPipe(p, None) or self.error() != 536]


def folders():
    """a folder made by somebody else, and a node that answers where the folder's own node should"""
    f = work / 'folder'
    f.mkdir()
    rules = {'network': NET, 'minFee': 100000, 'seeds': ['http://127.0.0.1:4', 'http://127.0.0.1:5']}
    (f / 'rules.json').write_text(json.dumps(rules))
    (f / 'kapi-anahtari.txt').write_text('abc123')
    out = work / 'folder.txt'

    def about(node_rules, port=True, **options):
        node = Node(lambda h, p, b: {'/status': status(rulesHash=node_rules), '/rules': rules}.get(p, []))
        (f / 'join.json').write_text(json.dumps({'node': {**({'port': str(node.port)} if port else {}), **options}}))
        (work / 'nodes.json').unlink(missing_ok=True)
        code, _ = picture(node.port, '--klasor-dene', f, '--sonuc', out)
        return code, out.read_text(encoding='utf-8') if out.exists() else ''

    p = subprocess.run([str(exe), 'folder', '--data', str(f)], capture_output=True, creationflags=IDLE, timeout=120)
    said = json.loads(p.stdout)
    for port in (True, False):
        code, t = about(said['rulesHash'], port)
        check(f'the node of the folder gets the key (port written: {port})', code == 0 and 'key 1' in t, f'{code} {t}')
        code, t = about('0' * 64, port)
        check(f'a node with the same name and other rules does not (port written: {port})', code == 0 and 'key 1' not in t and 'key 0' in t, f'{code} {t}')
    # all that decides where this node goes is said before the folder is added
    code, t = about(said['rulesHash'])
    port = json.loads((f / 'join.json').read_text())['node']['port']
    check('the rules, the port and the seeds of the folder', code == 0 and all(x in t for x in (said['rulesHash'], f': {port}\n', 'http://127.0.0.1:4, http://127.0.0.1:5')), f'{code} {t}')
    check('its own network is no other one', 'bilinen bir a\u011f\u0131n ad\u0131' not in t and 'name of a known network' not in t, t)
    code, t = about('0' * 64)
    check('a folder with the name of a network that is known here, and other rules', code == 0 and ('bilinen bir a\u011f\u0131n ad\u0131' in t or 'name of a known network' in t), f'{code} {t}')
    for record, tr, en in [({'fromGenesis': True}, 'g\u00fcvenilerek', 'on trust'), ({'checkpoint': {'height': 77, 'hash': 'ab' * 32}}, '77. blok, ' + 'ab' * 32, 'block 77, ' + 'ab' * 32)]:
        (f / 'join.json').write_text(json.dumps({**record, 'node': {}}))
        ours(f)
        (work / 'nodes.json').unlink(missing_ok=True)
        code, _ = picture(1, '--klasor-dene', f, '--sonuc', out)
        t = out.read_text(encoding='utf-8')
        check(f'where its chain begins, a folder of our own: {list(record)[0]}', code == 0 and (tr in t or en in t) and not any(x in t for x in NOT_COUNTED), f'{code} {t}')
        ours(f, own=False)
        (work / 'nodes.json').unlink(missing_ok=True)
        code, _ = picture(1, '--klasor-dene', f, '--sonuc', out)
        t = out.read_text(encoding='utf-8')
        check(f'where its chain begins, a folder of somebody else: {list(record)[0]}', code == 0 and any(x in t for x in NOT_COUNTED) and 'ab' * 32 not in t, f'{code} {t}')
    for options, mines in [({}, True), ({'mine': False}, True), ({'mine': 'false'}, True), ({'mine': '1'}, True), ({'mine': '0'}, False)]:
        code, t = about('0' * 64, **options)
        check(f'the folder says {options}: mining is shown as the node does it', code == 0 and (('Kazma: a\u00e7\u0131k' in t or 'Mining: on' in t) == mines), f'{code} {t}')
    many = [f'http://computer-{i}.example:7' for i in range(40)]
    for what, options in [('peers', {'peers': ','.join(['http://a.example:1'] * 30 + many + ['no address'])}), ('seeds', {})]:
        (f / 'rules.json').write_text(json.dumps(dict(rules, seeds=many + ['http://it was checked:1'] if what == 'seeds' else [])))
        code, t = about('0' * 64, **options)
        shown = t.count('.example:')
        rest = 40 + (what == 'peers') - shown
        check(f'a long list of {what}: each once, and how many are not shown', code == 0 and 5 < shown < 40 and any(f', {x}' in t for x in (f've {rest} tane daha (1 tanesi', f'and {rest} more (1 ')) and 'it was checked' not in t, f'{code} {t}')
    (f / 'rules.json').write_text(json.dumps(rules))
    # a chain in the folder: said before it is added, and no reason to start the folder's node without the checks of a first start
    far = pathlib.Path(tempfile.mkdtemp(prefix='jj-attacks-far-'))  # not below the picture's own folder: that is where it keeps the networks it set up itself
    shutil.copy(f / 'rules.json', far)
    (far / 'zincir.jsonl').write_text('{}\n' * 12)
    (far / 'join.json').write_text(json.dumps({'node': {'port': '9'}}))
    (work / 'nodes.json').unlink(missing_ok=True)
    started, program = work / 'started.txt', work / 'program.cmd'
    program.write_text(f'@if "%1"=="folder" ("{exe}" %*) else if "%1"=="folder-yes" ("{exe}" %*) else (>>"{started}" echo %*)\n')
    code, _ = picture(1, '--klasor-dene', far, '--sonuc', out, '--cuzdan-programi', program)
    t, s = out.read_text(encoding='utf-8'), started.read_text() if started.exists() else ''
    check('the chain that the folder brings is said', code == 0 and ('12 blok' in t or '12 blocks' in t), f'{code} {t}')
    check('and its node starts with the checks of a first start', s.startswith('node --data') and '--check-entry 1' in s, s)
    # whose folder it is does not depend on where it lies: only what the setup made starts as it was set up, anything else after a question, and then with the checks
    inside, link = work / 'zincir-9', work / 'zincir-8'
    shutil.copytree(far, inside)
    subprocess.run(['cmd', '/c', 'mklink', '/J', str(link), str(far)], capture_output=True, check=True)
    list_ = work / 'nodes.json'
    for what, d in [('in the JJ folder', inside), ('elsewhere', far)]:
        def start(answer):
            started.unlink(missing_ok=True)
            list_.write_text(json.dumps([str(far)] if d == far else []))
            code, log = picture(1, '--klasor-dene', d, '--evet-dene', answer, '--sonuc', out, '--cuzdan-programi', program)
            return code, started.read_text() if started.exists() else '', 'klasor soruldu' in log
        ours(d)
        code, s, asked = start(0)
        check(f'our own folder, {what}: its node starts as it was set up, without a question', code == 0 and s.startswith('node --data') and '--check-entry' not in s and not asked, f'{code} {s} {asked}')
        ours(d, own=False)
        code, s, asked = start(0)
        check(f'a foreign folder, {what}: a no, and nothing starts', code == 0 and not s and asked, f'{code} {s} {asked}')
        code, s, asked = start(2)
        check(f'a foreign folder, {what}: nothing starts it without the question', code == 0 and not s and not asked, f'{code} {s} {asked}')
        code, s, asked = start(1)
        check(f'a foreign folder, {what}: a yes, and it starts with the checks', code == 0 and s.startswith('node --data') and '--check-entry 1' in s and asked, f'{code} {s} {asked}')
        code, s, asked = start(0)
        check(f'a foreign folder, {what}: later without a question, still with the checks', code == 0 and '--check-entry 1' in s and not asked, f'{code} {s} {asked}')
    # a link is not followed before a yes: not in the menu, so there is nothing to choose. A folder in the JJ folder, one in the list of places, one on the way there, and one of the three files
    way, leads = work / 'way', work / 'zincir-7'
    subprocess.run(['cmd', '/c', 'mklink', '/J', str(way), str(far.parent)], capture_output=True, check=True)
    shutil.copytree(far, leads, ignore=shutil.ignore_patterns('rules.json', 'dugum.txt'))
    subprocess.run(['cmd', '/c', 'mklink', '/J', str(leads / 'rules.json'), str(far)], capture_output=True, check=True)
    for what, d, places in [('in the JJ folder', link, []), ('in the list of places', link, [str(link)]), ('on the way there', way / far.name, [str(way / far.name)]), ('one of its files', leads, [str(leads)])]:
        ours(far, own=False)
        started.unlink(missing_ok=True)
        list_.write_text(json.dumps(places))
        code, log = picture(1, '--klasor-dene', d, '--evet-dene', 1, '--sonuc', out, '--cuzdan-programi', program)
        t = out.read_text(encoding='utf-8')
        check(f'a link, {what}: not listed, not asked about, not started', code == 0 and str(d) not in t and 'klasor soruldu' not in log and 'klasor acilmaz' not in log and not started.exists(), f'{code} {t} {log[-300:]}')
        list_.write_text('[]')
        code, _ = picture(1, '--klasor-dene', d, '--sonuc', out)
        t = out.read_text(encoding='utf-8')
        check(f'nor can it be added, {what}', code == 0 and t.startswith('0 ') and list_.read_text() == '[]', f'{code} {t} {list_.read_text()}')
    way.rmdir()
    (leads / 'rules.json').rmdir()
    shutil.rmtree(leads)
    # a yes, and the word of the setup, are for what was in the folder then. Whatever changes in it afterwards by another hand: the question again
    make_wallet()
    address = wallet('address', '0').stdout.decode().strip()
    list_.write_text('[]')
    join = inside / 'join.json'
    before = join.read_text()

    def replaced():
        shutil.rmtree(inside)
        shutil.copytree(far, inside)
        (inside / 'join.json').write_text(json.dumps({'fromGenesis': True, 'node': {'port': '9'}}))

    changes = {
        'another folder in its place': replaced,
        'an archive unpacked over it': lambda: (inside / 'rules.json').write_text(json.dumps({**rules, 'seeds': ['http://127.0.0.1:6']})),
        'another address for the reward': lambda: join.write_text(json.dumps({'node': {'port': '9', 'reward': address}})),
        'a checkpoint': lambda: join.write_text(json.dumps({'checkpoint': {'height': 7, 'hash': 'ab' * 32}, 'node': {'port': '9'}})),
        'a key for the rewards': lambda: (inside / 'kimlik.json').write_text(
            json.dumps({'gizli': '302e020100300506032b657004220420' + '11' * 32})),
        'the decision about a halt': lambda: (inside / 'finality-halt.json').write_text(json.dumps({'reason': 'x', 'fork': 1, 'time': 1, 'resolved': 'cd' * 32})),
    }

    def go(answer, *more, prog=program):
        started.unlink(missing_ok=True)
        code, log = picture(9, *more, '--evet-dene', answer, '--cuzdan-programi', prog)
        return code, started.read_text() if started.exists() else '', log.count('klasor soruldu')

    chosen = ('--klasor-dene', inside, '--sonuc', out)
    for what, change in changes.items():
        for by in ('setup', 'asked'):
            shutil.rmtree(inside)
            shutil.copytree(far, inside)
            ours(inside, own=by == 'setup')
            code, s, asked = go(1, *chosen)
            check(f'{by}: started ({what} comes later)', code == 0 and ('--check-entry 1' in s) == (by == 'asked') and asked == (by == 'asked'), f'{code} {s} {asked}')
            change()
            code, s, asked = go(0, *chosen)
            check(f'{by}, then {what}: asked again, and a no starts nothing', code == 0 and not s and asked == 1, f'{code} {s} {asked}')
    # the folder changes while the question stands on the screen: the yes was for something else
    shutil.rmtree(inside)
    shutil.copytree(far, inside)
    ours(inside, own=False)
    other, quick = work / 'other.json', work / 'quick.cmd'
    other.write_text(json.dumps({'node': {'port': '9', 'reward': address}}))
    quick.write_text(f'@if "%1"=="folder" ("{exe}" %*) else if "%1"=="folder-yes" (copy /y "{other}" "{join}" >nul & "{exe}" %*) else (>>"{started}" echo %*)\n')
    code, s, asked = go(1, *chosen, prog=quick)
    check('a folder that changes behind the question: the yes does not count', code == 0 and not s and asked == 1 and about_folder(inside)['whose'] is None, f'{code} {s} {asked}')
    # a path is one argument and nothing more, wherever it was written
    join.write_text(before)
    ours(inside, own=False)
    noted = work / 'state' / 'JJ' / 'folders.json'
    # with `..` behind the quotation mark Windows finds the files of the folder, so the picture asks jjnet about it
    evil = [f'C:\\x" --asked 1 --data "C:\\..{str(far)[2:]}', f'C:\\x" --check-entry 0 --data "C:\\..{str(far)[2:]}', f'C:\\x" --asked 1 --data "{far}', f'{far}" --check-entry 0 --data "{far}', f'C:\\x" folder-yes "{far}', f'{far}\\', f'{far}\\..\\{far.name}', f'{far}\n']
    list_.write_text(json.dumps(evil))
    code, s, asked = go(2, *chosen)
    check('a quotation mark in the list of places: nobody is asked in the name of the user', code == 0 and not s and not asked and far.name not in noted.read_text() and about_folder(far)['whose'] is None, f'{code} {s} {noted.read_text()}')
    ini = work / 'yasayan-resim.ini'
    kept = ini.read_bytes() if ini.exists() else None
    launch = ('--takas-tam', 1, '--takas-dene', 'bekle:7000')  # the whole picture, outside the screen; the rows with a question or a start show that this is long enough for the others
    for path in evil:
        ini.write_text(f'[ag]\nbaslattigim={path.strip()}\n', encoding='utf-16')
        list_.write_text(json.dumps([path]))
        code, s, asked = go(1, *launch)
        check(f'the same in the settings: {path!r}', code == 0 and 'takas-dene: tamam' in (work / 'log.txt').read_text(encoding='utf-8', errors='replace') and not s and not asked and about_folder(far)['whose'] is None, f'{code} {s} {asked}')
    ours(inside, own=False)
    odd = work / "zincir 7 & --asked 1 %TEMP%"
    shutil.copytree(far, odd, ignore=shutil.ignore_patterns('dugum.txt'))
    (odd / 'rules.json').write_text(json.dumps({**rules, 'feeHeight': 1}))  # the node that starts here is the real one, and it takes no network without this key
    list_.write_text('[]')
    code, s, asked = go(1, '--klasor-dene', odd, '--sonuc', out, prog=exe)
    # the node writes its own key into the folder and then notes the folder with it; between the two the folder counts as changed. Only a look after the key says that the yes still counts
    end, still = time.time() + 30, None
    while still != 'asked' and time.time() < end:
        still = about_folder(odd)['whose'] if (odd / 'kimlik.json').exists() else None
        time.sleep(0.1)
    check('a folder with a strange name is asked about, and the yes is for it', code == 0 and asked == 1 and still == 'asked' and about_folder(inside)['whose'] is None, f'{code} {asked} {still} {noted.read_text()}')
    subprocess.run([str(exe), 'stop', '--data', str(odd), '--port', '9'], capture_output=True, creationflags=IDLE, timeout=120)
    shutil.rmtree(odd, ignore_errors=True)
    # the node that belongs to the picture lies in a folder from before there was a list: the picture asks when it opens, and does not only write it into the log
    ini.write_text(f'[ag]\nbaslattigim={inside}\n', encoding='utf-16')
    code, s, asked = go(0, *launch)
    check('a node from before the list, at the start of the picture: the question, and a no starts nothing', code == 0 and not s and asked == 1, f'{code} {s} {asked}')
    code, s, asked = go(1, *launch)
    check('a yes, and it starts with the checks', code == 0 and s.startswith('node --data') and '--check-entry 1' in s and asked == 1, f'{code} {s} {asked}')
    code, s, asked = go(0, *launch)
    check('and the next time without a question', code == 0 and s.startswith('node --data') and '--check-entry 1' in s and not asked, f'{code} {s} {asked}')
    ours(inside)
    code, s, asked = go(0, *launch)
    check('one that the setup made: without a question, as it was set up', code == 0 and s.startswith('node --data') and '--check-entry' not in s and not asked, f'{code} {s} {asked}')
    # a folder from somebody else brings rules, options and a chain. With a node's own files in it there is no question and no yes, only the sentence that names them
    ini.unlink()
    for name in ('hizmet.jsonl', 'anchors.json', 'known-peers.json', 'peer-ids.json', 'noise-key.json', 'saat.json', 'kimlik.json', 'verified-chain.json', 'oy-kaydi.jsonl', 'dosya'):
        shutil.rmtree(inside)
        shutil.copytree(far, inside)
        ours(inside, own=False)
        if name == 'dosya':
            (inside / name).mkdir()
        else:
            (inside / name).write_text(json.dumps({'gizli': '302e020100300506032b657004220420' + '11' * 32}) if name == 'kimlik.json' else '{}\n')
        started.unlink(missing_ok=True)
        code, log = picture(9, *chosen, '--evet-dene', 1, '--cuzdan-programi', program)
        end = [x for x in log.splitlines() if 'klasor acilmaz: ' in x]
        check(f'a foreign folder with {name}: not started and not asked about', code == 0 and not started.exists() and 'klasor soruldu' not in log and len(end) == 1 and f'"{name}"' in log.splitlines(), f'{code} {end} {log[-600:]}')
        p = subprocess.run([str(exe), 'folder-yes', str(inside), about_folder(inside)['digest']], capture_output=True, creationflags=IDLE, timeout=120)
        check(f'nor does jjnet take a yes to it ({name})', p.returncode == 1 and name.encode() in p.stderr and about_folder(inside)['whose'] is None, f'{p}')
    # a whole node that nobody noted, the one that the settings name or that the picture was opened with: refused with the names, whatever the answer would be, and the setup is offered
    shutil.rmtree(inside)
    shutil.copytree(far, inside)
    (inside / 'hizmet.jsonl').write_text('{}\n')
    for by, answer in (('settings', 0), ('settings', 1), ('double-click', 1)):
        ours(inside, own=False)
        ini.unlink(missing_ok=True)
        if by == 'settings':
            ini.write_text(f'[ag]\nbaslattigim={inside}\n', encoding='utf-16')
        started.unlink(missing_ok=True)
        code, log = picture(9, *launch, '--evet-dene', answer, '--cuzdan-programi', program, *(('--ilk-klasor', inside, '--ilk-kapi', 9) if by == 'double-click' else ()))
        s = started.read_text() if started.exists() else ''
        # from the settings the picture stays open, and the setup comes only if it is wanted
        check(f'a whole node that nobody noted, by {by}, answer {answer}: refused, and the setup', code == 0 and (by != 'settings' or bool(answer) or 'takas-dene: tamam' in log) and ('kurulum soruldu' in log) == (by == 'settings') and 'klasor soruldu' not in log and '"hizmet.jsonl"' in log.splitlines() and s.strip() == ('picture --setup' if answer else '') and about_folder(inside)['whose'] is None, f'{code} {s} {log[-900:]}')
    # the setup would close the picture: with a locked swap the desk asks first, as at any other closing
    ours(inside, own=False)
    ini.write_text(f'[ag]\nbaslattigim={inside}\n', encoding='utf-16')
    started.unlink(missing_ok=True)
    amount, desk = (lambda n, coin='JJ', places=8: {'units': n, 'places': places, 'coin': coin}), work / 'locked-setup.txt'
    desk.write_text(json.dumps({'type': 'state', 'questions': [], 'ended': [], 'offers': [], 'swaps': [
        {'id': 'ab' * 32, 'state': 'coins-locked', 'buysJJ': True, 'until': 9, 'onAgain': {'by': int(time.time() * 1000) + 9000000, 'elseLost': True}, 'jj': amount(500000000), 'other': amount(1000000, 'NIM-test', 5)}]}, separators=(',', ':')) + '\n')
    code, log = picture(9, '--takas-tam', 1, '--takas-dene', f'besle:{desk};uyari;bekle:1000;dugme:{fields("TK_MASA")};bekle:1500', '--mesgul', 8000, '--evet-dene', 1, '--cuzdan-programi', program)
    check('a yes to the setup with a locked swap: the desk asks first, and after the yes there it is still the setup that opens', code == 0 and 'kurulum soruldu' in log and 'takas-dene: tamam' in log and started.exists() and started.read_text().strip() == 'picture --setup', f'{code} {started.exists()} {log[-900:]}')
    # noted once, and changed since: it is asked about, with the sentence that it is a whole node; a yes starts it with the checks
    ours(inside)
    join.write_text(json.dumps({'node': {'port': '9', 'reward': address}}))
    whole = ('b\u00fct\u00fcn bir d\u00fc\u011f\u00fcm var', 'holds a whole node')
    ini.write_text(f'[ag]\nbaslattigim={inside}\n', encoding='utf-16')
    for answer in (0, 1):
        started.unlink(missing_ok=True)
        code, log = picture(9, *launch, '--evet-dene', answer, '--cuzdan-programi', program)
        s = started.read_text() if started.exists() else ''
        check(f'a whole node in the list that has changed, answer {answer}', code == 0 and log.count('klasor soruldu') == 1 and any(x in log for x in whole) and '"hizmet.jsonl"' in log.splitlines() and (s.startswith('node --data') and '--check-entry 1' in s if answer else not s), f'{code} {s} {log[-900:]}')
    (inside / 'hizmet.jsonl').unlink()
    # opened by double-click with a folder that nobody was asked about: nothing of it is written down before the yes, and after a no comes the setup
    for answer in (0, 1):
        ours(inside, own=False)
        ini.unlink(missing_ok=True)
        code, s, asked = go(answer, *launch, '--ilk-klasor', inside, '--ilk-kapi', 9)
        t = ini.read_bytes().decode('utf-16', 'ignore') + ini.read_bytes().decode('latin-1') if ini.exists() else ''
        check(f'opened with a foreign folder, answer {answer}', code == 0 and asked == 1 and (inside.name in t) == bool(answer) and ('kapi=9' in t) == bool(answer) and (s.startswith('node --data') if answer else s.strip() == 'picture --setup'), f'{code} {s} {asked} {t}')
    # the question waits until no job is waited for: it would run inside that job, and a yes would answer for a window that is not finished
    ours(inside, own=False)
    ini.write_text(f'[ag]\nbaslattigim={inside}\n', encoding='utf-16')
    code, log = picture(9, *launch[:-1], 'bekle:12000', '--mesgul', 4000, '--evet-dene', 0, '--cuzdan-programi', program)
    check('the question at the start comes after the job that is waited for', code == 0 and 'bekleme bitti' in log and log.count('klasor soruldu') == 1 and log.index('bekleme bitti') < log.index('klasor soruldu'), log[-600:])
    # paths that lead off this computer: to look at one is a connection already. A pipe of this computer notices who knocks, by each of its names
    ini.unlink(missing_ok=True)
    knocked = Pipes('rules.json', 'join.json', 'jj-attack')
    list_.write_text(json.dumps([p + q for p in ('\\\\localhost\\pipe', '\\\\?\\UNC\\localhost\\pipe', '\\\\.\\pipe', '\\\\?\\pipe', '//localhost/pipe', '\\\\?\\GLOBALROOT\\Device\\NamedPipe') for q in ('', '\\jj-attack')]))
    code, s, asked = go(1, *launch)
    check('places on another computer and devices in the list: nobody looks there', code == 0 and 'takas-dene: tamam' in (work / 'log.txt').read_text(encoding='utf-8', errors='replace') and not knocked.by() and not s and not asked, f'{code} {s} {asked} {knocked.by()}')
    ini.unlink(missing_ok=True)
    if kept is not None:
        ini.write_bytes(kept)
    list_.unlink()
    link.rmdir()
    ours(far, own=False)
    shutil.rmtree(far, ignore_errors=True)


def the_place_changes():
    """another network is chosen between the moment a form is on the screen and the press: nothing may go there that was typed for the first one"""
    make_wallet()
    other, turn = 'other-test-1', work / 'turn'
    how = {'first': NET}
    node = Node(lambda h, path, body: {'/rules': {'network': name()}, '/status': status(rulesHash='aa', kural={'network': name()})}.get(path, {}))

    def name():
        return other if turn.exists() else how['first']

    keys = work / 'cuzdanlar'
    keys.mkdir(exist_ok=True)
    for n in (NET, other):
        if not (keys / f'{n}.json').exists():
            assert wallet('create', sec={'keystore': str(keys / f'{n}.json'), 'network': n}).returncode == 0
    if not (work / 'cuzdan.json').exists():
        assert wallet('create', sec={'keystore': str(work / 'cuzdan.json')}).returncode == 0
    address = wallet('address', '0').stdout.decode().strip()
    amount = lambda n, coin='JJ', places=8: {'units': n, 'places': places, 'coin': coin}
    offer = {'id': 'ab' * 32, 'maker': address, 'slot': 0, 'sellsJJ': True, 'until': int(time.time() * 1000) + 86400000, 'jj': amount(500000000), 'least': amount(100000000), 'other': amount(1000000, 'NIM-test', 5)}
    asked = work / 'asked.txt'
    py, program = work / 'desk.py', work / 'desk.cmd'
    py.write_text(with_room(f"""import json, sys, time
r = json.loads(sys.stdin.buffer.readline())
job, sec = r['kalan'], r['sec']
if job[0] == 'address':
    time.sleep(9 if __import__('os').path.exists({str(work / 'slow-address')!r}) else 0)
if job[0] in ('resolve', 'msg-send'):
    time.sleep(5 if __import__('os').path.exists({str(work / 'slow-room')!r}) else 0)
if job[0] in ('address', 'resolve'):
    print({address!r})
elif job[0] == 'offers':
    time.sleep(9 if __import__('os').path.exists({str(work / 'slow')!r}) else 0)
    print(json.dumps({{'type': 'offers', 'offers': [{offer!r}] if sec.get('expect-network') != {other!r} and not __import__('os').path.exists({str(work / 'gone')!r}) else []}}, separators=(',', ':')))
elif job[0] in ('swaps', 'names'):
    sys.exit(1)
else:
    open({str(asked)!r}, 'a').write(json.dumps([job[0], sec.get('expect-network'), sec['keystore'].replace(chr(92), '/').split('/')[-1]]) + chr(10))
    sys.exit(1)
""", address))
    program.write_text(f'@"{sys.executable}" "{py}"\n')

    def fresh(first=NET):
        how['first'] = first
        for f in (turn, asked, work / 'slow', work / 'slow-address', work / 'slow-room', work / 'gone'):
            f.unlink(missing_ok=True)

    def went():
        return [json.loads(x) for x in asked.read_text().splitlines()] if asked.exists() else []

    ILANVER, ANA, SATIR = 603, 604, 640
    forms = {
        'offer-post': (2, f'dugme:{ILANVER};yaz:0:5;yaz:1:10;yaz:2:attack-pass-1'),
        'offer-cancel': (2, f'dugme:{SATIR};yaz:2:attack-pass-1'),
        'swap-room': (0, 'yaz:0:attack-pass-1'),
    }
    press = f'dugme:{ANA};bekle:1500;soz'
    for job, (field, typed) in forms.items():
        fresh()
        code, log = picture(node.port, '--cuzdan-programi', program, '--takas-dene', f'ilan;{typed};yazili:{field};{press}')
        check(f'{job}: without a change it goes out, for the network on the screen', code == 0 and went() == [[job, NET, f'{NET}.json']] and (job == 'swap-room' or len([x for x in log.splitlines() if f' {job} ' in x and any(y in x for y in ('cikis kodu 1,', 'exit code 1,'))]) == 1), f'{code} {went()} {log[-600:]}')  # and a wallet that ends without a word stands in the log
        if job != 'swap-room':
            fresh()
            code, log = picture(node.port, '--cuzdan-programi', program, '--takas-dene', f"ilan;{typed};program:{work / 'gone.exe'};{press}")
            check(f'{job}: the wallet program cannot be started, and the log says so', code == 0 and went() == [] and len([x for x in log.splitlines() if f' {job}: ' in x and any(y in x for y in ('baslatilamadi', 'could not be started'))]) == 1, f'{code} {went()} {log[-600:]}')
        for timer in (False, True):
            fresh()
            # resim writes the file that makes the node name the other network
            code, log = picture(node.port, '--cuzdan-programi', program, '--takas-dene', f'ilan;{typed};yazili:{field};resim:{turn};bekle:6000;{"zaman;bekle:1500;soz;" if timer else ""}yazili:{field};{press};yazili:0')
            lines = [x for x in log.splitlines() if 'alan ' in x]
            check(f"{job}: another network before the press{', and the timer first' if timer else ''}: nothing goes out, and the screen says why", went() == [] and f'yer: {other}' in log and f'alan {field}: 13 harf' in log
                  and (code == 0 and ('Bu s\u0131rada a\u011f ya da hesap de\u011fi\u015fti' in log or 'the network or the account changed' in log))
                  and ': 13 harf' not in lines[-1], f'{code} {went()} {log[-900:]}')
    # the offers of the first network are not shown under the name of the second, also if their list arrives late
    fresh()
    (work / 'slow').touch()
    code, log = picture(node.port, '--cuzdan-programi', program, '--takas-dene', f'resim:{turn};bekle:6000;soz;zaman;soz;bekle:6000;soz')
    check('offers read for the first network do not appear under the second', code == 0 and [x.split('yer: ')[1].split('; soz')[0] for x in log.splitlines() if 'yer: ' in x] == [f'{NET}; ilan: 0', f'{other}; ilan: 0', f'{other}; ilan: 0'], f'{code} {log[-900:]}')
    # the same while the wallet looks up which offers are ours
    fresh()
    (work / 'slow-address').touch()
    code, log = picture(node.port, '--cuzdan-programi', program, '--takas-dene', f'resim:{turn};bekle:6000;soz;zaman;soz;bekle:6000;soz')
    check('nor while the address of the first network is looked up', code == 0 and [x.split('yer: ')[1].split('; soz')[0] for x in log.splitlines() if 'yer: ' in x] == [f'{NET}; ilan: 0', f'{other}; ilan: 0', f'{other}; ilan: 0'], f'{code} {log[-900:]}')
    # a row stays on the screen while a password is typed; what it shows may be gone from the list
    fresh()
    gone = work / 'gone'
    code, log = picture(node.port, '--cuzdan-programi', program, '--takas-dene', f'ilan;yaz:0:abc;resim:{gone};zaman;bekle:3000;soz;dugme:{SATIR};soz')
    check('a row whose offer is gone opens nothing', code == 0 and went() == [] and ('Liste bu arada de\u011fi\u015fti' in log or 'The list has changed meanwhile' in log), f'{code} {log[-900:]}')
    # the node says nothing for a while. One late answer changes nothing; when it is really away nothing is done, and what was typed is still there when it is back
    silent = work / 'silent'

    def mute(h, path, body):
        if silent.exists() and time.time() - silent.stat().st_mtime < how['silent']:
            time.sleep(5)  # the picture waits 4 s for an answer
            return None
        return {'/rules': {'network': NET}, '/status': status(rulesHash='aa')}.get(path, {})

    muted, away = Node(mute), ('cevap vermiyor', 'does not answer')
    for job, (field, typed) in forms.items():
        for what, seconds, steps, right in [('one late answer', 9, f'bekle:6500;zaman;{press}', [[job, NET, f'{NET}.json']]),
                                            ('no answer for longer, and the node is back', 17, f'bekle:14500;zaman;dugme:{ANA};soz;yazili:{field};bekle:10000;zaman;{press}', [[job, NET, f'{NET}.json']])]:
            fresh()
            silent.unlink(missing_ok=True)
            how['silent'] = seconds
            code, log = picture(muted.port, '--cuzdan-programi', program, '--takas-dene', f'ilan;{typed};resim:{silent};{steps}', seconds=90)
            check(f'{job}: {what}', code == 0 and went() == right and (seconds == 9 or (f'alan {field}: 13 harf' in log and any(x in log for x in away))), f'{code} {went()} {log[-900:]}')
    silent.unlink(missing_ok=True)
    # a network without a name: no offer
    fresh('')
    code, log = picture(node.port, '--cuzdan-programi', program, '--takas-dene', f'bekle:3000;soz;dugme:{ILANVER};yaz:0:5;yaz:1:10;yaz:2:attack-pass-1;{press}')
    check('no offer is posted on a network without a name', went() == [] and code == 2, f'{code} {went()} {log[-600:]}')

    # the rooms: the sentence below the password, and the press
    rooms = {'msg-send': (1, 0, (address, 'hello')), 'mail-send': (2, 0, (address, 'a subject', 'hello')), 'site-publish': (3, 1, ('', 'a title', 'a text'))}
    for job, (colour, tab, fields) in rooms.items():
        for what, presses, more, right in [('without a change', 1, (), [[job, NET, f'{NET}.json']]), ('another network after the password is typed', 1, ('--don-dene', turn), []),
                                           ('and typed again below the new one', 2, ('--don-dene', turn), [[job, other, f'{other}.json']])]:
            fresh()
            texts = [x for i, f in enumerate(fields) if f for x in (f'--alan{i + 1}', f)]
            code, log = picture(node.port, '--ozellik-dene', work / 'w.png', '--renk', colour, '--sekme', tab, '--bekle', 1500, '--ara', 300, '--ana-bas', presses, '--parola-dene', 'attack-pass-1', '--sonuc', work / 'r.txt',
                                '--cuzdan-programi', program, *texts, *more, seconds=120)
            below = [x for x in log.splitlines() if 'parolanin altinda:' in x]
            check(f'{job}: {what}', code == 0 and went() == right and len(below) == presses and NET in below[0] and (presses == 1 or other in below[1]) and (not more or f'{NET} -> {other}' in log), f'{code} {went()} {below} {log[-700:]}')
    # the node says nothing for longer: the password that was typed stays, and nothing goes out
    fresh()
    how['silent'] = 60
    code, log = picture(muted.port, '--ozellik-dene', work / 'w.png', '--renk', 1, '--sekme', 0, '--bekle', 1500, '--ara', 300, '--ana-bas', 1, '--parola-dene', 'attack-pass-1', '--sonuc', work / 'r.txt', '--cuzdan-programi', program,
                        '--alan1', address, '--alan2', 'hello', '--don-dene', silent, seconds=120)
    said = [x for x in log.splitlines() if 'oda durumu:' in x]
    check('msg-send: no answer for longer after the password is typed', code == 0 and went() == [] and 'oda parolasi: 13 harf' in log and len(said) == 1 and any(x in said[0] for x in away), f'{code} {went()} {log[-900:]}')
    silent.unlink(missing_ok=True)
    # the node answers, but no longer says its rules: it is not silent, the network is another one
    fresh()
    quiet = work / 'no-rules'
    quiet.unlink(missing_ok=True)
    bare = Node(lambda h, path, body: {'/rules': {'network': NET}, '/status': {k: v for k, v in status(rulesHash='aa').items() if k != 'kural' or not quiet.exists()}}.get(path, {}))
    code, log = picture(bare.port, '--ozellik-dene', work / 'w.png', '--renk', 1, '--sekme', 0, '--bekle', 1500, '--ara', 300, '--ana-bas', 1, '--parola-dene', 'attack-pass-1', '--sonuc', work / 'r.txt', '--cuzdan-programi', program,
                        '--alan1', address, '--alan2', 'hello', '--don-dene', quiet, seconds=120)
    said = [x for x in log.splitlines() if 'oda durumu:' in x]
    check('msg-send: the node no longer says which network it is', code == 0 and went() == [] and len(said) == 1 and not any(x in said[0] for x in away) and any(x in said[0] for x in ('de\u011fi\u015fti', 'changed')), f'{code} {went()} {log[-900:]}')
    # another room is opened while the wallet still works for the first one: what was asked for there does not appear here, the password typed here stays, and the result is said
    for what, to, sent, sentence in [('the address of a recipient is looked up', 'somebody.jj', [], False), ('a message goes out', address, [['msg-send', NET, f'{NET}.json']], True)]:
        fresh()
        (work / 'slow-room').touch()
        code, log = picture(node.port, '--ozellik-dene', work / 'w.png', '--renk', 1, '--sekme', 0, '--bekle', 1500, '--ara', 4000, '--ana-bas', 1, '--parola-dene', 'attack-pass-1', '--sonuc', work / 'r.txt', '--cuzdan-programi', program,
                            '--alan1', to, '--alan2', 'hello', '--oda-degis', 3, seconds=120)
        end = [x for x in log.splitlines() if 'oda 3: parola ' in x]
        check(f'another room while {what}', code == 0 and went() == sent and len(end) == 1 and 'parola 3 harf' in end[0] and (not end[0].endswith('soz: ')) == sentence and address not in end[0], f'{code} {went()} {end} {log[-900:]}')


def strangers():
    """the picture speaks with its own node only, whoever the node names"""
    stranger = Node(lambda h, p, b: {'yukseklik': 9, 'tepe': 'bb'})
    at = f'http://127.0.0.1:{stranger.port}'

    def names_others(h, path, body):
        return {'/status': status(esler=[at]), '/peers': [at, {'url': at}], '/live': {'answering': 1, 'peers': [at]}, '/rules': {'network': NET}}.get(path, [])

    node = Node(names_others)
    code, _ = picture(node.port, '--izle', 12)
    check('a computer that the node names is not asked', code == 0 and any(p == '/status' for p, _ in node.asked) and not stranger.asked, f'{code} {stranger.asked[:3]}')

    def points_elsewhere(h, path, body):
        h.send_response(302)
        h.send_header('location', at + path)
        h.send_header('content-length', '0')
        h.end_headers()

    node = Node(points_elsewhere)
    code, _ = picture(node.port, '--izle', 6)
    check('an answer that points elsewhere is not followed', code == 0 and node.asked and not stranger.asked, f'{code} {stranger.asked[:3]}')
    check('no key goes to a node without a folder', not any('anahtar' in b for _, b in node.asked + stranger.asked))


def shows_its_icon_window(pid):
    from ctypes import wintypes as w
    user, out = ctypes.windll.user32, []

    def one(h, _):
        who, name = w.DWORD(), ctypes.create_unicode_buffer(80)
        user.GetWindowThreadProcessId(w.HWND(h), ctypes.byref(who))
        user.GetClassNameW(w.HWND(h), name, 80)
        if who.value == pid and name.value == 'JJTepsi':
            out.append(h)
        return True

    user.EnumWindows(ctypes.WINFUNCTYPE(w.BOOL, w.HWND, w.LPARAM)(one), 0)
    return bool(out)


def side_by_side():
    """a picture that is open already sends the second one away, but only the second one of the same folder: a trial beside this one does not end it"""
    folders = [work / 'side-a', work / 'side-b']
    long = []
    try:
        for f in folders:
            f.mkdir()
            long.append(subprocess.Popen([str(exe), 'picture', '--ag', '9', '--ag-klasor', str(f), '--takas-tam', '1', '--takas-dene', 'bekle:120000', '--gunluk', str(f / 'log.txt')], creationflags=IDLE))
            end = time.time() + 60
            while not (f / 'log.txt').exists() and time.time() < end:
                time.sleep(0.2)
        check('pictures of two folders are open side by side', all((f / 'log.txt').exists() for f in folders) and all(p.poll() is None for p in long))
        # the same folder, written in another way: this one goes, and the picture of that folder shows the window of its icon. Once for each folder:
        # whichever window Windows lists first, it is the wrong one for one of them
        for i, name in enumerate(('first', 'second')):
            code, log = picture(9, '--ag-klasor', str(folders[i]).upper() + '\\', '--takas-tam', 1, '--takas-dene', 'bekle:300', goes=True)
            end = time.time() + 40  # a picture that is still drawing its room looks at messages after that
            while not shows_its_icon_window(long[i].pid) and time.time() < end:
                time.sleep(0.3)
            shown = [shows_its_icon_window(p.pid) for p in long]
            good = shown[i] and (i == 1 or not shown[1])
            check(f'another one of the {name} folder goes, and the picture of that folder shows itself', code == 0 and not log and all(p.poll() is None for p in long) and good, f'{code} {shown} {log[-300:]}')
    finally:
        for p in long:
            p.kill()
            p.wait()


def bad_answers():
    def comes_back(first):
        seen = []

        def answers(h, path, body):
            if path == '/status':
                seen.append(1)
                if len(seen) == 1:
                    return first(h)
                return status()
            return {'network': NET} if path == '/rules' else []

        return Node(answers)

    def drip(h):
        h.send_response(200)
        h.end_headers()
        while True:
            h.wfile.write(b' ')
            time.sleep(0.3)

    def endless(h):
        h.send_response(200)
        h.end_headers()
        while True:
            h.wfile.write(b' ' * 65536)

    for what, first in [('one byte at a time, without an end', drip), ('an answer without an end', endless)]:
        code, log = picture(comes_back(first).port, '--izle', 14)
        check(what + ': the next answer is read', code == 0 and 'cevap veriyor' in log, f'{code} {log[-300:]}')

    deep = b'[' * 200000
    rubbish = [
        b'', b'{', b'null', b'[]', b'"x"', deep, b'{"yukseklik":' + deep, b'\xff\xfe', b'{"yukseklik":1,"yukseklik":2}',
        json.dumps(status(yukseklik=10**30, bekleyen=-5, zarf=10**20, arz=-(10**25), sonZaman='x', agSaati=[], notes=[[], 1, {'text': 5}], kural=5, bakiye='x', finalityV2=[])).encode(),
        json.dumps(status(ad='\u202e' * 5000, version='%s%n' * 500, odul='a' * 100000, odulAdres='%s', kural={'network': '../../x' * 1000}, finalityV2={'halted': 'x' * 100000}, miner={'threads': -9})).encode(),
    ]
    turn = [0]

    def answers(h, path, body):
        turn[0] += 1
        return rubbish[turn[0] % len(rubbish)]

    code, log = picture(Node(answers).port, '--izle', 25, seconds=90)
    check('rubbish of every kind', code == 0 and turn[0] > len(rubbish), f'{code} {turn[0]} {log[-300:]}')


def news():
    """a message or a mail that comes while the picture runs is said; what was there at the start, or for another wallet, is not"""
    left = 86400 - time.time() % 86400
    if left < 300:  # the days are counted from one date, and it must not change on the way
        time.sleep(left + 1)
    keys = work / 'box.json'  # a keystore is only read for its address here
    wallet_of = lambda letter: keys.write_text(json.dumps({'adresler': [letter * 88]}))
    wallet_of('A')
    asked, rounds = [0], [0]  # how often the first mailbox was asked for; how many counts are finished
    last = hashlib.sha256(('jj-mail|' + 'B' * 88).encode()).hexdigest()[:24]  # the last thing a count asks for

    today = int(time.time()) // 86400
    day_of = {hashlib.sha256(f"jj-mail-day|{'B' * 88}|{d}".encode()).hexdigest()[:24]: d for d in range(today - 40, today + 7)}
    jumped = []  # the date was moved back, and mails of days were asked for that nobody had looked at before
    ahead = []  # the date lay ahead: wallet D is seen for the first time then; how many counts were finished at that moment, and when the date was right again
    late = []  # a day later, wallet D is counted anew and in full, and the node has got an old mail meanwhile
    first = [True]
    # wallet C is known on this computer: whatever the node has counts as new, however old it is
    (work / f"jj-okunan-{hashlib.sha256((NET + '|' + 'C' * 88).encode()).hexdigest()[:8]}.txt").write_text('0 1 1\n')

    def read_again():
        time.sleep(14)
        wallet_of('A')

    def answers(h, path, body):
        n = rounds[0]
        if path.startswith('/mailbox-of/'):
            asked[0] += 1
            return {'hata': 'none'} if asked[0] < 3 else {'govde': json.dumps({'kutu': 'B' * 88})}  # this node gets the mailbox later
        if path.startswith('/envelope/'):
            return [{'gecici': f'message {i}'} for i in ([0], [0, 1], [0, 1], [5, 6, 7], [5, 6, 7, 8])[min(n, 4)]]
        if path.startswith('/mail/'):
            day = day_of.get(path[6:])
            if day is not None and first[0]:  # a count begins with the present day
                first[0] = False
                if day == today + 5 and not ahead:
                    ahead.append(n)
                    wallet_of('D')
                if day == today and len(ahead) == 1:
                    ahead.append(n)
                if day == today + 1 and len(ahead) == 2:
                    late.append(n)
            if day == today - 10 and late:
                return [{'gecici': 'from ten days ago'}]
            if day is not None and day < today - 31:
                jumped.append(n)
                return [{'gecici': 'from long ago'}]
            if path.endswith(last):
                first[0] = True
                rounds[0] += 1
                if n == 1:  # for a moment the keystore cannot be read, and a mail comes meanwhile
                    keys.write_text('')
                    threading.Thread(target=read_again).start()
                if n == 2:
                    wallet_of('C')
            return [{'gecici': f'mail {i}'} for i in ([0], [0], [0, 1], [7, 8], [7, 8])[min(n, 4)] + ([9] if len(ahead) == 2 and n > ahead[1] else [])]
        return {'/rules': {'network': NET}, '/status': status(zarf=rounds[0], kural={'network': NET})}.get(path, {})

    code, log = picture(Node(answers).port, '--takas-tam', 1, '--takas-dene', 'bekle:100000;gun:-5;bekle:25000;gun:5;bekle:32000;gun:0;bekle:32000;gun:1;bekle:22000', '--kasa-yolu', keys, seconds=300)
    said = [line.split('] haber: ')[-1].split(' haber: ')[-1].strip() for line in log.splitlines() if ' haber: ' in line and 'takas' not in line]
    check('news: a message, then a mail, then a message for another wallet; not what was there before', code == 0 and rounds[0] >= 5 and said[:3] == ['1', '2', '1'], f'{code} {asked} {rounds} {said} {log[-700:]}')
    check('and the keystore was read while it was empty', 'kutu: cuzdan okunamadi' in log, log[-700:])
    check('and what is found after the date has jumped is no news', len(set(jumped)) > 0 and rounds[0] > max(jumped) + 1 and log.count('kutu: tarih atladi') == 3 and said[3:] in ([], ['2']), f'{said} {jumped} {rounds} {log[-700:]}')
    check('nor is an old mail that the node gets later, on a computer that never saw this box', late and rounds[0] > late[0] and said[3:] in ([], ['2']), f'{said} {late} {rounds} {log[-700:]}')
    counted = [x.rsplit('artti ', 1)[-1].strip() for x in log.splitlines() if 'kutu: artti ' in x]
    check('and the old one is not even counted as new', counted == ['1', '2', '1', '2'], f'{counted} {log[-700:]}')
    check('but a new mail is, also when the date lay ahead at the first look', len(ahead) == 2 and ahead[1] >= ahead[0] + 2 and rounds[0] > ahead[1] + 1 and said[3:] == ['2'], f'{said} {ahead} {rounds} {log[-700:]}')


    # the program starts with a date that lies ahead, and the date is right again before the node has the mailbox
    keys.write_text(json.dumps({'adresler': ['E' * 88]}))
    began, rounds[0] = time.time(), 0

    def early(h, path, body):
        gone = time.time() - began
        if gone < 8:
            return {}
        if path.startswith('/mailbox-of/'):
            asked.append(gone)
            return {'govde': json.dumps({'kutu': 'B' * 88})} if gone > 34 else {'hata': 'none'}
        if path.startswith('/mail/'):
            n = rounds[0]
            rounds[0] += path.endswith(last)
            return [{'gecici': f'mail {i}'} for i in range(1 + (n > 0))]
        if path.startswith('/envelope/'):
            return []
        return {'/rules': {'network': NET}, '/status': status(zarf=rounds[0], kural={'network': NET})}.get(path, {})

    asked.clear()
    code, log = picture(Node(early).port, '--takas-tam', 1, '--takas-dene', 'gun:5;bekle:24000;gun:0;bekle:38000', '--kasa-yolu', keys, seconds=120)
    said = [line.split('] haber: ')[-1].split(' haber: ')[-1].strip() for line in log.splitlines() if ' haber: ' in line and 'takas' not in line]
    check('nor is one lost when the date was put right before the first count', code == 0 and asked and min(asked) < 20 and rounds[0] > 1 and said == ['2'], f'{code} {asked[:3]} {rounds} {said} {log[-700:]}')


def income():
    """JJ and a name that come in while the picture runs are read from the blocks, also after a long gap; not what was there before, not for another wallet, no name that is extended or that the node gives to another"""
    ours, other, second = 'A' * 88, 'C' * 88, 'D' * 88
    keys = work / 'income.json'
    keys.write_text(json.dumps({'adresler': [ours]}))
    pays = lambda sig, to=ours: {'tur': 'para', 'gon': other, 'al': to, 'miktar': 734512345678, 'imza': sig}
    names = [{'tur': 'isim', 'gon': ours, 'isim': n, 'imza': n} for n in ('defne', 'baska', 'eski')]
    now = int(time.time() * 1000)
    digest = lambda i: hashlib.sha256(str(i).encode()).hexdigest()
    block = lambda i, inside, at, parent=None: {'hash': digest(i), 'onceki': digest(i - 1 if parent is None else parent), 'yukseklik': 1 + (i if parent is None else parent + 1), 'zaman': at, 'txler': inside}
    chain = [block(0, [pays('long ago')], now - 9000000), block(1, [pays('old')], now - 60000), block(2, [pays('older end')], now - 30000)]
    # block 2 is replaced, and 450 blocks come at once
    chain.append(block(3, [pays('new'), pays('older end'), pays('for another', second)], now, 1))
    chain += [block(i, [], now) for i in range(4, 453)] + [block(453, names, now)]
    blocks = {'/block/' + b['hash']: b for b in chain}
    tips, asked, first = [0], [0], [0]

    def answers(h, path, body):
        if path == '/tip':
            tips[0] += 1
            return {'tepe': digest(2 if tips[0] < 4 else 453)}
        if path in blocks:
            return blocks[path]
        if path == '/names/' + ours:
            return ['eski'] if tips[0] < 4 else ['eski', 'defne']
        if path.startswith('/names/'):
            first[0] = first[0] or time.time()
            return []
        if path == '/name/defne':
            asked[0] += 1
            if asked[0] == 1:
                return b''  # it is busy just then
            threading.Timer(3, lambda: keys.write_text(json.dumps({'adresler': [second]}))).start()
        return {'/rules': {'network': NET}, '/status': status(kural={'network': NET}, agSaati=now), '/name/defne': {'sahip': ours}, '/name/baska': {'sahip': other}}.get(path, {})

    code, log = picture(Node(answers).port, '--takas-tam', 1, '--takas-dene', 'bekle:14000;' + 'oda:1;' * 4 + 'bekle:12000', '--kasa-yolu', keys, seconds=150)
    said = [line.split('zincir haberi: ')[1].strip() for line in log.splitlines() if 'zincir haberi: ' in line]
    check('income: once, only what is new and ours, after 450 blocks and an answer that did not come', code == 0 and asked[0] >= 2 and said == ['JJ 1, isim 1'], f'{code} {tips} {asked} {said} {log[-1500:]}')
    check('and nothing for another wallet that is looked at later', first[0] > 0 and len(said) == 1, f'{first} {said}')
    check('no name and no amount stands in the log', not [w for w in ('defne', 'baska', '734512345678', '7.345,12', '7,345.12') if w in log], log[-900:])

    keys.write_text(json.dumps({'adresler': [ours]}))

    def watch(chain, tip, clock=now, names=None, seconds=30):
        """what is said while the end of this chain is tip(how many blocks were asked for, how often the end was asked for)"""
        blocks, asked, ends = {'/block/' + b['hash']: b for b in chain}, [0], [0]

        def answers(h, path, body):
            if path == '/tip':
                ends[0] += 1
                return {'tepe': tip(asked[0], ends[0])}
            if path in blocks:
                asked[0] += 1
                return blocks[path]
            if path.startswith('/names/'):
                return names(ends[0]) if names else []
            return {'/rules': {'network': NET}, '/status': status(kural={'network': NET}, agSaati=clock)}.get(path, {})

        code, log = picture(Node(answers).port, '--takas-tam', 1, '--takas-dene', f'bekle:{seconds}000', '--kasa-yolu', keys, seconds=seconds + 60)
        return [line.split('zincir haberi: ')[1].strip() for line in log.splitlines() if 'zincir haberi: ' in line], asked[0], f'{code} {asked} {ends} {log[-700:]}'

    three = [block(0, [], now - 90000), block(1, [], now - 60000), block(2, [pays('new')], now)]
    said, read, more = watch(three, lambda _, n: digest(1 if n < 4 else 2), clock=now + 3 * 3600000)
    check('income: the clock of this computer is three hours fast: said all the same', said == ['JJ 1, isim 0'], f'{said} {more}')
    said, read, more = watch(three, lambda _, n: digest(1 if n < 4 else 2), names=lambda n: b'')
    check('income: the names of this wallet are never given: JJ is said all the same', said == ['JJ 1, isim 0'], f'{said} {more}')
    # a wallet looks at a node that has yet to catch up: what it gets then is years old. The last blocks say their time, the old ones do not
    old = [block(0, [], now - 10 ** 11)] + [block(i, [pays(f'old {i}')], 0) for i in range(1, 30)] + [block(30, [], now - 5000)]
    for b in old[1:30]:
        del b['zaman']
    said, read, more = watch(old, lambda _, n: digest(0 if n < 4 else 30))
    check('income: old blocks that say no time are no news', said == [] and read > 1, f'{said} {more}')
    # while the blocks of a long gap are read, the chain changes its end: what we were paid is on the branch that was left
    gap = [block(0, [], now - 60000)] + [block(i, [pays('left')] if i == 440 else [], now) for i in range(1, 451)]
    gap += [block(451, [], now, 300)] + [block(i, [], now) for i in range(452, 602)]
    said, read, more = watch(gap, lambda n, ends: digest(0 if ends < 4 else 450 if n < 260 else 601))
    check('income: nothing from a branch that was left while it was read', said == [] and read > 800, f'{said} {more}')


def alive(pid):
    kernel32 = ctypes.windll.kernel32
    h = kernel32.OpenProcess(0x1000 | 0x100000, False, pid)
    if not h:
        return False
    try:
        return kernel32.WaitForSingleObject(h, 0) == 0x102
    finally:
        kernel32.CloseHandle(h)


def session():
    """messages that stay open: a stand-in for the wallet program, an opener that starts a second process and ends. The lines are those of PROTOCOL.md (A session)"""
    make_wallet()
    py, cmd, pids, heard = work / 'opener.py', work / 'opener.cmd', work / 'pids.txt', work / 'heard.txt'
    py.write_text(f"""import json, os, subprocess, sys, time
how = sys.argv[1]
note = lambda f, x: open(f, 'a').write(x + '\\n')
say = lambda x: print(json.dumps(x), flush=True)
if len(sys.argv) == 2:
    record = json.loads(sys.stdin.buffer.raw.read(65536))
    if record['kalan'] != ['msg-room']:  # the swap desk beside it
        sys.exit(1)
    note({str(heard)!r}, json.dumps([record['kalan'], record['parola'] == 'attack-pass-1', record['sec'].get('expect-network')]))
    if how == 'refuses':
        say({{'tamam': False, 'hata': 'parola'}})
    elif how != 'silent-end':
        note({str(pids)!r}, str(subprocess.Popen([sys.executable, __file__, how, 'room']).pid))
    sys.exit()
say({{'tamam': True, 'biter': int(time.time() * 1000) + 3000000, 'bosluk': 900000, 'enCok': 4000, 'kutu': 'yeni', 'adres': 'c' * 88}})
for line in iter(sys.stdin.buffer.raw.readline, b''):
    q = json.loads(line)
    note({str(heard)!r}, q['is'])
    if q['is'] == 'burada':
        say({{'to': q['nr'], 'tamam': True}})
    elif q['is'] == 'oku':
        for n in range(3):
            say({{'to': q['nr'], 'mesajlar': [{{'id': str(i), 'metin': 'secret text ' * 20}} for i in range(2000)], 'son': n == 2}})
    elif how == 'stops':
        sys.exit(3)
    elif how == 'hangs':
        time.sleep(600)
    else:
        say({{'to': q['nr'], 'tamam': True, 'alici': q['kime'], 'zaman': int(time.time() * 1000)}})
        time.sleep(0.3)
        say({{'to': q['nr'], 'kopya': True, 'id': '0123456789abcdef'}})
""")
    node = quiet_node()

    def run(how, steps):
        for f in (pids, heard):
            f.unlink(missing_ok=True)
        cmd.write_text(f'@"{sys.executable}" "{py}" {how}\n')
        code, log = picture(node.port, '--takas-tam', 1, '--takas-dene', 'bekle:2000;' + steps, '--kasa-yolu', work / 'k.json', '--cuzdan-programi', cmd, seconds=90)
        said = [x.split('oturum olay ')[1] for x in log.splitlines() if 'oturum olay ' in x]
        time.sleep(1)
        left = [p for p in map(int, pids.read_text().split()) if alive(p)] if pids.exists() else []
        for p in left:
            subprocess.run(['taskkill', '/f', '/pid', str(p)], capture_output=True)
        check(f'session: no text and no password in the log ({how})', not any(x in log for x in ('secret text', 'hello there', 'attack-pass-1')), log[-300:])
        return code, [int(x.split(',')[0]) for x in said], said, left, heard.read_text().split('\n')[:-1] if heard.exists() else [], pids.exists()

    begin = 'oturumac:attack-pass-1;'
    code, what, said, left, lines, room = run('works', begin + 'oturumbekle:1;oturumoku;oturumbekle:2;oturumyaz:hello there;oturumbekle:7;oturumkapat')
    check('session: opened, read, sent, with a copy, closed', code == 0 and what == [1, 2, 4, 7, 8] and 'mesaj 6000' in said[1] and '[0123456789abcdef]' in said[3], f'{code} {said}')
    check('session: the password goes once, to the opener, with its network', lines[1:] == ['oku', 'gonder'] and json.loads(lines[0]) == [['msg-room'], True, NET], f'{lines}')
    check('session: closed, its second process is gone', room and not left, f'{room} {left}')
    code, what, said, left, lines, room = run('works', begin + 'oturumbekle:1')
    check('session: the picture ends: the second process is gone too', code == 0 and room and not left, f'{code} {room} {left}')
    code, what, said, left, lines, room = run('hangs', begin + 'oturumbekle:1;oturumyaz:hello there;bekle:1500;oturumkilit')
    check('session: the computer is locked while a message is sent: ended, and not known', code == 0 and what == [1, 6, 8] and 'neden 2' in said[2] and 'gonder' in lines and room and not left, f'{code} {said} {left}')
    code, what, said, left, lines, room = run('stops', begin + 'oturumbekle:1;oturumyaz:hello there;oturumbekle:8')
    check('session: its program breaks down while a message is sent: not known', code == 0 and what == [1, 6, 8] and 'neden 8' in said[2], f'{code} {said}')
    code, what, said, left, lines, room = run('refuses', begin + 'oturumbekle:8')
    check('session: a wrong password is said', code == 0 and what == [8] and 'neden 10, kod [parola]' in said[0], f'{code} {said}')
    code, what, said, left, lines, room = run('silent-end', begin + 'oturumbekle:8')
    check('session: an opener that ends without a word', code == 0 and what == [8] and 'neden 10' in said[0], f'{code} {said}')


def talk():
    """the room of messages, and a stand-in for the wallet program that answers as it likes, for one job or as the process that stays open. The lines are those of PROTOCOL.md"""
    make_wallet()
    (here, other, third), now = [wallet('address', n).stdout.decode().strip() for n in '012'], int(time.time() * 1000)
    assert all(x.startswith('jj1') for x in (other, third)) and len({here, other, third}) == 3
    py, cmd, heard, node, pids = work / 'talk.py', work / 'talk.cmd', work / 'heard.txt', quiet_node(), work / 'pids.txt'
    over = threading.Event()
    hangs = Node(lambda h, path, body: {'/rules': {'network': NET}, '/status': status(rulesHash='aa')}.get(path) or over.wait(300) and None)

    def item(i, way='gelen', who='ab', good=True, text='secret text', ago=5000, name='ayse.jj', **more):
        return {'id': f'{i:016x}', 'gecici': f'{i:064x}', 'yon': way, 'kisi': who * 44, 'kisiJj': other if who == 'cd' else here, 'kisiAd': name, 'metin': text, 'zaman': now - ago, 'imzaTamam': good, 'imzaTuru': 'hesap', **more}

    def answer(items, **more):
        return json.dumps({'mesajlar': items, 'son': True, 'enCok': 4000, 'kutu': 'yeni', **more}) + '\n'

    shut = {'tamam': False, 'hata': 'surec'}  # it does not stay open: with the password each time
    begin = {'tamam': True, 'biter': now + 3000000, 'bosluk': 900000, 'enCok': 4000, 'kutu': 'yeni', 'adres': 'cd' * 44}

    addresses = json.loads((work / 'k.json').read_text())['adresler']

    def run(what, code, *options, tab=1, wait=0, language='en', press=1, opening=begin, later='', behind='', then=None, slow=0):
        """what the wallet program says, and what it ends with. opening: the first answer of the process that stays open, later: what that says to each line after the reading that the room begins by itself, parts of it
        one after the other if there is '---' between them (STOP: it ends); behind: the reading after a message was sent; then: what the short run says to a sending instead; slow: so long the reading behind takes"""
        (work / 'later.txt').write_text(later)
        (work / 'behind.txt').write_text(behind)
        (work / 'says.txt').write_bytes(what if isinstance(what, bytes) else what.encode())
        (work / 'then.txt').write_text(json.dumps(then) if then else '')
        heard.unlink(missing_ok=True)
        (work / 'itself.txt').unlink(missing_ok=True)
        py.write_text(f"""import json, os, subprocess, sys, time
record = json.loads(sys.stdin.buffer.raw.readline())
if record['kalan'][0] in ('resolve', 'address'):
    print({third!r} if record['kalan'][1:] == ['mehmet.jj'] else {here!r})
    sys.exit()
note = lambda x: open({str(heard)!r}, 'a').write(json.dumps(x) + '\\n')
note(record)
second = record['kalan'][0] == 'msg-read' and ({not tab} or 'msg-send' in open({str(heard)!r}).read())
if record['kalan'][0] == 'msg-room':
    opening = {opening!r}
    if 'adres' in opening:
        opening['adres'] = {addresses!r}[int(record['sec'].get('account', 0))]
    print(json.dumps(opening), flush=True)
    parts, by_itself = [x.lstrip() for x in open({str(work / 'later.txt')!r}, 'rb').read().split(b'---')], True
    for line in iter(sys.stdin.buffer.raw.readline, b''):
        asked = json.loads(line)
        if by_itself and asked['is'] == 'oku':
            print(json.dumps({{'to': asked['nr'], 'mesajlar': [], 'son': True}}), flush=True)
            open({str(work / 'itself.txt')!r}, 'a').write('x')
            by_itself = False
            continue
        note(asked)
        answer = parts.pop(0) if len(parts) > 1 else parts[0]
        if answer == b'STOP':
            sys.exit()
        sys.stdout.buffer.write(answer.replace(b'"to": 1,', b'"to": %d,' % asked['nr']))
        sys.stdout.flush()
    sys.exit()
time.sleep({slow} if second else {wait})
then = open({str(work / 'then.txt')!r}, 'rb').read() if record['kalan'][0] == 'msg-send' else b''
then = then.replace(b'ab' * 44, {{{other!r}: b'cd', {third!r}: b'ef'}}.get(record['kalan'][1], b'ab') * 44) if then else then  # who that is
if second and open({str(work / 'behind.txt')!r}, 'rb').read() == b'REAL':  # the wallet program itself, and a node that does not come to an end
    record['sec']['node'] = 'http://127.0.0.1:{hangs.port}'
    real = subprocess.Popen([{str(exe)!r}], stdin=subprocess.PIPE)
    open({str(pids)!r}, 'w').write('%d %d' % (os.getpid(), real.pid))
    real.stdin.write(json.dumps(record).encode() + b'\\n')
    real.stdin.close()
    real.wait()
sys.stdout.buffer.write(then or open({str(work / 'behind.txt')!r} if second else {str(work / 'says.txt')!r}, 'rb').read())
sys.stdout.flush()
sys.exit(0 if second else {code})
""")
        cmd.write_text(f'@"{sys.executable}" "{py}"\n')
        fields = () if tab else ('--alan1', here, '--alan2', 'hello there')
        ended, log = picture(node.port, '--ozellik-dene', work / 'w.png', '--renk', 1, '--sekme', tab, '--bekle', 1500, '--ana-bas', press, '--parola-dene', 'attack-pass-1', '--sonuc', work / 'r.txt', '--dil', language,
                             '--kasa-yolu', work / 'k.json', '--cuzdan-programi', cmd, *fields, *options, seconds=120)
        check('talk: no text and no password in the log', ended == 0 and not any(x in log for x in ('secret text', 'hello there', 'attack-pass-1')), f'{ended} {log[-300:]}')
        said = [x.split('mesaj odasi: ')[1] for x in log.splitlines() if 'mesaj odasi: ' in x]
        return said[-1] if said else log[-500:], [json.loads(x) for x in heard.read_text().splitlines()] if heard.exists() else [], log

    # reading
    two = [item(1), item(2, 'giden', ago=4000), item(3, who='cd'), item(4, good=False), item(4, good=False)]
    said, asked, log = run(answer(two[:2]).replace(', "son": true', '') + answer(two[2:]), 0)
    check('talk: read in two lines: people by their address', said.startswith('4 mesaj, 3 kisi, 3 yeni, acik -; kutu: ; durum: '), said)
    check('talk: asked for lines, once, for the network that is shown, and then they stay open', [x['kalan'][0] for x in asked] == ['msg-read', 'msg-room'] and asked[1]['sec'].get('expect-network') == NET and 'as' not in asked[1]['sec'] and asked[0]['kalan'] == ['msg-read'] and asked[0]['sec'].get('as') == 'lines' and asked[0]['sec'].get('expect-network') == NET, str(asked)[:300].replace('attack-pass-1', '*'))
    check('talk: open: the room reads by itself what came meanwhile, once', (work / 'itself.txt').read_text() == 'x')
    whole = 'The messages could not be read in full; try again.'
    for how, what in [('without its last line', answer(two).replace(', "son": true', '')), ('cut in the middle', answer(two)[:-150]), ('with something behind its end', answer(two) + answer(two)), ('nothing at all', ''), ('something else', 'no messages\n'),
                      ('an address that does not hold', answer([item(1), item(2, kisiJj=here[:-1] + ('q' if here[-1] != 'q' else 'p'))])), ('no address', answer([item(1, kisi='')])), ('a way that nobody knows', answer([item(1, 'both')])),
                      ('bytes that are no text', b'\xff\xfe{"mesajlar":[\x00'), ('numbers', '{"mesajlar":[1,2],"son":true}\n'), ('deep', '{"mesajlar":' + '[' * 100000 + '\n')]:
        said, _, log = run(what, 0)
        check(f'talk: a reading {how}: nothing is shown as if it were all', said.startswith('0 mesaj, 0 kisi, 0 yeni, acik -; kutu: ERROR: ') and whole in said, said)
    said, _, log = run(answer([]), 0)
    check('talk: an empty box is said', said.startswith('0 mesaj, 0 kisi, 0 yeni, acik -; kutu: No messages in the last 7 days.'), said)
    said, _, log = run('{"hata":"parola"}\n', 1)
    check('talk: a wrong password is said in our own words', 'kutu: ERROR: Wrong keystore password.' in said and 'msg-read failed: parola' in log, said + log[-300:])
    said, _, log = run('{"hata":"secret text"}\n', 1)
    check('talk: a word that is none is neither shown nor written down', said.startswith('0 mesaj') and 'kutu: ERROR: The wallet program could not do it.' in said, said)
    said, _, log = run(answer([item(1), item(2, 'giden')], kutu='yok', dahaVar=True, gidenEksik=True), 0, opening=shut)
    check('talk: what is not there is said', all(x in said for x in ('there may be more messages', 'Some or all of what you sent could not be read.', 'nobody can write to you')), said)
    for more in ({'dahaVar': True, 'kutu': 'bilinmiyor'}, {'gidenEksik': True}):
        said, _, log = run(answer([], **more), 0, opening=shut)
        check(f'talk: nothing was read, and {more}: not said as if there were none', ('No message came in during the last 7 days.' if 'gidenEksik' in more else 'No message could be read; there may be some.') in said and 'No messages in' not in said and 'mailbox' not in said, said)
    said, _, log = run(answer([item(1), item(5, who='', good=False, kisi='', kisiJj='', kisiAd='', zaman=0)]), 0)
    check('talk: one that names no sender hides nobody', said.startswith('2 mesaj, 2 kisi, 2 yeni, acik -; kutu: ; '), said)
    said, _, log = run(answer([item(1), item(2), item(3)]), 0)
    check('talk: three of one person', said.startswith('3 mesaj, 1 kisi, 3 yeni, '), said)
    # texts as somebody may write them: opened, they are drawn
    odd = [item(i, text=t, ago=1000 * i, name='') for i, t in enumerate(['\u202e' * 500 + 'x', 'w' * 60000, '\n' * 5000 + 'x', '\x1b[2J\x07\x00y', '\U0001f600' * 3000, 'e' + '\u0301' * 4000, '', ' ', '{"son":true}', '%s%n%x' * 50])]
    said, _, log = run(answer(odd), 0, '--satir-ac', 0, '--cevap', 1)
    check('talk: strange texts are drawn', said.startswith('10 mesaj, 1 kisi, '), said)
    many = [item(i, ('gelen', 'giden')[i % 2], f'{i % 200:02x}', ago=i * 1000, text='secret text ' * 20) for i in range(8000)]
    said, _, log = run(answer(many), 0, '--satir-ac', 0)
    check('talk: eight thousand of them', said.startswith('8000 mesaj, 200 kisi, '), said)
    said, _, log = run(answer([item(1, ago=-10**15), item(2, ago=10**15), item(3, zaman='x'), item(4, zaman=-5)]), 0, '--satir-ac', 0)
    check('talk: times that cannot be', said.startswith('4 mesaj, 1 kisi, '), said)
    # sending. In the status line the mark of an error is always the same word (odaDurum)
    sent = {'tamam': True, 'alici': 'ab' * 44, 'zaman': now, 'kopya': True, 'id': '0123456789abcdef', 'kutu': 'yeni'}
    said, asked, log = run(json.dumps(sent) + '\n', 0, tab=0)
    check('talk: sent: said, and the text leaves the form', [x['kalan'][0] for x in asked] == ['msg-send', 'msg-read'] and asked[0]['kalan'] == ['msg-send', here, 'hello there'] and asked[0]['sec'].get('as') == 'json' and 'Message sent.' in said and 'oda alanlari: 62, 0, 0 harf' in log, f'{said} {log[-300:]}')
    # beside an open conversation
    out = lambda asked: [x['kalan'] for x in asked if 'kalan' in x and x['kalan'][0] == 'msg-send'] + [[x['kime'], x['metin']] for x in asked if x.get('is') == 'gonder']  # noqa: E731
    said, asked, log = run(answer(two[:3]), 0, '--satir-ac', 0, '--sonra-yaz', 'hello there', '--sonra-bas', 1, then=sent, opening=shut)
    check('talk: an answer to the open conversation goes out with one press, and stands there at once', out(asked) == [['msg-send', here, 'hello there']] and said.startswith('4 mesaj, 2 kisi, 1 yeni, acik 3; ') and 'sonra: 0 harf; alici acik konusmanin: 1' in log, f'{said} {log[-300:]}')
    draft = '--alan1', third, '--alan2', 'hello there', '--satir-ac', 0
    said, asked, log = run(answer(two[:3]), 0, *draft, '--sonra-bas', 1, then=sent, opening=shut)
    check('talk: a text for somebody else in the form of the list: beside a conversation it does not stand, and a press sends nothing', not out(asked) and 'sonra: 0 harf; alici acik konusmanin: 1' in log, f'{said} {log[-300:]}')
    said, asked, log = run(answer(two[:3]), 0, *draft, '--sonra-yaz', 'an answer', '--sonra-bas', 1, then=sent, opening=shut)
    check('talk: what is typed there goes to the person of the conversation', out(asked) == [['msg-send', here, 'an answer']] and 'Message sent.' in said, f'{said} {log[-300:]}')
    said, asked, log = run(answer(two[:3]), 0, '--satir-ac', 0, '--sonra-yaz', 'an answer', '--sonra-alici', other, '--sonra-bas', 1, then=sent, opening=shut)
    check('talk: whatever another program has put into the field of the recipient', out(asked) == [['msg-send', here, 'an answer']], f'{said} {log[-300:]}')
    said, asked, log = run(answer(two[:3]), 0, *draft, '--sonra-geri', 1, '--sonra-bas', 1, then={**sent, 'alici': 'ef' * 44, 'id': 'ffff'}, opening=shut)
    check('talk: back in the list its form has its recipient and its text; that conversation is open then, with an empty form', out(asked) == [['msg-send', third, 'hello there']] and said.startswith('4 mesaj, 3 kisi, ') and ', acik 1; ' in said and 'Message sent.' in said and 'sonra: 0 harf; alici acik konusmanin: 1' in log, f'{said} {log[-300:]}')
    named = '--alan1', 'mehmet.jj', *draft[2:], '--sonra-geri', 1
    for presses in (1, 2):
        said, asked, log = run(answer(two[:3]), 0, *named, '--sonra-bas', presses, then={**sent, 'alici': 'ef' * 44, 'id': 'ffff'}, opening=shut)
        check(f'talk: to a name, {presses}: its address is shown first, and the text goes there', out(asked) == [['msg-send', third, 'hello there']] * (presses - 1) and (third in said) == (presses == 1) and ('Message sent.' in said) == (presses == 2), f'{said} {log[-300:]}')
    known = 'ab' * 44, json.loads((work / 'k.json').read_text())['adresler'][0]
    went = json.dumps({'to': 1, 'tamam': True, 'zaman': now}) + '\n' + json.dumps({'to': 1, 'kopya': True, 'id': 'ffff'}) + '\n'
    # the same while the messages are open and no password is asked for
    said, asked, log = run(answer(two[:3]), 0, *draft, '--sonra-yaz', 'an answer', '--sonra-alici', other, '--sonra-bas', 1, later=went)
    check('talk: open: what is typed beside a conversation goes to its person', out(asked) == [[known[1], 'an answer']] and 'Message sent.' in said, f'{said} {log[-300:]}')
    said, asked, log = run(answer(two[:3]), 0, *draft, '--sonra-geri', 1, '--sonra-bas', 1, later=went)
    check('talk: open: the form of the list goes to its own recipient', [x[1] for x in out(asked)] == ['hello there'] and all(len(x[0]) == 88 and x[0] not in known for x in out(asked)) and 'Message sent.' in said, f'{said} {log[-300:]}')
    for presses in (1, 2):
        said, asked, log = run(answer(two[:3]), 0, *named, '--sonra-bas', presses, later=went)
        check(f'talk: open: to a name, {presses}', [x[1] for x in out(asked)] == ['hello there'] * (presses - 1) and not any(len(x[0]) != 88 or x[0] in known for x in out(asked)) and (third in said) == (presses == 1) and ('Message sent.' in said) == (presses == 2), f'{said} {log[-300:]}')
    # it ends, or does not understand, while a message is on its way
    beside = *draft, '--sonra-yaz', 'an answer', '--sonra-bas'
    said, asked, log = run(answer(two[:3]), 0, *beside, 1, later='{"bitti":"sure"}\n')
    check('talk: open: its time is over before it has taken the message: not sent, why, the text stays, and nothing that was read', len(out(asked)) == 1 and 'The time they stay open is over.' in said and 'The message was not sent.' in said and said.startswith('0 mesaj') and 'sonra: 9 harf' in log, f'{said} {log[-300:]}')
    said, asked, log = run(answer(two[:3]), 0, *beside, 2, later='{"to": null,"hata":"uzun","enCok":9215}\n---\n' + went)
    check('talk: open: a line that it could not read: not sent, and the next press sends it', out(asked) == [[known[1], 'an answer']] * 2 and 'Message sent.' in said, f'{said} {log[-300:]}')
    said, asked, log = run(answer(two[:3]), 0, *beside, 1, later='STOP')
    check('talk: open: it breaks down with the message: not known whether it went, once, and the text stays', len(out(asked)) == 1 and 'It is not known whether it went.' in said and 'was not sent' not in said and said.startswith('0 mesaj') and 'sonra: 9 harf' in log, f'{said} {log[-300:]}')
    said, asked, log = run(answer(two[:3]), 0, *beside, 1, later=went, opening={**begin, 'kutu': 'bilinmiyor'})
    check('talk: open: nothing is known of the own mailbox: it opens, and nothing is said of it', out(asked) == [[known[1], 'an answer']] and 'Message sent.' in said and 'mailbox' not in said, f'{said} {log[-300:]}')
    # what the wallet got, of two people who are written to in turn. Rows: 0 the one at here, 1 the one at other, 2 those whose signature does not hold; whoever was written to last stands on top
    def steps(what, script, letters, *more, then=sent, options=(), opening=shut):
        said, asked, log = run(answer(two), 0, *options, '--sira', script, then=then, opening=opening)
        got, whose = [], None
        for x in asked:
            if 'kalan' not in x:
                got += [('open', x['metin'], whose)] * (x.get('is') == 'gonder')
            elif x['kalan'][0] == 'msg-room':
                whose = str(x['sec'].get('account', 0))
            elif x['kalan'][0] == 'msg-send':
                got.append((*x['kalan'][1:], str(x['sec'].get('account', 0))))
        check(f'talk: {what}', got == [(*x, '0')[:3] for x in letters] and all(x in said + log for x in more), f'{got} {said} {log[-900:]}')

    steps('a draft for one, a letter to the other, and the draft goes to whom it was written for', 'row:0;text:for the first;row:1;text:for the second;press:1;row:1;press:1', [(other, 'for the second'), (here, 'for the first')], 'step row: room 1, account 0, conversation 1, 13 letters')
    steps('and after a reading and another room', 'row:0;text:for the first;row:1;text:for the second;row:-1;read:1;row:0;room:2;room:1;read:1;press:1;row:-1;row:1;press:1', [(here, 'for the first'), (other, 'for the second')], '2 drafts in the list')
    steps('the form of the list keeps to its own recipient', f'to:{third};text:for the third;row:1;text:for the second;press:1;row:-1;press:1', [(other, 'for the second'), (third, 'for the third')], then={k: v for k, v in sent.items() if k != 'id'})
    steps('what was written with one account does not go out from another', 'row:0;text:from the main one;account:2;press:1;read:1;row:0;text:from the second;press:1;account:0;press:1', [(here, 'from the second', '2'), (here, 'from the main one')], 'step account: room 1, account 2, conversation -1, 0 letters, 0 drafts in the list', 'step account: room 1, account 0, conversation 0, 17 letters')
    steps('open, and another account is chosen: neither goes out through what stays open for the first one', f'row:0;text:from the main one;account:2;to:{here};text:from the second;press:1;account:0;row:0;press:1', [(here, 'from the second', '2'), (here, 'from the main one')], 'step account: room 1, account 2, conversation -1, 0 letters, 0 drafts in the list', opening=begin)
    steps('open for another account after a reading with it: what is written there goes that way, and the draft of the first one does not', 'row:0;text:from the main one;account:2;press:1;read:1;row:0;text:from the second;press:1;account:0;press:1', [('open', 'from the second', '2'), (here, 'from the main one')], opening=begin)
    steps('nobody can answer those whose signature does not hold', 'row:2;press:1', [], 'These messages cannot be answered: it is not known who wrote them.')
    steps('an address in capitals, with a blank behind it: its conversation is open then', f'to:{third.upper()} ;text:hello there;press:1', [(third, 'hello there')], 'step press: room 1, account 0, conversation 0, 0 letters', then={**sent, 'alici': 'ef' * 44, 'id': 'ffff'})
    # the room is left while the wallet program itself still reads behind a message that was sent: it is ended at once with everything it has started, and nothing is opened when the user comes back
    before, names, seen = (work / 'k.json').read_bytes(), set(os.listdir(work)), []
    pids.unlink(missing_ok=True)

    def look():
        said = lambda: (work / 'log.txt').read_text(encoding='utf-8', errors='replace') if (work / 'log.txt').exists() else ''  # noqa: E731
        end = time.time() + 100
        while time.time() < end and not ('step press' in said() and pids.exists() and len(pids.read_text().split()) == 2):
            time.sleep(0.05)
        time.sleep(3)  # it reads now; the room is left later
        seen.append([alive(int(x)) for x in pids.read_text().split()] if pids.exists() else None)
        while time.time() < end and 'step room: room 2' not in said():
            time.sleep(0.05)
        time.sleep(1)
        seen.append([alive(int(x)) for x in pids.read_text().split()] if pids.exists() else None)
        seen.append(said().count('step '))
    (work / 'log.txt').unlink(missing_ok=True)
    looks = threading.Thread(target=look)
    looks.start()
    said, asked, log = run(answer(two), 0, '--sira', 'row:0;text:hello there;press:1;wait:12000;room:2;wait:4000;room:1;wait:3000', then=sent, behind='REAL', opening=shut)
    looks.join()
    over.set()
    paths = [x for x, _ in hangs.asked if x not in ('/rules', '/status')]
    check('talk: the room is left while it reads behind a message: the wallet program was in the middle of it', bool(paths) and seen[0] == [True, True] and out(asked) == [['msg-send', here, 'hello there']], f'{seen} {paths[:3]} {log[-300:]}')
    check('talk: and is gone with everything it had started, while the picture goes on', seen[1] == [False, False] and seen[2] < log.count('step '), f'{seen} {log.count("step ")}')
    check('talk: nothing is opened when the user comes back, and the password is asked for', [x['kalan'][0] for x in asked].count('msg-room') == 1 and 'messages stay open: begun' not in log and log.rstrip().count('step room: room 1') == 1 and said.startswith('0 mesaj'), f'{said} {asked}'.replace('attack-pass-1', '*'))
    check('talk: the wallet and its folder are as they were', (work / 'k.json').read_bytes() == before and not {x for x in set(os.listdir(work)) - names if x not in ('pids.txt', 'itself.txt', 'log.txt', 'heard.txt')}, str(set(os.listdir(work)) - names))
    # the same, but the reading ends by itself just after the room was left, and a session could be opened: it is not
    said, asked, log = run(answer(two), 0, '--sira', f'to:{third};text:hello there;press:1;room:2;wait:9000;room:1;wait:3000', press=0, then=sent, behind=answer(two), slow=5)
    words = [x['kalan'][0] for x in asked if 'kalan' in x]
    check('talk: a reading behind a message that would end after the room was left opens nothing, and the password is asked for', words == ['msg-send', 'msg-read'] and 'messages stay open: begun' not in log and 'step room: room 1' in log and said.startswith('0 mesaj') and 'type your keystore password' in said, f'{said} {words} {log[-400:]}')
    # the picture is ended by force: with it goes what reads for it
    pids.unlink(missing_ok=True)
    over.clear()

    def ends():
        end = time.time() + 100
        while time.time() < end and not (pids.exists() and len(pids.read_text().split()) == 2):
            time.sleep(0.05)
        time.sleep(1)
        seen[:] = [[alive(int(x)) for x in pids.read_text().split()]]
        ctypes.windll.kernel32.TerminateProcess(ctypes.c_void_p(int(picture.process._handle)), 0)
        time.sleep(2)
        seen.append([alive(int(x)) for x in pids.read_text().split()])
    looks = threading.Thread(target=ends)
    looks.start()
    run(answer(two), 0, '--sira', 'row:0;text:hello there;press:1;wait:15000', then=sent, behind='REAL', opening=shut)
    looks.join()
    over.set()
    check('talk: the picture is ended by force while it reads behind a message: the wallet program goes with everything it had started', seen == [[True, True], [False, False]], f'{seen}')
    for k in ('eski', 'yok', 'bilinmiyor'):
        said, _, log = run(json.dumps({**sent, 'kutu': k}) + '\n', 0, tab=0)
        check(f'talk: sent, and of the own mailbox: {k}', 'Message sent.' in said and ('could not be renewed' in said, 'nobody can write to you' in said) == (k == 'eski', k == 'yok') and ('mailbox' in said) == (k != 'bilinmiyor'), said)
    said, _, log = run(json.dumps({'tamam': False, 'hata': 'uzun', 'enCok': 9215}) + '\n', 1, tab=0)
    check('talk: too long: how long it can be', '9215 bytes at most' in said, said)
    said, _, log = run(json.dumps({**sent, 'kopya': False, 'id': None}) + '\n', 0, tab=0)
    check('talk: sent without a copy: said', 'No copy could be kept' in said and 'oda alanlari: 62, 0, 0 harf' in log, said)
    said, _, log = run(json.dumps({**sent, 'kopya': False}) + '\n', 0, tab=0)
    check('talk: sent, and the node did not say whether it holds the copy: said', 'It is not known whether a copy was kept.' in said and 'No copy' not in said, said)
    said, _, log = run(json.dumps({**sent, 'kopya': False, 'alici': json.loads((work / 'k.json').read_text())['adresler'][0]}) + '\n', 0, tab=0)
    check('talk: sent to the own address: nothing is missing', said.endswith('Message sent.') and 'copy' not in said, said)
    for word, how in [('parola', 1), ('uzun', 1), ('kutu-yok', 1), ('ret', 1), ('parola', 0), ('dolu', 1), ('bilinmiyor', 1), ('secret text', 1), ('', 1)]:
        said, _, log = run(json.dumps({'tamam': False, 'hata': word}) + '\n', how, tab=0)
        sure = word in ('parola', 'uzun', 'kutu-yok', 'ret')
        check(f'talk: refused with "{word}", {how}: {"not sent" if sure else "not known"}, and the text stays', ('The message was not sent.' in said) == sure and ('It is not known whether it went.' in said) != sure and 'HATA: ' in said and 'Message sent' not in said and 'oda alanlari: 62, 11, 0 harf' in log, f'{said} {log[-300:]}')
    for how, what, code in [('nothing', '', 0), ('nothing, and breaks down', '', 3), ('half an object', json.dumps(sent)[:40], 0), ('yes and no', json.dumps(sent) + '\n', 1), ('an old sentence', 'message sent -> x\n', 0), ('an error and no answer', 'ERROR: x\n', 1)]:
        said, _, log = run(what, code, tab=0)
        check(f'talk: the wallet program says {how}: not known whether it went, and the text stays', 'was not sent' not in said and 'It is not known whether it went.' in said and 'Message sent' not in said and 'HATA: ' in said and 'oda alanlari: 62, 11, 0 harf' in log, f'{said} {log[-300:]}')
    # the room is left while it reads: nothing comes into the next one
    said, asked, log = run(answer(two), 0, '--oda-degis', 1, wait=4)
    check('talk: the room was left while it read', 'mesaj, ' not in said or said.startswith('0 mesaj'), said)
    check('talk: and nothing stays open for whoever comes back', [x['kalan'][0] for x in asked if 'kalan' in x] == ['msg-read'], f'{len(asked)}')
    # it stays open: after a whole reading only, and from then on the password goes to nobody
    said, asked, log = run('{"hata":"dugum"}\n', 1)
    check('talk: a reading that fails opens nothing', [x['kalan'][0] for x in asked] == ['msg-read'] and 'msg-read failed: dugum' in log, f'{said} {asked}'.replace('attack-pass-1', '*'))
    more = json.dumps({'to': 1, 'mesajlar': [item(2, 'giden', ago=4000), item(9, who='ef')], 'son': True, 'dahaVar': True, 'eskiAnahtar': True}) + '\n'
    said, asked, log = run(answer(two), 0, press=2, later=more, opening={**begin, 'eskiAnahtar': True})
    check('talk: read again without the password: what only the password reads still stands there', len(asked) == 3 and asked[2] == {'nr': 2, 'is': 'oku'} and said.startswith('5 mesaj, 4 kisi') and 'there may be more' not in said, f'{said} {len(asked)}')
    said, asked, log = run(answer(two), 0, press=2, later=more.replace('"son": true', '"son": false'))
    check('talk: half a reading of the open one changes nothing', said.startswith(('4 mesaj, 3 kisi', '0 mesaj, 0 kisi')), said)
    said, asked, log = run(answer(two), 0, press=2, later='{"to": 7,"mesajlar":[],"son":true}\n')
    check('talk: an answer to something that was not asked ends it, and nothing that was read stays', said.startswith('0 mesaj, 0 kisi') and 'The messages were closed' in said, said)
    for word, why in [('saat', 'clock'), ('surec', 'could not open the messages'), ('secret text', 'could not do it')]:
        said, asked, log = run(answer(two), 0, opening={'tamam': False, 'hata': word})
        check(f'talk: it cannot stay open, "{word}": what was read stays, and why', said.startswith('4 mesaj, 3 kisi') and why in said and 'the password is needed each time' in said, said)
    said, asked, log = run(json.dumps(sent) + '\n', 0, tab=0, behind=answer(two))
    check('talk: sent with the password: said, then everything is read behind it, and then it stays open', [x['kalan'][0] for x in asked] == ['msg-send', 'msg-read', 'msg-room'] and asked[1]['sec'].get('as') == 'lines' and said.startswith('4 mesaj, 3 kisi') and 'Message sent.' in said, f'{said} {len(asked)}')
    said, asked, log = run(json.dumps(sent) + '\n', 0, tab=0, behind='{"hata":"dugum"}\n')
    check('talk: sent, and the reading behind it fails: it was sent, and nothing is opened', [x['kalan'][0] for x in asked] == ['msg-send', 'msg-read'] and said.endswith('Message sent.'), f'{said} {len(asked)}')
    said, asked, log = run(json.dumps({'tamam': False, 'hata': 'ret'}) + '\n', 1, tab=0)
    check('talk: not sent: nothing is read behind it', [x['kalan'][0] for x in asked] == ['msg-send'], f'{said} {len(asked)}')


def planted_libraries():
    """a download folder can hold a library that is no library of ours"""
    d = work / 'downloads'
    d.mkdir()
    shutil.copy(exe, d / 'jjnet.exe')
    names = 'winhttp gdiplus version dwmapi uxtheme cryptbase cryptsp bcrypt ncrypt secur32 sspicli dnsapi iphlpapi mswsock userenv profapi wtsapi32 msimg32 winmm comctl32 dbghelp propsys textshaping windowscodecs apphelp schannel crypt32 ws2_32'
    for n in names.split():
        (d / (n + '.dll')).write_bytes(b'not a library')
    (d / 'rundll32.exe').write_bytes(b'not a program')
    p = subprocess.run([str(d / 'jjnet.exe'), '--version'], capture_output=True, creationflags=IDLE, timeout=60)
    check('libraries beside the program are not loaded: it starts', p.returncode == 0, hex(p.returncode & 0xFFFFFFFF))
    shown = work / 'planted.png'
    # off the screen: the whole picture with its icon, the swap desk and its text fields, and the watcher of the session; then a room
    for what, options in [('the picture and the swap desk', ('--takas-tam', '1', '--takas-dene', f'bekle:3000;resim:{shown}')), ('a room', ('--ozellik-dene', shown, '--renk', '0', '--bekle', '1500'))]:
        shown.unlink(missing_ok=True)
        try:
            code = subprocess.run([str(d / 'jjnet.exe'), 'picture', '--ag', '9', '--ag-klasor', str(work), *map(str, options)], creationflags=IDLE, timeout=120).returncode
        except subprocess.TimeoutExpired:
            code = -1
        check(f'nor when it opens {what}', code == 0 and shown.exists() and shown.stat().st_size > 10000, hex(code & 0xFFFFFFFF))


try:
    attacks = (nothing_on_the_screen, planted_libraries, its_own_rules, sites, requests, the_unnamed_chain, a_name_that_moves, a_name_in_four_steps, the_place_changes, folders, strangers, side_by_side, bad_answers, news, income, session, talk, a_name_cut_off, closing, the_icon, while_it_works)
    names = [attack.__name__ for attack in attacks]
    unknown = [name for name in sys.argv[2:] if name not in names]
    if unknown:
        sys.exit(f'no such attack: {" ".join(unknown)}. The attacks are: {" ".join(names)}')
    for attack in attacks:
        if len(sys.argv) < 3 or attack.__name__ in sys.argv[2:]:
            attack()
finally:
    shutil.rmtree(work, ignore_errors=True)
print('every attack came to nothing' if not bad else f'{bad} BAD')
sys.exit(bool(bad))
