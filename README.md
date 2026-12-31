# JJ

In other languages: [Türkçe](docs/README.tr.md)

JJ is an experimental peer-to-peer network with its own coin, also called JJ. The nodes keep the chain. They also host
small websites, mailboxes, mail and messages, and they resolve `.jj` names. This repository holds the core: the
consensus rules, the node, the wallet and the end-to-end tests.

## Status

- **Experimental.** There is no public network. A private chain run by the author exists and has only ever run on private
  machines. Its coins and those of the test network are test coins without value. A main network, if there is one, starts from
  its own first block, announced beforehand, and nothing of the earlier chains is carried over to it. At its start the members
  that make blocks final are nodes run by the author, so a final then means that the author's nodes voted for it. Membership goes
  by rule: a node that serves well and, once the network asks for a bond, puts it up becomes a member, whoever runs it ([`THREAT_MODEL.md`](THREAT_MODEL.md), "Finality v2").
- A public test network is being prepared: [`docs/TESTNET.md`](docs/TESTNET.md). It does not run yet.
- The next version changes the format once, among other things to signatures that are made to withstand quantum computers. Its design, not built yet: [`docs/NEXT-NETWORK.md`](docs/NEXT-NETWORK.md).
- The code runs on 64-bit Windows and Linux (x86-64), and on 64-bit ARM Linux.
- Some field names are Turkish, because the project started in Turkish and existing data
  is signed over those names. Each one is listed with its meaning in [`src/wire.rs`](src/wire.rs) and
  [`PROTOCOL.md`](PROTOCOL.md). Everything else is in English.
- [`docs/SPECIFICATION.md`](docs/SPECIFICATION.md): the rules of the chain, complete enough for a second implementation, with test vectors in
  [`tests/vectors/spec`](tests/vectors/spec). [`PROTOCOL.md`](PROTOCOL.md) is the entry point and the list of names.
- [`THREAT_MODEL.md`](THREAT_MODEL.md): what JJ protects, against whom, what it does not protect, and the accepted risks.
- [`SECURITY.md`](SECURITY.md): how to report a vulnerability privately.
- [`CONTRIBUTING.md`](CONTRIBUTING.md): build, test, and project habits for contributors.

## What is in here

