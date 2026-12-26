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
    services = asked("Get-Service WinDefend, WdNisSvc, wscsvc -ErrorAction SilentlyContinue | % { $h=@{} } { $h[$_.Name]=[string]$_.Status } { [pscustomobject]$h }")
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
    (folder / 'rules.json').write_text(json.dumps(dict(network='clean-windows', timedHeight=1, blockTime=1000, window=20, initialWork=256, p2pEncryption='require')))
    with socket.socket() as s:
        s.bind(('127.0.0.1', 0))
        port = s.getsockname()[1]
    out = open(work / 'node.txt', 'wb')
    p = subprocess.Popen([str(exe), 'node', '--port', str(port), '--data', str(folder), '--name', 'trial', '--discovery', '0', '--reward', address], stdout=out, stderr=out, stdin=subprocess.DEVNULL,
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


def double_click(source, work, mark):
    """through the desktop's own Explorer, as a double-click goes; without anything behind the name, so it opens what a new user sees"""
    folder = work / ('downloaded' if mark else 'not-marked')
    folder.mkdir()
    exe = pathlib.Path(shutil.copyfile(source, folder / 'jjnet.exe'))
    what = '3 with the mark of a download' if mark else '3 without the mark, to compare'
    if mark:
        with open(f'{exe}:Zone.Identifier', 'w', newline='') as f:
            f.write('[ZoneTransfer]\r\nZoneId=3\r\n')
        with open(f'{exe}:Zone.Identifier') as f:
            say(f'{what}: the mark on the file reads {f.read().split()}')
    ours = lambda: {i: p for i, p in running().items() if os.path.normcase(p) == os.path.normcase(str(exe))}  # noqa: E731
    before, screens = windows(), {i for i, p in running().items() if p.lower().endswith('smartscreen.exe')}
    begun, seen, started, asked_screen = time.time(), {}, None, None
    subprocess.Popen(['explorer.exe', str(exe)])
    pictures = [5, 25]
    while time.time() - begun < 30:
        now = time.time() - begun
        for h, x in windows().items():
            if h not in before and seen.get(h) != x:
                seen[h] = x
                say(f'{what}: after {now:.1f} s a new window: {x}')
        processes = running()
        if started is None and any(os.path.normcase(p) == os.path.normcase(str(exe)) for p in processes.values()):
            started = now
            say(f'{what}: after {now:.1f} s the program RUNS')
        if asked_screen is None and any(p.lower().endswith('smartscreen.exe') and i not in screens for i, p in processes.items()):
            asked_screen = now
            say(f'{what}: after {now:.1f} s the program of SmartScreen was started')
        if pictures and now > pictures[0]:
            shot(f'{"marked" if mark else "not-marked"}-{pictures.pop(0)}s')
        time.sleep(0.3)
    left = ours()
    say(f'{what}: IN SHORT: the program {"never ran" if started is None else f"ran after {started:.1f} s and " + ("still runs" if left else "had ended")}; new windows: {len(seen)}; '
        f'SmartScreen {"was started" if asked_screen is not None else "was already running" if screens else "was not started: that no warning came says nothing about a user"}; the file {"is there" if exe.exists() else "IS GONE"}')
    for i in left:
        subprocess.run(['taskkill', '/F', '/T', '/PID', str(i)], capture_output=True, creationflags=NO_WINDOW)
    time.sleep(2)


def main():
    if (os.environ.get('GITHUB_ACTIONS'), os.environ.get('RUNNER_ENVIRONMENT')) != ('true', 'github-hosted'):
        sys.exit('only on a computer that GitHub lends for one job')
    user.SetProcessDPIAware()
    threading.Timer(1500, lambda: (say('something took too long: the rest was not looked at'), os._exit(0))).start()
    source, work, tool = pathlib.Path(sys.argv[1]).resolve(), pathlib.Path(tempfile.mkdtemp(prefix='clean-windows-')), None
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
    for what, f in (('1', first), ('2', lambda: mining(exe, work, tool)), ('3', smartscreen), ('3', lambda: double_click(source, work, True)), ('3', lambda: double_click(source, work, False))):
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
