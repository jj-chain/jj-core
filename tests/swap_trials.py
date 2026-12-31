"""swap_trials.py <jjnet.exe> <jj.exe> --mouse --language tr|en: a swap after the yes, by the window, the mouse and the keyboard, up to the money on both sides.

What it proves: the wallet and the node are the finished file, the ones people get, and they do a whole swap. In the picture's desk an offer is placed, another wallet takes it, the
desk is told yes twice, both sides lock, both take theirs, both balances are right on both chains, and the desk says that the swap is complete. Then the same with the picture closed
between the two locks and opened again, and an offer whose taker never locks: nothing leaves the picture's wallet.
What it does not prove:
- the window is a trial build, jj.exe, made of the same source with the trial options: only that one can be told to ask another node of the other chain (--takas-ek). That the
  finished window hands its own node of the other chain to the wallet is not shown; picture/options.py sees to it that the finished file refuses the option.
- the other chain is a stand-in on this computer (nimiq_stand_in.py): it reads the real bytes, keeps the rules of the locks, counts the fee and looks at the start height, but it checks no
  signature and not whose key signed, and it is not Nimiq.
- what was locked and nobody takes comes back, the coins of the other chain after two hours and the JJ after a day: nobody waits for that here. tests/swap_*.rs do it with a clock of their own.
- that the 24 words of a new wallet can be seen: tried nowhere, since their window is kept out of every photo.
Like picture_trials.py, whose hands and eyes it uses, it runs only on a computer that GitHub lends for one job. Exit code 0: all of it went well.
"""
import json
import pathlib
import re
import shutil
import socket
import subprocess
import sys
import threading
import time

import nimiq_stand_in
import picture_trials as t  # it stops here on any other computer

c, NIM, JJ = t.c, 100_000, 100_000_000
WANTED, GIVEN, FEE = 2 * JJ, 10 * NIM, 100_000  # FEE: the least that this JJ network takes (src/chain.rs, MIN_FEE), and nothing here asks for more
REAL = 'rpc.testnet.nimiqwatch.com'  # whom the wallet asks about the other chain when it is told nobody (src/wallet_cli.rs, other_chain)
window_of_trials = pathlib.Path([a for a in sys.argv[1:] if not a.startswith('--')][1]).resolve()
OPTION = '--takas-ek\0'.encode('utf-16-le')


def logged(tr, en):
    return len(re.findall(f'(?:{tr}|{en})', t.written()))


def on_the_desk(p, what, sentences):
    """a sentence of the desk, read from the screen alone. t.says() looks for it in what the program has put together too; these it draws as they stand in its file, where they always are"""
    seen = []
    t.step(p, what, lambda: t.readable(sentences[t.language], seen) or time.sleep(0.5), 60)


class Relay:
    """hands on to the node what the wallet asks it, and counts how often the wallet looks at the takes of its address: once in each round of the desk (src/wallet_cli/takes.rs, round)"""
    def __init__(self, port, address):
        self.port, self.looks, self.line = port, 0, f'GET /takes/{address} '.encode()
        self.door = socket.create_server(('127.0.0.1', 0))
        self.url = f'http://127.0.0.1:{self.door.getsockname()[1]}'
        threading.Thread(target=self.opens, daemon=True).start()

    def opens(self):
        while True:
            try:
                s = self.door.accept()[0]
            except OSError:  # stop()
                return
            threading.Thread(target=self.one, args=(s,), daemon=True).start()

    def one(self, s):
        try:
            with s, socket.create_connection(('127.0.0.1', self.port), 10) as node:
                s.settimeout(60)
                node.settimeout(60)
                asked = b''
                while b'\r\n\r\n' not in asked and (x := s.recv(65536)):
                    asked += x
                head, _, body = asked.partition(b'\r\n\r\n')
                length = re.search(rb'(?i)\r\ncontent-length: *(\d+)', head)
                while length and len(body) < int(length[1]) and (x := s.recv(65536)):
                    asked, body = asked + x, body + x
                node.sendall(asked)
                while x := node.recv(65536):
                    s.sendall(x)
            self.looks += asked.startswith(self.line)  # once it has its answer
        except OSError:  # for the wallet a node that does not answer
            pass

    def stop(self):
        self.door.close()


