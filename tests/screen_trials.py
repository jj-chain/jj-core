"""screen_trials.py <jjnet.exe> --mouse --language tr|en: the finished file on other screens than the 1024x768 of a hosted runner, and on one that changes while the program runs.

What it proves, with the mouse and the program's own node:
- started at 1366x768 with 100 and 125 per cent, and at 1920x1080 with 100, 125 and 150: the menu, the window of the icon, the one of the network, the four rooms with each tab, the desk for swaps,
  the windows for a new wallet, for the last check and for closing are on the screen with every part that can be used, nothing lies over one, the main button and the way out can be read, and
  a payment goes through;
- the size falls (1920x1080 to 1366x768) while one of the four rooms, the desk or the last check is open, or while only the picture is there; it rises again with the room Amber, the desk, the last
  check or the picture alone. What is open then has the whole screen if it is a room, all of it can be used and left, and what is opened after that is as above;
- the scale rises from 100 to 150 per cent while a room is open: the same. For which scale the next window is made is written into the log.
KNOWN is empty. It held a fault of the program that these trials found on 27.12.2026: when the size fell, an open room kept the places of the larger screen, and its way out and three of the main
buttons were outside. It is mended in picture/edges.h (odaYeniEkran) and picture/panels.h (panelYeniEkran). What is put on this list is a warning beside each run and not red; what is on it and does
not occur is said to be mended, and has to be taken out of it.
KNOWN_AT_TIMES holds a fault that comes now and then: see there. It is a warning with its count and not red, and nothing is said in a run in which it did not come.
Limits, logged and not red. A program that runs does not notice another scale: from 100 to 150 per cent the window of the icon stays 380 wide, and started at 150 it has about 550. All of it can be
used, and a new start mends it.
What it does not prove:
- two screens, and a window that goes from one to the other;
- 175 per cent and more, screens above 1920x1080, and 150 per cent at 1366x768, which Windows does not offer there;
- a real screen with its driver, a lid that is closed, a remote session;
- a scale that its user changes in the settings of Windows: here it is changed by a call that Microsoft does not document;
- a size that changes while the window of the icon, of the network, for a new wallet or for closing is open, or a room in another tab than its first: the tabs are opened after the change;
- that it looks right: sizes, places and two texts for each room are looked at, not the drawing;
- that the Turkish wording can be read on other screens. The reader of the runners knows English only, and of "Dışarı çık" it makes "Dipri Gik": the way out is read in the English run alone. In
  Turkish the main buttons and the yes are held against what it makes of them, and nobody reads the rest.
Like picture_trials.py, whose hands and eyes it uses, it runs only on a computer that GitHub lends for one job. Exit code 0: all of it went well.
"""
import ctypes
import ctypes.wintypes as w
import json
import os
import struct
import subprocess
import sys
import threading
import time

u = ctypes.WinDLL('user32')
u.SetProcessDpiAwarenessContext.argtypes = [ctypes.c_void_p]
AWARE = u.SetProcessDpiAwarenessContext(-4)  # before clicks.py says less: otherwise Windows gives this program the places of a screen that is not there once the scale has changed

import picture_trials as t  # noqa: E402  (it stops here on any other computer)

c, user = t.c, t.user
STEPS = [100, 125, 150, 175, 200, 225, 250, 300, 350, 400, 450, 500]
START, LARGE, SMALL = (1024, 768), (1920, 1080), (1366, 768)
# the same for the program that makes the photos
SEES = "Add-Type -Namespace Jj -Name Screen -MemberDefinition '[DllImport(\"user32.dll\")] public static extern IntPtr SetThreadDpiAwarenessContext(IntPtr x);'; $null = [Jj.Screen]::SetThreadDpiAwarenessContext([IntPtr](-4))\n"
t.READER = t.READER.replace("$ErrorActionPreference = 'Stop'\n", "$ErrorActionPreference = 'Stop'\n" + SEES)
assert SEES in t.READER


def shot(n=[0]):
    """t.shot(), at any scale"""
    n[0] += 1
    width, height = size()
    try:
        subprocess.run(['powershell', '-NoProfile', '-Command', SEES + f"Add-Type -A System.Drawing;$b=New-Object Drawing.Bitmap {width},{height};[Drawing.Graphics]::FromImage($b).CopyFromScreen(0,0,0,0,$b.Size);"
                        f"$b.Save('{t.shots() / f'screen-{n[0]}.png'}')"], capture_output=True, timeout=60)
    except (OSError, subprocess.SubprocessError) as e:  # a picture less; what is red stays red for its own reason
        print('    no picture of the screen:', repr(e)[:200], flush=True)


t.shot = shot


