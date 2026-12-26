"""clean_windows.py <jjnet.exe>: what a Windows that never saw this program does with the finished file: what Defender says about it, before and while it mines on a
network of its own, and what a double-click does when the file carries the mark of a download.

A first look, not a test: it says what it finds, in lines that begin with CLEAN-WINDOWS, and always ends with 0. It changes no setting of Windows or Defender, and scans nothing
where Defender may send files to Microsoft. Only on a computer that GitHub lends for one job: it opens windows, and the program keeps its folder in the profile.
"""
import ctypes
import ctypes.wintypes as w
import json
import os
import pathlib
import re
import shutil
import socket
import subprocess
import sys
import tempfile
import threading
import time
import traceback
import urllib.request

NO_WINDOW, IDLE = 0x08000000, 0x40
user, kernel = ctypes.WinDLL('user32', use_last_error=True), ctypes.WinDLL('kernel32', use_last_error=True)
EACH = ctypes.WINFUNCTYPE(w.BOOL, w.HWND, w.LPARAM)
user.EnumWindows.argtypes = [EACH, w.LPARAM]
user.GetClassNameW.argtypes = user.GetWindowTextW.argtypes = [w.HWND, w.LPWSTR, ctypes.c_int]
user.IsWindowVisible.argtypes = [w.HWND]
kernel.OpenProcess.argtypes, kernel.OpenProcess.restype = [w.DWORD, w.BOOL, w.DWORD], w.HANDLE
kernel.QueryFullProcessImageNameW.argtypes = [w.HANDLE, w.DWORD, w.LPWSTR, ctypes.c_void_p]
kernel.CloseHandle.argtypes = [w.HANDLE]


def say(*what):
    print('CLEAN-WINDOWS', *what, flush=True)


def powershell(command, seconds=120):
    r = subprocess.run(['powershell', '-NoProfile', '-Command', "$ErrorActionPreference='Stop';[Console]::OutputEncoding=[Text.Encoding]::UTF8;" + command], capture_output=True, timeout=seconds, creationflags=NO_WINDOW)
    if r.returncode:
        raise OSError(r.stderr.decode('utf-8', 'replace').strip()[:300] or f'powershell ended with {r.returncode}')
    return r.stdout.decode('utf-8', 'replace').strip()


def asked(command):
    """an answer of PowerShell as a dictionary; what cannot be asked is said, and is no answer"""
    try:
        return json.loads(powershell(command + ' | ConvertTo-Json -Compress') or '{}')
    except (OSError, ValueError, subprocess.SubprocessError) as e:
        return {'cannot be asked': re.sub(r'\s+', ' ', str(e))[:300]}


def registry(path, name):
    import winreg
    try:
        with winreg.OpenKey(winreg.HKEY_LOCAL_MACHINE, path, 0, winreg.KEY_READ | winreg.KEY_WOW64_64KEY) as k:
            return winreg.QueryValueEx(k, name)[0]
    except OSError:
        return 'not set'


# ---- Defender
def defender():
    """its state; True if a scan can be made without a file leaving this computer"""
    services = asked("Get-Service | ? { $_.Name -in 'WinDefend','WdNisSvc','wscsvc' } | % { $h=@{} } { $h[$_.Name]=[string]$_.Status } { [pscustomobject]$h }")
    say('1 Defender, its services:', services)
    state = asked('Get-MpComputerStatus | select AMRunningMode,AMServiceEnabled,AntivirusEnabled,RealTimeProtectionEnabled,BehaviorMonitorEnabled,IoavProtectionEnabled,OnAccessProtectionEnabled,'
                  'AntivirusSignatureVersion,AntivirusSignatureAge,AMEngineVersion,IsTamperProtected')
    say('1 Defender, its state:', state)
    how = asked('Get-MpPreference | select MAPSReporting,SubmitSamplesConsent,PUAProtection,ExclusionPath,DisableRealtimeMonitoring,DisableIOAVProtection')
    say('1 Defender, its settings:', how)
    maps, sends = how.get('MAPSReporting'), how.get('SubmitSamplesConsent')
    if state.get('RealTimeProtectionEnabled') is not True:
        say('1 READ THIS: its protection in real time is not on here. That nothing stops the program on this computer says nothing about the computer of a user, where it is on')
    if how.get('PUAProtection') != 1:
        say('1 READ THIS: it is not set to look for unwanted programs (PUA), and that is the group in which miners are often put. A clean answer here does not cover that group; on a user\'s Windows it can be on')
    if maps == 0:
        say('1 READ THIS: it does not ask the cloud here (MAPS is off). On a user\'s Windows it does, and there an unknown file can be judged otherwise')
    quiet = maps == 0 or sends == 2  # MAPS off, or: never send a sample
    if not quiet:
        say(f'1 NO SCAN is made: Defender could send a file to Microsoft (MAPSReporting {maps}, SubmitSamplesConsent {sends})')
    return quiet


