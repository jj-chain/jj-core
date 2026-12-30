"""hard_end_trials.py <jjnet.exe> --mouse --language tr|en: the picture, its own node and whatever they have started are ended in the same moment, without being asked, and opened again.

What it proves, with the finished file, the mouse, and a second node as the only other one of a throwaway network:
- ended four times while it mines, at any moment: every block that the node had told of is on the disk; opened again by a double-click it asks nothing, reads at least those blocks from the
  disk and drops none, has the same chain, goes on mining for the same address, and has the same blocks as the other node in the end;
- ended when a payment has left and is in no block yet: the other node still has it, it comes back from there, and it is paid once;
- the same when no other node has it: the wallet has kept it and hands the very same one over again (handed-over.json); it is shown as waiting meanwhile, and paid once;
- ended right after the block with the payment: it stays paid, once. The wallet file is the same to the byte after all of it, and the same password opens it.
What it does not prove:
- a power cut: here Windows goes on and writes what the programs had handed to it. What is lost then, and a line that is cut off in the middle, is tried by tests/recovery.rs and
  tests/chain_file.rs on the files alone;
- an end in the middle of a write: one line in a second takes far less than a thousandth of it, so the four ends practically never meet one. tests/chain_file.rs and tests/recovery.rs carry that;
- an end in the middle of a purchase of a name, or of a swap;
- finality votes, and a network of more than two nodes;
- what the window shows about a payment that was handed over again: the commands of the wallet are asked here. Nor a payment that is older than a day, which goes again only by send-again.
Like picture_trials.py, whose hands and eyes it uses, it runs only on a computer that GitHub lends for one job. Exit code 0: all of it went well.
"""
import ctypes
import ctypes.wintypes as w
import json
import os
import random
import re
import sys
import threading
import time

import picture_trials as t  # it stops here on any other computer

c, JJ, FEE = t.c, 100_000_000, 100_000  # FEE: the least that this JJ network takes (src/chain.rs, MIN_FEE), and the window asks for no more
t.shots = lambda of=t.shots: (of() / 'hard-end').mkdir(exist_ok=True) or of() / 'hard-end'  # the trial before it in the same job numbers its photos from 1 too
KEYSTORE = t.home / 'cuzdanlar' / f'{t.NET}.json'
c.kernel.CreateJobObjectW.argtypes, c.kernel.CreateJobObjectW.restype = [ctypes.c_void_p, w.LPCWSTR], w.HANDLE
c.kernel.AssignProcessToJobObject.argtypes = [w.HANDLE, w.HANDLE]
c.kernel.TerminateJobObject.argtypes = [w.HANDLE, w.UINT]


def run_in_a_job(line, _run=c.run):
    """what a program of a job starts is in the job too: the node, and the program of the wallet"""
    p = _run(line)
    p.job = c.kernel.CreateJobObjectW(None, None)
    assert p.job and c.kernel.AssignProcessToJobObject(p.job, p.process), ctypes.get_last_error()
    return p


c.run = run_in_a_job


def double_click():
    """a console of its own and nothing on its command line: that is how the program knows a double-click (src/own_console.rs)"""
    before = c.IDLE
    c.IDLE |= 0x10  # CREATE_NEW_CONSOLE
    try:
        return t.picture(line=[str(t.exe)])
    finally:
        c.IDLE = before


class Own(t.Node):
    """the node that the picture starts itself, in a folder as the setup makes it, with the other node as its peer"""
    def __init__(self, rules, peer):
        self.folder, self.port = t.home / 'own', t.free_port()
        t.own_nodes.append((self.folder, self.port))
        self.folder.mkdir()
        (self.folder / 'rules.json').write_text(rules)
        (self.folder / 'join.json').write_text(json.dumps({'fromGenesis': True, 'node': {'port': str(self.port), 'mine': '0', 'peers': f'http://127.0.0.1:{peer.port}'}}))
        about = json.loads(t.jjnet('folder', '--data', self.folder))
        known = t.work / 'state' / 'JJ' / 'folders.json'
        known.parent.mkdir(parents=True, exist_ok=True)
        known.write_text(json.dumps({'\\\\?\\' + os.path.realpath(self.folder): {'by': 'setup', 'at': str(self.folder), 'digest': about['digest']}}))

    def at(self, height):
        """the hash of the block there, from the tip down"""
        s = self.status()
        h, n = s['tepe'], s['yukseklik']
        while n > height:
            b = t.ask(self.port, '/block/' + h)
            assert b, f'the node does not give block {n}'
            h, n = b['onceki'], n - 1
        return h

    def more(self, n):
        height = self.height()
        assert t.wait(lambda: self.height() >= height + n, 180), f'the node finds no blocks: {self.status()}'


