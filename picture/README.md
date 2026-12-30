# The living picture

A native Windows program (Win32, GDI+, C++17, no further library) that shows a JJ network on the desktop and gives the wallet a window. It listens to the node
on this computer. A click on a colour opens its room: amber wallet, mining and swaps, turquoise messages, green mail, violet names and sites.
From a room the edges of the screen lead on to its two neighbours: hold the mouse there for half a second, click on the light, or press Alt and an arrow key. The view goes
along the web to the next colour; the desktop is not shown in between.

## What it does and does not do

- It holds no key. Everything that needs the wallet is done by `jjnet`, started for one job at a time; the password goes to it through a pipe, never on a command line,
  and is wiped after use. Only `jjnet` opens the keystore. In the window that makes a wallet, a password that was shown, the words that are asked back and the 24 words are wiped from the program and from their
  fields once they are not needed; a copy that Windows made of a longer text while it was typed or drawn can stay in the memory of this process until it is used again or the program ends. One job stays open:
- Messages stay open for a while after the password was typed once in their room, an hour at most and less if nobody uses them (`session.h`, `talk.h`). First everything is read once with the
  password, since only that reaches messages under older mailbox keys; after a message that was sent with it, this happens behind the room, and the password waits for it. Whoever leaves the room or locks the computer before a reading with the password has ended ends it, whether it was asked for or goes on behind a message: its program is closed, the password goes with it, and nothing stays open. A message that is being sent goes on to its end. The process that goes on
  (`jjnet`, asked for `msg-room`) has neither the password nor the 24 words, only what it takes to read and to sign messages: it cannot pay or register a name. Its two mailbox keys
  would open mails as well, for whoever could read its memory. The room says until when they are open and has a button that ends it. They also end after 15 minutes without use, when the user leaves the computer, when the network, the wallet or the account is another one, when the clock
  jumps, when that process does not answer, and with the picture. Everything that was read is then wiped from the room, and until then it stays in the memory of the picture, also when the room
  is left: the open process cannot read all of it again.
- The room of messages keeps the texts that were read, received and sent, in its memory until it is left (while the messages stay open: until they are closed), and then wipes them. The same goes for a message or
  a mail that was sent, once it has gone. Wiped are the texts that the program holds itself (with the job, with what waits, in the list, in the question before closing) and the fields they stood in: other letters are written over the whole place of a field, which has its full size from the beginning, also before a window goes.
  Not reached is what Windows copies for itself and gives back as it is: a copy of a line that is typed into a field with many lines or shown there, what was marked and deleted in a
  field (kept to be able to undo it), and the copies made while a text is drawn, as every message in a conversation is: in a small program that draws as the picture does, texts of up to 70 letters left none, and those of 80 and more nearly always the whole from the ninth letter on, until about 60 other pictures were drawn. Of a line typed into a field with many lines the whole was found
  there in 11 or 12 of 12 tries for most lengths, after the field had been wiped. These copies stay in the memory of this process until it is used again. That the room is left does not end them, the end of the program does; to read
  them somebody has to read the memory of this process while it runs. A message that is clicked is copied (`clipboard.h`). A process of its own
  puts it on the clipboard, since Windows would keep the copy in the memory of the picture; it gets the text through a pipe that nobody else has. When the messages close, or the program does, the clipboard is emptied if that message still
  stands there. Windows is asked to keep it out of the history of the clipboard and off other devices, with the three marks that Microsoft names for that ("Clipboard Formats"); what the history does with them was not tried. Not reached are a program that reads the clipboard meanwhile, and where its user has pasted it.
  The message stays on the clipboard when the picture is ended by force or crashes, and when another program holds the clipboard in the tenth of a second in which the picture closes. What is copied or cut in a field goes the same way. The text of a message, and subject and text of a mail, have the marks too, and leave the clipboard when the room is left; what is copied in any other field stays there. A text that was not sent
  belongs to the conversation it was written in; it waits there, also while another room is open, until the room is closed. Nothing of them is written to the disk; what is kept
  there is only which envelopes were read. Who wrote a message is told by the full address; one whose signature does not hold stands in no conversation (`messages.h`).