def scanner():
    data, files = pathlib.Path(os.environ['ProgramData']) / 'Microsoft/Windows Defender/Platform', pathlib.Path(os.environ['ProgramFiles']) / 'Windows Defender/MpCmdRun.exe'
    newest = sorted(data.glob('*/MpCmdRun.exe'), key=lambda f: [int(x) for x in re.findall(r'\d+', f.parent.name)])
    return newest[-1] if newest else files if files.exists() else None


def scan(tool, what, file):
    """with -DisableRemediation nothing is done to the file, its excluded folders count as well, and what it finds stands in the output and not in its list of threats"""
    t = time.time()
    r = subprocess.run([str(tool), '-Scan', '-ScanType', '3', '-File', str(file), '-DisableRemediation'], capture_output=True, timeout=600, creationflags=NO_WINDOW)
    out = (r.stdout + r.stderr).decode('mbcs', 'replace')
    threats = re.findall(r'(?m)^\s*Threat\s*:\s*(.+?)\s*$', out)
    said = 'found nothing' if r.returncode == 0 and not threats else f'FOUND {threats}' if threats else 'gave no clear answer'
    say(f'{what}: {said}; exit code {r.returncode} (0: nothing found, 2: found, or the scan went wrong), {time.time() - t:.0f} s')
    print('    ' + re.sub(r'\s*[\r\n]+\s*', ' | ', out.strip())[:900], flush=True)
    return r.returncode, threats


def scanner_works(tool, work):
    """the file with which every scanner is tried (EICAR): harmless text, that each of them has to report. Without it "found nothing" could also mean that nothing was looked at"""
    f = work / 'control' / 'eicar.txt'
    f.parent.mkdir()
    try:
        f.write_text('X5O!P%@AP[4\\PZX54(P^)7CC)7}$' + 'EICAR-STANDARD-' + 'ANTIVIRUS-TEST-FILE!$H+H*')
        code, threats = scan(tool, '1 the control file that must be found', f)
        if not threats:
            say('1 READ THIS: the control file was NOT found, so the scans of the program below say nothing')
    finally:
        shutil.rmtree(f.parent, ignore_errors=True)


def threat_list(when):
    n = asked('@(Get-MpThreatDetection).Count | % { [pscustomobject]@{detections=$_} }')
    say(f'{when} the list of threats of this Windows:', n, '' if n.get('detections') in (0, None) else asked('Get-MpThreatDetection | select -First 5 ThreatID,ProcessName,@{n="what";e={$_.Resources -join ";"}}'))