class Taker:
    """the other wallet: the finished file in a console, as somebody at the other end would use it"""
    def __init__(self, name, node, mine, keystore, coin):
        self.heard = t.work / f'taker-{name}.txt'
        with open(self.heard, 'wb') as f:
            self.p = subprocess.Popen([str(t.exe), 'offer-take', mine, '--keystore', str(keystore), '--node', f'http://127.0.0.1:{node.port}', '--nimiq', coin.url], stdin=subprocess.PIPE, stdout=f, stderr=f,
                                      creationflags=t.NO_WINDOW, env={k: v for k, v in t.os.environ.items() if k != 'JJ_INPUT'})
        self.types(t.PASSWORD, 'yes')

    def types(self, *lines):
        self.p.stdin.write(''.join(x + '\n' for x in lines).encode())
        self.p.stdin.flush()

    def said(self):
        return self.heard.read_text(encoding='utf-8', errors='replace')

    def stop(self):
        if self.p.poll() is None:
            self.p.kill()


def nimiq_address(name, keystore, coin):
    """where this wallet keeps its coins of the other chain, as the wallet itself says it. Asked of a copy: the question leaves a request in the folder of the keystore"""
    aside = t.work / f'asks-{name}' / keystore.name
    aside.parent.mkdir()
    shutil.copy(keystore, aside)
    said = t.jjnet(record={'parola': t.PASSWORD, 'kalan': ['swap-ask', '1', 'NIM-test', '1'], 'sec': {'keystore': str(aside), 'network': t.NET, 'node': NODE[0], 'nimiq': coin.url}})
    return re.search(r'address for this: (NQ\w{34})', said)[1]


NODE = ['']


