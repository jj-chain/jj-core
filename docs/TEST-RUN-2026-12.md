# A private test run, December 2026

How the network `jj-fable-test-1` has done since it began. The project runs all of it, and nobody else can join: this is not the public test network of [`TESTNET.md`](TESTNET.md), which does not run yet.
Its coins have no value. All times are UTC. The numbers go up to block 15,181 of 30 December 2026, 22:19; a second part follows when the network has run for 14 days without a break.

## What it is

- **One machine mines.** It found 15,166 of the 15,181 blocks. The other 15 are from a second machine, which has not mined since 22 December.
- **Two more nodes:** one that the others can reach, and one that only follows. They check every block and rule themselves.
- **Three probers** measure one of these nodes, and all four parts of the project's work on it: messages, sites, mail and names.
- **There is no finality.** No block of this network is final: it has no bonded members, and finality v2 is not in its rules.
- **It is hardly used.** Apart from the results of the probers the chain holds three payments, two names and one swap for worthless test coins of another network, all made as trials.

## What it shows, and what it does not

It shows that the program runs for days, that the nodes stay together, and that a node which was away comes back by itself.

It shows nothing about miners who compete, about finality, or about nodes of other people. One operator runs everything here and could change everything.

## Blocks

| | |
|---|---|
| First block | 17 December, 11:58 |
| Without a break since | 22 December, 07:22 (block 3,091) |
| Time between two blocks since then | 61.6 s on average, half of them under 42 s; the aim is 60 s |
| Longest wait since then | 9 min 12 s (25 December, 00:17) |
| Blocks on each whole day, 23 to 29 December | 1,395 to 1,409; 1,440 would be exactly 60 s |

A wait of some minutes is chance and not a fault: a block is found by luck, and now and then luck takes long.

## Breaks

**The chain stood still five times, all in the first days.** The computers were switched off, and with one miner nothing goes on then. For the first and the last break this is noted; for the three between them it is what the times suggest.

| After block | From | To | Length |
|---|---|---|---|
| 736 | 18 December, 00:36 | 18 December, 09:56 | 9 h 20 min |
| 1,474 | 18 December, 22:09 | 19 December, 07:03 | 8 h 53 min |
| 2,000 | 19 December, 15:39 | 20 December, 13:46 | 22 h 7 min |
| 2,029 | 20 December, 13:57 | 21 December, 07:08 | 17 h 11 min |
| 3,090 | 22 December, 00:51 | 22 December, 07:22 | 6 h 31 min |

**The node that the others reach was away twice since then.** The chain went on both times.

| When | Why | How long |
|---|---|---|
| 30 December, about 17:50 | its host was restarted by the provider | under 3 minutes |
| 30 December, 22:10:49 | it got a newer program | 45 seconds at most |

After both, the miner, the follower and the probers found it again by themselves, and the blocks that it had missed were handed to it. No result of a prober says "failed" because of it: a round in which the node was away gives no result.

## New programs

- **21 December, 0.1.0 to 0.2.0**, on all machines, with a new rule (swaps) that began about a day later at a set height.
- **30 December, 0.2.0 to a build of `main`** (commit `e473612`), on the node that the others reach and its probers. The file was built twice on different machines, with the same result ([`RELEASING.md`](RELEASING.md), "Two machines"), and first tried
  on a copy of the node's data. The node went on at the block where it had stopped, with the same address and the same rules. The miner still runs 0.2.0: both work together.

## Faults that were found, and are mended

| What happened | Since when it is mended |
|---|---|
| With 0.1.0 the node that the others reach stood still three times (after blocks 531, 1,639 and 2,140) while the miner went on alone. A miner that nobody can reach had to hand over every block itself, and one that was lost was never handed over again. The first two times the chain file was copied by hand | 0.2.0 hands over what is missing. It healed the third case by itself: 267 blocks. It has not come back, and `tests/e2e/bad-day.mjs` tries it every night |
| With 0.2.0 a node dropped expired messages only when it was started. After nine days it held about 10,600 where about 6,000 were due | in `main` since pull request #184. After the change of the program the expired ones were gone within minutes |

## Open

- **Three of the 9,352 records of the probers hold one failed message result each** (27 and 29 December). All three are from the same prober. The cause is not known.
- **The node with 0.2.0 did not end when it was asked to**, before the change of the program on 30 December, and was ended by force after 30 seconds. Its chain file was whole. The program has no answer of its own to the signal with which
  a container is stopped, and the system passes over that signal for the first process of a container. With `--init`, as [`ops/testnet/docker`](../ops/testnet/docker/README.md) says, a container ends at once; this one had been started without it. The program of `main` does the same and is to be mended.

A fault that touches security and is still open is not described in public before its mend is out ([`SECURITY.md`](../SECURITY.md)).
