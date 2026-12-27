# Frequently asked questions

## Is there a public JJ network I can join?

Not yet. jj-core is experimental, and the repository describes the consensus rules, node, and wallet while the public network is still being prepared. Treat any JJ from a local run as test value only.

## What do I need to build it?

Install Rust with rustup so the pinned toolchain in `rust-toolchain.toml` is used, and make sure a C compiler is available for the bundled code. Then run `cargo build --release`.

## How do I try a single node?

After building, run:

```bash
./target/release/jj node --single
```

Use a fresh data directory when testing a change that affects storage or consensus, so old local state cannot hide a bug.

## Can I reuse wallet words between networks?

No. Keep recovery words for each network separate, store them offline, and never paste them into an issue, log, screenshot, or chat. A wallet created for a local test should not be trusted with real value.

## Where should I report a security problem?

Follow `SECURITY.md` and report it privately. For ordinary bugs, open an issue with the commit, operating system, Rust version, exact command, and relevant log lines with secrets removed.