# ---- the node
def mining(exe, work, tool):
    """a node alone on a network of its own, on a free port; scanned while it mines and after"""
    env = {**os.environ, 'LOCALAPPDATA': str(work / 'state')}

    def jjnet(record):
        r = subprocess.run([str(exe)], input=json.dumps(record).encode(), capture_output=True, timeout=120, creationflags=NO_WINDOW, env={**env, 'JJ_INPUT': 'json'})
        assert r.returncode == 0, r.stderr[-300:]
        return r.stdout.decode()
    words, keys, folder = work / 'words.txt', work / 'keys.json', work / 'node'
    words.write_text(jjnet({'parola': '', 'kalan': ['words'], 'sec': {}}))
    jjnet({'parola': 'trial pass 1', 'kalan': ['restore'], 'sec': {'file': str(words), 'keystore': str(keys), 'network': 'clean-windows'}})
    address = jjnet({'parola': '', 'kalan': ['address', '0'], 'sec': {'keystore': str(keys)}}).strip()
    folder.mkdir()
    (folder / 'rules.json').write_text(json.dumps(dict(  # as in picture_trials.py
        network='clean-windows', timedHeight=1, blockTime=1000, window=20, initialWork=256, scoreHeight=1, feeHeight=1, networkSigHeight=1, strictBlockHeight=1, transferHeight=1, nameCommitHeight=1,
        swapHeight=1, blockLimitHeight=1, p2pEncryption='require')))
    with socket.socket() as s:
        s.bind(('127.0.0.1', 0))
        port = s.getsockname()[1]
    out = open(work / 'node.txt', 'wb')
    p = subprocess.Popen([str(exe), 'node', '--port', str(port), '--data', str(folder), '--name', 'trial', '--discovery', '0', '--rate', '4000', '--reward', address], stdout=out, stderr=out, stdin=subprocess.DEVNULL,
                         creationflags=NO_WINDOW | IDLE, env=env)

    def height():
        try:
            return json.loads(urllib.request.urlopen(f'http://127.0.0.1:{port}/status', timeout=5).read()).get('yukseklik', 0)
        except (OSError, ValueError):
            return 0
    try:
        end = time.time() + 120
        while height() < 5 and time.time() < end and p.poll() is None:
            time.sleep(1)
        first = height()
        say(f'2 the node mines: {first} blocks' if first >= 5 else f'2 the node did NOT mine: {first} blocks, ended {p.poll()}: ' + (work / 'node.txt').read_text(errors='replace')[-300:].replace('\n', ' | '))
        if first < 5:
            return  # the scans would say nothing about a program that mines
        if tool:
            scan(tool, '2 the program, while it mines', exe)
        time.sleep(30)
        say(f'2 half a minute later: {height()} blocks, the node {"still runs" if p.poll() is None else f"has ended with {p.poll()}"}, the file {"is there" if exe.exists() else "IS GONE"}')
    finally:
        p.kill()
        p.wait(20)
        out.close()
    if tool:
        scan(tool, '2 the program, after it mined', exe)
    threat_list('2')


# ---- the double-click
def program_of(pid):
    h, b, n = kernel.OpenProcess(0x1000, False, pid), ctypes.create_unicode_buffer(1000), w.DWORD(1000)
    if not h:
        return '?'
    try:
        return b.value if kernel.QueryFullProcessImageNameW(h, 0, b, ctypes.byref(n)) else '?'
    finally:
        kernel.CloseHandle(h)


def windows():
    """{handle: what a report says of it} of all that are shown"""
    out = {}

    def one(h, _):
        if user.IsWindowVisible(h):
            name, title, pid, r, cloaked = ctypes.create_unicode_buffer(100), ctypes.create_unicode_buffer(200), w.DWORD(), w.RECT(), w.DWORD()
            user.GetClassNameW(h, name, 100)
            user.GetWindowTextW(h, title, 200)
            user.GetWindowThreadProcessId(w.HWND(h), ctypes.byref(pid))
            user.GetWindowRect(w.HWND(h), ctypes.byref(r))
            ctypes.windll.dwmapi.DwmGetWindowAttribute(w.HWND(h), 14, ctypes.byref(cloaked), 4)
            if not cloaked.value:
                out[h] = f'{name.value} "{title.value}" of {pathlib.PureWindowsPath(program_of(pid.value)).name}, {r.right - r.left}x{r.bottom - r.top}'
        return True
    user.EnumWindows(EACH(one), 0)
    return out


