# Environment variables

What the programs, the build, `scripts/` and the tests of this repository read from the environment. For ordinary use nobody has to set any of them.
The settings of a node are options and files, not variables: see the header of [`src/node.rs`](../src/node.rs).

## For users

| Variable | Read in | What it does |
|---|---|---|
| `JJ_DATA` | `src/setup.rs`, `src/supervisor.rs`, `src/wallet_cli.rs` | The JJ folder, instead of `JJ` in the home folder: the keystore, `bekci.json`, and the place of the folder that the setup proposes. `jjnet node` does not read it; it uses `--data`. The desktop program keeps its keystores and settings in `JJ` in the home folder even if `JJ_DATA` is set; only the setup that it opens, and its search for node folders after a double-click when it knows no node yet, use `JJ_DATA`. |
| `JJ_INPUT` | `src/bin/jjnet.rs`, `src/wallet_cli.rs` | `json`: command, options and password come as one JSON record on the standard input, not on the command line. For programs that call the wallet. |
| `USERPROFILE`, then `HOME` | `src/setup.rs`, `src/supervisor.rs`, `src/wallet_cli.rs` | The home folder, if `JJ_DATA` is not set. |
| `LOCALAPPDATA` | `src/own_folders.rs` | Windows: the list of the user's own node folders is in `JJ\folders.json` there. |
| `XDG_STATE_HOME`, then `HOME` | `src/own_folders.rs` | Other systems: the same list is in `jj/folders.json` there, or in `.local/state/jj/folders.json` in the home folder. |
| `SSH_CONNECTION`, `DISPLAY`, `WAYLAND_DISPLAY` | `src/setup.rs` | `jjnet setup` opens a browser only if the first one is not set and, on Linux, one of the other two is. |
| `JJ_NO_BROWSER` | `src/setup.rs` | Set to anything but an empty text: the setup opens no browser, neither from `jjnet setup` nor from the desktop program. It prints the address of its page, as with `--no-open`. |

## For the build

| Variable | Read in | What it does |
|---|---|---|
| `JJ_BUILD_COMMIT` | `build.rs` | The full commit hash that `jjnet --version` shows, for a build outside a git checkout. `scripts/repro-build.sh` sets it. |
| `JJ_PICTURE_CHECK` | `build.rs` | `1`: the desktop program gets its trial options. Never for a program that users get. |
| `JJ_ANY_COMPILER` | `scripts/repro-build.sh` | `1`: the script goes on with another compiler than the pinned one. Not with `--out`. |

## For tests

| Variable | Read in | What it does |
|---|---|---|
| `JJNET` | `tests/e2e/bad-day.mjs`, `tests/e2e/catch-up-test.mjs`, `tests/e2e/offers-test.mjs`, `tests/e2e/seed-gone-test.mjs`, `tests/e2e/unreachable-miner-test.mjs` | The `jjnet` to test, instead of the one in `target/release`. |
| `JJ_TEST_CHAIN` | `tests/e2e/node-test.mjs`, `tests/e2e/metrics-test.mjs` | A folder with a copy of an existing chain. Without it the checks that need one are skipped. |
| `JJ_FINISHED_FILE` | `tests/delay_load.rs` | The `jjnet.exe` to look at, instead of the one that cargo has just built. |
| `JJ_WRITE_VECTORS` | `tests/spec_vectors.rs` | `1`: writes the files in `tests/vectors/spec` anew. A changed value there is a changed consensus rule. |
| `JJ_SEEDS` | `tests/spec_vectors.rs` | A folder into which the ignored test `sweep_seeds_of_the_mixed_chain` writes its chains. |
| `JJ_NIMIQ_NET` | `tests/nimiq_rules.rs` | `1`: lets the ignored tests talk to the test network of Nimiq. |
| `JJ_NIMIQ_TEST_BUYER` | `tests/nimiq_rules.rs` | Any text; a throwaway key is made from it. The ignored test `on_their_test_network` needs it, together with `JJ_NIMIQ_NET`. |
| `JJ_XRP_NET` | `tests/xrp_rules.rs` | `1`: lets the ignored test talk to the test network of the XRP Ledger. |
| `JJ_XRP_TEST_KEY` | `tests/xrp_rules.rs` | Any text; a throwaway key is made from it. The same test needs it, together with `JJ_XRP_NET`. |

## Set by the tests for themselves

Do not set these. A test sets them for a program that it starts.

| Variable | Read in | What it does |
|---|---|---|
| `JJ_JOIN_TEST_CHILD` | `tests/join_program.rs` | What the started copy of the test shall run. |
| `JJ_TEST_ROOM` | `tests/take_run.rs` | The folder of the started copy of the test. |
| `JJ_TEST_NODE` | `tests/take_run.rs` | The address of the node for that copy. |
| `JJ_PICTURE_LINE` | `picture/program.h` | A command line for the check build of the desktop program. `picture/attacks.py` sets it. |
| `JJ_SELF_TRIAL` | `picture/self_test.h` | Tells a program that a trial has started it. |
| `JJ_SLOW` | `picture/self_test.h` | How long a stand-in for the wallet program waits. |