def waiting(node, sender):
    """what this wallet has sent and is in no block yet; a node also has a record of its own there, for whom it mines. Silence is no empty list"""
    x = t.wait(lambda: x if isinstance(x := t.ask(node.port, '/pending'), list) else None, 30)
    assert x is not None, 'the node does not say what waits'
    return [y for y in x if y['gon'] == t.raw[sender]]


class HardEnd:
    def __init__(self, node, peer, mine, other, miner):
        self.node, self.peer, self.mine, self.other, self.miner, self.sent = node, peer, mine, other, miner, 0

    def waits(self, node=None):
        return waiting(node or self.node, self.mine)

    def money(self, address):
        """as the node says it. node.has() takes silence for 0"""
        x = t.wait(lambda: x if 'bakiye' in (x := t.ask(self.node.port, '/balance/' + t.raw[address])) else None, 60)
        assert x, 'the node does not say who has how much'
        return x['bakiye']

    def history(self):
        """what the wallet says about its payments to the other one: the first word of each line. "waiting", or the date of its block"""
        o = {'keystore': str(KEYSTORE), 'node': f'http://127.0.0.1:{self.node.port}'}
        return [x.split()[0] for x in t.jjnet(record={'parola': t.PASSWORD, 'kalan': ['history'], 'sec': o}).splitlines() if '  sent  ' in x and self.other in x]

    def ends(self, p):
        """all of it at once"""
        assert c.kernel.TerminateJobObject(p.job, 1), ctypes.get_last_error()
        c.said(p.ended(10000) == 1 and t.wait(lambda: not self.node.status(), 10) and bool(self.peer.status() or self.peer.p.poll() is not None), 'the picture and its node are ended', f'{p.ended()} {self.node.status()}')

    def said(self):
        """what the node has written so far. It goes on in the same file after a new start"""
        f = self.node.folder / 'dugum.txt'
        return f.read_text(encoding='utf-8', errors='replace') if f.exists() else ''

    def opens(self, height):
        """a double-click. Its node starts with it, and nothing is asked: (the picture, the first answer of the node). height: what it had told of before, 0 at the very first start"""
        before = len(self.said())
        p = double_click()
        first = t.step(p, 'its own node runs', self.node.status, 90)
        ready = t.step(p, 'it says how high the chain is that it has read from the disk', lambda: re.findall(r' ready .* height=(\d+) ', self.said()[before:]))
        odd = [x for x in self.said()[before:].splitlines() if 'stored blocks are not used' in x or 'cannot read back' in x]
        c.said(int(ready[-1]) >= height and not odd, f'at least block {height}, and none of its blocks was dropped', f'{ready} {odd}')
        time.sleep(16)  # it reads the list of its nodes every twelve seconds: a question about the folder would have come by then
        there = [x for x in c.windows(p.pid) if x != c.main and (x.startswith('JJ') or x == t.DIALOG)]
        c.said(not there, 'it asks nothing', f'{there}: {t.inside(p)}')
        return p, first

    def sends(self, p, whole):
        """a payment by the window, up to the yes"""
        amount = {'tr': f'{whole},5', 'en': f'{whole}.5'}[t.language]
        o = t.room(p, 0)
        t.fill(p, o, t.FIELD, self.other, 'recipient')
        t.fill(p, o, t.FIELD + 1, amount, 'amount')
        t.fill(p, o, t.PASS, t.PASSWORD, 'password')
        t.press(p, o, t.MAIN, 'send')
        t.agree(p, o, amount)
        return whole * JJ + JJ // 2

    def stays(self, had, amount, cost):
        """ten blocks later it is still paid once"""
        self.node.more(10)
        now = self.money(self.other) - had[1], had[0] - self.money(self.mine)
        c.said(now == (amount, cost), 'ten blocks later: paid once, with one fee', f'{now}, and not {(amount, cost)}')
        c.said(not self.waits(), 'and no payment waits any more', f'{self.waits()}')

    # ---- the parts
    def while_mining(self):
        p, _ = self.opens(0)
        self.node.mines(True, self.mine)
        for n in range(1, 5):
            self.node.more(3)
            time.sleep(random.random())
            told = self.node.status()
            self.ends(p)
            c.said(told['tepe'].encode() in (self.node.folder / 'zincir.jsonl').read_bytes(), f'end {n}, at block {told["yukseklik"]}: the last block that it had told of is on the disk', told['tepe'])
            p, first = self.opens(told['yukseklik'])
            c.said(first['yukseklik'] >= told['yukseklik'] and self.node.at(told['yukseklik']) == told['tepe'], 'it goes on from its chain', f'{told} {first}')
            t.step(p, 'and mines again, for the same address', lambda: (x := self.node.status()).get('mining') is True and x.get('odul') == t.raw[self.mine], 60)
        self.node.mines(True, self.miner)  # from here on only the payments move the money of the wallet
        self.node.more(2)
        self.node.mines(False)
        t.step(p, 'both nodes have the same blocks', lambda: self.node.status().get('tepe') == self.peer.status().get('tepe'), 90)
        self.p = p

    def on_its_way(self):
        """the other node has the payment, and mines nothing"""
        p, had = self.p, (self.money(self.mine), self.money(self.other))
        amount = self.sends(p, 1)
        t.step(p, 'the other node has the payment', lambda: len(self.waits(self.peer)) == 1, 60)
        height = self.node.height()
        self.ends(p)
        p, _ = self.opens(height)
        t.step(p, 'the payment has come back from the other node', lambda: len(self.waits()) == 1, 90)
        c.said((self.money(self.mine), self.money(self.other)) == had and self.history() == ['waiting'], 'it is not paid yet, and the wallet says that it waits', f'{self.history()}')
        self.node.mines(True, self.miner)
        t.by_block(p, self.node, 'it is paid', lambda: self.money(self.other) == had[1] + amount)
        self.stays(had, amount, amount + FEE)
        self.node.mines(False)
        self.p = p

    def nobody_has_it(self):
        t.step(self.p, 'both nodes have the same blocks', lambda: self.node.status().get('tepe') == self.peer.status().get('tepe'), 90)
        self.peer.stop()
        p, had, before = self.p, (self.money(self.mine), self.money(self.other)), len(self.history())
        amount = self.sends(p, 1)
        first = t.step(p, 'the payment waits', self.waits, 60)[0]
        c.said(len(h := self.history()) == before + 1 and h[0] == 'waiting', 'and the wallet says so', f'{h}')
        height = self.node.height()
        self.ends(p)
        p, _ = self.opens(height)
        h, w = self.history(), self.waits()  # in this order: the wallet looks, and hands over what the node does not have
        c.said((self.money(self.mine), self.money(self.other)) == had, 'nothing has left the wallet', f'{had}')
        c.said(w == [first] and len(h) == before + 1 and h[0] == 'waiting', 'the wallet has handed the payment over again: the very same one, and it is shown as waiting', f'{w} {h}')
        self.node.mines(True, self.miner)
        t.by_block(p, self.node, 'it is paid', lambda: self.money(self.other) == had[1] + amount)
        self.turns_up(first, 'the same one once more, after its block', 'seq')
        self.stays(had, amount, amount + FEE)
        self.p = p

    def turns_up(self, tx, what, why):
        answer = t.ask(self.node.port, '/tx', {'tx': tx})
        c.said(answer.get('sonuc') == why and tx not in self.waits(), f'{what}: it is not taken, "{why}"', f'{answer}')

    def right_after_its_block(self):
        """the node starts to mine, for somebody else, when the payment waits: so its block is the next one, and not one that came while the window was still used"""
        self.node.mines(False)
        p, had = self.p, (self.money(self.mine), self.money(self.other))
        amount = self.sends(p, 3)
        t.step(p, 'the payment waits', self.waits, 60)
        c.said(self.money(self.other) == had[1], 'it is not paid yet')
        for _ in range(3):  # not mines(): that looks first, and blocks come meanwhile
            answer = t.ask(self.node.port, '/mine', {'anahtar': (self.node.folder / 'kapi-anahtari.txt').read_text().strip(), 'on': True})
            if answer.get('mining') is True:
                break
            print(f'    the node did not say that it mines: {answer}', flush=True)
        end = time.time() + 90
        while self.node.has(self.other) != had[1] + amount and time.time() < end:  # no waiting between the looks: the end comes as soon as it is paid
            pass
        if self.node.has(self.other) != had[1] + amount:
            c.said(False, 'the payment is in a block', f'{self.node.status()}')
            raise t.Red
        at = self.node.height()
        self.ends(p)
        print(f'    ended at block {at}', flush=True)
        p, _ = self.opens(at)
        c.said((self.money(self.other) - had[1], had[0] - self.money(self.mine)) == (amount, amount + FEE), 'it is still paid', f'{had} {self.money(self.mine)} {self.money(self.other)}')
        t.step(p, 'the node mines again', lambda: self.node.status().get('mining') is True, 60)
        self.stays(had, amount, amount + FEE)
        c.said(len(h := self.history()) == 3 and 'waiting' not in h, 'the wallet has three payments, each once', f'{h}')
        self.node.mines(False)
        self.peer = t.Node(self.peer.folder, self.peer.port, '--mine', '0')
        t.step(p, 'the other node comes back and has the same blocks', lambda: self.node.status().get('tepe') == self.peer.status().get('tepe'), 120)
        t.press(p, t.icon(p), t.ICON + 9, 'close')
        t.press(p, t.window(p, t.CLOSING), t.STOP_NODE, 'the node stops too')
        t.ended(p, 'it closes in order', 60)