| Path | What it is |
|---|---|
| `src/chain.rs` | Consensus rules: transactions, blocks, rewards, difficulty, RandomX proof of work, finality. |
| `src/blocks.rs` | Where the contents of the blocks are: in memory, or in the chain file with the last ones in memory. |
| `src/headers.rs` | What stays in memory of every block: parent, height, time, work. |
| `src/pmap.rs` | The map the states of the last blocks are kept in: what they have in common is in memory once. |
| `src/node.rs` | The node: storage, sync, block and tx relay, finality votes, mining, sites, mail, names, HTTP API, site gateway. |
| `src/wallet.rs`, `src/wallet_cli.rs` | Keystore (24 words, scrypt + AES-256-GCM), key derivation, encrypted envelopes, the wallet commands. |
| `src/messages.rs` | Messages between accounts: the sender's copy, where it lies, and what a reader takes for true. |
| `src/hidden_input.rs` | Turns the terminal echo off while a secret is typed. |
| `src/services.rs` | Sites, mailboxes, files, work stamps. |
| `src/bridge.rs` | Reads names on other networks (ENS, Base, Kaia, Unstoppable Domains, Solana Name Service) that their owners bound to JJ. |
| `src/prober.rs` | Probes nodes for the services they claim to provide and writes the results to the chain. |
| `src/setup.rs`, `assets/setup` | First run: the setup page on 127.0.0.1 and the same questions in the terminal. |
| `src/own_console.rs` | Started by double-click on Windows: keeps the window open after an error until a key is pressed. |
| `src/double_click.rs` | What a double-click does in a build without the desktop program: the setup, or the node it made before. With it, a double-click opens `picture/`. |
| `src/own_folders.rs` | Which node folders the setup made on this computer, and about which ones the user was asked, each with the digest of what decides what its node does. Any other folder, and one that has changed, is started by nothing without a question. |
| `src/join.rs`, `src/pin.rs`, `src/sshsig.rs` | The list of known networks (`assets/networks.json`, none open today), signed checkpoints, and the rule that a chain without the checkpoint block is never followed. |
| `src/supervisor.rs` | Keeps a node and its helper jobs running. |
| `src/wire.rs` | Every fixed protocol name, with its English meaning. |
| `src/finality.rs`, `src/votelog.rs`, `src/bond.rs` | Finality v2: its rules, the log of the votes that this node signed, the bonds of the members. |
| `src/rules.rs` | Where the rules of a node come from, and how the rules of a peer are compared with them. |
| `src/chain_file.rs`, `src/appends.rs`, `src/verified.rs` | Files that must be whole after a crash; the files that only grow; which part of the chain file this node has verified before. |
| `src/resync.rs`, `src/final_claims.rs`, `src/early_sigs.rs` | Loading a fork that is deeper than `stateDepth`; finals that peers claim; finality signatures that arrive before their block. |
| `src/p2p.rs`, `src/peers.rs`, `src/names.rs` | The encrypted transport between nodes; which peers a node chooses; looking up the name of a peer. |
| `src/randomx.rs` | The bindings to the RandomX library. |
| `src/probes.rs` | The compact records of the probers. |
| `src/swap.rs`, `src/deal.rs`, `src/swap_run.rs` | Swaps: the locks on the chain, the texts that two people give each other, the program that does the next step. |
| `src/other.rs`, `src/nimiq.rs`, `src/xrp.rs` | What a swap needs of another chain, and the two chains that have it: Nimiq and the XRP Ledger. |
| `src/offers.rs`, `src/takes.rs` | The offer board, and taking an offer. |
| `src/history.rs` | `jjnet history`: what came into and went out of the wallet's own accounts. |
| `src/client.rs` | A small HTTP client for talking to a node. |
| `src/strict.rs` | Reads JSON that says one thing only: a text in which a key stands twice is refused. |
| `src/stop.rs`, `src/version.rs`, `src/picture.rs` | `jjnet stop`; the version and commit that `jjnet --version` prints; the start of the desktop program. |
| `src/node/`, `src/wallet_cli/`, `src/prober/` | Parts of `src/node.rs`, `src/wallet_cli.rs` and `src/prober.rs`. |
| `src/lib.rs` | The list of all these modules. |
| `src/bin/` | `jjnet` (node and wallet in one program) and small tools, such as `verify-chain`, which checks a chain file from its first block without a node. |
| `metrics-page.html`, `bridge-page.html`, `gateway.js` | What a node serves to a browser: the numbers of the network, the page that binds a name of another network, and the script by which a published page asks the wallet. |
| `picture/` | The desktop program for 64-bit Windows (x86-64), in C++, built into `jjnet.exe` and opened with `jjnet picture` or a double-click: [`picture/README.md`](picture/README.md). |
| `docs/SPECIFICATION.md` | The consensus rules in words, with test vectors in `tests/vectors/spec`. |
| `tests/` | Rust tests and the end-to-end suites (`tests/e2e`, Node.js). |
| `fuzz/` | Fuzz targets, a workspace of its own ([`docs/LONG-RUNS.md`](docs/LONG-RUNS.md)). |
| `scripts/` | The recovery drill and the check of a data directory, the reproducible build, the check of the RandomX sources. |
| `ops/testnet` | For the machines of a test network: rules, server scripts, containers, a table with alarms ([`docs/TESTNET.md`](docs/TESTNET.md)). |
| `third_party/RandomX` | RandomX by tevador, BSD-3-Clause, built from source. |

## Build

You need:

- Rust through `rustup`, which installs the version pinned in `rust-toolchain.toml`.
- On Linux: a C/C++ compiler (gcc or clang) for RandomX, `pkg-config`, and the development files of OpenSSL. On Ubuntu 24.04, as root: `apt-get install build-essential pkg-config libssl-dev git`
- On Windows: the MSVC build tools, for RandomX and the desktop program, and the Windows SDK, whose `rc.exe` adds the icon and the manifest.

```
cargo build --release
```

This builds `target/release/jjnet` (`jjnet.exe` on Windows). `jjnet --version` prints the version and the commit, as does the
start log; `/status` shows the version only. Releases and how to check one: [`docs/RELEASING.md`](docs/RELEASING.md). Upgrades, backups, recovery:
[`docs/UPGRADING.md`](docs/UPGRADING.md).

## Join or try a network

`jjnet setup` asks which network and which folder, in your browser or in the terminal, checks the rules and starts the node. There is no public
network yet: you can join one that somebody runs, or start a private one. See [`docs/JOINING.md`](docs/JOINING.md).

## Run a single node

```
jjnet node --port 7801 --data ./node1 --network devnet-1 --block-time 60
```

- `--network` names a new chain; it has block times, the strict block form and fees from block 1. A node refuses to start, or to talk to peers, if the network name does not match.
- `--block-time` (in seconds) is only needed when the data directory is new. The node writes the chain's rules to
  `rules.json` there, the start difficulty (`--difficulty`, 16) included. A `--difficulty` that contradicts the rules stops the start.
