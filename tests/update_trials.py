"""update_trials.py <jjnet.exe> <older jjnet.exe> --mouse --language tr|en: the older file is used, the new one is put in its place, and then the older one again, all on one JJ folder.

The older file is a build of commit 90189a2 (24.12.2026): the first version on main whose window a user could work with, and there is no published release to take instead. The unsigned draft
v0.2.0 is older still, has no window, and cannot be fetched without a secret.
The window and the mouse make: the wallet from 24 words, the language, a setting of the icon, the names and the payments; and they show the amount and the names. Commands of the file that is
in place make and read: the messages, the offers and the swap that is asked for (the windows use others for these: the desk and the room of messages are not opened here). The trial itself writes
the folder of the node, its rules and the list of folders, in the form of the setup: the setup of the older file does not run.
The network of the folder is one of jjnet 0.2, and the new file is of 0.3: it has no network in common with the older one. An update that goes on with the same chain comes back
to this trial when there is a build of 0.3 to start from.
What it proves:
- the new file, opened by a double-click in the place of the older one, does not start the node of that folder. The reason is in the node's log, with the version that can open it. The program
  asks nothing, stays open, speaks the same language, keeps what was switched on, and closes. The wallet has the same address;
- nothing in the folder of the node has changed but its log, and the wallet, the keys, the book of offers and every setting are the same;
- the older file goes on where it stopped: the same block, the same statement of what its node verified, the amount, the name, the message and the open swap. Then it pays once more.
What it does not prove:
- any other older version, its setup, or settings that a still older one wrote;
- that the window says why its node does not run: it says only that the node cannot be reached, and its menu opens the log;
- a real network: the chain here is a throwaway one, the node has no peers and signs no finality votes. What the nodes of the two versions do with each other's folders is tried by
  tests/e2e/two-versions-test.mjs;
- "start with Windows" switched on, and a new file with another name or in another place;
- a file that is replaced while it runs, or in the middle of a purchase or of a swap with coins in a lock;
- the board of offers across an exchange: it is in the memory of the node only, and ends with it. What stays is the wallet's book of its own offers;
- drafts of messages: neither version keeps any on the disk.
The other chain is nimiq_stand_in.py.
Like picture_trials.py, whose hands and eyes it uses, it runs only on a computer that GitHub lends for one job. Exit code 0: all of it went well.
"""
import configparser
import json
import os
import pathlib
import re
import shutil
import socket
import sys
import threading
import time

import nimiq_stand_in
import picture_trials as t  # it stops here on any other computer

c, JJ, OLDER = t.c, 100_000_000, '90189a2'
older_file = pathlib.Path([a for a in sys.argv[1:] if not a.startswith('--')][1]).resolve()
new_file = t.work / 'new.exe'
NAME = 'older-name'
REAL = 'rpc.testnet.nimiqwatch.com'  # whom the window asks about the open swap: it is a finished file and cannot be told another
KEYSTORE = t.home / 'cuzdanlar' / f'{t.NET}.json'
BOOK = 'JJ/cuzdanlar/takas/my-offers'
MESSAGE = 'by the older file'
REFUSED = 'RULES INVALID: these rules are of a network of jjnet 0.2 (they have timedHeight). This program does not open it; use jjnet 0.2 for that network. Nothing was changed'


class Own(t.Node):
    """the node that the picture starts itself, in the folder that the setup made"""
    def __init__(self, folder, port):
        self.folder, self.port = folder, port

    def rests(self):
        """it mines no more, and the block it was at is in: (height, hash)"""
        self.mines(False)
        time.sleep(3)
        s = self.status()
        return s['yukseklik'], s['tepe']


def double_click():
    """a console of its own and nothing on its command line: that is how the program knows a double-click (src/own_console.rs)"""
    before = c.IDLE
    c.IDLE |= 0x10  # CREATE_NEW_CONSOLE
    try:
        return t.picture(line=[str(t.exe)])
    finally:
        c.IDLE = before


def put(file):
    """as a user updates: the file is replaced, its place and its name stay. The log of the one before goes where it is uploaded from if this is red, however it ends:
    what the older file logs is not asked about"""
    if t.log.exists():
        shutil.move(t.log, t.shots() / f'{t.language}-picture-{put.n}.txt')
        put.n += 1
    shutil.copy(file, t.exe)