# ---- the screen
class MODE(ctypes.Structure):  # DEVMODEW
    _fields_ = [('name', w.WCHAR * 32), ('v', w.WORD), ('dv', w.WORD), ('size', w.WORD), ('extra', w.WORD), ('fields', w.DWORD), ('x', w.LONG), ('y', w.LONG), ('turn', w.DWORD), ('fixed', w.DWORD),
                ('a', ctypes.c_short * 5), ('form', w.WCHAR * 32), ('px', w.WORD), ('bits', w.DWORD), ('width', w.DWORD), ('height', w.DWORD), ('flags', w.DWORD), ('hz', w.DWORD), ('rest', w.DWORD * 8)]


def size():
    return user.GetSystemMetrics(0), user.GetSystemMetrics(1)


def scale(to=None):
    """in per cent. As the settings of Windows do it: -3 asks, -4 sets, both counted from what Windows advises for this screen. None: Windows did not answer, as it can while the screen changes"""
    n, m = w.UINT(), w.UINT()

    def asked(what, answer):
        scale.said = f'{what}: {answer}'
        return answer == 0
    if not asked('GetDisplayConfigBufferSizes', u.GetDisplayConfigBufferSizes(2, ctypes.byref(n), ctypes.byref(m))):
        return None
    paths, modes = ctypes.create_string_buffer(72 * n.value), ctypes.create_string_buffer(64 * m.value)
    if not asked('QueryDisplayConfig', u.QueryDisplayConfig(2, ctypes.byref(n), paths, ctypes.byref(m), modes, None)) or not n.value:
        return None
    b = ctypes.create_string_buffer(struct.pack('<iI', -3, 32) + paths.raw[:12] + bytes(12), 32)
    if not asked('DisplayConfigGetDeviceInfo', u.DisplayConfigGetDeviceInfo(b)):
        return None
    low, now, _ = struct.unpack('<iii', b.raw[20:])
    if to:
        s = ctypes.create_string_buffer(struct.pack('<iI', -4, 24) + paths.raw[:12] + struct.pack('<i', STEPS.index(to) + low), 24)
        asked('DisplayConfigSetDeviceInfo', u.DisplayConfigSetDeviceInfo(s))
    return STEPS[now - low]


def for_new_programs():
    """the scale that a program gets which starts now. The jjnet.exe under trial asks Windows the same (GetDpiForSystem)"""
    r = subprocess.run([sys.executable, '-c', 'import ctypes as c; u = c.windll.user32; u.SetProcessDpiAwarenessContext.argtypes = [c.c_void_p]; u.SetProcessDpiAwarenessContext(-4); '
                        'print(u.GetDpiForSystem())'], capture_output=True, text=True, timeout=60)
    return round(int(r.stdout) / 0.96) if r.stdout.strip().isdigit() else r.stderr[-300:]


def screen(wanted, percent=100):
    if size() != wanted:
        m = MODE()
        m.size = ctypes.sizeof(m)
        assert u.EnumDisplaySettingsW(None, w.DWORD(0xFFFFFFFF), ctypes.byref(m))
        m.width, m.height, m.fields = *wanted, 0x180000
        answer = u.ChangeDisplaySettingsExW(None, ctypes.byref(m), None, 0, None)
        assert answer == 0, f'Windows does not change the screen to {wanted}: {answer}'
    for _ in range(4):
        if (now := t.wait(scale, 5)) == percent:
            break
        if now:
            scale(percent)
            t.wait(lambda: scale() == percent, 5)
    if not c.said(bool(t.wait(lambda: size() == wanted and scale() == percent, 15)), f'the screen has {wanted[0]}x{wanted[1]} at {percent} %', f'{size()} {scale()} %; {scale.said}'):
        raise t.Red
    if not c.said(bool(t.wait(lambda: for_new_programs() == percent, 15)), '  and a program that starts now gets that scale', f'{for_new_programs()}'):
        raise t.Red
    time.sleep(3)  # the programs hear of it, and the taskbar finds its place


# ---- looking
def rect(h):
    r = w.RECT()
    user.GetWindowRect(h, ctypes.byref(r))
    return r.left, r.top, r.right, r.bottom


def parts(h):
    """what can be seen of a window's parts, and is no more than text or a frame: {part: its place}"""
    out = {}

    def one(d, _):
        if user.IsWindowVisible(d) and (r := rect(d))[2] > r[0] and r[3] > r[1]:
            out[d] = r
        return True
    user.EnumChildWindows(h, t.EACH(one), 0)
    return out


WINDOW, OUTSIDE, COVERED, MISSING, UNREACHED = 'the window', 'outside', 'covered', 'missing', 'out of reach'
ACCOUNT, READER = t.PASS + 1, 0  # READER: where a room shows an answer. It is hidden while the list has lines, so it is never missing