- Before anything is sent the full terms are shown and the amount (or the name) has to be typed again (`confirm.h`, `swaps.h`). What is signed is what was shown.
- What others can see: while a swap or an offer is open in the room, the node asks its peers for new words every few seconds. A peer can tell from this that somebody
  at this node waits for a word about an offer, but not for which address (`src/node/offers.rs`).
- Text from the network, from a site or from another program is shown as plain text at most; an error sentence it does not know goes to the log, not to the screen.
- It talks to the node on this computer (`127.0.0.1`) and to nobody else. An answer that points elsewhere is not followed; one that is broken, too large or too slow is
  not read (`data.h`). JSON with a key that stands twice, or that is written with an escape, is refused: another program could read it differently.
- A site's request is made anew from the fields that the window showed (`gateway.h`), and `jjnet` takes no others (`src/strict.rs`).
- A chain without a name is the real JJ chain only if its first block is the known one; any other is an unknown private network, and no wallet is opened there.
- Swaps are for test coins and networks with a name only.
- What was typed in a room and not sent waits there while another room is open: in the memory of the program, never in a file. The password goes at every step from room to
  room. Before the program closes, or begins anew for another network, it says that such a text would be lost; when Windows itself ends, it does not. What was sent does not wait.
- When the screen gets another size, an open room, the desk for swaps and every window in the middle of the screen are laid out anew: what was typed, the password, an open conversation and the work that
  is waited for stay (`odaYeniEkran`, `panelYeniEkran`).
- Nothing is written on the picture itself. It does not start with Windows unless that is switched on in its menu.

## Folders from somebody else

A node's folder decides which network it joins, whom it calls and who is paid for what this computer mines. What is defended against, and what is not:

- **A folder that somebody else made, until and at the user's yes.** Nothing starts its node without a question that says what it will do. It may bring `rules.json`,
  `join.json` and `zincir.jsonl`; with any other file in it, one that a node writes for itself, there is no question and no start: the names are shown and the setup is offered.
  Only a folder whose place is in `jjnet`'s own list already gets the question, with the sentence that it holds a whole node. A node of your own from before there was a list is noted
  once by hand: `jjnet folder --data <dir>` gives the digest, then `jjnet folder-yes <dir> <digest> own`.
- **Links.** Before the yes none is followed: a folder that is a link, or one of whose three files is, is not listed and not looked into.
- **Files in the JJ folder that an archive can bring**, the list of places (`nodes.json`) and the settings. A path in them is no permission, it reaches `jjnet` as one argument, and it
  is refused before the first look at it if it does not lead to a disk of this computer: a look at a share would already be a connection.
- **Not defended: the folder of a node after it is ours, against somebody who can write into it.** An archive unpacked over one's own node folder is outside of this, as with every
  node program. If rules, options, key or a decision about a halt change there, the question comes again; that is an extra, and no promise about the other files.

