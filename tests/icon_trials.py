"""icon_trials.py <jjnet.exe> --mouse --language tr|en: the lines of the icon's window that picture_trials.py does not press: size, place, "always on top", the two logs, and the state of the network.

What it proves, with the finished file and the mouse:
- "Smaller" and "Larger" change the picture by the same step, down to the smallest size and up to more than its own, and its middle stays where it is; the size is kept;
- the picture is dragged with the mouse, its place is kept, and a new start finds it there with its size, also with its middle past the edge of the screen. "Fit to the wallpaper" puts both back;
- "Always on top" does so, is kept, and is taken back; and each window of the program lies above the picture then: the mouse meets each of its buttons, and Esc closes it (not tried with a room);
- "Open the log" and "Open the node's log" open the file in Notepad, and what stands there is what the program wrote;
- "Network status" says the block of the node, and the version of the program as `jjnet --version` does; without a node it says that none can be reached.
Until 29.12.2026 the picture came to lie over the program's own windows then: every line of the icon and of the menu but "Close" and "Start with Windows" puts it on top again, and so does a menu that
is closed without a choice. The window of the icon after a setting, those of the network, for a new wallet and for swaps lay under it, and some of their buttons could not be reached.
What it does not prove:
- the same with the lines of the menu, but for the network;
- the largest size (5.0): it is made larger until it is above 1, no further;
- that the picture is drawn well at another size, or lies exactly on a shape in a wallpaper: the runners have none of ours;
- the wheel of the mouse on the picture, which changes its size too;
- the line for notices of messages, and the one that ends the watching of another computer;
- notes and warnings of a node in the window about its state; a log that is too large or that cannot be opened.
Like picture_trials.py, whose hands and eyes it uses, it runs only on a computer that GitHub lends for one job. Exit code 0: all of it went well.
"""
import ctypes
import ctypes.wintypes as w
import json
import os
import pathlib
import re
import subprocess
import sys
import threading
import time

import picture_trials as t  # it stops here on any other computer

c, user = t.c, t.user
STEP, LEAST = 1.3, 180  # window.h: menuYap, OL_EN_AZ
ON_TOP, FIT, LARGER, SMALLER, STATE, LOG, NODE_LOG = (t.ICON + n for n in (2, 3, 4, 5, 8, 11, 12))
user.GetWindow.restype, user.GetWindow.argtypes = w.HWND, [w.HWND, w.UINT]
user.PostMessageW.argtypes = [w.HWND, w.UINT, w.WPARAM, w.LPARAM]


def shots():
    """in a folder of its own: in the same job picture_trials.py has photos with the same names"""
    out = pathlib.Path(os.environ['RUNNER_TEMP']) / 'shots' / 'icon'
    out.mkdir(parents=True, exist_ok=True)
    return out


t.shots = shots


def kept():
    """what stands in the settings: the middle of the picture, and its size in thousandths"""
    return tuple(ctypes.windll.kernel32.GetPrivateProfileIntW('pencere', x, -1, str(t.ini)) for x in ('x', 'y', 'olcek'))


def by_itself():
    """the middle of the screen, and as large as the screen is high (window.h, varsayilanYer)"""
    width, height = user.GetSystemMetrics(0), user.GetSystemMetrics(1)
    return width // 2, height // 2, round(1000 * height / c.units())


