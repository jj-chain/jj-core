# Upgrading a node

For operators; the section "The desktop program" is for everyone who uses the window on Windows. How releases are made and how to check a download: [`RELEASING.md`](RELEASING.md).

## Two things that are upgraded separately

- **The program.** `/status` `version` is the version number, for everyone to see. `jjnet --version` and the start log also give the commit and
  the kind of build, which only you can see: `(commit ...)` is a release build; "built in a working tree" is an ordinary build in a git
  checkout, and local changes are not detected; "without git metadata" means that the commit is unknown. A build from source made between
  two releases shows the number of the last one, so the number alone does not prove a release. A new program on the old rules file follows the old rules.
- **The rules file**, `rules.json` in the data directory, named by its hash: the start log and `/status` `rulesHash`. The program version is not in it
  and does not change it. A rule with a height in the future does nothing until the chain gets there.

`/status` `peerVersionClaims` lists what this node's peers say they run (a version number; `null`: the peer stated none, or something that
is not one, so it probably runs a release from before this field). **It is a claim.** Any node can answer anything. Use it to find whom to call, not as proof.

## Every upgrade

1. Read the release notes, download, and check signature and hash (RELEASING.md). No good signature: not a release, do not install it.
2. Stop the node: `jjnet supervisor stop`, or stop the process. Wait until it is gone.
3. **Back up the data directory** (next section) while the node is stopped.
4. `node scripts/recovery-drill.mjs check <data directory>`. If it reports a problem, solve that first (see "Recovery drill"). A chain file damaged
   long ago was used without a word by programs before `jjnet repair-chain`; newer ones refuse to start on it.
5. Keep the old program file; put the new one in its place. If the notes bring a new rules file, replace `rules.json` too.
6. Start it, and pass `--rules-hash <hash from the notes>` at least this once: with another file the node does not start.
7. Check the commit in the start log against the release notes, and `/status`: `version`, `rulesHash`, `yukseklik` grows, `peerWarnings` is absent. `adres` is the same as before.

**Builds from source made before the first release** (up to 2026-12-15, before the work stamps of mail and messages covered the whole envelope) do not fit together with later ones. They share one chain, but refuse each
other's mail and messages, and their probers mark each other's nodes down. If you run such a build, upgrade all nodes, wallets and probers at once. The first release will be made after that change.

**Wallets of one account on several computers:** update all of them together. A newer wallet announces that the account knows messages with a permission (`izin1`, PROTOCOL.md, "A permitted key"). From then on an older one shows messages
that somebody wrote in a session as "signature invalid", and does not show what you sent from a session yourself. The same holds if you go back to an older wallet, until the next 30-day period begins; after the update the messages are right again, as long as the nodes hold them (a week).

Upgrade one node at a time. If you run several finality members, wait until one votes again (`/status`
`finalityV2`: `voteQuarantine` is null, and `voteWarning` is null or only names the height where finality v2 starts) before you stop the next.

## From 0.2 to 0.3

**0.3 is a program for new networks. It does not go on with a chain of 0.2.** It is to follow one form of blocks and transactions, the one that a network has from its first block; the older forms are being taken out of it, step by step. A chain
cannot be converted, because its blocks are signed and hashed in the old form. So for a network of 0.2 stay on 0.2, which still gets fixes, and use 0.3 for a new network, in a data directory of its own.

If 0.3 finds a `rules.json` that it does not follow, it says `RULES INVALID` with the reason and ends with exit code 3. It writes nothing into the directory: put the old program back and the node goes on. The reasons so far:

- The rules name no network (`these rules name no network ...`). `jjnet node --network <name> --block-time <seconds>` in an empty directory starts a network; one without a name cannot be started any more.
- The rules have one of the keys `timedHeight`, `timeHeight`, `strictBlockHeight`, `blockLimitHeight`, `feeHeight`, `networkSigHeight`, `transferHeight` and `nameCommitHeight` (`these rules are of a network of jjnet 0.2 (they have timedHeight) ...`).
  Every network of 0.2 that has a name has some of them, so this is the sentence that its directory gets. Do not take the keys out of the file: the chain in the directory was made with them. In a new network what they switched on holds from the
  first block, without a key.