def under_mouse(h, d, x, y):
    """is it this part that a press there meets? At a grey one Windows names the window that it is in"""
    at = user.WindowFromPoint(w.POINT(int(x), int(y)))
    return at == d or at == h and not user.IsWindowEnabled(d), at


def reached(h, d):
    return under_mouse(h, d, *t.middle(d))[0]


def numbers(h):
    return {user.GetDlgCtrlID(d): d for d in parts(h)}


def wrong(h):
    """{(part, what is wrong with it): in words}: not all of it on the screen, or under something else. Of what is on the screen five points are looked at"""
    width, height = size()
    out = {}
    for d, (left, top, right, bottom) in {h: rect(h), **parts(h)}.items():
        no = user.GetDlgCtrlID(d) if d != h else WINDOW
        name = f'{no} "{t.text(d)[:30] if not user.GetWindowLongPtrW(d, -16) & 0x20 else ""}" at {left},{top},{right},{bottom}'
        if left < 0 or top < 0 or right > width or bottom > height:
            out[no, OUTSIDE] = f'{name} is not all on the screen of {width}x{height}'
        left, top, right, bottom = max(left, 0), max(top, 0), min(right, width), min(bottom, height)
        if d != h and right > left and bottom > top:
            for x, y in ((0.5, 0.5), (0.2, 0.25), (0.8, 0.25), (0.2, 0.75), (0.8, 0.75)):
                met, at = under_mouse(h, d, left + (right - left) * x, top + (bottom - top) * y)
                if not met:
                    out[no, COVERED] = f'{name} lies under {t.whose(at)}'
                    break
    return out


# ---- what has to be there
NAMES = ['Amber', 'Turquoise', 'Green', 'Violet']  # for this file. t.TITLES has them as the program says them
FORMS = [  # picture/jobs.h: what each tab of each room has beside the tabs, the main button and the way out
    [{t.FIELD, t.FIELD + 1, t.PASS, ACCOUNT}, set(), set(), {t.SETTING, t.SETTING + 1, t.SETTING + 2}, set()],
    [{t.FIELD, t.FIELD + 1, t.PASS, ACCOUNT}, {t.PASS, ACCOUNT}],
    [{t.FIELD, t.FIELD + 1, t.FIELD + 2, t.PASS, ACCOUNT}, {t.PASS, ACCOUNT}],
    [{t.FIELD, t.PASS, ACCOUNT}, {t.FIELD + 1, t.FIELD + 2, t.PASS, ACCOUNT}, {t.PASS, ACCOUNT}, {t.FIELD, ACCOUNT}, {t.FIELD, t.FIELD + 1, t.PASS, ACCOUNT}]]
OF_THE_ICON = {t.ICON + n for n in (2, 3, 4, 5, 7, 8, 9, 10, 11, 13, 14, 20, 21, 22, 23)}
OF_THE_NETWORK = {t.STATE_OK, t.STATE_NET}
OF_THE_CLOSING = {t.KEEP_NODE, t.STOP_NODE, t.NOT_NOW}
OF_THE_LISTS = {t.SWAP[x] for x in ('offers', 'swaps', 'new', 'main', 'hide', 'a1')}  # the desk, before it is opened with the password
OF_THE_OFFER = {t.SWAP[x] for x in ('way', 'coin', 'a1', 'a2', 'a3', 'main', 'back')}


def of_the_room(n, k):
    return FORMS[n][k] | {t.TAB + x for x in range(len(FORMS[n]))} | {t.MAIN, t.LEAVE}


FALLS = ': the size falls while it is open'
KNOWN = {}  # {(the trial, the window): {a part of it that is outside of the screen: whether the mouse still has to reach its middle}}
looked = {}  # what was found at the places of KNOWN: (what is there, what is outside, what the mouse reaches)
# The window of the network, opened by a click on the picture, does not get the keyboard: Windows refuses it. Esc does nothing then until its user clicks in the window, and so does this trial. Seen on
# 29.12.2026 on both servers in 19 of 152 programs just started, each time as the desktop had been clicked for the first time before, and in none of 390 other openings. A run has two such openings, so
# that it did not come does not tell that it is mended, and no run says so: who mends it takes it out of this list, and then it is red
NO_KEYBOARD = 'the window of the network has not got the keyboard'
KNOWN_AT_TIMES = {NO_KEYBOARD}
opened, refused = [], []  # the trial of each opening of that window by a click on the picture, and of each in which it had no keyboard
first_seen = {}  # {a window without a list above: the parts it had at the first screen}


def found(h, place, wanted):
    """(all that is wrong, what of it is new)"""
    bad, there, known = wrong(h), numbers(h), KNOWN.get(place, {})
    for x in wanted - there.keys():
        bad[x, MISSING] = f'{x} is not there, or has no size'
    for x in [x for x, kind in bad if kind == OUTSIDE and known.get(x)]:
        if x in there and not reached(h, there[x]):
            bad[x, UNREACHED] = f'the middle of {x} cannot be pressed'
    return bad, {k: v for k, v in bad.items() if k[1] != OUTSIDE or k[0] not in known}