class Swap:
    def __init__(self, node, coin, mine, other, sender, nim):
        self.node, self.coin, self.mine, self.other, self.sender, self.nim = node, coin, mine, other, sender, nim

    def jj(self, address):
        """as the node says it. node.has() takes silence for 0, and here that would be money that has gone"""
        x = t.wait(lambda: x if 'bakiye' in (x := t.ask(self.node.port, '/balance/' + t.raw[address])) else None, 60)
        assert x, 'the node does not say who has how much'
        return x['bakiye']

    def money(self):
        """(JJ, coins of the other chain) of the picture's wallet, and of the other one"""
        return tuple((self.jj(a), self.coin.has(n)) for a, n in zip((self.mine, self.other), self.nim))

    def picture(self, relay=None):
        """the trial build has no settings file (picture/window.h, ayarYolu): its language, too, is an option. relay: through which its desk asks the node"""
        more = f',"nimiq":"{self.coin.url}"' + (f',"node":"{relay.url}"' if relay else '')
        p = t.picture(line=[str(t.exe.with_name('jj.exe')), '--ag', str(self.node.port), '--dil', t.language, '--takas-ek', more])
        t.step(p, 'it hears the node', lambda: t.NET in '\n'.join(t.menu_once(p)), 60)
        o = t.room(p, 0)
        t.tab(p, o, 4, 'swaps')
        t.press_until(p, o, t.MAIN, 'the desk', lambda: t.DESK in c.windows(p.pid))
        return p, t.window(p, t.DESK)

    def open_desk(self, p, d):
        t.fill(p, d, t.SWAP['a1'], t.PASSWORD, 'the password of the desk')
        t.press(p, d, t.SWAP['main'], 'open the desk')
        t.control(p, d, t.SWAP['desk'], 'close the desk', 90)
        t.press(p, d, t.SWAP['swaps'], 'the swaps')

    def offered(self, name, relay=None):
        """the picture with an open desk, and somebody who takes its offer"""
        assert not self.node.offers(), 'an offer is left from before'
        p, d = self.picture(relay)
        t.press(p, d, t.SWAP['new'], 'new of the desk')
        t.press(p, d, t.SWAP['way'], 'the other way')
        for x, y in (('a1', '2'), ('a2', '10'), ('a3', t.PASSWORD)):
            t.fill(p, d, t.SWAP[x], y, f'{x} of the offer')
        t.press(p, d, t.SWAP['main'], 'place the offer')
        offer = t.step(p, 'the node has the offer', self.node.offers, 90)[0]
        c.said((offer['maker'], offer['jj'], offer['other'], offer['sells']) == (t.raw[self.mine], WANTED, GIVEN, False), 'it gives 10 and wants 2 JJ', f'{offer}')
        self.open_desk(p, d)
        return p, d, Taker(name, self.node, self.mine, self.sender, self.coin)

    def yes(self, p, d, taker, step, before, still=lambda: None):
        """the desk asks for this step, and gets the amount and the yes. still: looked at between the two, right before the press"""
        try:
            t.step(p, f'the desk asks: {step}', lambda: logged(rf'karar bekliyor \({step}\)', rf'waits for a decision \({step}\)') > before, 150)
        except t.Red:
            print('    who takes it:', taker.said()[-900:], flush=True)
            raise
        t.press(p, d, t.OFFER, 'the question')
        t.fill(p, d, t.SWAP['a1'], '10', 'the amount that is given')
        still()
        n = logged('takas: cevap evet', 'swap: answer yes')
        t.press(p, d, t.SWAP['main'], 'yes')
        t.step(p, 'the wallet has taken the yes', lambda: logged('takas: cevap evet', 'swap: answer yes') > n, 90)

    def asked(self, step):
        return logged(rf'karar bekliyor \({step}\)', rf'waits for a decision \({step}\)')

    def up_to_the_first_lock(self, name):
        """the first yes, and the other side locks its JJ"""
        first, second, had, sent = self.asked('ask-seller'), self.asked('lock-coins'), self.money(), len(self.coin.sent())
        p, d, taker = self.offered(name)
        self.takers.append(taker)
        self.yes(p, d, taker, 'ask-seller', first)
        n = t.step(p, 'who takes it is asked to lock the JJ', lambda: re.search(r'type: yes (\d+)', taker.said()), 90)
        c.said(self.money() == had and len(self.coin.sent()) == sent, 'nobody has locked anything yet', f'{had} {self.money()}')
        taker.types(f'yes {n[1]}')
        t.by_block(p, self.node, 'the JJ of the other side are locked', lambda: self.jj(self.other) < had[1][0])
        return p, d, taker, had, sent, second

    def to_the_end(self, p, d, taker, had, sent, second):
        """the second yes, and everything after it by itself"""
        def still():
            c.said(len(self.coin.sent()) == sent and self.coin.has(self.nim[0]) == had[0][1], 'asked, and before the second yes, the picture has locked nothing', f'{self.coin.sent()[sent:]}')
        over = logged('takas bitti: complete', 'swap over: complete')
        self.yes(p, d, taker, 'lock-coins', second, still)
        lock = t.step(p, 'its coins go into a lock', lambda: self.coin.sent()[sent:], 60)[0]
        terms = nimiq_stand_in.terms(bytes.fromhex(lock['recipientData']))
        hours = (terms['timeout'] / 1000 - time.time()) / 3600
        c.said((lock['from'], lock['value'], terms['sender'], terms['recipient'], terms['rounds']) == (self.nim[0], GIVEN, *self.nim, 1) and 1.9 < hours <= 2, 'as agreed: 10, for the other side, for two hours',
               f'{lock} {terms} {hours:.2f} h')
        t.step(p, 'the desk has the end of the swap', lambda: logged('takas bitti: complete', 'swap over: complete') > over, 180)
        on_the_desk(p, 'and says it', {'tr': 'Takas tamamlandı.', 'en': 'The swap is complete.'})
        t.step(p, 'the other side has heard of its end too', lambda: 'The swap is complete' in taker.said() and taker.p.poll() == 0, 90)
        now, moves = self.money(), self.coin.sent()[sent:]
        got, paid = now[0][0] - had[0][0], had[1][0] - now[1][0]
        print(f'    the picture: {got / JJ} JJ and {(now[0][1] - had[0][1]) / NIM} NIM-test; the other: {-paid / JJ} JJ and {(now[1][1] - had[1][1]) / NIM} NIM-test', flush=True)
        c.said((now[0][1] - had[0][1], now[1][1] - had[1][1]) == (-GIVEN, GIVEN) and [x['fee'] for x in moves] == [0, 0], 'of the other coin 10 went over, by one lock and one claim, without a fee', f'{had} {now} {moves}')
        c.said((WANTED - got, paid - WANTED) == (FEE, FEE), f'of the JJ 2 went over, and each side paid the fee of {FEE / JJ} JJ once', f'{had} {now}')

    takers = []

    def close(self, p):
        t.press(p, c.windows(p.pid)[t.DESK], t.SWAP['hide'], 'hide')
        t.gone(p, t.DESK)
        t.leave(p, c.windows(p.pid)[t.ROOM])
        t.press(p, t.icon(p), t.ICON + 9, 'close')
        t.ended(p, 'the picture closes, and asks nothing')

    def whole(self):
        at = self.up_to_the_first_lock('whole')
        self.to_the_end(*at)
        t.answers(at[0], 'after the swap')
        self.close(at[0])

    def closed_between(self):
        p, d, taker, *rest = self.up_to_the_first_lock('between')
        t.step(p, 'the desk asks for the coins', lambda: self.asked('lock-coins') > rest[2], 150)
        self.close(p)
        c.said(len(self.coin.sent()) == rest[1], 'closed between the two locks: no coin has left')
        rest[2] = self.asked('lock-coins')  # the new desk asks once more
        p, d = self.picture()
        self.open_desk(p, d)
        self.to_the_end(p, d, taker, *rest)
        self.close(p)

    def never_locks(self):
        """last: the request stays on the board for twenty minutes, and the same taker would be asked about it again"""
        first, second, had, sent = self.asked('ask-seller'), self.asked('lock-coins'), self.money(), len(self.coin.sent())
        relay = Relay(self.node.port, t.raw[self.mine])
        p, d, taker = self.offered('never', relay)
        self.takers.append(taker)
        self.yes(p, d, taker, 'ask-seller', first)
        t.step(p, 'who takes it is asked to lock the JJ, and does not', lambda: re.search(r'type: yes (\d+)', taker.said()), 90)
        on_the_desk(p, 'the desk says that nothing is locked', {'tr': 'Satıcının cevabı bekleniyor. Bir şey kilitlemedin.', 'en': "Waiting for the seller's answer. You have locked nothing."})
        begun, looks = time.time(), relay.looks
        t.step(p, 'the wallet of the desk has looked four times more what the others say', lambda: relay.looks >= looks + 4, 180)
        print(f'    that took {time.time() - begun:.0f} s', flush=True)
        c.said(self.money() == had and len(self.coin.sent()) == sent and self.asked('lock-coins') == second, 'nothing was locked, and the desk has not asked for it', f'{had} {self.money()} {self.coin.sent()[sent:]}')
        self.close(p)
        relay.stop()