def near(a, b):
    return a[:2] == b[:2] and abs(a[2] - b[2]) <= max(2, b[2] // 100)


def is_there(p, wanted, what):
    """the settings are written once the picture has come to rest"""
    t.step(p, what, lambda: near(kept(), wanted), 60)
    print(f'    {kept()}', flush=True)


def rect(p):
    r = w.RECT()
    user.GetWindowRect(t.main_window(p), ctypes.byref(r))
    return r.left, r.top, r.right, r.bottom


def line(p, no, what):
    t.press(p, t.icon(p), no, what)


def closes(p):
    line(p, t.ICON + 9, 'close')
    t.ended(p, 'it closes')


def tidy(before=t.tidy):
    """t.tidy(), on every way out of a trial that began (t.watch has one of its own): first the Notepads that are left"""
    try:
        no_notepad(at_first)
    finally:
        before()


# ---- the trials
def sizes():
    p = t.picture('--ag', t.free_port())
    line(p, FIT, 'fit to the wallpaper')
    x, y, first = by_itself()
    is_there(p, (x, y, first), 'it has the place and the size of a first start')
    now, seen = first, []

    def look():
        time.sleep(0.5)
        left, top, right, bottom = rect(p)
        seen.append((now, right - left))
        if right - left < user.GetSystemMetrics(0):  # a larger one is cut at the screen. It is not quite the same on both sides
            c.said(max(abs((left + right) // 2 - x), abs((top + bottom) // 2 - y)) <= 4 + 0.03 * (right - left), '  its window has the same middle', f'{left},{top},{right},{bottom}')
    look()
    for n in range(2):
        line(p, SMALLER, 'smaller')
        now = max(LEAST, now / STEP)
        is_there(p, (x, y, round(now)), 'it is smaller by one step, and its middle has stayed')
        look()
    while now > LEAST:
        line(p, SMALLER, 'smaller')
        now = max(LEAST, now / STEP)
        is_there(p, (x, y, round(now)), 'smaller again')
    line(p, SMALLER, 'smaller than the smallest')
    time.sleep(3)
    c.said(near(kept(), (x, y, LEAST)), 'it stays at the smallest size', f'{kept()}')
    t.answers(p, 'and goes on')
    look()
    while now <= 1000:
        line(p, LARGER, 'larger')
        now *= STEP
        is_there(p, (x, y, round(now)), 'it is larger by one step, and its middle has stayed')
        look()
    pairs = [(a, b) for a, b in zip(seen, seen[1:]) if max(a[1], b[1]) < user.GetSystemMetrics(0)]
    c.said(len(pairs) >= 6 and all(abs(b[1] - a[1] * b[0] / a[0]) <= 4 for a, b in pairs), 'its window on the screen has changed by the same steps', f'{seen}')
    print('    size and width of its window:', [(round(n), wide) for n, wide in seen], flush=True)
    t.answers(p, 'above its own size it goes on')
    line(p, FIT, 'fit to the wallpaper')
    is_there(p, (x, y, first), 'it is as at a first start again')
    closes(p)


def drags(p, dx, dy, grabbed=lambda h: c.place(h, True)):
    """with the button held. A pixel of the picture can be gone when the mouse is there: then it is looked for again"""
    h = t.body(p)
    for _ in range(10):
        at = grabbed(h)
        user.SetCursorPos(*at)
        time.sleep(0.15)
        if user.WindowFromPoint(w.POINT(*at)) == h:
            break
    user.mouse_event(2, 0, 0, 0, None)
    for k in range(1, 11):
        time.sleep(0.05)
        user.SetCursorPos(at[0] + dx * k // 10, at[1] + dy * k // 10)
    time.sleep(0.3)
    user.mouse_event(4, 0, 0, 0, None)


def on_the_right(x, y):
    """a line of the picture, well to the right of its middle: whoever has that one can take the middle past the left edge"""
    def grabbed(h):
        end = time.time() + 20
        while time.time() < end:
            for k in range(120, 60, -1):
                for off in range(-30, 31, 3):
                    for at in ((x + k, y + k + off), (x + k, y - k + off)):
                        if user.WindowFromPoint(w.POINT(*at)) == h:
                            return at
        raise AssertionError(f'no line of the picture to the right of {x},{y}')
    return grabbed


def place():
    p = t.picture('--ag', t.free_port())
    line(p, FIT, 'fit to the wallpaper')
    x, y, first = by_itself()
    is_there(p, (x, y, first), 'it has the place of a first start')
    line(p, SMALLER, 'smaller')  # at its first size its window can reach the edge of the screen, and is cut there
    size = round(first / STEP)
    is_there(p, (x, y, size), 'it is smaller')
    t.key(0x1B)
    t.gone(p, 'JJTepsi')
    time.sleep(1)
    dx, dy, was = -150, 60, rect(p)
    drags(p, dx, dy)
    is_there(p, (x + dx, y + dy, size), 'it has gone with the mouse, and its place is kept')
    c.said(c.NETWORK not in c.windows(p.pid) and t.ROOM not in c.windows(p.pid), 'and that was no click: nothing has opened')
    time.sleep(1)
    before = rect(p)
    c.said(all(abs(b - a - d) <= 4 for a, b, d in zip(was, before, (dx, dy, dx, dy))), 'its window has gone as far as the mouse', f'{was}, now {before}')
    closes(p)
    p = t.picture('--ag', t.free_port())
    time.sleep(2)
    after = rect(p)
    c.said(near(kept(), (x + dx, y + dy, size)) and max(abs(a - b) for a, b in zip(before, after)) <= 4, 'a new start finds it there', f'{kept()}; {before}, now {after}')

    x1, y1 = x + dx, y + dy
    drags(p, -x1, 0, on_the_right(x1, y1))  # the mouse stays on the screen, the middle does not
    is_there(p, (0, y1, size), 'its middle is at the left edge')
    drags(p, -60, 0, on_the_right(0, y1))
    is_there(p, (-60, y1, size), 'and now past it')
    time.sleep(1)
    before = rect(p)
    closes(p)
    p = t.picture('--ag', t.free_port())
    time.sleep(2)
    after = rect(p)
    c.said(near(kept(), (-60, y1, size)) and max(abs(a - b) for a, b in zip(before, after)) <= 4, 'a new start finds it past the edge too', f'{kept()}; {before}, now {after}')
    line(p, FIT, 'fit to the wallpaper')
    is_there(p, (x, y, first), 'it is back in the middle, with the size of a first start')
    closes(p)


# "always on top" and the program's own windows


def under_the_picture(p, h):
    """by the order in which Windows has them: the picture has gaps that move, so a click can meet either"""
    main, x = t.main_window(p), h
    while x := user.GetWindow(x, 3):  # GW_HWNDPREV: the next one above
        if x == main:
            return bool(user.IsWindowVisible(main))  # while a room is open it is hidden
    return False


def buttons(h):
    out = []
    user.EnumChildWindows(h, t.EACH(lambda d, _: (user.IsWindowVisible(d) and user.IsWindowEnabled(d) and out.append(d)) or True), 0)
    return out


def ground(h):
    """a point of the window itself that the mouse meets, beside its parts and beside the picture"""
    r = w.RECT()
    user.GetWindowRect(h, ctypes.byref(r))
    for y in range(r.top + 12, r.bottom - 12, 9):
        for x in range(r.left + 12, r.right - 12, 9):
            if user.WindowFromPoint(w.POINT(x, y)) == h:
                return x, y


def beside_the_picture(p, h, name, what, esc=True):
    """is it above the picture, which of its buttons does the mouse meet, does a click on its ground lift it, does Esc close it"""
    time.sleep(1)
    under, all_ = under_the_picture(p, h), buttons(h)
    if not c.said(bool(user.IsWindow(h) and user.IsWindowVisible(h) and all_), f'{what}: it stands there, with its buttons', f'{len(all_)} buttons; {list(c.windows(p.pid))}'):
        raise t.Red
    hits = dict.fromkeys(all_, 0)
    for _ in range(10):  # the picture moves
        for d in all_:
            hits[d] += user.WindowFromPoint(w.POINT(*t.middle(d))) == d
        time.sleep(0.15)
    always, never = [d for d in all_ if hits[d] == 10], [d for d in all_ if not hits[d]]
    print(f'TABLE {what}: {"UNDER" if under else "above"} the picture; the mouse meets {len(always)} of {len(all_)} buttons each time, {len(never)} never: '
          f'{[t.text(d)[:24] for d in all_ if d not in always]}', flush=True)
    c.said(not under and len(always) == len(all_) > 0, f'{what}: it is above the picture, and the mouse meets each button', f'under it: {under}; not met: {[t.text(d) for d in all_ if d not in always]}')
    lifted = False
    if under and (at := ground(h)):
        t.press_at(*at)
        time.sleep(0.7)
        lifted = not under_the_picture(p, h)
        print(f'TABLE {what}: a click on its ground {"lifts it above the picture" if lifted else "does not lift it"}', flush=True)
    if esc:
        t.key(0x1B)
        shut = bool(c.until(p, lambda: name not in c.windows(p.pid), 5))
        print(f'TABLE {what}: Esc {"closes" if shut else "does NOT close"} it', flush=True)
        c.said(shut, f'{what}: Esc closes it', f'{list(c.windows(p.pid))}; the keyboard is with {t.whose(user.GetForegroundWindow())}')
        if not shut:  # what comes after it finds a clean screen
            user.PostMessageW(h, 0x10, 0, 0)  # WM_CLOSE: as from the taskbar
        t.gone(p, name)
    elif under:
        c.said(lifted, f'{what}: there is a way out of it, although it is under the picture')


def by_a_line(p, no, name, what, esc=True):
    i = t.icon(p)
    c.said(not under_the_picture(p, i), 'the window of the icon, just opened, is above the picture')
    t.press(p, i, no, f'the line for {what}')
    h = t.window(p, name)
    beside_the_picture(p, h, name, what, esc)
    return h


def beside_other_windows(p):
    """a click with the right button on the picture where no window lies over it. clicks.py would put such a window out of the way"""
    h = t.body(p)
    left, top, right, bottom = rect(p)
    for y in range(bottom - 20, top, -5):
        for x in range(max(left, 0) + 5, right, 5):
            if user.WindowFromPoint(w.POINT(x, y)) == h:
                user.SetCursorPos(x, y)
                time.sleep(0.15)
                for flag in (0x8, 0x10):
                    user.mouse_event(flag, 0, 0, 0, None)
                    time.sleep(0.1)
                return


def is_on_top(p):
    return bool(user.GetWindowLongPtrW(t.main_window(p), -20) & 8)  # WS_EX_TOPMOST


def goes_on_top(p, on):
    i = t.icon(p)
    t.press(p, i, ON_TOP, 'always on top')
    t.step(p, f'the picture is {"above" if on else "below"} other windows', lambda: is_on_top(p) == on and user.GetWindowLongPtrW(user.GetDlgItem(i, ON_TOP), -21) == (6 if on else 5))  # tray.h
    return i


def on_top():
    p = t.picture('--ag', t.free_port())
    c.said(not is_on_top(p), 'at first it lies below other windows')
    beside_the_picture(p, goes_on_top(p, True), 'JJTepsi', 'the window of the icon, once a line for a setting is pressed')
    i = t.icon(p)
    t.press(p, i, FIT, 'another setting')
    time.sleep(1)
    for what in ('closes', 'opens'):
        c.icon(c.LEFT)(t.body(p))
        t.step(p, f'a click on the icon {what} its window', lambda: ('JJTepsi' in c.windows(p.pid)) == (what == 'opens'))
        time.sleep(1)  # one that comes at once is taken for the second half of a double click
    c.said(not under_the_picture(p, t.icon(p)), 'and then it is above the picture')
    t.key(0x1B)
    t.gone(p, 'JJTepsi')
    by_a_line(p, STATE, c.NETWORK, 'the network, from the icon')
    m, lines = t.menu(p)
    t.choose(m, next(n for n, x in enumerate(lines) if x.startswith({'tr': 'Ağın durumu', 'en': 'Network status'}[t.language])))
    beside_the_picture(p, t.window(p, c.NETWORK), c.NETWORK, 'the network, from the menu')
    s = t.clicked(p, lambda: c.click(t.body(p), False, True), c.NETWORK)
    t.clicked(p, lambda: beside_other_windows(p), c.MENU)
    t.key(0x1B)
    t.gone(p, c.MENU)
    beside_the_picture(p, s, c.NETWORK, 'the network, a menu closed beside it')
    s = t.clicked(p, lambda: c.click(t.body(p), False, True), c.NETWORK)
    beside_the_picture(p, s, c.NETWORK, 'the network, by a click on the JJ of the picture')
    closes(p)
    p = t.picture('--ag', t.free_port())
    c.said(is_on_top(p), 'after a new start it is above other windows too')
    goes_on_top(p, False)
    closes(p)


def on_top_beside_a_node(p, aside):
    """what only opens beside a node: the window for a new wallet, the question before closing, a room, and the desk once it is open. Gives back the picture, which was started anew"""
    goes_on_top(p, True)
    t.key(0x1B)
    t.gone(p, 'JJTepsi')
    by_a_line(p, t.ICON + 6, t.WALLET_WINDOW, 'a new wallet, from the icon')
    by_a_line(p, t.ICON + 9, t.CLOSING, 'the question before closing, from the icon')
    line(p, t.ICON + 9, 'close')
    t.press(p, t.window(p, t.CLOSING), t.KEEP_NODE, 'the node stays')
    t.ended(p, 'it closes')
    keystore = t.home / 'cuzdanlar' / f'{t.NET}.json'
    keystore.parent.mkdir(parents=True, exist_ok=True)
    keystore.write_bytes(aside.read_bytes())
    p = t.picture()
    t.step(p, 'it hears the node', lambda: t.NET in '\n'.join(t.menu_once(p)), 60)
    t.press(p, t.icon(p), t.ICON + 20, 'the line of a room')
    o = t.arrived(p, t.window(p, t.ROOM), 0)
    beside_the_picture(p, o, t.ROOM, 'a room, from the icon', esc=False)
    t.tab(p, o, 4, 'swaps')
    t.press_until(p, o, t.MAIN, 'the desk', lambda: t.DESK in c.windows(p.pid))
    d = t.window(p, t.DESK)
    t.fill(p, d, t.SWAP['a1'], t.PASSWORD, 'the password of the desk')
    t.press(p, d, t.SWAP['main'], 'open the desk')
    t.control(p, d, t.SWAP['desk'], 'close the desk', 90)
    t.press(p, d, t.SWAP['hide'], 'hide')
    t.gone(p, t.DESK)
    t.leave(p, o)
    by_a_line(p, t.ICON + 24, t.DESK, 'the desk for swaps, from the icon')
    goes_on_top(p, False)
    t.key(0x1B)
    t.gone(p, 'JJTepsi')
    d = by_a_line(p, t.ICON + 24, t.DESK, 'the desk, without "always on top"', esc=False)
    t.press(p, d, t.SWAP['desk'], 'close the desk')
    t.control(p, d, t.SWAP['a1'], 'the password again')
    t.press(p, d, t.SWAP['hide'], 'close the window')
    t.gone(p, t.DESK)
    return p


def notepads():
    """{window: its title} of Notepad"""
    out, title = {}, ctypes.create_unicode_buffer(300)

    def one(h, _):
        pid = w.DWORD()
        user.GetWindowThreadProcessId(h, ctypes.byref(pid))
        if user.IsWindowVisible(h) and t.file_of(pid.value).lower() == 'notepad.exe':
            user.GetWindowTextW(h, title, 300)
            if title.value:
                out[h] = title.value
        return True
    user.EnumWindows(t.EACH(one), 0)
    return out


def shown_in(h):
    """what stands in the parts of a window, each up to 300 letters"""
    out = []
    user.EnumChildWindows(h, t.EACH(lambda d, _: out.append(t.text(d)) or True), 0)
    return out


def no_notepad(but=()):
    """closes each that was not there before: as a user does, and if it does not go, its program is ended. One that comes late is waited for. True: they went by themselves"""
    time.sleep(1)
    new = lambda: [h for h in notepads() if h not in but]  # noqa: E731
    for h in new():
        user.PostMessageW(h, 0x10, 0, 0)  # WM_CLOSE
    if t.wait(lambda: not new(), 15):
        return True
    for h in new():
        pid = w.DWORD()
        user.GetWindowThreadProcessId(h, ctypes.byref(pid))
        subprocess.run(['taskkill', '/f', '/pid', str(pid.value)], capture_output=True, timeout=30)
    t.wait(lambda: not new(), 10)
    return False


def opens_the_log(p, no, file, what):
    before = notepads()
    first = next(x for x in file.read_text(encoding='utf-8', errors='replace').splitlines() if x.strip())[:200]
    try:
        line(p, no, what)
        new = lambda: next((h for h, title in notepads().items() if h not in before and file.stem in title), None)  # noqa: E731
        h = t.step(p, f'Notepad opens {file.name}', new, 40)
        t.step(p, 'and shows what the program wrote', lambda: any(first in x for x in shown_in(h)), 20)
    finally:  # what comes after this in the same job has to find no foreign window in front
        c.said(no_notepad(before), 'Notepad closes without a question')
    t.answers(p, 'the picture goes on')


def state(p, what, parts):
    """the window by its line. The line about the block and the versions, as the program has put it together: with each of the parts, and it can be read"""
    line(p, STATE, 'the state of the network')
    s = t.window(p, c.NETWORK)
    found = []

    def looks():
        for _, b in t.memory(p, t.HEAP):
            for x in re.finditer(re.escape(parts[0].encode('utf-16-le')) + rb'(?:[^\0]\0|[^\0][\x01-\x20]){0,160}', b):
                words = x[0].decode('utf-16-le', 'replace')
                if all(y in words for y in parts):
                    found.append(words)
                    return True
        return time.sleep(0.5)
    t.step(p, what, looks, 40)
    print(f'    "{found[0]}"', flush=True)
    seen = []
    t.step(p, '  and it can be read on the screen', lambda: t.readable(found[0], seen) or time.sleep(0.5), 20)
    t.press(p, s, t.STATE_OK, 'ok')
    t.gone(p, c.NETWORK)


def with_a_node(rules, mine, aside):
    folder, port = t.as_setup_makes_it('own', rules)
    t.setting('kapi', str(port))
    t.setting('baslattigim', str(folder))
    p = t.picture()
    node = t.Node.__new__(t.Node)  # the one that the picture starts
    node.folder, node.port = folder, port
    t.step(p, 'its own node runs', node.status, 90)
    t.step(p, 'the picture hears it', lambda: t.NET in '\n'.join(t.menu_once(p)), 60)
    t.trial('the log of the picture', opens_the_log, p, LOG, t.log, 'open the log')
    t.trial('the log of the node', opens_the_log, p, NODE_LOG, folder / 'dugum.txt', "open the node's log")
    node.mines(True, mine)
    assert t.wait(lambda: node.height() >= 12, 90), 'the node finds no blocks'
    node.mines(False)
    time.sleep(8)  # the picture asks it every few seconds
    height, version = node.height(), t.jjnet('--version')
    number, commit = re.match(r'jjnet (\S+)', version)[1], re.search(r'commit ([0-9a-f]{10})', version)
    print(f'    {version.strip()}; block {height}', flush=True)
    words = {'tr': ('Blok ', ', kayıt '), 'en': ('Block ', ', commit ')}[t.language]
    c.said(bool(commit), 'the program says its commit', version)
    state(p, 'it says the block of the node, and the version', [f'{words[0]}{height} ', f'jjnet {number}{words[1]}{commit[1] if commit else ""}'])
    p = on_top_beside_a_node(p, aside)
    line(p, t.ICON + 9, 'close')
    t.press(p, t.window(p, t.CLOSING), t.STOP_NODE, 'the node stops too')
    t.ended(p, 'it closes', 60)
    t.setting('baslattigim', None)
    t.setting('kapi', None)


def without_a_node():
    p = t.picture('--ag', t.free_port())
    time.sleep(3)
    line(p, STATE, 'the state of the network')
    s = t.window(p, c.NETWORK)
    t.says(p, 'it says that there is no node', {'tr': 'JJ ağı bu bilgisayarda çalışmıyor. Başlat menüsündeki JJ ile aç.',
                                                 'en': 'The JJ network is not running on this computer. Start it with JJ in the Start menu.'}[t.language])
    t.press(p, s, t.STATE_OK, 'ok')
    t.gone(p, c.NETWORK)
    closes(p)


def all_trials():
    threading.Thread(target=t.watch, args=(8,), daemon=True).start()  # its step has 10 minutes
    t.language_of_the_program()
    t.close_all()
    words, aside = t.work / 'mine.txt', t.work / 'mine.json'
    words.write_text(t.jjnet(record={'parola': '', 'kalan': ['words'], 'sec': {}}))
    t.jjnet(record={'parola': t.PASSWORD, 'kalan': ['restore'], 'sec': {'file': str(words), 'keystore': str(aside), 'network': t.NET}})
    mine = t.jjnet(record={'parola': '', 'kalan': ['address', '0'], 'sec': {'keystore': str(aside)}}).strip()
    t.raw[mine] = json.loads(aside.read_text())['adresler'][0]
    rules = json.dumps(dict(network=t.NET, timedHeight=1, blockTime=1000, window=20, initialWork=256, scoreHeight=1, feeHeight=1, networkSigHeight=1, strictBlockHeight=1, transferHeight=1,
                            nameCommitHeight=1, swapHeight=1, blockLimitHeight=1, p2pEncryption='require'))
    for what, f, *more in (('smaller and larger', sizes), ('dragged, kept and put back', place), ('always on top', on_top), ('without a node', without_a_node), ('beside a node', with_a_node, rules, mine, aside)):
        t.trial(what, f, *more)
        t.close_all()
        ctypes.windll.kernel32.WritePrivateProfileStringW('pencere', 'ustte', None, str(t.ini))  # what is red in one trial is not taken into the next


if __name__ == '__main__':
    begun, at_first, t.tidy = time.time(), notepads(), tidy
    print("This shows: the icon's lines for size, place, always on top, the two logs and the state of the network do what they say. It does not show: the largest size, how the picture is drawn at\n"
          'another size, the wheel, the line for notices, the warnings of a node, a log that cannot be opened.', flush=True)
    try:
        t.trial('all', all_trials)
        t.trial('what was logged', t.nothing_swallowed)
    finally:
        t.tidy()
    print(f'all of it went well; {time.time() - begun:.0f} s' if not c.bad else f'{c.bad} did not')
    sys.exit(bool(c.bad))
