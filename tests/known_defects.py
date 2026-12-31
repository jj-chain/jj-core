"""known_defects.py: runs the tests that are marked #[ignore], but for the sweeps, and compares those that fail with the list below. A test that fails and is not in the list
is red, and so is one of the list that does not fail any more, is gone, or could not run: then the list or the program is wrong.
"""
import re
import subprocess
import sys

# None now. A test of a defect that is known and not mended yet is named here as program::test
KNOWN = set()
LIST = 'KNOWN in tests/known_defects.py'


def read(lines):
    """The result of each test, how many failed by the result lines, how often cargo says that a program failed, and which programs did not come to their end"""
    program, open_, results, failed, programs, cut = None, None, {}, 0, 0, []
    for x in lines:
        start = re.match(r'\s+Running (?:unittests )?(\S+) \(', x)
        if start or re.match(r'\s+Doc-tests ', x):
            if open_:
                cut.append(open_)
            program = open_ = re.split(r'[\\/]', start[1])[-1].removesuffix('.rs') if start else 'doc'
        elif x.startswith('test result: '):
            open_ = None
            m = re.search(r' (\d+) failed;', x)
            failed += int(m[1]) if m else 0
        elif re.match(r'error: (?:test|doctest) failed, to rerun pass', x):
            programs += 1
        # a doc-test is named by its file, item and line; a mark such as "- should panic" is no part of a name
        elif m := re.match(r'test (.+?)(?: - should panic| - compile(?: fail)?)? \.\.\. (ok|FAILED)', x):
            name = f'{program}::{m[1]}'
            # two programs can have one name: what failed once has failed
            if results.get(name) != 'FAILED':
                results[name] = m[2]
    return results, failed, programs, cut + ([open_] if open_ else [])


def wrong(lines, code, known=KNOWN):
    """What is not as it should be, one sentence each"""
    results, by_lines, programs, cut = read(lines)
    failed = {n for n, r in results.items() if r == 'FAILED'}
    found = [f'{p} did not come to its end' for p in cut]
    for n in sorted(failed - known):
        program, name = n.split('::', 1)
        where = f'--{program}' if program in ('lib', 'doc') else f'--test {program}'
        found.append(f'{n} fails, and it is none of the known defects ({LIST}): mend it. Alone it runs with: cargo test --release {where} -- --ignored --exact "{name}"')
    if not results and code:
        return found + [f'cargo test ended with {code} before a test ran']
    if not results:
        found.append('no test marked as ignored ran, or no line of them was understood')
    for n in sorted(known - failed):
        found.append(f'{n} does not fail any more: take it out of {LIST}, and its #[ignore] off' if n in results else f'{n} stands in {LIST} and did not run: if it is gone, take it out there')
    # cargo ends with 101 for a failed test, and also when something does not compile
    if code != (101 if failed else 0):
        found.append(f'cargo test ended with {code}, and {len(failed)} tests failed')
    # the known defects fail each time, so the exit code does not show a failure whose own line was not understood. These two numbers do
    if by_lines != len(failed):
        found.append(f'the result lines count {by_lines} failed tests, and {len(failed)} were found by their names')
    if programs != len({n.split('::')[0] for n in failed}):
        found.append(f'cargo names {programs} test programs that failed, and failed tests were found in {len({n.split("::")[0] for n in failed})}')
    return found


def said(lines, code, known=KNOWN):
    """What the tests said that fail and are not known, and without any test what cargo said"""
    results = read(lines)[0]
    names = {n.split('::', 1)[1] for n, r in results.items() if r == 'FAILED' and n not in known}
    parts, now = [], None
    for x in lines:
        if m := re.fullmatch(r'---- (.+) stdout ----', x):
            now = [m[1]] if m[1] in names else None
            if now:
                parts.append(now)
        elif x in ('failures:', 'successes:') or x.startswith('test result:'):
            now = None
        elif now is not None:
            now.append(x)
    if code and not results:
        at = [i for i, x in enumerate(lines) if re.match(r'error(\[\w+\])?:', x)]
        parts.append([lines[j] for j in sorted({j for i in at for j in range(i, min(i + 6, len(lines)))})])
    return ['\n'.join(p).strip() for p in parts if p]


def beside_the_run(text, most=4000):
    """As in cargo_test.py: whoever is not signed in at GitHub sees no log, only such lines, and of each the first 4096 characters"""
    if len(text) > most:
        text = text[:1500] + '\n[...]\n' + text[-(most - 1510):]
    print('::error::' + text.replace('%', '%25').replace('\r', '%0D').replace('\n', '%0A'), flush=True)