## Build

    build.bat [out.exe]          the program
    build.bat <out.exe> check    with the trial options (`JJ_DENETIM`); never for users
    cargo build --release        `jjnet.exe` with the picture inside (`build.rs`); `jjnet picture` or a double-click opens it
    python -X utf8 texts.py      every text for the screen has its English; a window that asks for a yes reads nothing but the variables on its list
    python options.py <out.exe>  the user's program has no trial option
    python attacks.py <check build of jjnet.exe>   a node that means harm, from outside; `JJ_PICTURE_CHECK=1 cargo build --release` makes that build
    python -X utf8 clicks.py <check build of jjnet.exe>   every click on the picture and on its icon, on the whole program, on a desktop of its own; in CI also the
                                 program for users, with the mouse itself
    python -X utf8 ../tests/icon_trials.py <the finished jjnet.exe> --mouse --language tr|en   the lines of the icon: size, place, always on top, the logs, the state of the
                                 network. Only in `windows.yml`, after picture_trials.py.
    python -X utf8 ../tests/message_trials.py <the finished jjnet.exe> --mouse --language tr|en   the room of messages with a real wallet: a long conversation and the wheel,
                                 "Reply", two accounts, messages that do not go out, how the messages stay open without the password and end, that nothing of them is left then, and
                                 "Reply" in mail. Only in `windows.yml`
    python -X utf8 ../tests/picture_trials.py <the finished jjnet.exe> --mouse --language tr|en   the program for users beside real nodes: the rooms used, new
                                 wallets, another network, closing, starting with Windows. Only on the runners of GitHub (`windows.yml`, `release.yml`): it takes the mouse, the profile and settings of Windows
    python -X utf8 ../tests/screen_trials.py <the finished jjnet.exe> --mouse --language tr|en   the same program at 1366x768 and 1920x1080 with 100 to 150 %, and while size or
                                 scale change. Only in `windows.yml`. Its list `KNOWN` names what is known to leave the screen then: whoever mends that takes it out of the list
    python -X utf8 shots.py <check build of jjnet.exe> <folder> [part of a name]   an image of every window and of the setup in both languages, to look at them together; with the third
                                 argument only those whose name has it. Needs Pillow, and playwright for the setup
    python -X utf8 ../tests/update_trials.py <the finished jjnet.exe> <an older one> --mouse --language tr|en   an update as its user does it: the older file makes the
                                 folder, the new one takes its place, then the older one again. Only in `windows.yml`, which builds the older file from the history
    python -X utf8 ../tests/hard_end_trials.py <the finished jjnet.exe> --mouse --language tr|en   the picture and its node are ended in the same moment, while it mines and
                                 around a payment, and opened again. Only in `windows.yml`, in the job of the update

**A trial shows nothing on the screen of whoever uses the computer.** A check build puts no icon and no notice beside the clock and does not open as a whole picture or a setup, unless it runs
on a runner (`CI=true`) or, for the picture, on a desktop of its own. Without `--ag-klasor` it knows no settings: those of the user are neither read nor written, and `--kendini-dene` ends with code 4. The windows of a trial stand far outside the screen and have no button in the taskbar. The program sees to that itself, whatever script starts it. What `attacks.py` starts ends with it.

**Give people only what `scripts/repro-build.sh` made** (`docs/RELEASING.md`): it builds a commit, never a changed folder, and never with the trial options. A file from
`build.bat` or a plain `cargo build` is for the one who built it.

## Options

`jjnet picture` is the finished program, `jj.exe` is the one from `build.bat`, and both take the same three options.

    jjnet picture --demo                      a show without a node
    jj.exe --demo
    jjnet picture --ag 7805                   listens to the node on another port
    jj.exe --ag 7805
    jjnet picture --izle-adres <address>      shows the blocks that are mined for an address
    jj.exe --izle-adres <address>

- `--demo`: a show without a node. The events and the numbers are made up. It takes no value.
- `--ag <port>`: the port of the node on this computer that the picture listens to. Without it, `jjnet picture` and `jj.exe` use the network chosen last, or port 7801 if none was chosen. `--ag 0` means no node.
- `--to-clipboard`: only the program itself uses it (`clipboard.h`). From anybody else it ends with code 2.
- `--izle-adres <address>`: takes a JJ address, which begins with `jj1`. The picture shows the blocks that another computer mines for this address. It only reads and asks for no key.
  It needs a running node, because it reads the blocks from the node on this computer. The address is remembered for its network. `--izle-adres` without an address, as the last word of the command, stops the watching.

## Files

One program in parts. `jj.cpp` includes them in this order, and each uses what the ones above it have.