- The node mines by default; `--mine 0` turns mining off. `--reward <address>` sets where block rewards go.
  A program on the same computer can start and stop it while the node runs (`POST /mine`, PROTOCOL.md); the node keeps that choice in `join.json`,
  and an option on the command line still wins. An address that is not a JJ address stops the start.
- `--mining-thread <n>` sets how many threads mine (1; a node made by the setup starts with half the cores), always at the lowest priority.
  `--mine-only-idle 1` mines only while nobody uses mouse or keyboard. `--mine-low-priority 1` goes on at a quarter of the speed meanwhile. Both work on Windows only.
- `--stratum 1` lets a miner such as xmrig work for the node, once the chain's rules have RandomX (`randomxHeight`): it listens on `127.0.0.1`, at `--port + 20` or at the port given instead of `1`, and only this computer reaches it.
  The miner's user name is the JJ address that the rewards go to. `--mining-thread 0` leaves the mining to it alone. It gets work with `--mine 0` too, but none while mining waits (next point).
- At its start, and after the computer slept for more than 500 block times, a node whose newest block is older than that does not mine until it has newer blocks or a peer names a block that it has. The log says
  `MINING WAITS`. This keeps it from staying alone on a chain of its own. Without an answering peer the wait has no end: look for a peer that runs (`--peers`), or, only if the others do not come back, start it with
  `--mine-alone 1`. A node that knows no other node mines at once and does not need that option. To keep it in the folder, stop the node, write `"mine-alone": "1"` under `node` in its `join.json`, and confirm the folder
  again: `jjnet folder --data <dir>` shows the new digest, `jjnet folder-yes <dir> <digest> own` says yes to it. Take it out in the same way.
- `--offers 0`: the node carries no offers (PROTOCOL.md, "Offers"). It takes blocks with swaps like any other. To keep it in the folder, write `"offers": "0"` as above.
- `jjnet folder --data <dir>` says what the node in a folder will do when it is started (network, whether it mines, for whom, with whom it speaks, and how many blocks of a chain it brings along), as one line of JSON. It starts nothing. `digest` is of all that decides this; `jjnet folder-yes <dir> <digest>` writes down that somebody was shown it and said yes, and refuses if the folder is another by then. It also refuses a folder with more in it than `rules.json`, `join.json` and `zincir.jsonl`: the other files are a node's own (`more` names them), and a folder from somebody else must not bring them. `own` behind the digest says that it is your own node. A node in a folder of somebody else belongs started with `--check-entry 1`: then the rules and the checkpoint are checked as at a first start, and a checkpoint or `fromGenesis` in the folder's own `join.json` counts for nothing. With this option the node starts only in a folder that is in the list as it is now.
- `jjnet stop --data <dir>` ends a node. One that `jjnet supervisor` keeps running is ended with `jjnet supervisor stop`.
- `jjnet supervisor` starts the node and starts it again when it ends or no longer answers, and copies its data once a day (the last 7 days are kept). `status` shows how it goes, `backup` makes today's copy now.
  Its jobs are in `bekci.json` (PROTOCOL.md, "Supervisor config"); without that file there is one, `jjnet mine`. Backups: [`docs/UPGRADING.md`](docs/UPGRADING.md).
- More nodes join with `--peers http://127.0.0.1:7801`, the same `--network`, and the network's rules: either a copy of
  `rules.json` in the new data directory, or `--rules-hash <hash>`, which takes exactly that file from a peer. The first node
  prints the hash at start and shows it in `/status` as `rulesHash`. With neither, a joining node does not start. Get the hash
  from someone you trust, not from the peer itself. `--block-time` makes a new chain; do not use it to join one.
- Finality v2 (rules key `finalityV2Height`): a member node signs votes on its own, keeps every signed vote in
  `oy-kaydi.jsonl` (written and fsynced before the vote is sent; with a broken log it does not vote), and gossips votes and
  slashing evidence (`POST /vote`, `/evidence`). `/status` has a `finalityV2` part; `/confirmed` reports the highest "kilit"
  block, and `/confirmed?h=<height>` the lock mark of one block (`open`, `kilit` or `recovery`). On CONFLICTING FINALITY the
  node stops mining and signing and says so in its log and `/status`; the operator picks the chain to follow and restarts with
  `--finality-checkpoint <a block hash on it, above the fork>`. The halt is stored in `finality-halt.json` and stays in force over restarts until
  such a block is on the node's chain; the decision is stored there too, so the option is needed only once.