- A key that this program does not know (`rules: unknown key ...`): a typing mistake, or a file for another program. 0.2 followed such a file and said nothing.
- `p2pEncryption` is `prefer`. The node-to-node transport is either required or off.

0.2 refuses a data directory of 0.3 as well (`a network needs timedHeight 1`), and leaves it as it is. [`tests/e2e/two-versions-test.mjs`](../tests/e2e/two-versions-test.mjs) tries both.

A data directory with a `kural.json` and no `rules.json` is not converted any more; 0.2 does that once at its start. `--p2p-encryption prefer` is refused before anything is written, so take it out of a start script; and `/status` `p2p` has no `plain`. The list of known networks in 0.3 is empty.

**The wallet.** The wallet of 0.3 does nothing with a node of 0.2, and it does not open a keystore that names no network (one made before the networks had names): `OTHER NETWORK`. Such a keystore stays as it is, and 0.2 opens it.
Only `mnemonic` works with it, in a terminal, so nobody needs the old program to read the 24 words. For a network of 0.3 make a new wallet with `create --network <name>`, with new words: the old ones would give the same keys on both networks.
The scripts that you have must name the network too: `create` and `restore` without `--network` are refused. The node's option `--fee-height` is gone.

Finish what is under way with the wallet of 0.2 before you put 0.3 in its place on a computer: open swaps, purchases of names (their deposit burns after about a day) and payments that are in no block yet. 0.3 cannot finish them, because their
network is one of 0.2.

## The desktop program

For the picture and its rooms on Windows. A node that you run yourself is upgraded as above.

**From 0.2 to 0.3 this is no update.** The new file opens, but it does not start the node of a network of 0.2 (the section above); the reason is in the node's log, which its menu opens. It changes nothing: put the old file back.
What follows holds between two versions of 0.3.

1. Download the new file and check it ([`RELEASING.md`](RELEASING.md)).
2. Finish what is under way: a purchase of a name, and a swap in which coins are locked. Wait until every payment is in a block. The node that ends in step 3 loses what still waits, and a payment that
   was made with a version before `handed-over.json` is not kept: the new one neither hands it over nor asks before you make an equal one.
3. Choose "Close" in the menu of the picture. The node that the program started ends with it. Wait until it is gone; Windows does not replace a file that runs.
4. Keep the old file under another name, put the new one in its place under the old name, and open it.

It asks nothing. Address, balance, names, messages, open swaps, the language and the settings are as before, and the node goes on from the block where it stopped. Offers on the board are in the memory of
the node only: look whether yours is still there. The wallet is in the folder `JJ` in your user folder, not in the program file; the 24 words are its backup, not a copy of the program.

**Going back** works in the same way, with the old file in the place of the new one. The older file keeps the wallet, the names and the open swaps, and its node goes on where the newer one stopped. It shows only what its version knows:
messages written in a session appear as "signature invalid", and one from before the room of messages shows none that you sent to others.
An older file does not know the payments that are kept in `handed-over.json`: wait until they are in blocks, or do what "The wallet's `handed-over.json`" below says, before you go back.

[`tests/update_trials.py`](../tests/update_trials.py) puts this version in the place of a build of 24 December 2026, which is of 0.2, and then the old one back: it tries what is said about 0.2 above, and says at its top what
it does not prove. An update between two versions of 0.3 is not tried yet, because there is only one.

## Backup

The supervisor copies these files once a day and keeps 7 days; `jjnet supervisor backup` does it now. Without the supervisor, stop the node and
copy them yourself:

| File | What you lose without it |
|---|---|
| `kimlik.json` | the node's identity: membership, scores, a bond. **Secret** |
| `noise-key.json`, `peer-ids.json` | the transport key and pinned peers. **The key is secret.** With another key, peers refuse this identity for up to 30 days |
| `oy-kaydi.jsonl` | the vote log: which finality votes this identity signed |
| `finality-halt.json` | a halt after conflicting finals, or your decision about it |
| `rules.json` | the rules; a chain without them does not start |
| `join.json` | the checkpoint the node started with and the options kept by `jjnet setup` (not every node has it). Without it the node no longer insists on that block |
| `zincir.jsonl`, `kilit.json` | the chain and the last finality proof; peers have the chain |
| `hizmet.jsonl`, `zarflar.jsonl`, `dosya/` | sites, mailboxes, mail, messages, files |