put.n = 1


def files():
    """everything that the program keeps for its user: the JJ folder, and its list of folders"""
    return {f'{d.name}/{f.relative_to(d).as_posix()}': f.read_bytes() for d in (t.home, t.work / 'state') for f in d.rglob('*') if f.is_file()}


def empty_the_clipboard():
    def emptied():
        if not t.user.OpenClipboard(None):  # somebody else has it just now
            return False
        try:
            return t.user.EmptyClipboard()
        finally:
            t.user.CloseClipboard()
    assert t.wait(emptied, 10), 'the clipboard cannot be emptied'


def amounts(reading):
    """the digits of every amount that stands before "JJ". The reader takes O for 0, l, I and | for 1, and a comma for a point; any other digit is another amount"""
    found = re.findall(r'(?<![\w.,])([\dOolI|][\dOolI|.,]*(?:\s?[.,]\s?[\dOolI|]{2})?)\s*(?:[Jj]|[Il1]{2}\b)', reading)
    return [re.sub(r'\D', '', x.translate(str.maketrans('OolI|', '00111'))) for x in found]


def running():
    """what still runs out of the file that is about to be replaced: the picture, its node, the wallet's program for one of its jobs"""
    return [x['CommandLine'] for x in t.processes() if x['ExecutablePath'] and os.path.normcase(os.path.realpath(x['ExecutablePath'])) == os.path.normcase(os.path.realpath(t.exe))]


def settings():
    x = configparser.ConfigParser(interpolation=None)
    raw = t.ini.read_bytes()
    x.read_string(raw.decode('utf-16' if raw[:2] == b'\xff\xfe' else 'utf-8-sig'))
    return {(s, k): v for s in x.sections() for k, v in x[s].items()}


