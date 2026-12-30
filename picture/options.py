"""options.py <jj.exe or jjnet.exe>: shows that the user's program has none of the trial paths.

Every option in jj.cpp is read; all but the allowed ones must not stand in the program as text, and must end it with code 2.
The word with which the program starts itself for the clipboard stands in it, and ends it with code 2 when anybody else says it.
"""
import pathlib
import re
import subprocess
import sys

ALLOWED = {'--demo', '--ag', '--izle-adres'}
if '--help' in sys.argv[1:] or len(sys.argv) != 2:
    print(__doc__.splitlines()[0])
    sys.exit(0 if '--help' in sys.argv[1:] else 2)
exe = pathlib.Path(sys.argv[1]).resolve()
if not exe.is_file():
    sys.exit(f'no such file: {sys.argv[1]!r}')
begin = [str(exe)] + (['picture'] if 'jjnet' in exe.name else [])
source = pathlib.Path(__file__).with_name('jj.cpp').read_text(encoding='utf-8')
clipboard = pathlib.Path(__file__).with_name('clipboard.h').read_text(encoding='utf-8')
own, = re.findall(r'panoSozu\(\) \{ return L"(--[a-z-]+)"', clipboard)  # the program gives it to itself, and to nobody else
options = set(re.findall(r'k == L"(--[a-z0-9-]+)"', source)) | set(re.findall(r'a\[i\], L"(--[a-z0-9-]+)"', source))
options |= set(re.findall(r'panoSonu\(\) \{ return L"(--[a-z-]+)"', clipboard))
forbidden = sorted(options - ALLOWED)
assert ALLOWED <= options and '--ended-on-the-way' in forbidden and '--onay-dene' in forbidden and '--takas-dene' in forbidden and len(forbidden) > 30, 'the options could not be read'
data, bad = exe.read_bytes(), []
if data[:2] != b'MZ':
    sys.exit(f'not a Windows program: {sys.argv[1]!r}')
standing = [option for option in forbidden if (option + '\0').encode('utf-16-le') in data]
if standing:  # a check build: it is not started, its options would do something
    sys.exit(f'{len(standing)} trial options stand in the program: {standing}')
for option in forbidden:
    for args in ([option, '1'], [option], ['--ag', '1', option, '1']):
        try:
            code = subprocess.run([*begin, *args], timeout=20).returncode
        except subprocess.TimeoutExpired:
            code = 'opened'
        if code != 2:
            bad.append(f'{args}: {code}')
for args in ([own], ['--ag', '1', own]):  # started by this script, with too few bytes for a text: if it were taken nevertheless, nothing would reach the clipboard, and the code would be 1
    try:
        code = subprocess.run([*begin, *args], input=b'by hand', timeout=20).returncode
    except subprocess.TimeoutExpired:
        code = 'opened'
    if code != 2:
        bad.append(f'{args}: {code}')
print(f'{len(forbidden) + 1} options tried:', 'all refused' if not bad else bad)
sys.exit(bool(bad))