**Do not copy `vote-log-marker.json`.** The node tells by it whether the vote log is the one it wrote last. If you copied the whole directory or a disk
image, delete the marker in the copy before a node starts on it.

`verified-chain.json` is not in the backup either. It says which part of the chain file this node has verified, so that a start need not compute
the proof of work of every block again. Without it, or beside another chain file, the node verifies the whole file once, about 30 to 60 minutes per
100,000 blocks, and writes a new one. That is what happens after a restore. Deleting it is always safe.

The keystore (`cuzdan.json`) is not in the node's directory and not in the backup. Its 24 words are its backup.

### Restoring a node

Copy the files into an empty data directory and start the node with `--network` and a peer. It starts where the backup ends and catches up.

### Restoring a member node

Votes signed after the backup are not in its log, and a vote that conflicts with a forgotten one costs half the bond and excludes the identity for good.
README.md ("Restoring a node that signs finality votes") has the whole procedure. In short:

- **With a bond at stake, do not restore the identity.** Start the node with a new one, bond that, and unbond the old one.
- If the disk of the old node still has its directory, use that directory, with its marker, instead of the backup. Never put a log from one place beside a
  marker from another, and never run one identity in two places.
- **Why a restored node stays silent for a while.** It sees that the log has no marker and withholds its votes. It syncs, asks its peers for its own votes
  (two peers, or one after 10 minutes), and votes again only from a justified block more than 2E (`finalityEpochBlocks`) above everything it has seen: about a
  day with the default values. Such a vote cannot conflict with a forgotten one. `/status` `finalityV2.voteQuarantine` names the height it waits for. A quiet
  member leaves the set for inactivity meanwhile and comes back by voting.
- With three or four members the silence can stop finality, and then the wait does not end by itself: README.md has the two ways out.
- `--finality-vote-now` skips the wait and takes the risk. Never leave it in a start script.

## Rules changes and future heights

A new consensus rule is in the program first and does nothing. It becomes active through a key in `rules.json`, with a height in the
future. All operators install the same file before that height.

While the heights are ahead of the tip, a node with the new file and one with the old file stay connected, and both show the
difference in the log and in `/status` `peerWarnings`. This holds only for a key that carries its own height. A key without one counts as in force
at once, and the peers are dropped.

**A node that does not upgrade before height H:**

- *New program, old rules file:* it warns until H. From H on it drops, and is dropped by, the peers with the new rules. It follows the old rules
  alone or with others like it: a chain of its own. It does not stop by itself. Payments seen there mean nothing on the other chain.
- *Old program, new rules file:* do not do this. From 0.3 on a program refuses a file with a key that it does not know (`rules: unknown key ...`,
  exit code 3), so the node stays off until the program is updated too. 0.2 ignores such a key, shows the right `rulesHash`, and still breaks
  the rule. **The hash proves the file, not the program.** That is why the program is installed, and its version checked, first.
- *Old program, old rules file:* as the first case.

To come back after H: stop the node, install the program and the rules file, and start it with `--rules-hash` and a peer. Blocks above H that break
the new rules are refused when the file is read again, and the right ones come from the peers. If the node stays below H, move `zincir.jsonl` away
(keep it, and keep the vote log and its marker in place) and let it download the chain.

### Rollback

- **Before H**: stop, put the old program and, if it was changed, the old rules file back, start. The data files are the same. If a release
  changes a file format, its notes say so; then restore the backup, with the caution about votes above.
  The sites, mailboxes, mail and names in a `hizmet.jsonl` that was cleaned (see "Recovery drill") are read by older programs as before. They
  skip the `mail-gone` lines, so with them an expired mail can show up again if somebody sends it as new.
  A program from before the vote-log marker does not write it; when the newer one comes back it withholds votes as after a restore.
