# Probers: who runs them and how they are changed

Probers are the keys that write probe records (`deneme`, or `denemeler` from `proberRecordHeight` on). Their results set the work scores, and those scores decide who receives a reward share and which nodes are finality candidates. This document is the operating procedure for probers. The consensus rules themselves are in `src/chain.rs` and PROTOCOL.md (`probers`, `proberSchedule`, `proberSetHeight`, `proberRecordHeight`, `scoreHeight`; "Prober records").

## What the rules guarantee, and what they do not
- From `proberSetHeight` on, every authorised prober has its own score column, and the effective score is the lower median of the authorised probers' columns. A single dishonest prober out of three cannot make a node a member, nor drop an honest one. Two out of three can.
- The rules cannot tell who runs a key. Three keys held by one person give no protection at all. **Independence comes only from this procedure, not from the code.**
- The rules require `proberSetHeight` ≥ `scoreHeight`. Below `scoreHeight` the start score is 0.7, which is above the threshold, so silent probers would count every node as a member.

## The set
- **Size:** three probers. That is the smallest set in which one fault is tolerated. A larger set is better once more independent operators exist; keep the count odd.
- **Operators:** each prober is run by a different person, on a different machine and network (a different provider or home connection). No operator holds another prober's key.
- **Public list:** the operators and their addresses are listed in the rules file history and in the release notes.

### Public test network
On the public test network all three probers are run by the project. **That gives no independence.** It only exercises the mechanics: three columns, the median, and schedule changes. It must be stated as such in the test-network announcement.

## Keys
- **Generation and storage:** each operator creates the prober key on the machine that runs it, from a fresh seed. The seed is written down offline and never stored in chat, mail, cloud notes or the repository.
- **Separation:** the prober key is used for nothing else: no wallet funds, no node identity, no mailbox.
- **On disk:** the key file lives in the prober's data directory with owner-only permissions, and the machine runs nothing else that is reachable from the internet.
- **Rotation:** at least once a year, and immediately after any doubt. The state file beside the old key goes with it ("Its own nodes").

## Interval

`jjnet prober --interval <seconds>` is the time between two rounds; all probers of a network use the same. The default is 900. **A network without finality v2
sets 300 explicitly.** No consensus rule knows the interval: a score moves with each record, so the pace of the records is the pace of the scores.

| | Good or failed rounds | 300 s | 900 s |
|---|---|---|---|
| A new node reaches 0.6 and counts as a member | 3 good | 10 minutes | 30 minutes |
| A node with a full score stops and falls below 0.6 | 5 failed | 25 minutes | 75 minutes |
| The same for `mesaj`, on average (see "Who is asked for `mesaj`") | 5 failed, in 8 rounds | 40 minutes | 2 hours |
| A node that was away for a day or more is back at 0.6 | 9 good | 45 minutes | 2 hours 15 minutes |
| Single results in the chain, per day, 5 nodes and 3 probers | | 7 MB | 2.4 MB |
| Compact records (`proberRecordHeight`), the same network | | 0.3 MB | 0.1 MB |

- **Finality v2:** the member set changes once per epoch (about 12 hours) and drops members that do not vote, so the slower pace changes almost nothing.
- **Before finality v2** the members of each block are the nodes that are scored at that moment. A dead member counts until its score has fallen, and more than two thirds of the members must sign. In a small
  set, for example one of three, no block becomes final in that time. Hence 300 s.
- **Rewards:** a dead node keeps its part of the service share for the same time. On the other hand a restart of some minutes costs a node nothing.
- A shorter interval is for tests. At 20 s, the earlier default, three probers write 105 MB of single results a day for 5 nodes, and more than 5 nodes no longer fit in the blocks of the built-in miner.
  With compact records it is 4.7 MB, but a prober can write one record per block: an interval below the block time piles up rounds.

## Its own nodes

A prober cannot find out by itself who owns a name, which pages there are, or what is in the chain. It takes the word of its **own nodes** for that: the first entry of `--nodes`, or the first N with `--own N`.
All other entries are measured only. They never take the place of an own node, however late or silent that one is, and what one of them answers
decides about the results of the identity that it gives, and about no others. That identity is the first one that it gave, for as long as the prober's state file is there (see below); from then on another one
counts as a failure of the first. The log names each new one: `<node> is measured as <identity>`. The program does not check that an entry holds the identity that it names. So take only nodes into the list whose
address their operator has told you, and compare the identity with what the operator says. If two entries name one identity and you do not know why, take one of them out.

**The principle: a failure is written only when an own node passed the very same question in the same round.** The reason of a failure can be one that all nodes have; the own node shows that it is not. So:

- If the own node in use does not do `mesaj`, `site` or `isim` itself, whatever the reason, nobody is measured by that kind in the round: neither good nor failed.
- An entry that gives no `/status`, or another identity, is compared by `/status` alone. The own node in use answered it, so the entry fails all kinds that are asked, also one that the own node does not do itself.
  An own node that is not in use is measured like every other entry, by the same short question. That its whole `/status` is too long or too slow only means that it is not up to date.
- A page is asked for in the round after the one in which the own node named it, and only if the own nodes name it still: a new page had a round's time to reach the others.
- For `mail` the question is whether it reached the node. With two or more own nodes that are up to date, one of them at which it was not left has to have it. One own node alone can only show that it has it.
- With no own node in use no failure is written, only what was good.

**What counts as a failure:** that a node said no or something wrong, or that it said nothing in the time that a request has. What was cut, because it was longer than an answer may be, took longer, or had more open brackets or a longer number than an answer may have, is **not measured**.
The same if the node says that its store of envelopes is `full`, or that it takes one only with more zero bits in its stamp than it was given (`stamp` with `bits`): others can have filled it. A kind that goes on being cut or `full` while the own node in use can be measured counts as failed; the log says when that begins and ends.
For `mail` the prober cannot see that a store is full, because it leaves the mail at its own node only: a node that has no room for the mail when it is passed on fails `mail`.

**Entries that are given by a name.** What counts is what the system says about a name that leads nowhere:

- *There is no such name* counts like an answer that is cut: not measured at first, and failed from the fourth round in a row on. That holds also for the only name of the list.
- *Nobody answered the lookup* (the prober has no network, or the name server is silent) is not measured, however long it lasts.
- **Linux tells the two apart. Windows and macOS do not**: they say the same in both cases. There a name that leads nowhere counts like the first case only in a round in which another entry by name, not one of the own nodes, led to a public
  address: that shows that names can be looked up. Otherwise it is not measured. So on these systems a list with one single name never fails that entry when its name is gone. Give such an entry by its address.
- No place or no thread in the prober to look a name up: not measured.

**Who is asked for `mesaj`.** An entry whose last 9 results of `mesaj` in this run of the prober were good is asked in one round of four, drawn by chance for each entry. Every other one is asked in each round: a new one, one that comes
back, one that failed or was not measured because of its own answer. After 9 good results a score is at 0.6 or above, wherever it began, so nobody reaches 0.6 later than by a result in each round. One that stops is asked after four rounds
on average, and from then on in each round. The chance comes from the random numbers of the prober's computer, not from anything in the chain, and it is not told to anybody: a node cannot reckon in which rounds it is asked. The own nodes get an envelope in every
round, because without their answer nobody can fail; a result of theirs is written only in the rounds that are drawn for them too. Two entries of one node are asked in the same rounds.

A probe leaves an envelope at each entry that is asked, the nodes pass it on to each other, and each keeps it for a week. While all entries do well, the probers of a network leave about a quarter of entries × probers × rounds of them; in bad times it can be all: 672 rounds a week at 900 s, 2016 at 300 s. With three probers keep the list below about 30 entries at 300 s, and below
90 at 900 s; with more probers accordingly shorter. Above that the stores of the nodes get full of probes, `mesaj` is not measured, and messages of others are refused too.

- Of an answer only the fields that are needed are kept. It may have 1 MB, a file of a site 9 MB, `/probe-list` 3 MB, and `/status` of an own node, `/sites`, `/name-list` and the mail under a tag 32 MB and ten seconds.
- The `/status` of an entry that is only measured is read up to its identity and no further.
- Every request has its whole time, whatever the others took. The entries are asked beside each other, so many at once that a round takes no more than half the interval even if each of them takes all its time. More than
  64 at once it never is: that is enough time for about 190 entries at 300 s (the stores of the nodes set a lower limit, see above), since one entry can take 38 s and three after each other fit into half the interval. With more the log says that a round can take longer.
  The stamps for what is left at the entries are made before anybody is asked, and their time comes off that half: about a tenth of a second of one processor for each entry.
  What the prober asks its own nodes before and after that (a page, a name, the mail once more, handing over the round) is not in this calculation. The interval begins when the round has ended.

- **Put a node that you run yourself first.** With two or more of them, put them all in front and say how many (`--own 2`): the program uses the first one that is up to date, asks the others too who
  owns a name and which pages there are, and compares once in a round what they have in the chain. They need the same rules file.
