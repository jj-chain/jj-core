"""message_trials.py <jjnet.exe> --mouse --language tr|en: the room of messages as its user has it, with a real wallet, a real node and somebody else who writes.

picture_trials.py reads a message, opens a person, keeps a draft and sends one. Here is the rest. What it proves, with the finished file and the mouse:
- a conversation longer than its place opens at the newest text; the wheel goes to the oldest one and back, and nothing is missing or twice on the way;
- "Reply" puts the keyboard into the text, and what is typed goes to that person;
- the box for the account: a text that was begun with one account waits there and is not sent from another; the other account reads its own box and nothing of the first one, writes, and is a person of its own;
- a message that cannot go out (the recipient has no mailbox; the node is not there) says so, stays where it was written, and is sent once when it is sent again; a node that takes a question and
  never answers does not close the messages either;
- the messages stay open without the password: a room that is entered again shows them, a new one comes by itself, and whoever reads an older part stays there and is told, and it counts as unread
  until it is seen;
- they end when their process ends, when the user leaves the computer, and with the picture: nothing that was read or sent
  stands there, and nothing that was read is in the memory any more, a text that was not sent stands there;
- what was not sent goes with the room; closed with "Close now", no text that was read is in the memory of the program, and none at all in a file beside the wallet, and nothing stands in the form of the next one;
- mail: "Back to the list", "Reply" to whoever wrote, and the answer arrives.
What it does not prove: a message whose signature does not hold, a text that is too long, more messages than are read at once (picture/self_test.h has these with made-up readings); messages that are
older than a day; that the program holds no text that was typed (wiped()); that the messages end by themselves after 15 minutes without use and after an hour (it would take that long). That the user leaves the computer is only said to the program, as Windows
says it: a locked computer has no mouse for the rest of the trial.
Like picture_trials.py, whose hands and eyes it uses, it runs only on a computer that GitHub lends for one job. Exit code 0: all of it went well.
"""
import ctypes
import json
import sys
import threading
import time

import picture_trials as t  # it stops here on any other computer

c, ACCOUNT, MANY = t.c, 211, 14  # jobs.h: O_HESAP
KEYSTORE = t.home / 'cuzdanlar' / f'{t.NET}.json'
SAYS = {'tr': {'oldest': 'En eskisi bu', 'waits': 'Göndermediğin bir yazı bekliyor: ana hesap.', 'below': 'Aşağıda yeni mesaj var',
               'no answer': 'JJ düğümü cevap vermedi.', 'not sent': 'Mesaj gönderilmedi.',
               'ended': 'Cüzdan programı beklenmedik biçimde kapandı.', 'left': 'Bilgisayardan ayrıldın.', 'no mailbox': 'Alıcının henüz posta kutusu yok.'},
        'en': {'oldest': 'This is the oldest', 'waits': 'A text you have not sent waits: main account.', 'below': 'New message below',
               'no answer': 'The JJ node did not answer.', 'not sent': 'The message was not sent.',
               'ended': 'The wallet program ended unexpectedly.', 'left': 'You left the computer.', 'no mailbox': 'The recipient has no mailbox yet.'}}[t.language]


def field(o, n):
    return t.text(t.user.GetDlgItem(o, t.FIELD + n))


def stands(p, what, seconds=40):
    """a sentence of the program: only the screen shows that it is there, since the program holds all of its sentences in its memory"""
    seen = []
    t.step(p, f'it can be read: {what}', lambda: t.readable(what, seen) or time.sleep(0.5), seconds)


def wheel(o, notches):
    """over the texts. Up is away from oneself"""
    t.line_of_the_list(o, 200, 400)  # the mouse stands there; a click on a text only copies it
    for _ in range(abs(notches)):
        t.user.mouse_event(0x800, 0, 0, 120 if notches > 0 else -120, 0)
        time.sleep(0.05)
    time.sleep(0.5)


