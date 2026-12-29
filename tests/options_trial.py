"""Check that picture/options.py finds trial options in a file and in a program.

Run with python tests/options_trial.py. No program starts.
"""
import io
import pathlib
import re
import runpy
import subprocess
import tempfile
import types
from unittest import mock

FILE = pathlib.Path(__file__).resolve().parent.parent / 'picture' / 'options.py'


def run(content, name='jjnet.exe', answer=lambda args: 2):
    """options.py for a file with this content and this name. `answer` gets the arguments and gives the exit code of the program; None: it did not end"""
    started, out, end = [], io.StringIO(), None

    def program(command, timeout):
        args = command[1:]
        started.append(args)
        code = answer(args)
        if code is None:
            raise subprocess.TimeoutExpired(command, timeout)
        return types.SimpleNamespace(returncode=code)
    with tempfile.TemporaryDirectory() as folder:
        exe = pathlib.Path(folder) / name
        exe.write_bytes(content)
        with mock.patch('subprocess.run', program), mock.patch('sys.argv', ['options.py', str(exe)]), mock.patch('sys.stdout', out):
            try:
                runpy.run_path(str(FILE))
            except SystemExit as e:
                end = e.code
    return started, out.getvalue(), end


def a_program_without_trial_options():
    started, out, end = run(b'MZ')
    match = re.fullmatch(r'(\d+) options tried: all refused\n', out)
    assert match
    assert len(started) == 3 * int(match[1])
    assert all(args[0] == 'picture' for args in started)
    assert ['picture', '--onay-dene', '1'] in started
    assert ['picture', '--onay-dene'] in started
    assert ['picture', '--ag', '1', '--onay-dene', '1'] in started
    assert all('--demo' not in args and '--izle-adres' not in args for args in started)
    assert end == 0


def the_picture_as_a_program_of_its_own():
    started, _, _ = run(b'MZ', 'jj.exe')
    assert ['--onay-dene', '1'] in started
    assert all('picture' not in args for args in started)


def a_trial_option_in_the_file():
    started, _, end = run(b'MZ' + '--onay-dene\0'.encode('utf-16-le'))
    assert not started
    assert end == "1 trial options stand in the program: ['--onay-dene']"


def a_program_that_takes_a_trial_option():
    _, out, end = run(b'MZ', answer=lambda args: 0 if args == ['picture', '--takas-dene'] else 2)
    assert "['--takas-dene']: 0" in out
    assert 'all refused' not in out
    assert end == 1


def a_program_that_opens():
    _, out, end = run(b'MZ', answer=lambda args: None if args == ['picture', '--takas-dene'] else 2)
    assert "['--takas-dene']: opened" in out
    assert 'all refused' not in out
    assert end == 1


if __name__ == '__main__':
    a_program_without_trial_options()
    the_picture_as_a_program_of_its_own()
    a_trial_option_in_the_file()
    a_program_that_takes_a_trial_option()
    a_program_that_opens()
    print('options.py finds a trial option in the file, and one that the program takes')