def all_trials():
    threading.Thread(target=t.watch, daemon=True).start()
    found = {x[4][0] for x in socket.getaddrinfo(REAL, 443)}
    if not c.said(found <= {'127.0.0.1', '::1'}, 'the real node of the other chain cannot be reached from here', f'{REAL} is {found}'):
        raise t.Red
    trial = window_of_trials.read_bytes()
    c.said(OPTION in trial and OPTION not in t.exe.read_bytes(), 'the window is the trial build, and the finished file does not know its option')
    shutil.copy(window_of_trials, t.exe.with_name('jj.exe'))  # it takes the jjnet.exe beside it
    nimiq_stand_in.check()

    def wallet(name, keystore):
        words = t.work / f'{name}.txt'
        words.write_text(t.jjnet(record={'parola': '', 'kalan': ['words'], 'sec': {}}))
        keystore.parent.mkdir(parents=True, exist_ok=True)
        t.jjnet(record={'parola': t.PASSWORD, 'kalan': ['restore'], 'sec': {'file': str(words), 'keystore': str(keystore), 'network': t.NET}})
        address = t.jjnet(record={'parola': '', 'kalan': ['address', '0'], 'sec': {'keystore': str(keystore)}}).strip()
        t.raw[address] = json.loads(keystore.read_text())['adresler'][0]
        return address
    own, sender = t.home / 'cuzdanlar' / f'{t.NET}.json', t.work / 'other.json'
    mine, other, miner = wallet('mine', own), wallet('other', sender), wallet('miner', t.work / 'miner.json')
    folder = t.home / 'by-hand'
    folder.mkdir(parents=True)
    (folder / 'rules.json').write_text(json.dumps(dict(network=t.NET, blockTime=1000, window=20, initialWork=256, scoreHeight=1, feeHeight=1, networkSigHeight=1,
                                                       transferHeight=1, nameCommitHeight=1, swapHeight=1, p2pEncryption='require')))
    node = t.Node(folder, t.free_port(), '--reward', other)
    coin = nimiq_stand_in.Chain({})
    try:
        NODE[0] = f'http://127.0.0.1:{node.port}'
        # after two swaps of 2 JJ nearly 4 are left, and that is enough for the third: what was locked for the first two is not asked for again (src/takes.rs, put)
        assert t.wait(lambda: node.has(other) >= 8 * JJ, 180), f'the node finds no blocks: {node.status()}'
        node.mines(True, miner)  # from here on only the swaps move the money of the two
        nim = nimiq_address('mine', own, coin), nimiq_address('other', sender, coin)
        assert nim[0] != nim[1], nim
        with coin.guard:
            coin.balance[nim[0]] = 100 * NIM
        height = node.height()
        assert t.wait(lambda: node.height() > height + 2, 90), 'the node finds no more blocks'
        swap = Swap(node, coin, mine, other, sender, nim)
        for what, f in (('a whole swap', swap.whole), ('the picture is closed between the two locks', swap.closed_between), ('the other side never locks', swap.never_locks)):
            before = len(swap.takers)
            went = t.trial(what, f)
            if not went:
                print('    who takes it:', *(x.said()[-2500:] for x in swap.takers[before:]), flush=True)
                print('    sent to the other chain:', coin.sent()[-4:], flush=True)
            for x in swap.takers:
                x.stop()
            t.close_all()
            if not went:
                t.clear_the_screen()
        c.said(node.p.poll() is None, 'the node ran all the time', f'{node.p.poll()}')
        c.said(not coin.odd, 'the stand-in understood everything it was asked', f'{coin.odd[:5]}')
    finally:
        for x in Swap.takers:
            x.stop()
        coin.stop()
        node.stop()


if __name__ == '__main__':
    begun = time.time()
    print('This shows: the finished wallet and node do whole swaps, told by the window. It does not show:\n'
          '- that the finished window hands on a node of the other chain: the window here is a trial build;\n'
          '- anything about the real Nimiq: the other chain is a stand-in on this computer, and it checks no signature and not whose key signed;\n'
          '- that what was locked and nobody takes comes back (the other coins after two hours, the JJ after a day): nobody waits for that here;\n'
          '- that the 24 words of a new wallet can be seen: tried nowhere.', flush=True)
    try:
        t.trial('all', all_trials)
        t.trial('what was logged', t.nothing_swallowed)
    finally:
        t.tidy()
    print(f'all went well in {time.time() - begun:.0f} s' if not c.bad else f'{c.bad} did not')
    sys.exit(bool(c.bad))