def warn(title, what):
    print(f'::warning title={title}::{what}', flush=True)


def fits(p, h, what, wanted=None):
    """wanted: the parts it has to have. A red one does not end the trial: the rest of the window, and leaving it, are looked at too"""
    place = t.trial.now, what
    for _ in range(2):  # what is seen in the moment of a change is looked at once more
        c.until(p, lambda: not found(h, place, wanted or set())[1] and (before := parts(h)) and not time.sleep(0.4) and parts(h) == before, 8)
        there = numbers(h)
        bad, new = found(h, place, wanted if wanted is not None else first_seen.setdefault(what, set(there)))
        if not new:
            break
    lives = p.ended() is None and bool(there)
    if place in KNOWN and lives:
        looked[place] = set(there) | {WINDOW}, {x for x, kind in bad if kind == OUTSIDE}, {x for x, d in there.items() if reached(h, d)}
    if lives and bad and not new:
        print(f'KNOWN {what}: ' + '; '.join(bad.values()), flush=True)
        in_reach(h)
        return False
    good = c.said(lives and not new, f'{what}: all of it is there and on the screen, with nothing over it', f'NEW: {p.ended()} {len(there)} parts; ' + '; '.join(new.values()))
    if not good:
        in_reach(h)
        shot()
    return good


def say_what_is_known():
    """one warning for each trial, for GitHub shows ten of a step. And what is on the list and was not seen, though it was looked at. How many trials have met the fault"""
    met, mended = {}, []
    for place, known in KNOWN.items():
        if place not in looked:
            print(f'    not looked at: {place}', flush=True)  # its trial was red before that, and says so itself
            continue
        there, outside, reach = looked[place]
        if outside:
            met.setdefault(place[0], []).append(f'{place[1]}: ' + ', '.join(f'{x}{"" if known[x] is not False else " (no mouse reaches it)"}' for x in sorted(outside & known.keys(), key=str)))
        if gone := sorted((known.keys() & there) - outside - {READER}, key=str):
            mended.append(f'{place}: {gone} on the screen')
        if again := sorted(x for x in outside & reach if known.get(x) is False):
            mended.append(f'{place}: {again} in reach')
    for trial, where in met.items():
        warn('KNOWN fault of the program', f'{trial}; outside of the screen: ' + '; '.join(where))
    if mended:
        warn('mended', '; '.join(mended) + '. Take that out of KNOWN in tests/screen_trials.py')
    if refused:
        warn('KNOWN fault of the program', f'{NO_KEYBOARD} in {len(refused)} of {len(opened)} openings by a click on the picture: Esc does nothing until its user clicks in it')
    return len(met.keys() | set(refused))


def in_reach(h):
    """for the report: which of its parts the mouse can still press, by the middle of each as a user aims, and which not"""
    can, cannot = [], []
    for d, (left, top, right, bottom) in parts(h).items():
        words = t.text(d)[:24] if not user.GetWindowLongPtrW(d, -16) & 0x20 else 'password'
        (can if reached(h, d) else cannot).append(f'{user.GetDlgCtrlID(d)} "{words}" {left}-{right}, {top}-{bottom}')
    print(f'    the mouse reaches: {"; ".join(can)}\n    and does not reach: {"; ".join(cannot) or "none"}', flush=True)


def reads(h, no, what):
    d = user.GetDlgItem(h, no)
    left, top, right, bottom = rect(d)
    words, best = t.text(d), (0, '')
    n = len(t.plain(words))
    whole = lambda x: len(t.plain(x)) >= n - 1 - n // 12  # noqa: E731  of a label whose end is cut off the rest is alike enough
    for turned in (False, True, False, True):
        best = max(best, *((t.alike(words, x) if whole(x) else 0, x) for x in t.on_screen(left, top, right - left, bottom - top, turned)))
        if best[0] >= 0.85:
            break
    if not c.said(best[0] >= 0.85, f'  {what} can be read, to its end', f'"{words}", and there stands "{best[1]}" ({best[0]:.2f})'):
        shot()


# ---- hands
class Own(t.Node):
    """the node that the picture starts itself, in a folder as the setup makes it. So closing asks about it"""
    def __init__(self, rules):
        self.folder, self.port = t.as_setup_makes_it('own', rules)
        t.setting('kapi', str(self.port))
        t.setting('baslattigim', str(self.folder))