def copied(p, h, what, cut=False):
    """everything in a field, marked and copied with the keys; it says so, since the text leaves the clipboard with the room"""
    t.empty_clipboard()
    t.press_at(*t.middle(h))
    t.user.SendMessageW(h, 0xB1, 0, -1)
    t.together(0x11, 0x58 if cut else 0x43)
    t.step(p, f'Ctrl+{"X" if cut else "C"}: what stood in the field is on the clipboard', lambda: t.clipboard() == what, 10)
    c.said(t.user.GetClipboardOwner() != h, '  and the field itself has not put it there')


def newest(o, right=40):
    """the lowest text of one side of the open conversation, or nothing: found from below, so without going over all of them"""
    for down in range(t.talk_end(o) - 10, 88, -20):
        t.empty_clipboard()
        t.line_of_the_list(o, down, right)
        if t.wait(t.clipboard, 0.2):
            return t.clipboard() or ''
    return ''


def held(p, texts):
    """those that are in the memory of the picture"""
    return sorted({x for kind in (t.HEAP, t.VARIABLES) for _, b in t.memory(p, kind) for x in texts if x.encode('utf-16-le') in b or x.encode() in b})


def typed_still(p, x, typed):
    """said with the job, with its number, so that a change in what Windows does is seen: which of the typed texts are among those that were found"""
    if n := len(set(x) & set(typed)):
        print(f'::notice title=typed texts in the memory::{n} of {len(typed)} that were typed are still in the memory of the picture (process {p.pid}), held by it or given back by Windows as they are ({t.trial.now})', flush=True)


def wiped(p, read_, typed, what):
    """the messages are closed: what was read is nowhere in the memory of the picture. Red is only what Windows' own copies do not explain: it copies a line that is typed into a field with many lines, or shown
    in one, and gives the copy back as it is (picture/README.md); whether something else has overwritten it by then is chance, and from outside it cannot be told from a piece that the program holds.
    So a typed text is counted, and no more. A message that was read never stood in such a field: it is drawn. Should this trial ever read a mail, which does stand in one, that belongs to the typed ones.
    That the program itself holds nothing is asked for by picture/self_test.h, which can tell the two apart"""
    # Of a piece of memory that is given back Windows itself writes over the first 16 bytes, but not always: a text is looked for from its ninth letter on, else a copy that stays would be seen by chance only
    read_ = [x[8:] for x in read_]
    texts = [*read_, *typed]
    t.wait(lambda: not held(p, texts), 20)
    x = held(p, texts)
    c.said(not set(x) - set(typed), what, f'{x}')
    typed_still(p, x, typed)


def seen_marks():
    """the messages that count as read, as the program keeps them: the log says only when something unread has come, not when it was read"""
    return {x for f in t.ini.parent.glob('jj-okunan-*.txt') for x in f.read_text().splitlines() if x.startswith('0 ')}


def talk_with(p, o, who):
    """the conversation with this person, among the first three of the list"""
    for down in (22, 126, 230):
        t.line_of_the_list(o, down)
        t.step(p, 'a conversation is open', lambda: field(o, 0).startswith('jj1'))
        if field(o, 0) == who:
            return
        t.back_to_list(p, o)
    c.said(False, 'the conversation with this person is in the list', who)
    raise t.Red


def reply(o):
    t.line_of_the_list(o, t.talk_end(o) + 26, 250)


def command(keystore, node, *words, **options):
    return t.jjnet(record={'parola': t.PASSWORD, 'kalan': list(words), 'sec': {'keystore': str(keystore), 'node': f'http://127.0.0.1:{node.port}', **options}})


def account(p, o, n):
    t.fill(p, o, ACCOUNT, str(n), 'account')


def send(p, o):
    t.password(p, o)
    t.press(p, o, t.MAIN, 'send')


def times(node, sender, what):
    """how often the other one has it"""
    return command(sender, node, 'msg-read').count(what)


def read(p, o):
    """with the password, if it is asked for. After that the messages open behind the room, and its field goes: nothing is typed before"""
    t.read_box(p, o)
    t.stays_open(p, o)


