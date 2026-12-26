# Troubleshooting

JJ is experimental and has no public network yet. Use this guide to separate local setup problems from protocol, node and wallet bugs before opening an issue.

## Before you start

- Note the exact commit, operating system and Rust toolchain version.
- Confirm whether you are running a local devnet, a private testnet or only the unit and integration tests.
- Keep wallet seeds, private keys and gateway secrets out of logs, screenshots and issue reports.
- Reproduce the problem with the smallest command or test you can, and record the full error output.

## Build failures

- Check that the toolchain matches `rust-toolchain.toml` and that the workspace builds from a clean checkout.
- If a dependency error appears, compare `Cargo.lock` with the commit you intended to test before updating dependencies.
- For platform specific failures, include the target triple, linker or system library named in the error and the command that failed.
- Run the failing crate or test on its own first. A smaller failure is easier to review than a full workspace log.

## Node or devnet problems

- Verify the genesis, chain identifier and peer configuration match on every local node.
- Check that ports used by the node, RPC service and gateway are free, then restart one component at a time.
- Compare the latest block height and peer count across nodes before assuming consensus has stalled.
- Preserve the relevant log window around the first error. Later errors are often consequences of the first failure.

## Wallet and transaction problems

- Confirm the wallet is connected to the intended local network and that the account has test funds from that network.
- Check nonce, fee and expiry values when a transaction is rejected or remains pending.
- Do not reuse a wallet that has held real assets for experimental networks.

## Reporting a bug

Include the commit, command, configuration changes, expected behaviour, actual behaviour and a minimal reproduction. Follow the repository security policy for vulnerabilities or consensus issues that could be exploited.