def opens(node, fresh=True):
    """fresh: the picture finds its place by itself, as at the first start. Otherwise it goes where it was"""
    if fresh:
        for x in ('x', 'y', 'olcek'):
            assert ctypes.windll.kernel32.WritePrivateProfileStringW('pencere', x, None, str(t.ini))
    p = t.picture()
    t.step(p, 'its own node runs', node.status, 90)
    return p


def as_large(i, percent):
    """is the window of the icon made for this scale? It is 380 units wide (picture/tray.h), and smaller only where it would be higher than the screen has room (panels.h, panelOlcek)"""
    left, top, right, bottom = rect(i)
    r, now = w.RECT(), (right - left) / 380
    user.SystemParametersInfoW(0x30, 0, ctypes.byref(r), 0)
    return abs(now - percent / 100) <= 0.02 or now < percent / 100 and abs(r.bottom - r.top - 24 - (bottom - top)) <= 6


def the_icon(p, percent, was=None):
    """its window. was: the scale at which the program was started, if it is another one now"""
    i = t.icon(p)
    fits(p, i, 'the window of the icon', OF_THE_ICON)
    print(f'    it is {rect(i)[2] - rect(i)[0]} wide and {rect(i)[3] - rect(i)[1]} high', flush=True)
    if was in (None, percent):
        c.said(as_large(i, percent), f'  and it is made for {percent} %', f'{rect(i)}')
    elif as_large(i, percent):
        warn('mended', f'a program that runs notices another scale now: started at {was} %, its window is made for {percent} %. Take the limit out of tests/screen_trials.py')
    else:
        c.said(as_large(i, was), f'  LIMIT: it is made for {was} % still, the scale of the start', f'{rect(i)}')
    return i


def by_the_icon(p, n, percent=100, was=None):
    """a room by its line in the window of the icon: it does not matter where the picture is"""
    i = the_icon(p, percent, was)
    t.press(p, i, t.ICON + 20 + n, f'the line of the room {t.TITLES[n]}')
    return t.arrived(p, t.window(p, t.ROOM), n)


def out_of(p, h, name, no, what, where):
    """with the mouse. If that cannot be it is red, unless KNOWN says that no mouse reaches it, and Esc is tried: whoever sits there has to come out of it"""
    ready = t.pressable(h, no)
    if d := c.until(p, ready, 6):
        t.press_at(*t.middle(d))
    else:
        if KNOWN.get((t.trial.now, where), {}).get(no) is False:
            print(f'    {what} cannot be pressed, which is known: Esc instead', flush=True)
        else:
            c.said(False, f'{what} can be pressed', f'NEW: at {rect(user.GetDlgItem(h, no))} lies {t.whose(user.WindowFromPoint(w.POINT(*t.middle(user.GetDlgItem(h, no)))))}')
            shot()
        t.key(0x1B)
    t.gone(p, name)
    t.answers(p, f'  {"the mouse" if d else "Esc"} leads out of it, and the program goes on')


def last_check(p, o, other, amount):
    t.tab(p, o, 0, 'send')
    t.fill(p, o, t.FIELD, other, 'recipient')
    t.fill(p, o, t.FIELD + 1, amount, 'amount')
    t.fill(p, o, t.PASS, t.PASSWORD, 'password')
    t.press(p, o, t.MAIN, 'send')
    return t.window(p, t.YES, 60)


# ---- the trials
def without_a_wallet(node, keystore, aside):
    keystore.unlink(missing_ok=True)
    p = opens(node)
    try:
        o = t.room(p, 0)
        t.press(p, o, t.MAIN, 'make a wallet')
        k = t.window(p, t.WALLET_WINDOW)
        fits(p, k, 'the window for a new wallet')
        t.press(p, k, t.WALLET['choose'], 'I have 24 words')
        time.sleep(0.8)
        fits(p, k, 'and its part for 24 words')
        t.press(p, k, t.WALLET['cancel'], 'back')
        time.sleep(0.8)
        if t.WALLET_WINDOW in c.windows(p.pid):
            t.press(p, k, t.WALLET['cancel'], 'give up')
        t.gone(p, t.WALLET_WINDOW)
    finally:
        p.stop()
        keystore.write_bytes(aside.read_bytes())


def ground(h):
    """a point of the window itself that the mouse meets, beside its parts"""
    left, top, right, bottom = rect(h)
    for y in range(top + 12, bottom - 12, 9):
        for x in range(left + 12, right - 12, 9):
            if user.WindowFromPoint(w.POINT(x, y)) == h:
                return x, y


