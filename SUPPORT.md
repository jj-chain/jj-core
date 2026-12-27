# Support

Use this guide when a jj-core node, wallet, or consensus test does not behave as expected. The project is experimental and has no public network yet, so do not use real funds or production keys while reproducing a problem.

## Before opening an issue

1. Check the [README](README.md), [PROTOCOL.md](PROTOCOL.md), and documents under `docs/` for the current behaviour.
2. Search existing issues for the same consensus rule, wallet flow, or error message.
3. Retry with a fresh test wallet and synthetic data.
4. Note whether the problem affects consensus, node operation, wallet behaviour, or the bridge and metrics pages.

## Information to include

Include the jj-core version or commit, your operating system, the Rust toolchain version, the command you ran, the steps that reproduce the problem, and relevant logs with secrets removed.

## Protect wallet secrets

Never post a seed phrase, private key, wallet file, password, or access token in an issue. If a secret was shared publicly, move any test assets to a new wallet and stop using the exposed wallet.

## Other routes

Follow [CONTRIBUTING.md](CONTRIBUTING.md) for code changes. Follow [SECURITY.md](SECURITY.md) and [THREAT_MODEL.md](THREAT_MODEL.md) for a suspected security vulnerability instead of posting exploit details in a public issue.