- **From H on there is no rollback for one node.** The old rules are another chain. A fault found after H needs a new release that all operators install.
- A height can be moved or taken back only while it is ahead of the tip, with a new rules file and hash, installed by everyone.

## Activating finality v2

The order matters. Do not start a step before the one above it is confirmed.

1. **The release everywhere.** Publish the release that supports the pinned start block (`finalityV2Start`).
   Every operator installs it with the **old** rules file. An older program drops peers that announce the pin, and would not apply it.
2. **Check the version, node by node.** Every known node must show the release's number in `/status` `version`, and its operator
   confirms the commit from `jjnet --version` or the start log; the commit is not public. `peerVersionClaims` on your own node shows peers you may have forgotten. An unknown node is a reason to wait, not to assume.
3. **Enough members.** At least 5 scored finality members. (The program needs 3; with 3 or 4, one or two silent nodes stop finality.) The goal is at least 3 operators; as long as one runs them all, a final says only that this operator's nodes voted for it.
4. **The rules file with the pinned start block.** Choose S: an existing, recent block, final under the old rule, whose state has those members.
   `finalityV2Start` holds its height and hash. The node warns when the set at S has fewer members than `finalityMinMembers`.
5. **The height in the future.** The same file sets `finalityV2Height` H, with time for every operator to install it. The program refuses a pin
   without the height, so steps 4 and 5 are one file. Rehearse it on a copy of the chain with `verify-chain`. Publish the file and its rules
   hash in two places. Operators install it as in "Every upgrade", with `--rules-hash`.
   **Every member restarts with the new file while the chain is still more than 2E blocks below H** (1440 with the default values, about a day), and
   stays connected to at least two peers. A node writes its vote-log marker only with `finalityV2Height` in its rules, so an identity from
   before has none and starts in quarantine. More than 2E below H that ends as soon as the node has synced, because no vote can exist yet. Closer to H all such members
   would be quarantined together, and finality could not start without `--finality-vote-now`. So choose H well above 2E, for example several days ahead.
6. **Check again before H:** every known node reports the new `rulesHash` *and* the version of step 2, and every member
   shows `finalityV2.voteQuarantine` null. Do this while there are still more than 2E blocks to H. If one is missing, move H while it is still ahead.
7. **After H:** `/status` `finalityV2`: `active`, then the first final voted by the members, then finals at a normal pace, `halted` stays null.
8. Only then consider `bondHeight`.

## Probers: which node is their own

A prober now takes the word of its own nodes only, and hands its rounds to them only ([`PROBERS.md`](PROBERS.md), "Its own nodes"). Without a new option that is the **first entry of `--nodes`**.
If none of its own nodes is up to date, the rounds wait. If the second entry is yours too, add `--own 2`; with the server scripts that is `PROBE_OWN=2` in `node.conf`.
If the first one is not a node that you run or trust, change the order.

On a prober machine of the server scripts: `setup.sh install` with the new program and its checksum, as the first time. It puts the new program and the new unit in place; nothing else runs there that would need a backup. The unit belongs to the program: with the old one `PROBE_OWN` has no effect, and its limit of 64 tasks is too low for a long list
(`TasksMax` is 200 now). Whoever has a unit of his own changes both there.
Then `sudo systemctl restart jj-testnet-prober.service`, and look at the first line of its log: `(--own N)` has to be the number that you mean.
After the first round there has to be one line `<node> is measured as <identity>` for each entry of `--nodes`. An entry without it gets no results until it answers, and an old score of it stands still (with `proberRecordHeight` it goes after a week); the log names it (`it is not known who they are`).
The way back is the same command with the old program and its checksum, and the restart. An older program starts with this unit too: it does not know `--own` and ignores it, and the first line of its log does not have it.

Probers keep a new small file beside the key, `<key file>.state`: the next number and the identities of the entries ([`PROBERS.md`](PROBERS.md)). It holds no secret. Copy it together with the key, while the prober is stopped.
If the prober does not start and names this file, the file is damaged or belongs to another key: put the right one back, or move it away; without it the prober takes the next number and the identities from the nodes anew.