def network(p):
    """the window of the network, opened by a click on the picture. It has the keyboard then: else Esc goes to somebody else, and it looks as if the window did not close"""
    with t.Keyboard() as k:
        h = t.clicked(p, lambda: c.click(t.body(p), False, True), c.NETWORK)
        has = c.until(p, lambda: user.GetForegroundWindow() == h, 5)
    opened.append(t.trial.now)
    more = f'the program is {p.pid}; the keyboard at each change: {k.seen}'
    # one that had it and lost it, or that is gone, is another fault
    if has or NO_KEYBOARD not in KNOWN_AT_TIMES or not user.IsWindow(h) or any(who.startswith(f'{c.NETWORK} ') for _, who in k.seen):
        c.said(bool(has), '  and it has the keyboard', more)
        return h
    refused.append(t.trial.now)
    print(f'KNOWN {NO_KEYBOARD}: {more}', flush=True)
    if at := ground(h):
        t.press_at(*at)
    c.said(bool(c.until(p, lambda: user.GetForegroundWindow() == h, 5)), '  a click in it gives it the keyboard', f'clicked at {at}; the keyboard is with {t.whose(user.GetForegroundWindow())}')
    return h


def dragged(p):
    """the picture is moved with the mouse: whoever had the keyboard has it after that"""
    t.press_at(size()[0] - 40, 40)
    time.sleep(0.5)
    b, r, before = t.body(p), w.RECT(), user.GetForegroundWindow()
    for way in (1, -1):  # and back again, by one of its lines: the JJ is not in the middle of the screen then
        x, y = c.place(b, way == 1)
        for _ in range(20):
            user.SetCursorPos(x, y)
            time.sleep(0.3)
            if user.WindowFromPoint(w.POINT(x, y)) == b:
                break
            x, y = c.place(b, way == 1)
        user.GetWindowRect(b, ctypes.byref(r))
        left = r.left
        user.mouse_event(0x2, 0, 0, 0, None)
        time.sleep(0.2)
        for k in range(1, 7):
            user.SetCursorPos(x + way * 10 * k, y)
            time.sleep(0.1)
        user.mouse_event(0x4, 0, 0, 0, None)
        time.sleep(0.5)
        after = user.GetForegroundWindow()
        user.GetWindowRect(b, ctypes.byref(r))
        c.said(way * (r.left - left) > 20 and after == before, 'the picture is dragged, and whoever had the keyboard has it again', f'moved by {r.left - left}; before {t.whose(before)}; after {t.whose(after)}')


def everything(node, other, percent):
    p = opens(node)
    try:
        t.step(p, 'it hears the node', lambda: t.NET in '\n'.join(t.menu_once(p)), 60)
        m, lines = t.menu(p)
        width, height, r, out = *size(), w.RECT(), []
        for i in range(len(lines)):
            if not user.GetMenuItemRect(None, m, i, ctypes.byref(r)) or r.left < 0 or r.top < 0 or r.right > width or r.bottom > height:
                out.append(f'"{lines[i]}" at {r.left},{r.top},{r.right},{r.bottom}')
        c.said(len(lines) > 3 and not out, 'each line of the menu is on the screen', f'{len(lines)} lines; {out}')
        t.key(0x1B)
        t.gone(p, c.MENU)
        fits(p, network(p), 'the window of the network', OF_THE_NETWORK)
        t.key(0x1B)
        t.gone(p, c.NETWORK)
        for _ in range(5 if percent == 100 else 0):  # a click between the pixels of the picture gives the keyboard to the desktop, and the next one opens the window: here on purpose
            t.press_at(size()[0] - 40, 40)
            network(p)
            t.key(0x1B)
            t.gone(p, c.NETWORK)
        if percent == 100:
            dragged(p)
        the_icon(p, percent)
        t.key(0x1B)
        t.gone(p, 'JJTepsi')
        for n, name in enumerate(t.TITLES):
            o = t.room(p, n)
            has, tabs = [k for k in range(5) if user.GetDlgItem(o, t.TAB + k)], range(len(FORMS[n]))
            c.said(has == list(tabs), f'{name} has {len(tabs)} tabs', f'{has}')
            for k in tabs[::-1]:  # the first one last: it is the one to go on with
                t.tab(p, o, k, f'{k + 1} of {name}')
                fits(p, o, f'{name}, tab {k + 1} of {len(tabs)}', of_the_room(n, k))
            reads(o, t.MAIN, 'the main button')
            if t.language == 'en':
                reads(o, t.LEAVE, 'the way out')
            if n == 0:
                before, amount = node.has(other), {'tr': '1,5', 'en': '1.5'}[t.language]
                y = last_check(p, o, other, amount)
                fits(p, y, 'the last check', {t.YES_NO, t.YES_DO})
                reads(y, t.YES_DO, 'its yes')
                t.agree(p, o, amount)
                t.by_block(p, node, 'the payment arrives', lambda: node.has(other) == before + 150000000)
                t.tab(p, o, 4, 'swaps')
                t.press_until(p, o, t.MAIN, 'the desk', lambda: t.DESK in c.windows(p.pid))
                d = t.window(p, t.DESK)
                for x in ('swaps', 'offers', 'new', 'back'):  # beside the form for a new offer the lists have no button: the way back comes first
                    old = user.GetDlgItem(d, t.SWAP[x])
                    t.press(p, d, t.SWAP[x], f'{x} of the desk')
                    t.step(p, '  and the desk is made anew for it', lambda: not user.IsWindow(old))  # swaps.h, takasKur: all its parts, each time
                    fits(p, d, f'the desk, {x}', OF_THE_OFFER if x == 'new' else OF_THE_LISTS)
                t.press(p, d, t.SWAP['hide'], 'close the desk')
                t.gone(p, t.DESK)
            t.leave(p, o)
        t.press(p, t.icon(p), t.ICON + 9, 'close')
        k = t.window(p, t.CLOSING)
        fits(p, k, 'the window for closing', OF_THE_CLOSING)
        t.press(p, k, t.KEEP_NODE, 'the node stays')
        t.ended(p, 'it closes')
    finally:
        p.stop()