def closed(p, o):
    t.step(p, 'the messages are closed: the password is asked for', lambda: t.user.IsWindowVisible(t.user.GetDlgItem(o, t.PASS)), 60)
    t.step(p, 'and their process is gone', lambda: not t.room_processes(), 30)


def opened(p):
    """the room, its box read"""
    o = t.room(p, 1)
    read(p, o)
    t.list_has_lines(p, o, 'something stands in the inbox')
    return o


# ---- the parts
def long_one(p, node, mine, sender, who):
    texts = [f'number {n:02} of {MANY}' for n in range(1, MANY + 1)]
    for x in texts:
        t.from_outside(sender, node, mine, x)
    o = opened(p)
    t.opened_talk(p, o, who, texts[-1])
    at_first = t.texts_of(p, o, 40)
    c.said(at_first == texts[-len(at_first):] and 2 < len(at_first) < MANY, 'it opens at the newest one, and not all of them have a place', f'{at_first}')
    up = min(5, (t.talk_end(o) - 190) // 96)  # 96 is one notch: less than one view, so that two of them have a text in common, also on a wide screen
    seen, before = list(at_first), None
    while seen[0] != texts[0] and seen != before:
        before = list(seen)
        wheel(o, up)
        now = t.texts_of(p, o, 40)
        if not c.said(now and now[-1] in seen and now == texts[texts.index(now[0]):][:len(now)], 'a little further up, in their order and without a gap', f'{now} after {seen}'):
            raise t.Red
        seen = now + seen[seen.index(now[-1]) + 1:]
    c.said(seen == texts, 'the wheel has gone past all of them, up to the oldest', f'{seen}')
    wheel(o, 10)
    stands(p, SAYS['oldest'])
    wheel(o, -3 * MANY)
    c.said(t.texts_of(p, o, 40) == at_first, 'and back at the newest one', f'{at_first}')
    t.leave(p, o)


def answered(p, node, mine, sender, who):
    t.from_outside(sender, node, mine, 'a question')
    o = opened(p)
    t.opened_talk(p, o, who, 'a question')
    t.press(p, o, ACCOUNT, 'the field of the account')  # the keyboard is there now
    reply(o)
    time.sleep(0.5)
    t.write('an answer')
    t.step(p, '"Reply": what is typed stands in the text', lambda: field(o, 1) == 'an answer')
    c.said(field(o, 0) == who, 'and it is for whoever has asked', field(o, 0))
    command(sender, node, 'msg-read')  # the network knows the mailbox of the other one
    send(p, o)
    t.step(p, 'it has gone', lambda: not field(o, 1), 90)
    c.said(times(node, sender, 'an answer') == 1, 'the other one has it, once')
    c.said((x := newest(o, 560)) == 'an answer', 'and it stands in the conversation, as the newest one on the own side', x)
    t.leave(p, o)


def accounts(p, node, mine, sender, who):
    second = t.jjnet(record={'parola': '', 'kalan': ['address', '1'], 'sec': {'keystore': str(KEYSTORE)}}).strip()
    c.said(second.startswith('jj1') and second != mine, 'the wallet has a second address', second)
    command(KEYSTORE, node, 'msg-read', account='1')  # the network knows the mailbox of the second one
    t.from_outside(sender, node, second, 'for the second')
    o = opened(p)
    t.line_of_the_list(o, 22)
    t.step(p, 'the conversation is open', lambda: field(o, 0) == who)
    t.fill(p, o, t.FIELD + 1, 'begun with the first', 'a text of the first account')
    account(p, o, 1)
    t.step(p, 'with the other account the form is empty: the text is not sent from there', lambda: not field(o, 0) and not field(o, 1))
    stands(p, SAYS['waits'])
    closed(p, o)  # they were open for the first account

    def nobody_at(down, what):
        t.line_of_the_list(o, down)
        time.sleep(1)
        c.said(not field(o, 0), what, field(o, 0))
    first = 60  # the sentence about the text that waits stands above the list: the first row begins below it
    nobody_at(first, 'and nobody of the first account stands in the list')
    read(p, o)
    t.line_of_the_list(o, first)
    t.step(p, 'whoever has written to the second is there', lambda: field(o, 0) == who)
    c.said((x := (t.texts_of(p, o, 40), newest(o, 560))) == (['for the second'], ''), 'the second reads its own box: that text, and none of the first account', f'{x}')
    t.back_to_list(p, o)
    nobody_at(first + 104, 'and no other person')
    t.tab.at = 0  # an open conversation has led to this tab
    t.own_form(p, o)
    t.fill(p, o, t.FIELD, mine, 'recipient')
    t.fill(p, o, t.FIELD + 1, 'from the second', 'a text of the second account')
    send(p, o)
    t.step(p, 'the second account has written: its conversation is open, with an empty form', lambda: field(o, 0) == mine and not field(o, 1), 90)
    c.said('begun with the first' not in command(sender, node, 'msg-read'), 'what waits has not gone out')
    account(p, o, 0)
    closed(p, o)
    t.step(p, 'with the first account again nothing of the second stands in the form', lambda: field(o, 0) in ('', who) and field(o, 1) in ('', 'begun with the first'))
    if not field(o, 0):
        t.line_of_the_list(o, 22)  # nothing is read of this account now: the only row is the one with the text that waits
    t.step(p, 'and the text of the first is where it was written', lambda: field(o, 0) == who and field(o, 1) == 'begun with the first')
    read(p, o)
    c.said(field(o, 0) == who and field(o, 1) == 'begun with the first', 'reading leaves it there', f'{field(o, 0)} {field(o, 1)}')
    t.back_to_list(p, o)
    t.opened_talk(p, o, second, 'from the second')
    t.leave(p, o)


def refused(p, node, mine, keystore, nobody):
    o = opened(p)
    t.own_form(p, o)
    t.fill(p, o, t.FIELD, nobody, 'recipient')
    t.fill(p, o, t.FIELD + 1, 'to nobody', 'text')
    send(p, o)
    stands(p, SAYS['no mailbox'])
    c.said((field(o, 0), field(o, 1)) == (nobody, 'to nobody'), 'recipient and text still stand there', f'{field(o, 0)} {field(o, 1)}')
    command(keystore, node, 'msg-read')  # now there is a mailbox
    send(p, o)
    t.step(p, 'sent again, it has gone', lambda: not field(o, 1), 90)
    c.said(times(node, keystore, 'to nobody') == 1, 'and the other one has it once')
    t.leave(p, o)


def without_an_answer(p, node, mine, sender, who):
    """the node stops, and is there again; then it stands still for one reading: it takes the question and says nothing"""
    o = opened(p)
    talk_with(p, o, who)
    t.fill(p, o, t.FIELD + 1, 'while it was away', 'text')
    node.stop()
    try:
        refusals = lambda: t.written().count('msg-send')  # noqa: E731  (the log has a line for each that failed)
        before = refusals()
        send(p, o)
        t.step(p, 'the node does not answer, and the sending has failed', lambda: refusals() > before, 120)
        stands(p, f'{SAYS["no answer"]} {SAYS["not sent"]}')
        t.control(p, o, t.MAIN, 'the button')
        c.said((field(o, 0), field(o, 1)) == (who, 'while it was away'), 'recipient and text still stand there', f'{field(o, 0)} {field(o, 1)}')
    finally:  # the parts after this one need it
        again = t.Node(node.folder, node.port)
        node.p, node.out = again.p, again.out
    c.said(times(node, sender, 'while it was away') == 0, 'nothing has gone out')
    t.still_open(p, o, 'the node was away, and that is no reason to close them')
    send(p, o)
    t.step(p, 'sent again, it has gone', lambda: not field(o, 1), 90)
    c.said(times(node, sender, 'while it was away') == 1, 'and the other one has it once')
    t.tab(p, o, 1, 'inbox')
    t.control(p, o, t.MAIN, 'read')
    still = [ctypes.windll.ntdll[f'Nt{x}Process'] for x in ('Suspend', 'Resume')]
    assert not still[0](ctypes.c_void_p(int(node.p._handle)))
    try:
        t.press(p, o, t.MAIN, 'read')
        stands(p, SAYS['no answer'], 110)  # the program of the wallet gives a reading 50 s
        t.still_open(p, o, 'the node took the question and did not answer')
    finally:
        assert not still[1](ctypes.c_void_p(int(node.p._handle)))
    assert t.wait(node.status, 30), 'the node answers again'
    t.read_box(p, o)
    t.still_open(p, o, 'and the messages can be read again')
    t.leave(p, o)


def nothing_stays(p, node, mine, sender, who):
    """README.md: the texts are in the memory until the messages are closed, also when the room is left. On the disk is only which envelopes were read"""
    came, sent, left = 'came in 7391 blue', 'went out 7392 green', 'was left 7393 violet'
    t.from_outside(sender, node, mine, came)
    o = opened(p)
    t.opened_talk(p, o, who, came)
    t.fill(p, o, t.FIELD + 1, sent, 'text')
    send(p, o)
    t.step(p, 'it has gone', lambda: not field(o, 1), 90)
    t.fill(p, o, t.FIELD + 1, left, 'a text that is not sent')
    texts = came, sent, left
    c.said(held(p, texts) == sorted((came, sent, left)), 'as long as the room is open its texts are found in the memory: they can be found', f'{held(p, texts)}')
    t.leave(p, o)
    t.wait(lambda: held(p, texts) == sorted((came, sent)), 20)
    x = held(p, texts)
    c.said({came, sent} <= set(x), 'the room gone and the messages still open, their texts are still there', f'{x}')
    typed_still(p, x, (left,))
    o = t.room(p, 1)
    t.list_has_lines(p, o, 'the messages stand there again')
    t.step(p, 'the message that was clicked is on the clipboard', lambda: t.clipboard() == came, 5)
    t.line_of_the_list(o, -24, 580)  # "Close now"
    closed(p, o)
    t.step(p, 'closed, it is not there any more', lambda: t.clipboard() == '')  # None would be: not looked at
    wiped(p, (came,), (sent, left), 'closed, what was read is not there any more, with the room still there')
    t.leave(p, o)
    files = [f for d in (t.home, t.exe.parent, t.work / 'state') if d.exists() for f in d.rglob('*') if f.is_file() and f.name != 'jjnet.exe']
    c.said(not (x := [f.name for f in files if any(y.encode(k) in f.read_bytes() for y in (came, sent, left) for k in ('utf-8', 'utf-16-le'))]), f'and none in the {len(files)} files of the program', f'{x}')
    o = t.room(p, 1)
    t.tab(p, o, 0, 'write')
    c.said(not field(o, 0) and not field(o, 1), 'the next time the form is empty', f'{field(o, 0)} {field(o, 1)}')
    draft, h = 'was copied 7394 amber', t.user.GetDlgItem(o, t.FIELD + 1)
    t.fill(p, o, t.FIELD + 1, draft, 'a text that is copied')
    copied(p, h, draft)
    stands(p, {'tr': 'Kopyalandı; bu odadan çıkınca panodan silinir.', 'en': 'Copied; it leaves the clipboard when you leave this room.'}[t.language])
    c.said(field(o, 1) == draft, 'it still stands in the field', field(o, 1))
    copied(p, h, draft, cut=True)
    t.step(p, 'and is gone from the field', lambda: not field(o, 1), 5)
    t.leave(p, o)
    t.step(p, 'the room left, it is not on the clipboard any more', lambda: t.clipboard() == '', 10)


def mail(p, node, mine, sender, who):
    o = t.room(p, 2)
    t.read_box(p, o)  # the network knows the mailbox from here on
    t.leave(p, o)
    for n in (1, 2):
        command(sender, node, 'mail-send', mine, f'subject {n}', f'letter {n}')
    o = t.room(p, 2)
    t.read_box(p, o)
    t.list_has_lines(p, o, 'something stands in the inbox')
    t.opened_letter(p, o, 'letter 2')
    t.line_of_the_list(o, t.talk_end(o) + 26)
    t.step(p, '"Back to the list": the lines stand there again', lambda: t.lines_there(o))
    t.opened_letter(p, o, 'letter 2')
    copied(p, t.reader(o), 'letter 2')
    reply(o)
    t.step(p, '"Reply": the form is for whoever has written', lambda: field(o, 0) == who)
    t.tab.at = 0
    print(f'    the subject of the answer: "{field(o, 1)}"', flush=True)
    c.said('subject 2' in field(o, 1), 'with the subject of the letter', field(o, 1))
    t.fill(p, o, t.FIELD + 2, 'an answer by mail', 'text')
    command(sender, node, 'mail-read')
    send(p, o)
    c.said(bool(c.until(p, lambda: 'an answer by mail' in command(sender, node, 'mail-read') or time.sleep(1), 90)), 'the other one has the answer')
    c.said((x := t.wait(t.clipboard, 5)) == 'letter 2', 'the letter that was copied is still on the clipboard', f'{x!r}')
    t.leave(p, o)
    t.step(p, 'the room left, it is not', lambda: t.clipboard() == '', 10)


def without_the_password(p, node, mine, sender, who):
    """picture/talk.h: what stays open, and how it ends"""
    own, by_itself, further_down, draft = 'sent 7394 before', 'came 7395 by itself', 'came 7396 below', 'waits through every end'
    read_or_sent = sorted((own, by_itself, further_down))
    t.leave(p, opened(p))
    o = t.room(p, 1)
    t.list_has_lines(p, o, 'entered again, the messages stand there, and nothing was pressed')
    t.still_open(p, o, 'the room was left')
    t.line_of_the_list(o, 22)
    t.step(p, 'the conversation is open', lambda: field(o, 0) == who)
    t.fill(p, o, t.FIELD + 1, own, 'text')
    send(p, o)
    t.step(p, 'a message of our own has gone', lambda: not field(o, 1), 90)
    before = seen_marks()
    t.from_outside(sender, node, mine, by_itself)
    t.step(p, 'a new message comes into the open conversation by itself', lambda: newest(o) == by_itself, 90)
    t.step(p, 'and it was seen: it counts as read', lambda: len(seen_marks() - before) == 1, 40)
    wheel(o, 5)
    older = newest(o)
    c.said(older and older != by_itself, 'an older part is read', older)
    before, told = seen_marks(), t.unread_said()
    t.from_outside(sender, node, mine, further_down)
    stands(p, SAYS['below'])
    c.said((now := newest(o)) == older, 'and it has stayed where it was', f'{now}, before: {older}')
    t.step(p, 'the program counts it as unread', lambda: t.unread_said() > told, 40)
    c.said(seen_marks() == before, 'and nobody has seen it yet')
    wheel(o, -20)
    c.said((now := newest(o)) == further_down, 'the wheel leads to the new one', now)
    t.step(p, 'and now it counts as read', lambda: len(seen_marks() - before) == 1, 40)
    t.fill(p, o, t.FIELD + 1, draft, 'a text that is not sent')

    def all_there():
        c.said((x := (newest(o), newest(o, 560))) == (further_down, own), 'the newest text of each side stands there', f'{x}')
        c.said((x := held(p, read_or_sent)) == read_or_sent, 'and the texts are found in the memory', f'{x}')

    def nothing_but_the_draft():
        c.said((field(o, 0), field(o, 1)) == (who, draft), 'the text that was not sent still stands there, with its person', f'{field(o, 0)} {field(o, 1)}')
        c.said(not (x := newest(o) + newest(o, 560)), 'and nothing that was read or sent', x)
        wiped(p, (by_itself, further_down), (own,), 'and nothing that was read is in the memory')
    all_there()
    for x in t.room_processes():
        t.subprocess.run(['taskkill', '/f', '/pid', str(x)], capture_output=True, creationflags=t.NO_WINDOW)
    closed(p, o)
    stands(p, SAYS['ended'])
    nothing_but_the_draft()
    read(p, o)
    all_there()  # read again
    c.said(t.user.PostMessageW(t.main_window(p), 0x2B1, 7, 0), 'the picture hears that the computer was locked')  # WM_WTSSESSION_CHANGE, WTS_SESSION_LOCK
    closed(p, o)
    stands(p, SAYS['left'])
    nothing_but_the_draft()
    read(p, o)
    c.said(t.room_processes(), 'they are open once more')
    p.stop()
    c.said(t.wait(lambda: not t.room_processes(), 20), 'the picture is ended at once, and the process that held them open ends with it')


def all_trials():
    threading.Thread(target=t.watch, args=(18,), daemon=True).start()  # it takes 10, and its job has 23
    t.language_of_the_program()
    t.close_all()

    def somebody(who, keystore=None):
        words, aside = t.work / f'{who}.txt', keystore or t.work / f'{who}.json'
        words.write_text(t.jjnet(record={'parola': '', 'kalan': ['words'], 'sec': {}}))
        aside.parent.mkdir(parents=True, exist_ok=True)
        t.jjnet(record={'parola': t.PASSWORD, 'kalan': ['restore'], 'sec': {'file': str(words), 'keystore': str(aside), 'network': t.NET}})
        address = t.address_of(aside)
        t.raw[address] = json.loads(aside.read_text())['adresler'][0]
        return aside, address
    (_, mine), (sender, who), (nobodys, nobody) = somebody('mine', KEYSTORE), somebody('sender'), somebody('nobody')
    folder, port = t.work / 'node', t.free_port()
    folder.mkdir()
    (folder / 'rules.json').write_text(json.dumps(dict(network=t.NET, timedHeight=1, blockTime=1000, window=20, initialWork=256, scoreHeight=1, feeHeight=1, networkSigHeight=1, strictBlockHeight=1,
                                                       transferHeight=1, nameCommitHeight=1, swapHeight=1, blockLimitHeight=1, p2pEncryption='require')))
    node = t.Node(folder, port)
    t.setting('kapi', str(port))
    parts = [('a long conversation', long_one, sender, who), ('"Reply"', answered, sender, who), ('two accounts', accounts, sender, who), ('somebody without a mailbox', refused, nobodys, nobody),
             ('the node does not answer', without_an_answer, sender, who), ('nothing stays', nothing_stays, sender, who), ('mail', mail, sender, who),
             ('without the password', without_the_password, sender, who)]  # the last one: it ends the picture
    p, known = None, False

    def part(f, *more):
        nonlocal p, known
        if not p or p.ended() is not None or t.ROOM in c.windows(p.pid):
            t.close_all()
            t.clear_the_screen()
            p, new = None, t.picture('--ag', port)
            t.step(new, 'it hears the network', lambda: t.NET in '\n'.join(t.menu_once(new)), 60)
            p = new  # one that did not get so far is closed, and the next part has another
            if not known:
                o = t.room(p, 1)
                read(p, o)  # the network knows the mailbox from here on
                t.leave(p, o)
                known = True
        t.clear_the_screen()  # a notice about a message can lie over what is to be clicked, and this trial is not about notices
        f(p, node, mine, *more)
    for what, *how in parts:
        t.trial(what, part, *how)
    t.close_all()


if __name__ == '__main__':
    begun = time.time()
    print('This shows: the room of messages with a long conversation, "Reply", two accounts, messages that do not go out, messages that stay open without the password, and what is left when\n'
          'they are closed; and "Reply" in mail. It does not show: a\n'
          'signature that does not hold, a text that is too long, more messages than are read at once, messages older than a day, or the end after 15 minutes\n'
          'without use and after an hour.', flush=True)
    try:
        t.trial('all', all_trials)
        t.trial('what was logged', t.nothing_swallowed)
    finally:
        t.tidy()
    print(f'all went well in {time.time() - begun:.0f} s' if not c.bad else f'{c.bad} did not')
    sys.exit(bool(c.bad))