## Activating compact prober records

`proberRecordHeight` H changes how probers write their results ([`PROBERS.md`](PROBERS.md), "Compact records"). The same results give the same scores as before. What changes: scores for nodes that a prober
has not tested for a week are deleted, the first ones a week after H. Make sure before H that every prober tests every node that should stay a member. Nodes keep no new files. It needs `proberSetHeight` at or
below H; on a chain that does not have it yet, both can get the same future height.

1. **The release everywhere, with the old rules file.** Every node **and every prober machine**. An older node drops peers that announce the key only at H, but then it refuses the blocks
   with records; an older prober program goes on with single results, which no block takes from H on.
2. Check every known node's `/status` `version`, and ask each prober operator.
3. **The rules file with H in the future,** at least two days of blocks ahead, as in "Every upgrade". Rehearse it with `verify-chain` on a copy of the chain. Restart the probers' nodes first, then the others.
   The prober program itself needs no restart once it is the new release: it reads the rules from its node.
4. **After H:** the first block with a `denemeler` transaction of every prober within one interval, and scores that go on as before. If a prober writes nothing, look at its log: `a round was refused`
   names the reason, and `GET /probe-list/<its address>` on its node must show `compact: true`.

At H a running prober starts over by itself: it gives up what is not in a block by H - 1, says so in one line with the count, and writes records from then on. If a reorg replaces block H - 1 after that, results around it can be lost; the prober itself sends none twice, and writes nothing until its node is at H again.

## Recovery drill

Run it before you need it. `scripts/recovery-drill.mjs` (Node.js 21.7 or newer) has two commands:

- `check <data directory> [--rules-hash <hash>]` reads a stopped node's directory or a backup and reports damage. It writes nothing.
- `run --program <jjnet>` plays the chain file, rules file and backup cases below on two throwaway nodes of its own, in a temporary folder.

What the node does (tests: `tests/chain_file.rs`, `blocks_on_disk.rs`, `votelog_rules.rs`, `rules_source.rs`, and whole cases in `tests/recovery.rs`):