def while_open(node, other, what, n, first, then):
    """what: a room, the desk or the last check. n: the room. The screen changes from the first to the then while it is open"""
    screen(*first)
    p = opens(node)
    scales = then[1], first[1]
    try:
        o = by_the_icon(p, n, first[1])
        if what == 'desk':
            t.tab(p, o, 4, 'swaps')
            t.press_until(p, o, t.MAIN, 'the desk', lambda: t.DESK in c.windows(p.pid))
            h, name, no, back, wanted = t.window(p, t.DESK), t.DESK, t.SWAP['hide'], 'the way out of the desk', OF_THE_LISTS
        elif what == 'last check':
            h, name, no, back, wanted = last_check(p, o, other, '1'), t.YES, t.YES_NO, 'the no', {t.YES_NO, t.YES_DO}
        else:
            h, name, no, back, wanted = o, t.ROOM, t.LEAVE, 'the way out', of_the_room(n, 0)
        after = f'{what}, after' if h != o else 'tab 1, after'
        before = node.has(other)
        fits(p, h, f'{what}, before', wanted)
        screen(*then)
        t.answers(p, 'the program heard of it and goes on')
        print(f'    {what}: {rect(h)} on a screen of {size()}', flush=True)
        if h == o:
            c.said(bool(c.until(p, lambda: rect(h) == (0, 0, *size()), 5)), 'the room has the whole screen', f'{rect(h)} of {size()}')
        fits(p, h, after, wanted)
        if h == o:  # its other tabs, and the first one again
            for k in [*range(1, len(FORMS[n])), 0]:
                if KNOWN.get((t.trial.now, after), {}).get(t.TAB + k) is False:
                    print(f'    tab {k + 1} is KNOWN to be out of reach: not opened', flush=True)
                    continue
                t.tab(p, o, k, f'{k + 1} of {t.TITLES[n]}')
                fits(p, o, f'tab {k + 1}, after', of_the_room(n, k))
        out_of(p, h, name, no, back, after)
        if h != o:
            fits(p, o, 'the room below it', of_the_room(0, 4 if what == 'desk' else 0))
            out_of(p, o, t.ROOM, t.LEAVE, 'the way out', 'the room below it')
        for m in sorted({n, 1}):
            o = by_the_icon(p, m, *scales)
            fits(p, o, f'{t.TITLES[m]}, opened after it', of_the_room(m, 0))
            c.said(rect(o) == (0, 0, *size()), '  and it has the whole screen', f'{rect(o)} of {size()}')
            reads(o, t.MAIN, 'the main button')
            t.leave(p, o)
        c.said(node.has(other) == before, 'nothing was sent')
    finally:
        p.stop()