- **Without a node of your own,** put first the node of somebody you trust, and know that this prober is then as good as that node.
- **The probers of a network must not take the same node's word.** The list of nodes can be the same for all; the first entry is a different one for each. Otherwise one node decides for all of them, and
  the median of the columns protects nobody.

What a wrong word of an own node can do: name a wrong owner or a page that nobody else has, so that the others fail `isim` and `site` with this prober (with two own nodes both must say it as long as both are
up to date; otherwise the one that is left decides alone); name pages that it does not give, so that `site` is not measured, since a page is taken from own nodes only; keep the probe mail for itself, so that the others fail `mail` (with two own nodes: so that nobody fails it); not take the probe mail or the probe page, or fail a kind itself, `mesaj` too, so that nobody is measured by it (with two own nodes the one in use decides, and for `mail` any of them); say that rounds are in the chain that are not, or take them and keep them, so that they are
lost; name a next number far ahead, to which the round is then bound; name another network or other rules, or nothing at all, so that nothing is measured or written. Whoever can change what comes over plain HTTP
between the prober and its own node can do the same. What it cannot do: have one round counted twice, or make an entry that does `mesaj` fail it.

The program keeps a small state in `<key file>.state`: the prober's address, and for each network by its name the highest next number that it believed and the identity of each entry. After a restart an own node that
names a lower number is so believed after 60 looks only, as in the run before, and each round says that it waits. The number is kept only on a network with `proberRecordHeight`. The start names what was kept. If the file cannot be read or
belongs to another key, the prober does not start and says why.

- **To let one entry change its identity:** stop the prober, take the line of this address out of `entries` in the file (each entry has a line of its own, once this version has written the file; behind the last one there is no comma), start the prober, and compare the new line `<node> is measured as <identity>` with what the operator says.
  The same if the new identity is that of an own node: until then that node is not used, and the next own one takes over or the rounds wait.
- **If a network begins anew under the same name:** stop the prober, delete the file, start the prober. Every entry then gives its identity anew, so compare them all.
- While the prober runs, a change of the file does nothing.
- **With a new key** at the same path move the old file away too.

What the log says:

| Line | Meaning |
|---|---|
| `the rounds go to <node> now; <node>: <why>` | another own node is used from here on, or the same one again after a wait, and what is wrong with those before it (`it does not answer`; `its answer is cut (…)`; `it does not give the identity as which it is measured`; `its rules name another network than the one that this run is on`, which is that of the first own node that could be used; …). A node counts as up to date if it answers and its newest block is not older than 30 block times by its own clock |
| `WARNING: no node of its own is up to date` | in each round until one is. The own nodes are syncing or not running, or the network stands still, or their `/status` is longer than 32 MB or takes more than ten seconds (it lists every balance). The rounds wait; they have good results of `mesaj` only, and no failures |
| `WARNING: no node of --nodes gives a /status that can be used` | nothing was measured, and nothing is made up for later |
| `WARNING: its own nodes do not name the same owner`, `… the same pages` | nothing of that kind is measured in this round. Now and then right after a change; look at the nodes if it stays |
| `WARNING: none of its own nodes has the mail that was left there` | nobody is measured by `mail` in this round, but for entries that gave no `/status`. The own node was started anew, or does not keep mail |
| `WARNING: of its own nodes only <node> has the mail, where it was left` | nobody fails `mail` in this round. The own nodes do not pass mail on to each other, or the other one has no room: look at both |
| `WARNING: its own node <node>: it does not take …; it does not name …` | what the own node in use does not take or give in this round (its pages, the probe mail, the names, and in a line of its own the probe page or a page for the next round), each with the reason, and what is not asked for because of it. A page that is not named any more: it was replaced since the round before. `full`: its store of mail has no room |
| `WARNING: <node> said a round ago that the next number in the chain is N, and <node> says M now` | one of the two is on another branch, or says something wrong |
| `WARNING: the rules of <node> are others than those that are used` | an own node has another rules file: `proberRecordHeight` or `network` differs |
| `WARNING: <node> says that block N takes records` (or `single results`)`, and its rules say something else` | it is not believed, and gets no rounds |
| `kept from before, network "<name>": …` | at the start: what the state file holds, see above |
| `<node> is measured as <identity>` | once for each entry |
| `WARNING: <node> is measured as <identity>, like <node>: they count as one node` | two entries gave the same identity. If you do not know why, take one of them out |
| `WARNING: the network is "<name>" and not "<name>", as was said before` | at the start no own node could be used, and one that is behind named another network. The rounds from that time are dropped |
| `WARNING: the rounds wait: <node> names N as the next number in the chain, and M was believed before …` | in each round. The own node is on another branch or syncing, or the file is of a network that began anew |
| `WARNING: <node>: names N …: after 60 looks the node is believed` | it was below what was seen before, and no other own node was up to date |
| `WARNING: <node>: … below the height for records` | nothing is written until that height is there again. If it never came (one wrong answer named it), start the prober anew |
| `WARNING: <node>: a round was refused: unauthorized` (or `format`) | the round is given up. `unauthorized`: the key is not in the rules. `format`: another program or other rules |
| `WARNING: <node>: a round was refused: <why>; it is tried again`, `a result was refused: …`, `a round was sent N times and not answered` | once in a round. `kind`: the wrong form, so an old rules file or an old program. `network`: another network's name |
| `WARNING: <node>: the list is full`, `… have no room at its number any more` | the results that are named there are not written |
| `WARNING: 100 rounds wait for the chain; the oldest is given up` | the network stands still, or the own node does not pass the records on |
| `WARNING: <node> gives the identity …`, `… no identity (adres)` | all of it counts as failed for the identity that is kept, or it is not measured if it never gave one. If its operator made a new identity, see above |
| `WARNING: cannot write <file>` | the state file, see above. The prober goes on and tries it again; after a restart it knows less |
| `WARNING: no answer, and it is not known who they are: <node>, …`, `WARNING: no /status that can be used, and …`, `WARNING: a name that leads nowhere, and …` | in the first round and then every 20 rounds. These entries have not said who they are since the state file was made: the first ones say nothing, the others say something that is no `/status`. They get no results, not even failures. A score from before stands still, and with `proberRecordHeight` it goes after a week (see "Nodes that are no longer tested"). Look whether the address is right and a JJ node runs there |
| `WARNING: its own node <node> does not do <kind> itself (<why>)` | nobody is measured by this kind in this round, see "The principle". If it stays, look at that node; for `mesaj` its store of envelopes can be full, and then it is probably the same at the others |
| `WARNING: <kind> has not been measured for N rounds: scores of nodes that are up stand still` | from the 12th round in a row on, in each round until the kind is measured again. The other lines of the round say why |
| `WARNING: nothing was measured in this round: nothing is written` | no record for this round. The other lines say why |
| `WARNING: the prober itself could not look up the names of <node>, …` | the prober's computer had no place or no thread for it. Not measured in this round, and no word about these nodes |
| `WARNING: the names of <node>, … led nowhere, and it is not known whether they are gone or cannot be looked up here` | not measured in this round, see "Entries that are given by a name". If it stays, look at the name server of this computer, then at the names |
| `WARNING: the stamps cannot be made: this round is not made` | the program itself broke while it made them. Please report it |
| `WARNING: the program itself broke while it asked <node>` | an error in the prober, not in the node. Please report it with the lines before it |
| `not measured, because an answer was cut (…): <node> <kind>, …`, `not measured, because its store is full: …`, `not measured, because its name leads nowhere: …` | see "What counts as a failure". All kinds of an entry: already its `/status` |
| `WARNING: <node> <kind> goes on being cut` (or `full`, or `without a name that leads somewhere`), `<node> <kind>: an answer that is cut or full, or a name that is gone, counts as not measured again` | from the first line to the second one such an answer of this kind counts as failed |
| `WARNING: N entries, and 64 are asked at once at most` | in the first round and then every 20 rounds, see above. A longer `--interval` or a shorter list |
| `WARNING: none of its own nodes gives the file <hash>` | no `site` in this round. An own node names a page that it does not have, or its line is too slow for it (30 seconds) |
| `WARNING: none of its own nodes has the mail any more` | an own node had it before the others were asked, and none has it after that. Nobody fails `mail` in this round |
| `FAILED: <node> <kind>, …` | the results of this round that are failures |
| `WARNING: … this round is not written`, `… the rest of this round is not written` | on a network without `proberRecordHeight`, where nothing waits: no own node is up to date, it does not say the next number, or it refused a result or did not answer. Also when no own node has answered since the start |

With one own node nobody contradicts it. Every 20 rounds, and when 5 of them wait, the log says `the next number in the chain is N, and M rounds wait`. Compare N now and then with `mined` in
`/probe-list/<address>` of a node elsewhere.

On a network that gets block times at a later height (`timedHeight`), a node below that height does not count as up to date. A prober there waits until the height is reached.

## Compact records (`proberRecordHeight`)

From that height on a prober writes one record per round with the results for all its nodes, instead of one transaction per node and kind. A round in which nothing was measured has none. The same results give the same
scores, to the last bit. Three probers at 900 s, measured (`tests/prober_records.rs`, `what_a_record_costs`):

