# End-to-end suites

## How to run one

```
cargo build --release
node tests/e2e/<name>.mjs
```

- Run both from the root of the repository.
- The suites need Node.js 21.7 or newer and no npm packages.
- Run them one at a time: some measure times, and another suite beside them changes these. Each chooses free ports when it starts.
- `bad-day.mjs`, `catch-up-test.mjs`, `offers-test.mjs`, `seed-gone-test.mjs` and `unreachable-miner-test.mjs` run another `jjnet` if the environment variable `JJNET` names it.
- `node-test.mjs` and `metrics-test.mjs` also check a copy of an existing chain if `JJ_TEST_CHAIN` names its directory; see "Tests" in the [README](../../README.md#tests).

## The suites

### Node and network

| Suite | What it checks | Options |
|---|---|---|
| `node-test.mjs` | Several nodes keep one chain, on a fresh test chain and, if one is given, on a copy of an existing chain. | |
| `network-test.mjs` | Nodes find each other, the network goes on when the node that everyone knows stops, and a node that was down catches up on transactions. | |
| `network-id-test.mjs` | Networks with different names do not mix, and a node does not start with the rules of the wrong network. | |
| `format-test.mjs` | Transactions and finality votes with a malformed signature or address are rejected by the reference chain in `lib/protocol.mjs`. | |
| `public-port-test.mjs` | Only the allowed endpoints pass the public port, its limits hold, and a node that knows only this port still follows the chain. | |
| `metrics-test.mjs` | The numbers in `/metrics.json` agree with the status of the node and with each other, and the metrics page opens. | `--screenshot <file>`: saves two pictures of the page, a wide and a narrow one; only on Windows with Microsoft Edge |
| `rules-source-test.mjs` | A joining node takes the rules of a network only from a rules file or with the right `--rules-hash`, and drops peers with other rules. | |
| `data-dir-test.mjs` | What a node does at the start when its data directory is damaged or incomplete. | |
| `activation-test.mjs` | New rules become active at a future height on a running network, also for a node that gets the rules file late. | |
| `mining-test.mjs` | A RandomX chain grows from the blocks of miners that are connected to the miner endpoint. | `[version]`: a plain argument, the RandomX version, 1 if left out |
| `fee-test.mjs` | Sites need their stake all the time, a higher fee gets into a full queue, and it comes first in a block. | |
| `faucet-test.mjs` | The test faucet is off by default and refuses requests that come from a web page of another site. | |

### Peers, loss and recovery

| Suite | What it checks | Options |
|---|---|---|
| `p2p-encryption-test.mjs` | Traffic between nodes is encrypted, and a node without encryption is served as a client but is nobody's peer. | |
| `p2p-robustness-test.mjs` | A node stands up to oversized and broken requests, floods of peers and lying peers, and a new or late node still gets the honest chain. | |
| `catch-up-test.mjs` | A node that was off for a long time catches up by itself over a slow line that sometimes breaks. | |
| `seed-gone-test.mjs` | Nodes stay together and find each other again after the seed is gone for good. | |
| `unreachable-miner-test.mjs` | A miner that nobody can reach from outside hands the blocks that the seed misses over to it. | |
| `bad-day.mjs` | Nodes meet on one chain by themselves after lines and power fail in many ways. | `--only <text>`: only the scenarios whose name has this text; `--seed <number>`: repeats the chance of an earlier run; `--old <jjnet>`: runs the scenarios marked `since` with a version from before the fixes, and they must not end well |

### Attacks

| Suite | What it checks | Options |
|---|---|---|
| `attack-public.mjs` | An outsider at the public port cannot stop the node, fill its disk or keep a site owner from publishing. | |
| `attack-sync.mjs` | Slow, endless or made-up chains from an attacker do not stop the sync of a node or wear it out. | |

### Finality and probers

| Suite | What it checks | Options |
|---|---|---|
| `finality-v2-test.mjs` | Finality v2 on three nodes that the rules name as first members: nothing is final while one is missing, then it advances. | |
| `finality-v2-partition-test.mjs` | Finality v2 during and after short partitions, and the removal of a member that votes twice for one height. | |
| `finality-v2-long-partition-test.mjs` | What each side of a partition longer than an epoch does, during the cut and after it. | |
| `finality-v2-resync-test.mjs` | A node that was cut off for long loads the chain of the others as a whole, or refuses if the cut was too long. | |
| `rx-finality-test.mjs` | Finality v2 goes on when a chain switches from SHA-256 to RandomX. | |
| `prober-record-test.mjs` | Compact prober records keep every round once and in order while the prober runs across the height at which they start. | |

### Wallet, mail, sites and offers

| Suite | What it checks | Options |
|---|---|---|
| `wallet-test.mjs` | The Rust wallet agrees with the reference helpers, and its commands work against a node. | |
| `mail-test.mjs` | A node that was down fetches the mail and messages it missed, and keeps each one once. | |
| `mail-privacy-test.mjs` | No node stores or serves the plaintext of mail, and forged, changed, misplaced or oversized mail is not accepted as valid. | |
| `gateway-test.mjs` | A site can ask the wallet for a job without the site or the node ever getting the key or the password. | `--keep-open`: runs no checks; stays up, so that you can look at the page in a browser |
| `gateway-adversarial-test.mjs` | A hostile page cannot pose as another site, get a payment without approval, use an approval twice or mislead with the format of an amount. | |
| `site-serving-test.mjs` | Sites are served with the right content and address, stay apart from each other, and never show a file that their owner did not sign. | |
| `offers-test.mjs` | Offers and cancellations reach every node, and wrong offers are refused for the right reason. | |

### Name bridge

| Suite | What it checks | Options |
|---|---|---|
| `bridge-test.mjs` | An `.eth` name is bound to a JJ address with a wallet signature, and the binding follows the owner of the name. | `--live`: also reads real networks; needs the internet |
| `bridge-paths-test.mjs` | Messages, mail and payments to an external name reach the right wallet for every supported network, and false or outdated bindings do not work. | `--live`: also reads real networks; needs the internet |
| `bridge-base-kaia-test.mjs` | The bridge for `.base.eth` and `.kaia` names, with mock Base and Kaia endpoints. | `--live`: also reads real networks; needs the internet |
| `bridge-sol-test.mjs` | The bridge for `.sol` names, with a mock Solana endpoint. | `--live`: also reads real networks; needs the internet |
| `bridge-ud-test.mjs` | The bridge for the names of Unstoppable Domains, with mock Polygon and Ethereum endpoints. | `--live`: also reads real networks; needs the internet |

### Supervisor

| Suite | What it checks | Options |
|---|---|---|
| `supervisor-test.mjs` | The supervisor (`jjnet supervisor`) starts its jobs, restarts one that exits, takes backups and stops when told to. | `--heartbeat`: also waits until a job that stops answering is restarted, about 4.5 minutes |
| `supervisor-control-test.mjs` | A web page cannot stop the supervisor or start a backup through its control port. | |

### Two versions

| Suite | What it checks | Options |
|---|---|---|
| `two-versions-test.mjs` | A network keeps one chain while its nodes are upgraded one after the other, and on the way back. With an earlier version of 0.2: each program refuses the folder and the rules of the other, and changes nothing in it. | `--old <jjnet>` (required), `--new <jjnet>`: the programs of the earlier and of the newer version; without `--new` it takes the one in `target/release` |

## When they run

`.github/workflows/ci.yml` runs all suites but four on every pull request. The four are `bad-day.mjs`, `finality-v2-long-partition-test.mjs`, `finality-v2-resync-test.mjs` and `two-versions-test.mjs`; [`docs/LONG-RUNS.md`](../../docs/LONG-RUNS.md) says when they run.

## Helpers

| File | What it is for |
|---|---|
| `lib/address.mjs` | Converts between the readable address (`jj1...`) and the public key on the chain. |
| `lib/bip39-english.txt` | The English list of 2048 words for the wallet's mnemonics, read by `lib/keystore.mjs`. |
| `lib/first-members.mjs` | The identities of the nodes of a new test network before its first block, for `firstMembers` in the rules. |
| `lib/keystore.mjs` | Makes wallet keys from a mnemonic, and the keystore file encrypted with a password. For tests only. |
| `lib/mailbox.mjs` | Builds signed site manifests, mailboxes, and sealed mail and messages. |
| `lib/ports.mjs` | Chooses free ports for the nodes of a suite and notices when a node does not start. |
| `lib/protocol.mjs` | Keys, transactions, signatures, block hashes and votes, and a small reference chain in memory. |
| `lib/rules.mjs` | Gives a joining node the `--rules-hash` that it needs, read from the first node. |
| `lib/wait.mjs` | Waits for something that depends on blocks, instead of a fixed pause. |