| File | What |
|---|---|
| `program.h` | the program's own file, its options, where `jjnet` is |
| `shape.h` | random numbers, the shape |
| `draw.h` | drawing surface, the still layer |
| `language.h`, `english.h` | choosing the language; the English of every text |
| `waves.h` | swaying, the logo |
| `live.h` | what moves: rewards, transactions, sparks |
| `data.h` | JSON reader, requests to the node, threads |
| `node.h` | reads the node, log of the program |
| `window.h` | the window on the desktop, zoom, menu. The next start finds it where the user has put it, also with its middle past the edge of the screen; if nothing of it could be seen there, or the screen is another one by then, it comes to the middle |
| `wallet.h` | starts `jjnet`, turns its lines into Turkish |
| `clipboard.h` | puts a text on the clipboard, and takes a copied message off it when the messages close |
| `unseen.h` | characters that a text to be signed or sent may not hold; the wallet program reads the same list |
| `jobs.h` | the jobs of each colour, unread marks, fee question, mining |
| `gateway.h` | requests of sites to the wallet, warnings of the node |
| `records.h` | real records at the tips |
| `passage.h`, `room.h` | going into a colour, the room, choosing a network. A room can go into the taskbar (Windows+M, Windows+D, or its button there): its curtain goes with it, and notices are given meanwhile |
| `messages.h`, `conversation.h` | messages as the wallet program gives them · the room of messages: people, and the conversation with one of them |
| `talk.h` | those messages in the room: until when they are open, the button that ends it, and what is wiped when it ends |
| `session.h` | messages that stay open for a while: the process of the wallet program that goes on without the password, its lines, and the one way it ends |
| `edges.h` | from room to room: the edges, the way over the seam, the text that waits |
| `news.h` | notices of Windows: one way for all of them, one at a time; one waits as long as our room is in front or the computer is locked, and ten minutes at most while a film fills the screen or Windows says that it is busy; behind another program a room holds none back, unless that window stays above all others (one that covers the whole curtain was not measured); a room that was left with Windows+M or Windows+D is in the taskbar and holds none back: the notice came at the first try (once each on Server 2022 and on Server 2025, 30.12.2026); one that nobody saw is given again (on Server 2022 the earlier try stayed in the list of Windows beside it in 2 of 7 rounds); the title is JJ, the text one short sentence that says what has happened. Windows says "shown" within 50 ms, also while a notice of another program still stands there and ours waits behind it (6 of 6 on Server 2022 and 2025): it does not mean that ours can be seen |
| `notices.h` | news of another room inside a room: card and light; JJ and names that come in |
| `panels.h` | look and parts of the small windows |
| `wallet_window.h` | making a wallet, the 24 words |
| `confirm.h` | request of a site, fee, last check before sending |
| `network_window.h` | state of the network, and the question about a folder |
| `trial.h`, `self_test.h` | check build: images and trials outside the screen; the picture tries its own rules |
| `swaps.h` | the swap desk |
| `tray.h` | closing, icon next to the clock |
| `watch.h` | typed passwords go when the user leaves the computer |
| `jj.cpp` | includes, start, options |

## Words in the names

Names in the code and the texts are Turkish; comments are English. Accents are left out in names.

| | | | |
|---|---|---|---|
| `ac` open | `ad` name | `ag` network | `alan` field |
| `bak` look | `bitti` done | `bekler` waits | `ciz` draw |
| `cuzdan` wallet | `dal` branch | `dene` try | `denetim` check |
| `dil` language | `dongu` loop | `dugme` button | `dugum` node |
| `es` peer | `gecerli` valid | `genis` to wide text | `dar` to UTF-8 |
| `gonder` send | `gorus` view | `govde` body | `gunluk`, `kayit` log |
| `hesap` account | `ilan` offer | `is` job | `isim` name |
| `istek` request | `kapat` close | `kapi` gateway, port | `kasa` keystore |
| `kare` frame | `kazma` mining | `kilit` lock | `kur` set up |
| `miktar`, `tutar` amount | `oda` room | `oku` read | `olay` event |
| `onay` confirmation | `para` money, coin | `parola` password | `pencere` window |
| `perde` curtain | `renk` colour | `sahne` stage | `sart` terms |
| `sekme` tab | `sil` wipe | `sor` ask | `soru` question |
| `takas` swap | `tekerlek`, `teker` wheel | `tepsi` tray | `uc` tip |
| `ucret` fee | `uyari` warning | `yaz` write | `zarf` envelope |