| Nodes | Single results, per day | Compact records, per day | One record |
|---|---|---|---|
| 5 | 2.4 MB | 104 KB | 359 bytes |
| 50 | 23.6 MB | 130 KB | 449 bytes |
| 500 | 236 MB, more than the built-in miner's blocks take | 389 KB | 1,349 bytes |

A node costs 90 bytes more in the first record that names it. What an operator notices:

- **The program follows the rules by itself.** It asks its node which form the next block takes. At the height it starts over by itself: results that are in no
  block by then are given up, with one line that says how many, and records begin with the next round. A program from before this rule writes nothing that counts after the height; update it before.
- **Rounds wait for the chain.** A record waits until the one before it is in a block, and all wait while no node of its own is up to date (see above). The program keeps up to 100 rounds in memory, in order, and warns when it gives up the oldest. A stop of
  the program loses those that wait.
- **A round counts as a whole.** A miner that leaves the record out delays all its results. The single results no longer have signatures of their own; the record has.
- **A prober numbers its own nodes,** up to 5000 (`proberNodesMax`). With more than about 125 new nodes at once the first round takes several blocks.
- **A node that a prober no longer tests** loses that prober's scores and its number after a week (`proberNodeIdle`, 10080 blocks), if the prober has written at least 50 records since
  (`proberNodeIdleRounds`). See below.
- One key, one running program. Two with the same key always disturbed each other; now they also lose rounds.

### Nodes that are no longer tested

Below `proberRecordHeight` a score that nobody renews stays for ever, and so do a membership and a reward share that rest on it. From that height on:

| What happens | Scores of the node |
|---|---|
| One of three probers takes it off its list | after a week that prober counts with 0.5; the two others decide, nothing changes as long as they agree |
| Two of three take it off | after a week it is no longer a member and gets no share |
| All take it off | after a week it has left the state. Tested again, it starts like a new node |
| It is dead but still on the lists | failed results bring it below 0.6 within five rounds, as before. This is the fast way |
| A prober is silent, for whatever reason | nothing is deleted: its scores stand still. Two silent probers of three push nobody out, not even a node that the third one has given up |
| A silent prober comes back | it goes on from its old scores. Nothing is deleted before it has written 50 records, 12.5 hours at 900 s; so put back its whole `--nodes` list first |

- **A restart of the program while a node is down.** The identity of each entry is kept in the state file, so a node that is down at a restart goes on failing. Only an entry that has not answered since the file was made has no results.
- A prober that joined the set or that wrote single results before the height can have scores for nodes it never tests. They go a week and 50 records after its first record.
- Any kind of result counts as a test, and all kinds go together.
- `--interval` above about 3 hours would make the 50 records the slower limit.

## Changing the set: `proberSchedule`
Changes take effect from a height through the rules key `proberSchedule: [{ "height": H, "probers": [...] }]`. Choose H far enough ahead that all node operators can update their rules file before it: at least two days of blocks, and more for a planned change.

When the set changes at height H:
- a prober that leaves stops counting from H, and its columns are pruned;
- a prober that joins starts from the current effective score, so no score jumps at H.

### A prober goes offline
- Its last results keep counting. For a node it never tested it counts at the start value (0.5, below the threshold). With the lower median, the remaining two still decide, as long as they agree.
- If it stays offline for more than a day, replace it by a schedule change. With two silent probers the scores are frozen: a node that stops working keeps its membership, and a new node cannot get in. Act before that.

### A prober key is compromised (or its operator acts against the network)
1. Announce it.
2. Publish a schedule change that removes the key at the nearest safe height. Use a replacement key from another operator, or the two remaining probers until a third is found.
3. Until H, the compromised key is one of three columns. With the lower median it cannot change membership on its own.
4. Review its recent probe records, and record any wrong results in the incident note.

### An operator wants to stop
Use the same schedule change, with notice. Ideally the replacement operator is ready at the same H.

## Checks before a schedule change
- Every key in the new list has signed a test probe record on the test network.
- `proberSetHeight` ≥ `scoreHeight` still holds (and `proberRecordHeight` ≥ `proberSetHeight`), and the rules file passes the node's load checks (`rules invalid` otherwise).
- The change is announced together with H, the old list and the new list.

## Later
Bonded membership (rules key `bondHeight`, PROTOCOL.md "Bonded membership") makes finality membership depend on a locked bond as well as the score. Probers can then no longer bring in an identity without a bond. A dishonest majority of them can still keep everyone else out until only its own bonded identities remain; see [`THREAT_MODEL.md`](../THREAT_MODEL.md). It is meant for test networks first; a chain without `bondHeight` relies on the prober rules above.