def picture_alone(node):
    """the size falls and rises again. Then the line of the icon that puts the picture back on the wallpaper, and a room by the mouse on the picture"""
    screen(LARGE)
    p = opens(node)
    try:
        for wanted in (SMALL, LARGE, SMALL):
            screen(wanted)
            t.answers(p, 'the picture goes on')
            left, top, right, bottom = rect(t.main_window(p))
            c.said(left < wanted[0] and top < wanted[1] and right > 0 and bottom > 0, 'some of it is on the screen', f'{left},{top},{right},{bottom}')
            t.press(p, t.icon(p), t.ICON + 3, 'back on the wallpaper')
            t.key(0x1B)  # that window stays open: it is a setting
            t.gone(p, 'JJTepsi')
            time.sleep(3)
            o = t.room(p, 1)
            fits(p, o, f'{t.TITLES[1]}, by the mouse on the picture', of_the_room(1, 0))
            t.leave(p, o)
        p.stop()
        for x, there in (('x', 1700), ('y', 900)):  # as dragged there on the larger screen. The smaller one ends at 1366 and 768
            assert ctypes.windll.kernel32.WritePrivateProfileStringW('pencere', x, str(there), str(t.ini))
        p = opens(node, fresh=False)
        left, top, right, bottom = rect(t.main_window(p))
        c.said(0 < (left + right) // 2 < SMALL[0] and 0 < (top + bottom) // 2 < SMALL[1], 'started with a place of the larger screen, its middle is on this one', f'{left},{top},{right},{bottom}')
        o = by_the_icon(p, 0)
        fits(p, o, f'{t.TITLES[0]}, after that start', of_the_room(0, 0))
        t.leave(p, o)
    finally:
        p.stop()


def all_trials():
    threading.Thread(target=t.watch, daemon=True).start()

    def wallet(who):
        words, aside = t.work / f'{who}.txt', t.work / f'{who}.json'
        words.write_text(t.jjnet(record={'parola': '', 'kalan': ['words'], 'sec': {}}))
        t.jjnet(record={'parola': t.PASSWORD, 'kalan': ['restore'], 'sec': {'file': str(words), 'keystore': str(aside), 'network': t.NET}})
        address = t.jjnet(record={'parola': '', 'kalan': ['address', '0'], 'sec': {'keystore': str(aside)}}).strip()
        t.raw[address] = json.loads(aside.read_text())['adresler'][0]
        return address, aside
    (mine, aside), (other, _) = wallet('mine'), wallet('other')
    keystore = t.home / 'cuzdanlar' / f'{t.NET}.json'
    keystore.parent.mkdir(parents=True, exist_ok=True)
    keystore.write_bytes(aside.read_bytes())
    t.language_of_the_program()
    t.close_all()
    node = Own(json.dumps(dict(network=t.NET, timedHeight=1, blockTime=1000, window=20, initialWork=256, scoreHeight=1, feeHeight=1, networkSigHeight=1, strictBlockHeight=1, transferHeight=1,
                               nameCommitHeight=1, swapHeight=1, blockLimitHeight=1, p2pEncryption='require')))
    p = opens(node)
    node.mines(True, mine)
    t.step(p, 'the wallet has JJ', lambda: node.has(mine) >= 20 * 10 ** 8, 90)
    p.stop()

    def on(wanted, percent):
        screen(wanted, percent)
        t.trial(f'  no wallet, {wanted[0]}x{wanted[1]} at {percent} %', without_a_wallet, node, keystore, aside)
        t.close_all()
        everything(node, other, percent)
    for wanted, percent in ((LARGE, 100), (LARGE, 125), (LARGE, 150), (SMALL, 100), (SMALL, 125)):  # the first one shows what each window has (first_seen)
        t.trial(f'started at {wanted[0]}x{wanted[1]}, {percent} %', on, wanted, percent)
        t.close_all()
    falls, rises = ((LARGE, 100), (SMALL, 100)), ((SMALL, 100), (LARGE, 100))
    for what, n in (*((f'room {x}', n) for n, x in enumerate(NAMES)), ('desk', 0), ('last check', 0)):
        t.trial(what + FALLS, while_open, node, other, what, n, *falls)
        t.close_all()
        if n == 0:
            t.trial(f'{what}: the size rises while it is open', while_open, node, other, what, n, *rises)
            t.close_all()
    t.trial('the size changes while only the picture is there', picture_alone, node)
    t.close_all()
    t.trial('room Amber: the scale rises while it is open', while_open, node, other, 'room Amber', 0, (LARGE, 100), (LARGE, 150))
    t.close_all()


if __name__ == '__main__':
    begun = time.time()
    print('This shows: started at 1366x768 or 1920x1080 with 100 to 150 %, the windows of the program are on the screen and can be used, also when the\n'
          'size changes while a room, the desk or the last check is open. It does not show:\n'
          '- two screens; 175 % and more, 150 % at 1366x768; more than 1920x1080; a real screen with its driver, a lid that is closed, a remote session;\n'
          '- a change of the scale by the settings of Windows themselves: it is made by a call that is not documented;\n'
          '- a change while another window is open, or another tab of a room than its first; a rise with another room than Amber;\n'
          '- that it looks right, what a room draws below its button, and that the Turkish wording can be read there.', flush=True)
    known = 0
    try:
        c.said(bool(AWARE), 'this trial sees the screen as it is', f'{ctypes.get_last_error()}')
        t.trial('all', all_trials)
        known = say_what_is_known()
        t.trial('the screen of before', screen, START)
        t.trial('what was logged', t.nothing_swallowed)
    finally:
        t.tidy()
    print(f'nothing is wrong{f'; a known fault was met in {known} trials' if known else ''}; {time.time() - begun:.0f} s' if not c.bad else f'{c.bad} did not')
    sys.exit(bool(c.bad))