def own_trial():
    """The comparison itself, before it is relied on"""
    def run(*tests, end=True, of='tests/a.rs', failed=None, again=None):
        """What cargo prints for one program"""
        n = sum(x.endswith('FAILED') for x in tests) if failed is None else failed
        head = f'   Doc-tests {of}' if of == 'jj_core' else f'     Running {of} (x)'
        return [head, 'running 2 tests', *tests, *([f'test result: x. 0 passed; {n} failed; 0 ignored'] if end else []), *(['error: test failed, to rerun pass `x`'] if (n if again is None else again) else [])]
    bad, good, other = 'test bad ... FAILED', 'test good ... ok', 'test other ... FAILED'
    doc = 'test src/lib.rs - chain::{} (line {}) ... {}'
    end, listed, code_, count, programs = 'did not come to its end', 'does not fail any more', 'cargo test ended with', 'the result lines count', 'cargo names'
    new, gone = 'is none of the known defects', 'and did not run'
    for lines, code, why in [
        # as it should be: also with a mark behind the name, beside other programs, and with the path as Windows writes it
        (run(bad, good), 101, []), (run(bad.replace(' ...', ' - should panic ...'), good), 101, []),
        (run(good, of='unittests src/lib.rs') + run(bad) + run(doc.format('x', 12, 'ok'), of='jj_core'), 101, []),
        (run(bad, of='tests\\a.rs'), 101, []), (run(bad, of='unittests src/a.rs'), 101, []),
        # one more fails, or the known one not
        (run(bad, other), 101, [new]), (run(bad) + run(bad, of='tests/b.rs'), 101, [new]), (run('test bad ... ok'), 0, [listed]), (run(good), 0, [gone]),
        # a program that breaks off, before the next one, before the doc-tests and at the end
        (run(bad, end=False), 101, [end, count]), (run(good, end=False, of='tests/b.rs', again=1) + run(bad), 101, [end, programs]),
        (run(bad) + run(good, end=False, of='tests/b.rs') + run(of='jj_core'), 101, [end]),
        # cargo's own end
        ([], 101, [code_]), ([], 0, ['no test marked', gone]), (run(bad), 1, [code_]), (run(bad), 0, [code_]),
        # doc-tests of one file, and one test name in two programs of one name: what failed stays
        (run(bad) + run(doc.format('x', 12, 'FAILED'), doc.format('y', 14, 'ok'), of='jj_core'), 101, ['doc::src/lib.rs - chain::x (line 12) fails']),
        (run(bad) + run(other, of='tests/b.rs') + run('test other ... ok', of='src/bin/b.rs'), 101, [new]),
        # a failure whose line is not understood, and a program that breaks off behind its result line
        (run(bad, 'test other ... hello', 'FAILED', failed=2), 101, [count]), (run(bad) + run(good, of='tests/b.rs', again=1), 101, [programs]),
    ]:
        found = wrong(lines, code, {'a::bad'})
        assert len(found) == len(why) and all(any(w in f for f in found) for w in why), (lines, code, why, found)
    text = run(bad, other) + ['---- bad stdout ----', 'as always', '', '---- other stdout ----', 'it broke', '', 'failures:', '    other']
    assert said(text, 101, {'a::bad'}) == ['other\nit broke'] and said(['error[E1]: no', ' --> x'], 101) == ['error[E1]: no\n --> x']


def main():
    own_trial()
    # one pipe for both: "Running" and "error: test failed" come over stderr, "test result:" over stdout, and only in one pipe each stands where it belongs. In two, a program
    # seems not to have come to its end
    p = subprocess.Popen(['cargo', 'test', '--release', '--no-fail-fast', *sys.argv[1:], '--', '--ignored', '--skip', 'sweep'], stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    lines = []
    for raw in p.stdout:
        sys.stdout.buffer.write(raw)
        sys.stdout.buffer.flush()
        lines.append(raw.decode('utf-8', 'replace').rstrip())
    code = p.wait()
    found = wrong(lines, code)
    if found:
        beside_the_run('\n'.join(found))
        for x in said(lines, code)[:8]:  # GitHub shows ten of a step
            beside_the_run(x)
    else:
        print(f'the {len(KNOWN)} known defects fail as before, and no other test does')
    return 1 if found else 0


if __name__ == '__main__':
    sys.exit(main())