class Update:
    def __init__(self, node, coin, words, mine, other, miner):
        self.node, self.coin, self.words, self.mine, self.other, self.miner = node, coin, words, mine, other, miner
        self.starts = 0  # how often its node has said in its log what it verified before

    def wallet(self, *command, keystore=KEYSTORE):
        """a command of the file that is in place now"""
        takes = {'swaps': ('nimiq',), 'swap-ask': ('nimiq',)}.get(command[0], ())
        o = {'keystore': str(keystore), 'node': f'http://127.0.0.1:{self.node.port}', 'nimiq': self.coin.url}
        return t.jjnet(record={'parola': t.PASSWORD, 'kalan': list(command), 'sec': {k: v for k, v in o.items() if k != 'nimiq' or k in takes}})

    def seen(self):
        """what the wallet says, for a chain that rests"""
        return {'address': self.wallet('address', '0').strip(), 'JJ': self.node.has(self.mine), 'names': sorted(x.split()[0] for x in self.wallet('names').splitlines() if '.jj ' in x),
                'balance': self.wallet('balance').splitlines()[0], 'swap': [x.partition('  ')[2] for x in self.wallet('swaps').splitlines() if 'NIM-test' in x]}

    def messages(self):
        """{which: whether its signature counts}, of those that this trial sent"""
        text, out = self.wallet('msg-read'), {}
        for head, body in re.findall(r'^(\S.*)\n  (.+)$', text, re.M):
            if body == MESSAGE:
                out[body] = 'SIGNATURE INVALID' not in head
        return out

    def offers(self, amount):
        """(on the board, in the wallet's book)"""
        mine = [x for x in self.node.offers() if x['maker'] == t.raw[self.mine]]
        c.said([(x['jj'], x['sells']) for x in mine] == [(amount, True)], 'the board has the offer, and only this one', f'{mine}')
        book = json.loads((t.home.parent / BOOK).read_bytes())  # this file alone: others change while the node runs
        c.said([(x['made'], x['agreed']) for x in book.values()] == [(x['made'], 0) for x in mine], "and the wallet's book says the same", f'{book}')

    def stated(self):
        """(lines that the statement in the folder covers, lines of the chain file). For a node that does not run"""
        chain = (t.home / 'own' / 'zincir.jsonl').read_bytes()
        covers = json.loads((t.home / 'own' / 'verified-chain.json').read_text())['bytes']
        return chain[:covers].count(b'\n'), chain.count(b'\n')

    def verified(self, covered, lines):
        """what its node said at this start of the chain that lay there"""
        said = re.findall(r'chain file: (.*)', (t.home / 'own' / 'dugum.txt').read_text(encoding='utf-8', errors='replace'))
        new, self.starts = said[self.starts:], len(said)
        found = re.fullmatch(r'the first (\d+) lines were verified by this node before.*\n(\d+) lines read, the proof of work of (\d+) blocks computed.*', '\n'.join(new))
        c.said(found and tuple(map(int, found.groups())) == (covered, lines, lines - covered), 'its node takes over just what its statement covers, and computes what came after',
               f'the statement covers {covered} of {lines} lines; it says {new}')

    def amount(self, p):
        """a short number, for which t.says has too few letters: one wrong would be too many, and it could be a digit"""
        (whole, part), (mark, thousands) = divmod(self.had['JJ'], JJ), {'tr': ',.', 'en': '.,'}[t.language]
        shown, seen = f'{whole:,}'.replace(',', thousands) + f'{mark}{part // 1_000_000:02}', []  # the window cuts after two places
        t.step(p, 'the amount is the one of before', lambda: any(f'{shown} JJ'.encode('utf-16-le') in b for _, b in t.memory(p, t.HEAP)) or time.sleep(0.5), 60)

        def read():
            for turned in (False, True):
                seen[:] = t.on_screen(turned=turned)
                if any(re.sub(r'\D', '', shown) in amounts(x) for x in seen):
                    return True
            time.sleep(0.5)
        try:
            t.step(p, f'  and {shown} JJ can be read on the screen', read, 30)
        except t.Red:
            print('    read:', *(f'{amounts(x)} in {x[-900:]}' for x in seen), sep='\n      ', flush=True)
            raise

    def shows(self, p, names):
        """in the rooms: what this wallet has. The address goes to the clipboard, where the part before has left it too"""
        empty_the_clipboard()
        o = t.room(p, 0)
        t.tab(p, o, 1, 'balance')
        t.main_button(p, o, 'balance')
        t.list_has_lines(p, o, 'the balance has lines')
        self.amount(p)
        t.copies(p, o, 'a click on the first account copies the address of before', [20], self.mine)
        t.leave(p, o)
        o = t.room(p, 3)
        t.list_has_lines(p, o, 'the room of names has lines')
        for x in names:
            t.says(p, f'the name {x}', f'{x}.jj')
        t.leave(p, o)

    def opens(self, which, height, tip):
        """a double-click; its node goes on from this block, and nothing is asked"""
        covered, lines = self.stated()
        c.said(covered >= 100, 'there is a statement of what its node verified', f'{covered} of {lines} lines')
        p = double_click()
        first = t.step(p, 'its own node runs', self.node.status, 90)
        # before its chain is read it says only that it opens. It has no peer and mines nothing: what it has now is what lay in the folder
        c.said((first['yukseklik'], first['tepe'], first.get('mining')) == (height, tip, False), 'its node goes on from the same block', f'{height} {tip}; {first}')
        self.verified(covered, lines)
        time.sleep(16)  # it reads the list of its nodes every twelve seconds: a question about the folder would have come by then
        there = [x for x in c.windows(p.pid) if x != c.main and (x.startswith('JJ') or x == t.DIALOG)]
        c.said(not there, f'the {which} file asks nothing', f'{there}: {t.inside(p)}')
        c.said(self.node.height() == height, 'and nothing has come to it since', f'{self.node.status()}')
        t.step(p, 'it hears the network', lambda: t.NET in '\n'.join(t.menu_once(p)), 60)
        return p

    def closes(self, p):
        """a notice about a message lies where the line "close" is, and this trial is not about notices"""
        c.until(p, t.notices_there, 12)
        t.clear_the_screen()
        t.press(p, t.icon(p), t.ICON + 9, 'close')
        t.press(p, t.window(p, t.CLOSING), t.STOP_NODE, 'the node stops too')
        t.ended(p, 'it closes, and its node with it', 60)
        c.said(not self.node.status(), 'and the node has stopped')
        c.said(t.wait(lambda: not running(), 30), 'nothing of it runs on', f'{running()}')  # it writes in the folder, and Windows would not let its file be replaced

    def pays(self, p, amount, units):
        """a payment in the amber room, by the same password"""
        had = self.node.has(self.other)
        self.node.mines(True, self.miner)
        o = t.room(p, 0)
        t.fill(p, o, t.FIELD, self.other, 'recipient')
        t.fill(p, o, t.FIELD + 1, amount, 'amount')
        t.fill(p, o, t.PASS, t.PASSWORD, 'password')
        t.press(p, o, t.MAIN, 'send')
        t.agree(p, o, amount)
        t.by_block(p, self.node, f'{amount} JJ are at the recipient', lambda: self.node.has(self.other) == had + units)
        t.leave(p, o)

    def buys(self, p, name):
        self.node.mines(True, self.miner)
        o = t.room(p, 3)
        t.buy(p, o, name)
        t.by_block(p, self.node, f'{name} is ours', lambda: t.owner(self.node, name) == t.raw[self.mine], 60, 180)
        t.step(p, 'and the program that bought it ended well', lambda: t.purchases(0) == 1, 60)
        t.leave(p, o)

    def looks(self, p):
        """in the window of the icon: the language, and what is on"""
        i = t.icon(p)
        out = t.text(t.user.GetDlgItem(i, t.ICON + 13)), [t.user.GetWindowLongPtrW(t.user.GetDlgItem(i, t.ICON + n), -21) for n in (2, 7)]
        t.user.PostMessageW(i, 0x10, 0, 0)
        t.gone(p, 'JJTepsi')
        return out

    # ---- the three parts
    def older(self):
        t.language_of_the_program()
        p = double_click()
        t.step(p, 'its own node runs', self.node.status, 90)
        time.sleep(16)
        o = t.room(p, 0)
        t.press(p, o, t.MAIN, 'make a wallet')
        k = t.window(p, t.WALLET_WINDOW)
        t.press(p, k, t.WALLET['choose'], 'I have 24 words')
        time.sleep(0.5)
        t.press(p, k, t.WALLET['choose'], 'choose a file')
        t.dialog(p)
        time.sleep(1.5)
        t.write(f'{self.words}\n')
        t.gone(p, t.DIALOG)
        t.fill(p, k, t.WALLET['p1'], t.PASSWORD, 'the password')
        t.fill(p, k, t.WALLET['p2'], t.PASSWORD, 'the password again')
        t.press(p, k, t.WALLET['main'], 'make the wallet')
        t.step(p, 'the wallet is made', KEYSTORE.exists, 60)
        t.press_until(p, k, t.WALLET['main'], 'done', lambda: t.WALLET_WINDOW not in c.windows(p.pid))
        t.leave(p, o)
        self.node.mines(True, self.mine)
        t.by_block(p, self.node, 'the wallet has 20 JJ', lambda: self.node.has(self.mine) >= 20 * JJ)
        self.buys(p, NAME)
        i = t.icon(p)
        sways = lambda: t.user.GetWindowLongPtrW(t.user.GetDlgItem(i, t.ICON + 7), -21)  # noqa: E731  (tray.h: 6 on, 5 off)
        at_first = sways()
        t.press(p, i, t.ICON + 7, 'swaying')
        t.step(p, 'a setting is not as it is at first', lambda: {at_first, sways()} == {5, 6})
        self.kept = self.looks(p)
        self.wallet('mailbox-open')
        self.wallet('msg-send', self.mine, MESSAGE)
        self.wallet('offer-post', 'sell', '2', 'NIM-test', '10')
        self.offers(2 * JJ)
        self.wallet('swap-ask', '1', 'NIM-test', '5')
        self.node.mines(True, self.miner)
        t.step(p, 'the chain has more than 100 blocks: its node has stated what it verified', lambda: self.node.height() > 105, 330)  # less than what t.watch takes for a standstill
        self.rest, self.had = self.node.rests(), self.seen()
        c.said(self.had['address'] == self.mine and self.had['names'] == [f'{NAME}.jj'] and len(self.had['swap']) == 1 and self.messages() == {MESSAGE: True}, 'the older file has it all', f'{self.had}')
        self.closes(p)
        self.before, self.set_ = files(), settings()
        wanted = (f'JJ/cuzdanlar/{t.NET}.json', BOOK, 'JJ/yasayan-resim.ini', 'JJ/own/zincir.jsonl', 'JJ/own/kimlik.json', 'JJ/own/verified-chain.json')
        c.said(all(x in self.before for x in wanted), 'and has left its files', f'{sorted(self.before)}')

    def new(self):
        """its network is of 0.2: the new file says so and leaves it as it is"""
        put(new_file)
        log = t.home / 'own' / 'dugum.txt'
        had = log.stat().st_size
        p = double_click()
        t.step(p, 'its node ends, and the log says which version opens this folder', lambda: REFUSED in log.read_bytes()[had:].decode('utf-8', 'replace'), 90)
        time.sleep(16)  # as long as a question about the folder, or a second start of its node, would take
        c.said(not self.node.status(), 'no node runs')
        there = [x for x in c.windows(p.pid) if x != c.main and (x.startswith('JJ') or x == t.DIALOG)]
        c.said(not there, 'the new file asks nothing', f'{there}: {t.inside(p)}')
        t.answers(p, 'it stays open')
        c.said(self.looks(p) == self.kept, 'its language and what was switched on are as they were', f'{self.kept} {self.looks(p)}')
        c.said(self.wallet('address', '0').strip() == self.mine, 'the wallet has the same address')
        t.press(p, t.icon(p), t.ICON + 9, 'close')
        t.ended(p, 'it closes', 60)
        c.said(t.wait(lambda: not running(), 30), 'nothing of it runs on', f'{running()}')
        self.unharmed('after the new file', self.before, self.set_, book=True)
        now, own = files(), lambda x: x.startswith('JJ/own/') and x != 'JJ/own/dugum.txt'  # noqa: E731
        other = sorted(x for x in {*filter(own, now), *filter(own, self.before)} if now.get(x) != self.before.get(x))
        c.said(not other, 'in the folder of the node only its log is another one', f'{other}')
        t.trial('what the new file logged', t.nothing_swallowed)

    def unharmed(self, when, before, set_, book=False):
        """the folder against what it was. book: no offer was made or taken back since"""
        now, now_set = files(), settings()
        c.said(not (gone := sorted(set(before) - set(now))), f'{when} no file has gone', f'{gone}')
        same = [x for x in before if x == f'JJ/cuzdanlar/{t.NET}.json' or x.startswith('JJ/cuzdanlar/takas/') and x.endswith('.json') or x in ('JJ/own/rules.json', 'JJ/own/kimlik.json', 'JJ/own/noise-key.json')]
        c.said(not (other := [x for x in same if now.get(x) != before[x]]), f'{when} the wallet, the open swap, the rules and the keys are the same to the byte', f'{other}')
        was, is_ = json.loads(before[BOOK]), json.loads(now.get(BOOK, b'{}'))
        c.said(is_ == was if book else is_.keys() == was.keys() and all(is_[k]['made'] >= was[k]['made'] for k in was), f"{when} the wallet's book of offers {'is the same' if book else 'goes on from it'}", f'{was} {is_}')
        grows = [x for x in before if x.startswith('JJ/own/') and x.endswith('.jsonl')]
        c.said(not (other := [x for x in grows if not now.get(x, b'').startswith(before[x])]), f'{when} the chain and the mailboxes begin with what was there', f'{other}')
        c.said(not (other := {k: (v, now_set.get(k)) for k, v in set_.items() if now_set.get(k) != v}), f'{when} every setting is as it was', f'{other}')
        print(f'    {when}: new files {sorted(set(now) - set(before))}; changed {sorted(x for x in before if now.get(x) != before[x])}', flush=True)  # names alone: keys are among them

    def back(self):
        """nobody who goes back has lost anything"""
        put(older_file)
        p = self.opens('older', *self.rest)
        c.said(self.looks(p) == self.kept, 'its language and what was switched on are as they were', f'{self.kept}')
        now = self.seen()
        c.said(now == self.had, 'the older file sees the same address, balance, name and open swap', f'{self.had} {now}')
        c.said(self.messages() == {MESSAGE: True}, 'and the message is there')
        self.shows(p, [NAME])
        self.unharmed('after a look of the older file', self.before, self.set_, book=True)
        self.pays(p, *{'tr': ('2,5', 250_000_000), 'en': ('2.5', 250_000_000)}[t.language])
        self.wallet('offer-cancel')
        self.closes(p)
        self.unharmed('after the older file was used again', self.before, self.set_)
        chain = 'JJ/own/zincir.jsonl'
        c.said(len(files()[chain]) > len(self.before[chain]), 'and it has added blocks')