- Switching a running network to finality v2: pick a block S that is already on the chain and will not be reorganized, and at which the
  nodes that should be members are scored (`puan.mesaj` at least 0.6; the program needs 3, run at least 5; the goal is that they belong to at least 3 operators).
  The order of the steps is in [`docs/UPGRADING.md`](docs/UPGRADING.md), "Activating finality v2". Give every operator a `rules.json` with
  `"finalityV2Start": { "height": S, "hash": "<hash of block S>" }`, and a FUTURE
  `"finalityV2Height": H`, far enough ahead for everyone to restart (days). `"strictBlockHeight"` must be at or below H: if the network does
  not have it yet, set it to the same H. (What the rules demand: [specification](docs/SPECIFICATION.md), 9.3 and 10.2.) Peers of this release or later without the new keys stay connected until H; older ones drop out at once. Do the same on a new
  network once it has members. `--finality-v2-height 1` starts a new test chain with finality from its first block, but such a chain
  has no members at first: its first final comes after about 4 epochs and is RECOVERY, and forks from that time keep the limits of RECOVERY.
- When a node has itself verified two branches with conflicting finals, it either ignores the other branch, with a warning in the log and in `/status`
  (`finalityV2.ignoredBranches`), or stops as CONFLICTING FINALITY: [specification](docs/SPECIFICATION.md), section 14. The message shows the total work of both
  branches for information; the decision does not use it. Slashing evidence found in the two branches is submitted in all cases.
  A new node has no chain of its own to compare with: if the first peers it meets serve such a branch it may take that one first and stop
  when it learns the other. Start it with `--peers` you trust. `--finality-checkpoint` excludes nothing until its block is loaded; a signed checkpoint does (docs/JOINING.md).
- Restoring a node that signs finality votes. The supervisor's daily backup has the vote log, but votes signed after the backup are not in
  it, and a vote that conflicts with a forgotten one costs half the bond. **With a bond at stake, do not restore the identity:
  start the node with a new one, bond that, and unbond the old one.** If the old identity is used anyway, the node notices and
  withholds every finality vote (also the activity votes of a candidate) until it is safe: it syncs, asks its peers for its own
  votes (`GET /votes-of?voter=<address>`), and votes again only from a justified block more than 2E (`finalityEpochBlocks`)
  above everything it has seen. That is 2E blocks or more, about a day with the default values; a quiet member leaves the set for
  inactivity meanwhile and comes back by voting. `/status` (`finalityV2.voteLog`, `voteQuarantine`) and the log say so;
  `voteWarning` names every other reason why a node's votes do not count (not a candidate, epoch set too small, halted).
  - It notices by `vote-log-marker.json`, which is written after every vote and is never in a backup. Do not copy that file. A
    disk image or a copy of the whole directory carries it along: delete the marker after restoring one. If you forget, the node
    still notices when the chain is more than 2E above the tip noted in the marker; a younger image looks like a log that simply
    went on. A node that was only switched off for longer than 2E is quarantined too; it had left the set for inactivity anyway.
  - An identity made by the node itself starts with an empty marker and votes at once. Any other identity without a marker is
    quarantined, also a node updated from a version without it: start it
    with `finalityV2Height` H in its rules while the chain is still more than 2E blocks below H (a day and more with the default
    values), with peers connected. No vote can exist before H, so the quarantine ends as soon as the node has synced. With a closer
    H ALL such members would be quarantined together and finality could not start without `--finality-vote-now`.
  - After a crash a half-written last line of the log is cut off and kept as `oy-kaydi.jsonl.torn-<offset>`; the node goes on, because
    the log is synced before a vote is sent, so that vote never left it. With damage anywhere else in the log the node does not
    vote, and `/status` names the line and the offset.
  - It waits for the answers of two peers; with only one it goes on after 10 minutes, with a warning in `/status` (`voteWarning`).
  - Not covered: a forgotten vote that is in no block here and that no answering peer has, on a fork more than 2E above
    everything seen.
  - On a small network (3 or 4 members, or a whole network restored at once) the quarantine can stop finality: it ends only if the
    OTHER members can justify blocks, and fewer than `finalityMinMembers` (3) cannot. What you see: `finalityV2.final` stays where
    it is while `yukseklik` grows, and `/status` of the restored node names the identity and the height it waits for
    (`finalityV2.voteQuarantine`: `identity`, `why`, `waitsForJustified`). It does not end by itself. Two ways out: start that node
    once with `--finality-vote-now` (if a forgotten vote conflicts, half the bond is lost), or bond a fresh identity on a new
    node, which votes at once and joins at a later epoch, and retire the old one. Run at least 5 members
    before using bonds (PROTOCOL.md, "Bonded membership", has the numbers).
  - `--finality-vote-now` skips the quarantine. Dangerous with a bond: use it once, only if you know that no vote was forgotten
    or accept the loss, and never leave it in a start script.
