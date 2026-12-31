# Long runs

Checks that take too long for every push run on GitHub Actions on a schedule, on `main`. They are not part of `ci.yml`. A pull request that does not
change what they are made of does not start them: `bad-day.yml` also runs on one that changes itself, `tests/e2e/bad-day.mjs` or `src/node/handover.rs`. All times are UTC; GitHub may start a scheduled run later. The minutes are estimates.

| Workflow | When | What | Runner minutes | Red means |
|---|---|---|---|---|
| `fuzz-nightly.yml` | daily 01:17 | every target in `fuzz/fuzz_targets`, 20 minutes each; the corpus is kept between runs | about 250 | a crash, a hang or a memory limit (or the build broke) |
| `long-e2e.yml` | daily 03:41 | the ignored sweeps of `tests/finality_sim.rs`, and `finality-v2-long-partition-test.mjs` (a partition longer than E on real nodes) and `finality-v2-resync-test.mjs` (deep resync, stored halt, operator checkpoint) | about 30 | a sweep or a check failed |
| `bad-day.yml` | daily 02:13 | `tests/e2e/bad-day.mjs`: homes that nobody can reach, delay and lost connections, nodes off for thousands of blocks, a seed that restarts. At the end: did all nodes meet on one chain by themselves, and after how long? Then the faults of December 2026 with version 0.1.0, which must not end well | about 60 | nodes stayed apart, or the suite no longer notices an old fault |
| `mutation-weekly.yml` | Sunday 04:23 | `cargo-mutants` on `src/chain.rs` and `src/finality.rs`, 6 of 48 shards; 8 weeks cover both files | about 250 | the tool or the unchanged tests failed; survivors never turn it red |
| `names-weekly.yml` | Monday 05:37 | `scripts/check-names.mjs`: does the program still read the names of ENS and Basenames as other sources do? It also runs on a pull request that changes the reading, then only against networks made on the spot | about 10 | an answer differs, or could not be read (see below) |

`by-hand.yml` has no schedule. It builds one commit on two machines for each system and compares the files ([`RELEASING.md`](RELEASING.md), "Two machines"), and measures the memory of
a whole node on Linux with chains of 2,000 to 100,000 blocks (`tests/node_memory.rs`).
It also runs an earlier version and this one in one network (`two-versions-test.mjs`): nodes, wallets and probers mixed, upgraded one after the other, one taken back. About 150 minutes. Run it before a release; it also runs on a pull request that changes it.

**A finding from a real network becomes a scenario:** one line in `SCENARIOS` of `tests/e2e/bad-day.mjs`, with the date it was seen (`seen`) and the version that has the fix (`since`). Then the nightly run also tries it with version 0.1.0 and expects that it does not end well; for a fault that 0.1.0 does not have, leave `since` out.
A run prints the number of its chance; `--seed <number>` repeats the same cuts and restarts, though not the same blocks.

## The names of other networks

The contracts of ENS and Basenames are built into the program. If those networks change them, a node goes on reading the old ones, and nothing looks like an error: that is what happened when ENS opened its version 2. So the weekly run compares
the registrars of `eth` and `base.eth`, and the holder, the end and the version of a few known names, with sources that do not go through the program. It uses public endpoints only, no key, and changes nothing in any node.

A red run shows in the Actions tab under "Names weekly", and GitHub sends a mail to whoever changed the schedule last. The summary of the run has every line:

| Line | What to do |
|---|---|
| `COULD NOT BE READ` | An endpoint was down or answers in another form. Start the run again. If it stays, that part is not checked any more: find another source and change the script |
| `DIFFERENT`, one name | Look the name up at app.ens.domains or base.org. Sold or renewed in the same minutes: start the run again. Otherwise read it as the next line |
| `DIFFERENT`, a registrar, the version, or several names | Read the news and the deployments of ENS (docs.ens.domains) or Basenames (github.com/base/basenames). If contracts have changed, the reading in `src/bridge.rs` has to follow, with PROTOCOL.md. Until a release has it, tell the operators: a node without `--eth-rpc` and `--base-rpc` reads no such names and takes no binding |
| `NOT LOOKED AT` | A known name has changed its kind. Put another one into `NAMES` in the script |

**What it does not see:** nobody but the registry itself names the holder of a name in version 2 of ENS without a key, and nobody but Basenames the holder of a name on Base; for these it reads a second function or contract of the same network. And no script reads an announcement:
look at the news of ENS and Basenames before each release as well.

## Start a run by hand

Actions tab, pick the workflow, "Run workflow". Or:

```
gh workflow run fuzz-nightly.yml -f minutes=10
gh workflow run long-e2e.yml
gh workflow run names-weekly.yml
gh workflow run by-hand.yml -f old=v0.1.0        # without old: the newest release
gh workflow run mutation-weekly.yml -f group=3     # shards 18 to 23; without it, this week's group
```

GitHub turns schedules off in a public repository after 60 days without activity; turn them on again in the Actions tab.

## Where the results are

On the page of the run: the summary has the short result, "Artifacts" at the bottom the files.

- Fuzzing: pass or fail per target, executions and corpus size. Crash inputs are not printed and not uploaded. The corpus is in the Actions cache, `fuzz-corpus-<target>-...`.
- Mutation testing: `survived-mutants`, one line per change no test noticed; `mutants-shard-<n>` has the diffs (90 days).
- Long e2e: pass or fail and the number of checks. Failing seeds and node logs are not printed and not uploaded.

## From a finding to a fix

Logs and artifacts of this repository are public. A scheduled run therefore only says THAT something failed. The details are found again in
private, and anything that could be used against running nodes is reported through private vulnerability reporting (see SECURITY.md),
not in a public issue, until it is fixed.

1. Reproduce it on the same commit, on your own machine (Linux or WSL).
   - Crash: `cargo +nightly fuzz run <target> -- -max_total_time=3600`, longer if needed. The scheduled run's corpus is not downloadable.
     `cargo +nightly fuzz tmin <target> <file>` makes the input smaller.
   - Sweep: run the ignored sweep tests of `tests/finality_sim.rs`; the failure names the seed, and the same seed gives the same run.
   - Long partition, deep resync: `node tests/e2e/finality-v2-long-partition-test.mjs` or `finality-v2-resync-test.mjs` after `cargo build --release`.
   - Survivor: read its diff. Some changes cannot alter the behaviour (equivalent mutants); those need no test.
2. Not security-relevant (a survivor, a test problem): a public issue with the link to the run, the commit and what was expected.
   Security-relevant: a private report first, a public issue after the fix.
3. Fix it together with a fixed test under `tests/` that fails before the fix: the crash input, the seed, or a case that catches the mutant.