def all_trials():
    threading.Thread(target=t.watch, daemon=True).start()
    found = {x[4][0] for x in socket.getaddrinfo(REAL, 443)}
    if not c.said(found <= {'127.0.0.1', '::1'}, 'the real node of the other chain cannot be reached from here', f'{REAL} is {found}'):
        raise t.Red
    shutil.copy(t.exe, new_file)
    said = t.jjnet('--version').strip()
    put(older_file)
    was = t.jjnet('--version').strip()
    print(f'    the older file: {was}\n    the new file: {said}', flush=True)
    if not c.said(OLDER in was and was != said, f'the older file is the build of {OLDER}, and the other one is not', f'{was} | {said}'):
        raise t.Red
    nimiq_stand_in.check()

    def somebody(who):
        words, aside = t.work / f'{who}.txt', t.work / f'{who}.json'
        words.write_text(t.jjnet(record={'parola': '', 'kalan': ['words'], 'sec': {}}))
        t.jjnet(record={'parola': t.PASSWORD, 'kalan': ['restore'], 'sec': {'file': str(words), 'keystore': str(aside), 'network': t.NET}})
        address = t.jjnet(record={'parola': '', 'kalan': ['address', '0'], 'sec': {'keystore': str(aside)}}).strip()
        t.raw[address] = json.loads(aside.read_text())['adresler'][0]
        return words, address
    (words, mine), (_, other), (_, miner) = somebody('mine'), somebody('other'), somebody('miner')
    t.home.mkdir(exist_ok=True)
    rules = dict(network=t.NET, timedHeight=1, blockTime=1000, window=20, initialWork=256, scoreHeight=1, feeHeight=1, networkSigHeight=1, strictBlockHeight=1, transferHeight=1, nameCommitHeight=1,
                 swapHeight=1, blockLimitHeight=1, p2pEncryption='require',
                 randomxHeight=1, randomxInitialWork=16)  # with the work of the real network its node states what it has verified; the first blocks are cheap
    node = Own(*t.as_setup_makes_it('own', json.dumps(rules)))
    coin = nimiq_stand_in.Chain({})
    update = Update(node, coin, words, mine, other, miner)
    try:
        parts = [('the older file makes its things', update.older), ('the new file in its place', update.new), ('the older file again', update.back)]
        for n, (what, f) in enumerate(parts, 1):
            red = c.bad
            went = t.trial(what, f)
            t.close_all()
            if not went or c.bad > red:  # each part goes on from what the one before left: after a red one the next would say nothing
                print('    not tried after that:', [x for x, _ in parts[n:]], flush=True)
                break
        c.said(not coin.odd, 'the stand-in understood everything it was asked', f'{coin.odd[:5]}')
    finally:
        coin.stop()


if __name__ == '__main__':
    begun = time.time()
    print(f'This shows: a folder used by the older file (a build of {OLDER}; there is no published release) is refused by the new one, which changes nothing in it, and goes on under the older one. The wallet, the name, payments and settings\n'
          'are made in the window, messages, offers and the open swap by commands, and the folder of the node by this trial in the form of the setup. It does not show:\n'
          '- any other older version, its setup, settings of a still older one, or a node with peers or with finality votes;\n'
          '- an update that goes on with the same chain: these two versions have no network in common;\n'
          '- "start with Windows" switched on, or a new file with another name or in another place;\n'
          '- an update while the program runs, in the middle of a purchase or of a swap with coins in a lock;\n'
          '- the board of offers, which ends with the node, and drafts of messages: neither version keeps any on the disk.', flush=True)
    try:
        t.trial('all', all_trials)
    finally:
        t.tidy()
    print(f'all went well in {time.time() - begun:.0f} s' if not c.bad else f'{c.bad} did not')
    sys.exit(bool(c.bad))