- Probers (`jjnet prober`) test every 900 s by default. **On a network without finality v2 start them with `--interval 300`**:

  | | 300 s | 900 s |
  |---|---|---|
  | A new node is scored as a member after | 10 minutes | 30 minutes |
  | A dead node loses its membership and its part of the rewards after | 25 minutes | 75 minutes |

  Before finality v2 a dead member of a small set holds up finality for that time. [`docs/PROBERS.md`](docs/PROBERS.md), "Interval", has the reasons.
- Bonded membership (rules key `bondHeight`): a member also needs a bond. Send JJ to the node's own address (`adres` in `/status`), then
  `jjnet bond --identity <data>/kimlik.json --expect-network <name>`; `jjnet unbond --identity ...` asks for it back. `/status` shows the bond under
  `finalityV2.bonds`. Never run one identity in two nodes of a network: conflicting votes cost half the bond.
- `--allow-deep-reorg` (off by default) lifts the finality v2 depth rule ([specification](docs/SPECIFICATION.md), 13.3), which keeps a node from leaving its highest
  final block or more than an epoch of its chain. Use the flag only as a deliberate operator decision, for example to follow a
  chain chosen after a CONFLICTING FINALITY halt; it applies to that node only and is not a consensus rule.
- **After a long partition.** Block by block a node follows forks down to `stateDepth` (300 blocks by default). When a peer claims a final block that
  conflicts with the node's own, or one above it while its own final stands still, the node warns, naming the peer (log, `/status` `peerWarnings`
  and `finalityV2.unverifiedFinals`). A claim is not proof and stops nothing. It then loads that peer's chain as a whole beside its work (a
  deep resync, `DEEP RESYNC` in the log, `finalityV2.resync` in `/status`), only over the encrypted channel, one at a time. Meanwhile it mines,
  votes, syncs and serves as always; it needs memory for a second copy of the chain (the blocks themselves included, unlike the node's own chain), and about the processor time of a restart. If everything verifies,
  the usual rules decide: the node follows the other chain (and replaces its chain file in one step), ignores it, or stops with CONFLICTING
  FINALITY. A peer whose chain or claim does not verify is dropped.
- **The limit W** (2 epochs, about a day; specification, section 14). A branch that
  forks below a final older than W is refused with a warning, without a halt, and a node whose own last final is older than W does not follow another chain
  by itself. So two sides that both finalized (through RECOVERY) and meet again later than W stay split, with a warning. Near the limit one node may halt
  and another only warn, because their clocks and the moment they see the branch differ. In all these cases find out from operators you trust which chain is
  right, and restart the nodes on the other one with `--finality-checkpoint <a block hash on the right chain, above the fork>`: the node then loads
  that chain from a peer that has it, also when it is older than W, and keeps the decision.
- **Chain file.** A last line that was cut off by a crash is removed at the next start, with a warning, and kept beside the file as
  `zincir.jsonl.torn-<offset>`. Damage anywhere else stops the start, naming the place; `jjnet repair-chain --data <dir>` keeps the part before it and puts the
  damaged file aside. The proof of work of blocks that this node verified before is not computed again at a start (`verified-chain.json`; `--recheck` computes
  all of it). Blocks in the file that the chain does not take, above the height it reaches, get one warning with the first line and the reason. A disk that cannot be
  written does not stop the node: `WARNING: CANNOT WRITE` in the log, `diskWarnings` in `/status`; blocks wait in memory and are written when it works again.
  In memory the node keeps the headers of all blocks and the contents of the last `stateDepth` ones (at most 64 MB), and the state after each of these blocks: one whole, of the others what they changed (about 0.2 MB per 1,000 addresses); older blocks are read from the chain file
  when they are needed, so do not edit or replace that file while the node runs. A block that cannot be read back (a bad disk) is not served: one
  `WARNING: CANNOT READ BACK`, and `diskWarnings`. A data directory with a chain but without `rules.json` does not start
  either, unless `--rules-hash` and a peer bring the file back. All cases: [`docs/UPGRADING.md`](docs/UPGRADING.md), "Recovery drill".
- Pages of a node, for a browser on the same computer:

  | Address | What it shows |
  |---|---|
  | `http://127.0.0.1:<port>/metrics` | The numbers of the network: chain, use, the last 14 days, the latest blocks. For programs: `/metrics.json`. Both are on the public port too. |
  | `http://<name>.jj.localhost:<port+10>/` | A published site, at an address of its own. |
  | `http://127.0.0.1:<port>/s/<name>/` | The same site for a browser or tool that does not know `.localhost` names. It runs in a sandbox there and cannot ask the wallet for anything. |
  | `http://127.0.0.1:<port>/bridge` | Binds a name of another network (ENS, Base, Kaia, Unstoppable Domains, Solana) to a JJ address. The other wallet only signs a text. |

  The name bridge is off, and the node asks no other network, until it is told whom to ask: `--eth-rpc`, `--polygon-rpc`, `--base-rpc`, `--kaia-rpc`, `--sol-rpc`, each with one or more endpoints
  separated by commas. More than half of them have to agree; a single one decides alone, and the node warns of that.
- `--public-port <port>` opens the node to others: on this port it answers only what other nodes and readers need, everything else with 403. [`docs/JOINING.md`](docs/JOINING.md) and
  [`docs/TESTNET-JOIN.md`](docs/TESTNET-JOIN.md) say what to open and what not.
- `--faucet 1` is for tests on one computer: `POST /pay` then sends the node's own JJ to whoever asks, any amount. The public port never has it. It is not a faucet for a network ([`docs/TESTNET.md`](docs/TESTNET.md), "Faucet").
- The HTTP API is on `--port`. The site gateway is on `--port + 10`.
  Web pages cannot use the API to change anything: a `POST` with an `Origin` or `Referer` header is refused (except `/bind` from the node's
  own `/bridge` page), and a page of another origin cannot read `/status`, `/confirmed` and `/balance/<address>`. A tool that sends such a
  header must leave it out. Behind a proxy or tunnel with its own host name, give that name in `--address`, or pass
  `Host: 127.0.0.1:<port>` on, or these three answer 403. See "Web pages and the main port" in [PROTOCOL.md](PROTOCOL.md).
- `GET /balance/<address>` (also on the public port) gives one address's balance now and in the last final state, and its next sequence
  number. Use it instead of the lists of all balances in `/status` and `/confirmed`: a later release takes those off the public port. See
  "Balance of one address" in [PROTOCOL.md](PROTOCOL.md).
- For the other options, see the header of [`src/node.rs`](src/node.rs).
- The environment variables that the programs, the build and the tests read: [`docs/ENVIRONMENT.md`](docs/ENVIRONMENT.md).

## Wallet

```
jjnet create --network <name>   # new keystore for the network your node runs: asks for a password and shows the 24 words once
jjnet address       # prints your jj1... address
jjnet balance
jjnet history       # what came in and went out
jjnet send <to> <amount>
jjnet help
```

More commands. Those for swaps, names and waiting payments are explained below; all of them with their options are at the top of [`src/wallet_cli.rs`](src/wallet_cli.rs).

| Command | What it does |
|---|---|
| `mine` | A mining node that pays the keystore's address; it takes the options of a node. Without `--peers` it makes a chain of its own. |
| `mnemonic` | Shows the 24 words again, after the password, only in a real terminal. |
| `names`, `name-register`, `name-transfer` | The account's names; buy or renew one; give one away. |
| `mailbox-open` | Makes the account reachable for messages and mail. It needs no name. |
| `msg-send <to> "<text>"`, `msg-read` | Messages. For programs: PROTOCOL.md, "For a program that calls the wallet". |
| `mail-send <to> "<subject>" "<text>"`, `mail-read` | Mail. |
| `site-publish <folder or html file>` | Publishes a site under the account's address and its names. |
| `page-write "<title>" "<text>"` | The same without any HTML: a page with a title and a text. |

The keystore is kept in `JJ/cuzdan.json` under the user's home folder, or under `JJ_DATA` if that is set. The password and
the 24 words are never accepted on the command line. They are not shown while you type them at a terminal; if a terminal cannot hide
them, the wallet says so first.

`create --network <name>` (and `restore --network <name>`) makes a keystore for one network only. With a node of any other network the wallet
refuses it before it asks for the password. A keystore without this is for the chain without a name; with a node of a named network, such as every
test network, the wallet refuses it with `OTHER NETWORK`. Let every keystore have words of its own: the same 24 words give the same addresses on every network.
A program that calls the wallet can add `--expect-network <name>` (`UNNAMED` for the chain without a name): then nothing is done if the node or the
keystore is of another network. The wallet asks the node for its network once per run, and signs with the name in the keystore.

**Fees.** `send`, `raise`, `name-register` (its commitment), `name-transfer`, `bond`, `unbond` and payments requested by a page pay a network
fee. The wallet reads the minimum from its node, and a dishonest node could name any amount. So the wallet pays up to 0.01 JJ (10 times
the standard minimum) without asking. Above that it shows the fee and pays only if you type `yes`. Without a terminal it refuses and
sends nothing, unless `--fee <JJ>` covers the amount. `--fee` works with all these commands. A `--fee` below the minimum is raised to
the minimum with a note, and above 0.01 JJ only after the same question. `--fee-exact <JJ>` is never raised: if the node asks for more, nothing
is sent. One thing is never held up over its fee: the claim of the JJ in a swap, once your own coins are locked (below). `jjnet resolve <name>` prints the full address a payment to that name would go to.

**A payment that waits too long.** `raise` gives the first waiting transaction of the account a higher fee (`raise <sequence number>` another one); nothing else in it
changes. The least is a quarter more and at least the minimum fee more; `--fee <JJ>` pays more. Only one of the two versions can ever enter a block.
The lock of a swap is the exception: with another fee it is another lock, which the other side does not know. It pays nothing then, the swap does not happen, and the JJ come back by themselves only when the time of the lock has
passed. `raise` says so first and asks; without a terminal it refuses, unless `--raise-lock` is given.

**A payment that the node loses.** A node keeps what waits for a block in its memory only. If it stops before another node or a block has your payment, the payment is gone there. So the
wallet keeps the signed payment in `handed-over.json` next to the keystore (`send`, `name-transfer`, `raise` of either, and payments for a page), and `balance`, `history` and the commands that
send hand it over again if the node does not have it. They say so on stderr. It is the same payment with the same number, so it can be paid only once. After a day it is only shown, and
`send-again <id>` hands it over (`send-again` alone lists what is kept). Such a payment cannot be called back: whoever has it can hand it over until another transaction of the account has its number.
The file is on this computer only: a wallet with the same words on another one does not know what is kept here.
Not kept yet: `bond`, `unbond` and swaps; names that are being bought have a file of their own (below).

If the same payment (account, recipient, amount) is in no block yet, `send` asks before it makes a second one. Without a terminal it refuses, unless a word says what is meant: `--second-payment` for
one more, or `--instead <id>` for a new one in the place of the first, which the node does not have. What it says about the numbers is meant: if an earlier transaction of the account is missing at the node, a new payment takes that number, and then both can be paid.
If a block has another transaction with the number of a kept payment, the wallet first says that it may not go: that block can still be left, so do not send the payment anew yet. Once the block stays, it says that the payment did not go. `balance`, `history` and the commands that send say so for a day, and `history` shows it for a week.
If the number was used and the node does not show by what, that is said too: the payment may have been made, and you have to look for it with another node (`history --blocks <number> --node <address>`; the line names the number). If `handed-over.json` cannot be read, nothing is sent and no swap is begun until you have moved it to another folder; only an open swap and the second step of a name go on.

**Swapping JJ for another coin**, for trying out: so far against `NIM-test` and `XRP-test` only, the worthless coins of the test networks of Nimiq and of the XRP Ledger, and only on a JJ network with `swapHeight`. Nobody holds the money in between. Swaps against coins of value are refused until the conditions in
PROTOCOL.md, "Locked swaps", are met.

1. The buyer: `swap-ask 5 NIM-test 70`. It prints a text for the seller, and the Nimiq address to put the coins at. Free test coins: <https://faucet.pos.nimiq-testnet.com>. For XRP: `swap-ask 5 XRP-test 20`, test coins at <https://xrpl.org/resources/dev-tools/xrp-faucets>.
2. The seller: `swap-lock "<text>"`. It shows the terms, locks the JJ after `yes`, and prints an answer for the buyer. An XRP address exists only with 1 XRP on it, so the seller needs that much first; `swap-lock` says so and names the address.
3. The buyer, once the lock is in a block: `swap-pay "<answer>"`. It checks everything again on the chain and locks the other coin after `yes`.
4. Both: `swaps --watch 1` until it says that the swap is complete. If one side stops, the same command brings the other side's coins back.

To find somebody to swap with: `offers` lists what others offer, `offer-post sell 5 NIM-test 70` posts an offer of your own for up to a day (`buy` if you want JJ), `offer-cancel` takes it back. An offer locks nothing and binds nobody.

- **Taking one**: `offer-take <address of the maker> 3` (without an amount: all of it). It shows the terms, tells the maker after `yes`, and stays on.
- **Having one taken**: leave `swaps --watch 1` on after posting. It shows who takes the offer and the full terms. It declines by itself whoever does not have the coins; type `no 1` to decline somebody else.

Both programs then lead through the steps 1 to 4 and ask before each one that locks something. To accept, type `yes` and the number shown, for example `yes 1`. Each answer has twenty minutes; if none comes, nothing has happened. Both directions work the same way: the JJ are always locked first.

The folder `takas` next to the keystore has a file for each swap, and the file `my-offers`, which says which of your offers still count and how much of each is agreed. Do not delete the file of a swap that is open,
nor `my-offers` while an offer of yours stands. When a swap has ended, the buyer's file stays as a record; the seller's is removed. The seller's secret is in none of them: the program makes it from the wallet's 24 words when it is needed, so after
a restart `swaps` asks for the password. Before that it says which swaps wait for it, and until when.

**Balances.** `balance` asks the node about the keystore's own addresses only (`GET /balance/<address>`). A node of an older version does not
know that question; then the wallet reads the lists in `/status` and `/confirmed`, with the same output.

**What came in and went out.** `jjnet history` reads the last 3000 blocks of the wallet's node (`--blocks <number>` for more) and lists what they
say about the keystore's accounts: payments, names, bonds, swaps, and the block rewards of each day in one line, each with its state (final, not
final, in no block yet). It needs no password. JJ that come back without a transaction, such as a bond after its waiting time or a swap that ran
out, are in no block and are not listed, so the lines need not add up to the balance.

