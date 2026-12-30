# The next network version

What the next version of JJ changes, and why. **This is a design. None of it is in the program yet**, and details can change until the first network
of the new version runs. What the present program does is in the [specification](SPECIFICATION.md).

**In short**

| | Version 0.2, today | Next version |
|---|---|---|
| Signature of an account | Ed25519 | Ed25519 **and** ML-DSA-44; both must be valid |
| Address | the public key | a hash of both keys and of the network |
| Envelope of a mail or a message | X25519; the key comes from the 24 words | X25519 **and** ML-KEM-768; keys of 30 days that are random and then deleted |
| Final blocks | switched on later, once the network has members | from block 1, with first members named in the rules |
| Forms of blocks and transactions | old and new ones, switched by height | one form |
| Hash of a block | over the whole lists of signatures, payouts and votes | over a short text with three tree roots and the finality state |

All of this breaks the format, so it comes together and once. A network of the next version starts from its own first block. The new program does not open
a chain of 0.2 and converts nothing; such a chain goes on with the program 0.2, which still gets fixes.

## Two signatures per account

A large quantum computer could compute the private key of an Ed25519 account from its public key. No such computer is known today, but a chain cannot
change its signatures in a hurry. So every account signs twice:

- **Ed25519**, as today, and **ML-DSA-44**, the signature of the standard [FIPS 204](https://csrc.nist.gov/pubs/fips/204/final), made to withstand quantum
  computers. A forger has to break both. If a fault is found in the newer one, the older one still holds.
- It is not a choice. Two kinds of accounts would mean two kinds of addresses and checks for ever, and the accounts that matter most would be the last to change.
- Both signatures cover the same bytes, `jj2|<root of the network>|<kind of text>|<text>`. Neither half can be used alone, in another network, or for another
  kind of text.
- Finality votes, sites, offers and the sender of a mail are signed the same way.
- Both keys come from the same 24 words and the name of the network. There is no second secret to write down. The standard wants a fresh random seed for each
  key; ours is derived from the words, so we do not call it FIPS compliant.

**What it costs.** Calculated from the sizes of the standard and today's records, not measured:

| | today | next version |
|---|---|---|
| a payment | 409 bytes | about 3,550 bytes |
| the first transaction of an account, which carries its keys | 409 bytes | about 5,350 bytes |
| a finality vote | 469 bytes | about 3,630 bytes |
| votes of 5 members in a day | 3.4 MB | 26 MB |

**What it does not do.** A signature hides nothing. What keeps a mail secret is its envelope, and that changes too (next section). The connections between nodes stay
as they are for now, with X25519 alone. Who records them today could read them with a large quantum computer later, and see for example who asked for which mail. The text of
the mail in them is still closed by its own envelope. A second key agreement for the connections is a later step of its own.
The libraries for ML-DSA are young, and we know of no independent audit of the one we chose. The tests will check it against the vectors of NIST and against a second library.

## The envelope of mail and messages

Nodes give an envelope to anyone who asks for its tag, so anyone can keep it and wait. Today it is closed with one key agreement, X25519, and the mailbox key comes from the
24 words. Whoever breaks X25519 later, or finds the words later, opens every envelope that somebody kept. Two things change:

- **A second key agreement.** ML-KEM-768 of the standard [FIPS 203](https://csrc.nist.gov/pubs/fips/203/final), made to withstand quantum computers, joins X25519. To open an
  envelope without its keys, both have to be broken. There is one form of envelope. A wallet never falls back to X25519 alone.
- **Keys that are deleted.** The keys of both belong to a period of 30 days. The wallet makes them at random, not from the 24 words, and deletes them 30 days after the period
  ends. After that there is no key any more that opens the envelopes of that period, not even for their owner. A long-term key from the words goes in as well, but
  it opens nothing alone.

An envelope is also bound to the keys of its recipient, to the network and to the day, so nobody can address it anew. How exactly the secrets are joined is not decided yet; a
published standard comes first, if one is finished by then.

**Where the layout comes from.** One long-lived strand (a secret that goes into the key) and two that belong to a period and die with it, one of them ML-KEM: this is the
layout of [Sarmal](https://github.com/jakalijey/sarmal), an experimental envelope cipher by the same author, published so that it can be broken. JJ takes only the layout, in
standard parts (X25519, ML-KEM-768, HKDF, AES-GCM), and none of Sarmal's experimental parts (its three rooms, its RandomX machine). Nobody except its authors has attacked
Sarmal, and it is not used in JJ.

**What it costs.** A short message grows from 464 to about 5,100 bytes, for the second key agreement and the second signature in it. The public record of a mailbox grows from
about 470 to about 7,000 bytes, most of it for the signatures and their keys (all calculated, not measured). And a wallet that is restored from the 24 words opens no older mail,
also none that still waits on the nodes. The wallet keeps the mail that it opened or sent in an encrypted file, and that file needs a copy of its own.

**What it does not do.** Tag, time and size of an envelope stay visible. Who gets the computer and its password can read the kept mail, and open envelopes of the last 30 to 60 days.

## The new address

- An address is `01`, then the SHA-256 of `jj account|<root of the network>|` and both public keys. People still see a text that begins with `jj1`; it has another
  length.
- The network is part of it. The same 24 words give other keys and other addresses in another network, so no key is ever used in two of them.
- The first byte says which signatures the address stands for. Stronger ones can come later without a new form.
- Because the address is a hash, the keys have to be on the chain once: the first transaction of an account brings them.
- An address of version 0.2 is refused and never read as something else.

## Finality from block 1

Today a network that begins with this finality has no members at first. Its first final block comes after about four epochs (two days, with 720 blocks of one minute each), and by the
recovery rule, which is meant for the time after a long standstill. The next version names the first members in the rules file.

- They vote from the beginning, so the first blocks can become final like any later one.
- They have **no lasting right**. After two epochs the set is computed by the usual rules, from scores and, once the network asks for them, bonds. At most a quarter of it
  changes per epoch, or one member.
- **Whoever writes the rules file chooses the first members.** On a network that we start, these are nodes run by the author. A final block then means that the
  author's nodes voted for it, and no more than that ([threat model](../THREAT_MODEL.md), "Finality v2").
- If a third of them is silent at the start, nothing becomes final until the recovery rule helps.

## One form

Version 0.2 carries old forms: blocks without a time, names in one step, the first kind of finality votes, numbers written in several ways, and the heights at which
each rule was switched on. Every one of them is code that can be wrong, and a second way to say the same thing.

- In the next version every rule holds from block 1. Only bonds and locked swaps may begin at a later height (nobody has coins for a bond at block 1), and the values of
  the rules, such as limits, can still change at a height that is announced before.
- A rules file with an unknown or an old key is refused with a sentence that says so. The folder is not changed.
- Scores become whole numbers. Today they are floating point numbers, and a second program has to repeat every operation in the same order to get the same ones.
- The smallest fee is counted per byte, because records have very different sizes.

## The form of a block

**This part is still being checked by readers who try to break it.** It is the one that cannot be changed later.

- **The hash covers a short text**, at most 1,024 bytes: height, parent, miner, nonce, time, work, the number and the root of each list, and the finality state.
- **Three trees**, over the transactions, the payouts and the finality records, built as in [RFC 6962](https://www.rfc-editor.org/rfc/rfc6962), section 2.1. Whoever has the
  short text can check with a few hashes that one payment is in a block, without the rest of it.
- **A checked field for finality:** the member sets of this epoch and the next one (as hashes), the highest final block, and the height of the last recovery. Every node
  compares it with its own state and refuses a block where it is wrong.
- **Form before hash.** A node checks height, size and the exact form of a block before it computes a hash. There is one order of fields and one spelling for
  everything, so no two different texts are the same block.

**What this is for:** a phone that follows the chain without all of its blocks. It would see that a payment is in a final block by checking votes and a few hashes. It would
check neither the work nor whether the block is valid, so it trusts the members more than a full node does. If more than two thirds of them are dishonest, they can show it
a payment that never was; a full node refuses that block. The exact rules for such a reader will stand in the specification, and their limits in the threat model.

## The order of the work

1. Trial of the ML-DSA libraries: done, outside this repository.
2. One form, and the new form of a block.
3. First members in the rules, finality from block 1.
4. Whole numbers for scores.
5. Keys, addresses and both signatures; then the envelope and the record of a mailbox.
6. Limits, and the fee per byte.
7. Wallet, desktop program, specification and test vectors.
8. A trial network of our own, attacks on it, and then one that others can join.

There are no dates. The work goes into the branch `next`; `main` stays version 0.2 and gets fixes. Questions and objections are welcome as an
[issue](https://github.com/jj-chain/jj-core/issues), best before a step is built. A weakness in the present program is reported [privately](../SECURITY.md).