| Case | What the node does | What you do |
|---|---|---|
| Chain file, last line cut off (power loss) | Cuts it off with a warning, keeps it as `zincir.jsonl.torn-<offset>`, fetches the block again | Nothing |
| Chain file, damage anywhere else (a broken line, a byte that is not UTF-8) | Refuses to start: `CHAIN FILE DAMAGED`, with byte and line | `jjnet repair-chain --data <dir>` keeps the part before the damage and puts the damaged file aside as `zincir.jsonl.damaged`. Start with a peer: it has the missing blocks. Without any peer, restore a backup if that reaches higher |
| Chain file, damage that still looks like a line (a changed digit, a missing line) | Starts at the block before it and warns once: `WARNING: CHAIN FILE`, with the first line, the reason and the number of blocks not used. Fetches them from peers; then later starts say nothing | Start with a peer. Without any peer those blocks are lost: restore a backup if that reaches higher. The same warning comes with other rules than before, or a wrong clock |
| `verified-chain.json` missing, or the chain file was edited, repaired, restored or swapped | Verifies every block in full, the log says why. `--recheck` makes it do so at any time | Nothing; a long chain takes a while |
| The disk is full, or a file cannot be written | Goes on. Takes a half-written line back, so the file stays whole; if it cannot, it writes nothing behind it. One `WARNING: CANNOT WRITE` in the log, and `/status` `diskWarnings` while it lasts. **Blocks wait in memory** and are written in order once the disk works again, so the chain file is complete without a peer | Make room **before you stop the node**: blocks that still wait are lost with a stop, and come back from peers only. Sites, mailboxes, mail and messages that arrived meanwhile are missing from the file; after a restart they come back only from peers that have them |
| A block in the chain file cannot be read back while the node runs (a bad disk, or somebody changed the file) | Goes on. Each block read from the file is checked; one that is not what was stored counts as missing and is not served to peers. One `WARNING: CANNOT READ BACK` in the log, and `/status` `diskWarnings` while there are such blocks | Check the disk. Restart the node: the start finds the damage as in the rows above, and the blocks come back from peers |
| `hizmet.jsonl` or `zarflar.jsonl`, last line cut off | Cuts it off with a warning, keeps it as `<file>.torn-<offset>` | Nothing |
| `hizmet.jsonl` or `zarflar.jsonl`, damage anywhere else | The records are independent: skips the damaged lines, one warning with their number, uses the rest. The damaged file is kept as `<file>.damaged` | Nothing; peers have the site, mail or message again in most cases |
| `hizmet.jsonl` has grown: replaced sites and mailboxes, removed names, expired mail | Takes out the lines that are no longer needed, at a start, when that frees at least 1 MB and a quarter of the file. One log line with the sizes. Of expired mail 67 bytes each stay, so that it does not come back. If the new file cannot be written, the old one stays: `WARNING: CANNOT WRITE` and `diskWarnings` as above, and the next start tries again | Nothing. A node that runs for months cleans at its next start |
| This computer's clock is far ahead | Does not serve mail and messages that look expired, but keeps them in `hizmet.jsonl` and `zarflar.jsonl` until the newest block's time says so too | Set the clock and restart: they are back |
| `rules.json` missing beside a chain | Refuses to start: `RULES MISSING` | Put the file back, or `--rules-hash <hash>` and a peer |
| `rules.json` broken | Refuses to start | The same; remove the broken file first if you use `--rules-hash` |
| Vote log, last line cut off | Cuts it off, keeps it as `oy-kaydi.jsonl.torn-<offset>`, goes on: that vote was never sent | Nothing |
| Vote log, damage anywhere else, or not readable | Runs, but does not vote; `/status` `finalityV2.voteLog` names the line | Repair that line from a copy. Without the file the node withholds its votes as after a restore |
| Vote log or marker missing, or an older copy | Withholds its votes until that is safe | See "Restoring a member node" |
| `kimlik.json` missing | Starts with a new identity, as somebody else | Compare `adres`; restore the file |
| `finality-halt.json` present | Stays halted until you decide | README.md, "The limit W" |

These files are replaced in one step (a new version is written beside the old one, synced, and renamed), so a crash leaves the old one or the new one: `rules.json`,
`kilit.json`, `zarflar.jsonl`, `hizmet.jsonl`, `peer-ids.json`, `finality-halt.json`, `vote-log-marker.json`, `join.json`, a prober's `<key file>.state`, the chain file when another chain is adopted, and the wallet's
`name-commits.json`. `kimlik.json`, `noise-key.json`, the prober's key and the keystore are made whole or not at all, and never overwritten. A backup that fails leaves the earlier one of the
day. A leftover `*.new` is an unfinished version and can be deleted while the node is stopped.
The wallet's `handed-over.json` is replaced in one step too. An older wallet does not read it. So before you go back to one, run `send-again` for each keystore,
each network and each `--identity` that you use. For every line that ends with `NOT at the node`, run `send-again <id>`. Go back when each line that is left says `DID NOT GO`, `not known what became of it`
or `in block <height>, kept until that block stays`, or when no payment is kept. Lines of the first two kinds stay for seven days and need nothing. With `was seen in block <height> earlier` do not go back yet: wait until the node has caught up, or use another node. Otherwise the older one can take the number of a payment that has not gone.
For scripts: `send` without a terminal refuses a payment that is equal to one in no block yet (same account, recipient and amount). One that means to pay twice adds `--second-payment`.

Do not edit, replace or move the chain file while the node runs: it reads old blocks from it. The file's form has not changed, so an older program can go on with
it, and a newer one takes over a data directory as it is.

If you move the chain file away, keep `oy-kaydi.jsonl`, `vote-log-marker.json`, `finality-halt.json` and `join.json`. A file `zincir.jsonl.left-<height>` holds a branch that the node gave up for its checkpoint
([`JOINING.md`](JOINING.md)); the node does not read it, and it is not in the backup. A node without its chain has forgotten which blocks were final, and
follows what its peers show it. Start it with peers you trust, and with finality v2 compare a recent final block with another operator, or
pass it as `--finality-checkpoint`.