**Names that were begun.** Buying a name takes two transactions: a commitment with a deposit, and a few blocks later the name itself. A node that
does not answer in between is asked again for 30 seconds, and one that says that it is still opening for five minutes; all these times together have an end after ten minutes. If the node was away just before the second step, the wallet looks once more who has the name, as soon as the chain moves on or after 45 seconds. If the wallet stops before the second one, `name-register <name> --finish` goes on from there. It never sends a commitment, so it locks no deposit, and never renews a
name. `jjnet names-unfinished` lists such purchases with their account and the height of the commitment, and says for each what the chain shows now:
it can be finished (and for how many blocks), it still waits, its deposit is burned, somebody else has the name (and whether the deposit comes back),
or another run of the wallet is finishing it at this moment. If the node cannot tell, the list says "not known" and why. The list needs no password
and sends nothing; `--as json` prints one line for a program. A purchase leaves the list when its second step is some blocks deep or the name is yours. If somebody else has the name although your second step is in a block, the list says so for as long as it finds that block (`--as json` for some blocks only).
The secret that finishes a purchase stands only in `name-commits.json` next to the keystore, and is never printed. No entry ever leaves that file.

If `name-register` finds a purchase that it cannot place, it first asks the chain with the second step, which has no fee and locks
nothing; if the chain takes it, the name is bought, and what the deposit does not cover of the price is paid. If the chain does not take it, the first deposit may be burned, and buying the name costs a new one: at a terminal the wallet asks, elsewhere it stops, and goes on only with
`--new-deposit`. It then sends the same commitment again, and the chain refuses that while it has the first one, so two deposits are not locked at once.
The wallet goes on without that question only if it knows itself that the commitment never left this computer, or if it saw every block since the commitment was sent.
Two things a lying node can still do. It can state a height that is far too high (by more than `nameCommitMaxAge` blocks) when the commitment is sent; if that run ends before it
sees the commitment in a block, a later run can take a burned commitment for one that was never mined, and lock a second deposit without asking. And a node that was given the second step can show it in a block that does not exist. The wallet then takes the purchase for finished,
and buying the name again locks a second deposit under a new secret. The first one stays in the file and is listed by any honest node, but only one of the two
can be finished, and the deposit of the other burns. The second step also makes its secret public; a commitment that is sent again after it uses the
same one, so whoever kept it learns early which name is bought. While a purchase runs, a second one of the same name with the same account is refused, and so is an option that
`name-register` does not know.