def running():
    """{pid: path} of every process that can be asked"""
    ids, n = (w.DWORD * 4096)(), w.DWORD()
    ctypes.WinDLL('psapi').EnumProcesses(ids, ctypes.sizeof(ids), ctypes.byref(n))
    return {i: program_of(i) for i in ids[:n.value // 4] if i}


def shot(name):
    out = pathlib.Path(os.environ['RUNNER_TEMP']) / 'shots'
    out.mkdir(exist_ok=True)
    powershell('Add-Type -A System.Windows.Forms,System.Drawing;$s=[Windows.Forms.Screen]::PrimaryScreen.Bounds;$b=New-Object Drawing.Bitmap $s.Width,$s.Height;'
               f"[Drawing.Graphics]::FromImage($b).CopyFromScreen(0,0,0,0,$b.Size);$b.Save('{out / name}.png')")


def smartscreen():
    there = (pathlib.Path(os.environ['SystemRoot']) / 'System32' / 'smartscreen.exe').exists()
    now, policy = r'SOFTWARE\Microsoft\Windows\CurrentVersion', r'SOFTWARE\Policies\Microsoft\Windows\System'
    say('3 this Windows:', asked('Get-CimInstance Win32_OperatingSystem | select Caption,BuildNumber'), registry(r'SOFTWARE\Microsoft\Windows NT\CurrentVersion', 'InstallationType'))
    say(f'3 SmartScreen: its program is {"there" if there else "NOT there: this Windows has none to ask"}; SmartScreenEnabled: {registry(now + chr(92) + "Explorer", "SmartScreenEnabled")}; '
        f'policy EnableSmartScreen: {registry(policy, "EnableSmartScreen")}; UAC (EnableLUA): {registry(now + r"\Policies\System", "EnableLUA")}; '
        f'Smart App Control: {registry(r"SYSTEM\CurrentControlSet\Control\CI\Policy", "VerifiedAndReputablePolicyState")}; SEE_MASK_NOZONECHECKS: {os.environ.get("SEE_MASK_NOZONECHECKS", "not set")}')


def in_the_window(h, wanted=None):
    """what stands in a window that draws its parts itself (no messages reach them), by UI Automation: all their names, or the middle of the one that is wanted"""
    out = powershell('Add-Type -A UIAutomationClient,UIAutomationTypes;'
                     f'[Windows.Automation.AutomationElement]::FromHandle([IntPtr]{h}).FindAll([Windows.Automation.TreeScope]::Descendants,[Windows.Automation.Condition]::TrueCondition)'
                     ' | % { $c=$_.Current; $r=$c.BoundingRectangle; if ($c.Name -and $r.Width -gt 0 -and $r.Width -lt 10000) { "$([int]($r.X+$r.Width/2)) $([int]($r.Y+$r.Height/2)) $($c.Name -replace \'\\s+\',\' \')" } }; exit 0')
    parts = [x.split(' ', 2) for x in out.splitlines() if x.count(' ') >= 2]
    if wanted is None:
        return list(dict.fromkeys(x[2] for x in parts))
    return next(((int(x), int(y)) for x, y, name in parts if name.replace('\u2019', "'").strip() == wanted), None)


def press(what, h, name):
    """the mouse itself, as a user does it"""
    end = time.time() + 10
    while not (at := in_the_window(h, name)):
        if time.time() > end:
            say(f'{what}: "{name}" was NOT found in the window; there stands: {in_the_window(h)}')
            return False
        time.sleep(0.5)
    user.SetCursorPos(*at)
    time.sleep(0.3)
    for flag in 0x2, 0x4:
        user.mouse_event(flag, 0, 0, 0, None)
        time.sleep(0.05)
    say(f'{what}: "{name}" pressed')
    return True


def double_click(source, work, name, what, mark, anyway=False):
    """through the desktop's own Explorer, as a double-click goes; without anything behind the name, so it opens what a new user sees"""
    folder = work / name
    folder.mkdir()
    exe = pathlib.Path(shutil.copyfile(source, folder / 'jjnet.exe'))
    what = f'3 {what}'
    if mark:
        with open(f'{exe}:Zone.Identifier', 'w', newline='') as f:
            f.write('[ZoneTransfer]\r\nZoneId=3\r\n')
        with open(f'{exe}:Zone.Identifier') as f:
            say(f'{what}: the mark on the file reads {f.read().split()}')
    ours = lambda: [i for i, p in running().items() if os.path.normcase(p) == os.path.normcase(str(exe))]  # noqa: E731
    others = lambda n: {i for i, p in running().items() if p.lower().endswith(n)}  # noqa: E731
    before, screens, browsers = windows(), others('smartscreen.exe'), others('msedge.exe')
    begun, seen, started, asked_screen, warning, pressed, page = time.time(), {}, None, None, None, False, False
    subprocess.Popen(['explorer.exe', str(exe)])
    pictures, end = [5, 25], begun + 30
    while time.time() < end:
        now = time.time() - begun
        for h, x in windows().items():
            if h not in before and seen.get(h) != x:
                seen[h] = x
                page = page or 'JJ setup' in x or 'JJ kurulum' in x
                say(f'{what}: after {now:.1f} s a new window: {x}')
                if warning is None and x.startswith('ApplicationFrameWindow') and ' of explorer.exe' in x:
                    warning = h
        if started is None and ours():
            started = now
            say(f'{what}: after {now:.1f} s the program RUNS{" (after Run anyway)" if pressed else ""}')
        if asked_screen is None and others('smartscreen.exe') - screens:
            asked_screen = now
            say(f'{what}: after {now:.1f} s the program of SmartScreen was started')
        if warning and anyway and not pressed:
            pressed = True
            time.sleep(2)  # it slides in
            say(f'{what}: the warning says: {in_the_window(warning)}')
            shot(f'{name}-1-warning')
            if press(what, warning, 'More info'):
                time.sleep(1.5)
                say(f'{what}: after More info it says: {in_the_window(warning)}')
                shot(f'{name}-2-more-info')
                press(what, warning, 'Run anyway')
            pictures, end = [time.time() - begun + 5, time.time() - begun + 25], time.time() + 30
        if pictures and now > pictures[0]:
            pictures.pop(0)
            shot(f'{name}-{"last" if not pictures else "first"}')
        time.sleep(0.3)
    left, still = ours(), warning is not None and warning in windows()
    say(f'{what}: IN SHORT: Windows {"WARNED first" if warning else "showed no warning"}; the program {"did NOT run" if started is None else f"RAN after {started:.1f} s and " + ("still runs" if left else "had ended")}; '
        f'its setup page {"came up in the browser" if page else "was not seen"}; the file {"is there" if exe.exists() else "IS GONE"}')
    if still:  # so that the next start is seen by itself
        say(f'{what}: the warning still stands there: {in_the_window(warning)}')
        press(what, warning, "Don't run")
        time.sleep(2)
        if warning in windows():
            say(f'{what}: READ THIS: the warning did not go; it stands in the pictures of the next start too')
    for i in left + sorted(others('msedge.exe') - browsers):  # only what this start has opened
        subprocess.run(['taskkill', '/F', '/T', '/PID', str(i)], capture_output=True, creationflags=NO_WINDOW)
    time.sleep(3)


def main():
    if (os.environ.get('GITHUB_ACTIONS'), os.environ.get('RUNNER_ENVIRONMENT')) != ('true', 'github-hosted'):
        sys.exit('only on a computer that GitHub lends for one job')
    user.SetProcessDPIAware()
    threading.Timer(1500, lambda: (say('something took too long: the rest was not looked at'), os._exit(0))).start()
    source, work, tool = pathlib.Path(sys.argv[1]).resolve(), pathlib.Path(os.path.realpath(tempfile.mkdtemp(prefix='clean-windows-'))), None  # the long path: Windows names a running program by it, and TEMP is a short one here
    exe = pathlib.Path(shutil.copyfile(source, work / 'jjnet.exe'))

    def first():
        nonlocal tool
        if defender():
            tool = scanner()
            say('1 its scanner:', tool or 'NOT there: no scan is made')
        if tool:
            scanner_works(tool, work)
            scan(tool, '1 the program, never run here', exe)
        threat_list('1')
    for what, f in (('1', first), ('2', lambda: mining(exe, work, tool)), ('3', smartscreen),
                    ('3', lambda: double_click(source, work, 'marked', 'with the mark of a download', True)),
                    ('3', lambda: double_click(source, work, 'not-marked', 'without the mark, to compare', False)),
                    ('3', lambda: double_click(source, work, 'run-anyway', 'with the mark, More info and Run anyway', True, True))):
        try:
            f()
        except Exception as e:  # a first look: what broke is said, and the next part goes on
            say(f'{what} THIS PART BROKE, so it says nothing: {type(e).__name__}: {str(e)[:200]}')
            traceback.print_exc()
    say('that was all')
    sys.stdout.flush()
    os._exit(0)


if __name__ == '__main__':
    main()