def all_trials():
    threading.Thread(target=t.watch, args=(20,), daemon=True).start()  # its step has 25

    def wallet(who, keystore):
        words = t.work / f'{who}.txt'
        words.write_text(t.jjnet(record={'parola': '', 'kalan': ['words'], 'sec': {}}))
        keystore.parent.mkdir(parents=True, exist_ok=True)
        t.jjnet(record={'parola': t.PASSWORD, 'kalan': ['restore'], 'sec': {'file': str(words), 'keystore': str(keystore), 'network': t.NET}})
        address = t.jjnet(record={'parola': '', 'kalan': ['address', '0'], 'sec': {'keystore': str(keystore)}}).strip()
        t.raw[address] = json.loads(keystore.read_text())['adresler'][0]
        return address
    mine, other, miner = wallet('mine', KEYSTORE), wallet('other', t.work / 'other.json'), wallet('miner', t.work / 'miner.json')
    t.language_of_the_program()
    rules = json.dumps(dict(network=t.NET, timedHeight=1, blockTime=1000, window=20, initialWork=256, scoreHeight=1, feeHeight=1, networkSigHeight=1, strictBlockHeight=1, transferHeight=1, nameCommitHeight=1,
                            swapHeight=1, blockLimitHeight=1, p2pEncryption='require'))
    folder = t.work / 'peer'  # not in the JJ folder: the picture would list it
    folder.mkdir()
    (folder / 'rules.json').write_text(rules)
    peer = t.Node(folder, t.free_port(), '--mine', '0')
    x, wallet_file = HardEnd(Own(rules, peer), peer, mine, other, miner), KEYSTORE.read_bytes()
    try:
        for what, f in (('ended while it mines', x.while_mining), ('ended with a payment on its way', x.on_its_way), ('ended with a payment that nobody else has', x.nobody_has_it),
                        ('ended right after the block of a payment', x.right_after_its_block)):
            if not t.trial(what, f):  # each goes on from what the one before left
                break
        c.said(KEYSTORE.read_bytes() == wallet_file, 'the wallet file is the same to the byte')
        cut = [y for y in (x.node.folder / 'dugum.txt').read_text(encoding='utf-8', errors='replace').splitlines() if 'was not whole' in y]
        print(f'    lines that an end had cut off, as the node said it: {len(cut)} {cut[:3]}. None is no proof: an end practically never meets a write', flush=True)
    finally:
        t.close_all()
        x.peer.stop()


if __name__ == '__main__':
    begun = time.time()
    print('This shows: the picture and its node are ended without being asked, while mining and around a payment, and the wallet, the chain and the payments are right after a new start. It does not show:\n'
          '- a power cut: Windows goes on here and writes what it was given (the files alone: tests/recovery.rs, tests/chain_file.rs);\n'
          '- an end in the middle of a write, which these practically never meet (tests/chain_file.rs, tests/recovery.rs), of a purchase or of a swap;\n'
          '- finality votes, and more than two nodes;\n'
          '- what the window shows about a payment that was handed over again, and one that is older than a day.', flush=True)
    try:
        t.trial('all', all_trials)
        t.trial('what was logged', t.nothing_swallowed)
    finally:
        t.tidy()
    print(f'all went well in {time.time() - begun:.0f} s' if not c.bad else f'{c.bad} did not')
    sys.exit(bool(c.bad))