**Remote nodes.** With `--node http://<another machine>` the wallet warns on stderr: over plain HTTP the node's answers, including the
fee, can be read and changed on the way. Prefer a node on the same computer, or an encrypted tunnel.

## Tests

```
cargo test --release
cargo build --release
node tests/e2e/node-test.mjs        # and the other suites in tests/e2e
```

- The end-to-end suites start local nodes, many of them on fixed `127.0.0.x` ports. Run them one at a time.
- They need Node.js 21.7 or newer and no npm packages.
- Some checks load a copy of an existing chain. Point `JJ_TEST_CHAIN` at a directory that holds `zincir.jsonl` and
  `kural.json` or `rules.json`. Without it, those checks are reported as skipped.
- The bridge suites can also query real networks with `--live`.
- [`tests/e2e/README.md`](tests/e2e/README.md) lists every suite: what it checks and its options.

### Long runs

Fuzzing, mutation testing and the long finality checks run on a schedule on GitHub Actions: see
[`docs/LONG-RUNS.md`](docs/LONG-RUNS.md) for the times, how to start one and where the results are.

## License

Apache License 2.0, see [`LICENSE`](LICENSE). RandomX in `third_party/RandomX` is by tevador and others and keeps its own
BSD-3-Clause license, see [`third_party/RandomX/LICENSE`](third_party/RandomX/LICENSE).
