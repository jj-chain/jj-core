// Name rules, Namecoin-style (TEST-PLAN.md section 2 "Namecoin", section 0.1).
// Rules that need a block context use an in-memory chain of a small named network (tests/common/net.rs); expiry (one year = NAME_YEAR blocks) is
// tested through apply_tx on a state whose height is set directly, exactly as add_block sets it before applying a block's txs.
// Run: cargo test --release --test name_rules
use jj_core::chain::{apply_tx, name_commit_hash, name_price, Chain, Commit, Config, Name, State, MIN_FEE, NAME_YEAR, UNIT};
use jj_core::wallet::{account_from_seed, name_commit_tx, name_reveal_tx, name_tx, transfer_tx, Account};
use serde_json::{json, Value};
#[path = "common/net.rs"]
mod net;
use net::{block_on, chain, config, signed, NET};

// ---------------------------------------------------------------- helpers (each integration test file is its own crate)

fn acct(n: u8) -> Account { account_from_seed([n; 32]) }
fn add_on(z: &mut Chain, parent: &str, miner: &str, txs: Vec<Value>) -> String {
    let b = block_on(z, parent, miner, txs);
    z.add_block(&b, i64::MAX).expect("block must be accepted");
    b["hash"].as_str().unwrap().to_string()
}
fn mine(z: &mut Chain, miner: &str, txs: Vec<Value>) -> String { let tip = z.tip.clone(); add_on(z, &tip, miner, txs) }
fn state_with(height: i64, funded: &[(&Account, i64)]) -> State {
    let mut d = State::empty();
    d.height = height;
    for (a, m) in funded { d.balance.insert(a.address.clone(), *m); d.supply += m; }
    d
}
const SALT: &str = "0123456789abcdef0123456789abcdef";
/// `a` buys a name in one call: as if it had committed to it 3 blocks ago, with a tenth of the price as deposit (name_commit_rules.rs has the two steps).
/// The deposit is still in the supply. Some: the reason why the reveal is refused; the deposit is back then.
fn buy(d: &mut State, a: &Account, name: &str, seq: i64, cfg: &Config) -> Option<&'static str> {
    let (deposit, key) = (name_price(name) / 10, (a.address.clone(), name_commit_hash(name, SALT, &a.address)));
    *d.balance.get_mut(&a.address).unwrap() -= deposit;
    d.commits.insert(key.clone(), Commit { height: d.height - 3, deposit, used: false });
    let r = apply_tx(d, &name_reveal_tx(a, name, SALT, seq, NET), cfg);
    if r.is_some() { *d.balance.get_mut(&a.address).unwrap() += deposit; d.commits.remove(&key); }
    r
}
fn owner<'a>(d: &'a State, name: &str) -> Option<&'a str> { d.names.get(name).filter(|k| k.expiry >= d.height).map(|k| k.owner.as_str()) }

// ---------------------------------------------------------------- 1. a live name cannot be registered twice
#[test]
fn duplicate_registration_of_live_name_rejected() {
    let (a, b, m) = (acct(1), acct(2), acct(3));
    let mut z = chain(json!({}));
    mine(&mut z, &a.address, vec![]);
    mine(&mut z, &b.address, vec![]);
    let commit = |a: &Account, name: &str, seq: i64| name_commit_tx(a, name, SALT, UNIT, MIN_FEE, seq, NET);
    mine(&mut z, &m.address, vec![commit(&a, "alice", 0), commit(&a, "bobby", 1), commit(&b, "bobby", 0)]);
    for _ in 0..2 { mine(&mut z, &m.address, vec![]); }
    let reveal = |a: &Account, name: &str, seq: i64| name_reveal_tx(a, name, SALT, seq, NET);
    mine(&mut z, &m.address, vec![reveal(&a, "alice", 2)]);
    assert_eq!(owner(z.state(), "alice"), Some(a.address.as_str()));
    // without a commitment nobody else gets it, neither through the queue nor in a block
    let second = name_tx(&b, "alice", 1, NET);
    assert_eq!(z.add_tx(&second), Some("name-commit"));
    let tip = z.tip.clone();
    assert_eq!(z.add_block(&block_on(&z, &tip, &m.address, vec![second]), i64::MAX), Err("tx-name-commit"));
    // two reveals of one free name in the same block: the first has it, the second pays no price
    mine(&mut z, &m.address, vec![reveal(&a, "bobby", 3), reveal(&b, "bobby", 1)]);
    assert_eq!(owner(z.state(), "bobby"), Some(a.address.as_str()));
    assert_eq!(z.state().balance[&b.address], 5 * UNIT - MIN_FEE, "the loser has the deposit back");
}

// ---------------------------------------------------------------- 2. renewal by the owner extends from the old expiry
#[test]
fn owner_renewal_extends_from_old_expiry() {
    let a = acct(1);
    let cfg = config(json!({}));
    let mut d = state_with(10, &[(&a, 10 * UNIT)]);
    assert_eq!(buy(&mut d, &a, "alice", 0, &cfg), None);
    assert_eq!(d.names["alice"], Name { owner: a.address.clone(), expiry: 10 + NAME_YEAR, reg: 10, prev_end: -1 });
    d.height = 1000;
    assert_eq!(apply_tx(&mut d, &name_tx(&a, "alice", 1, NET), &cfg), None);
    assert_eq!(d.names["alice"].expiry, 10 + 2 * NAME_YEAR, "renewal adds a year to the old expiry, not to the current height");
    // renewing on the very last live block still counts as a renewal
    d.height = 10 + 2 * NAME_YEAR;
    assert_eq!(apply_tx(&mut d, &name_tx(&a, "alice", 2, NET), &cfg), None);
    assert_eq!(d.names["alice"], Name { owner: a.address.clone(), expiry: 10 + 3 * NAME_YEAR, reg: 10, prev_end: -1 });
    // each renewal pays the full price and burns it
    assert_eq!((d.balance[&a.address], d.supply), (7 * UNIT, 7 * UNIT));
}

// ---------------------------------------------------------------- 3. after expiry and grace the name is free for anyone
#[test]
fn expired_name_is_free_for_someone_else() {
    let (a, b) = (acct(1), acct(2));
    let cfg = config(json!({}));
    let grace = cfg.param("nameGraceBlocks", 0);
    let mut d = state_with(10, &[(&a, 10 * UNIT), (&b, 10 * UNIT)]);
    assert_eq!(buy(&mut d, &a, "alice", 0, &cfg), None);
    let end = 10 + NAME_YEAR;
    d.height = end; // last live block (expiry is inclusive)
    assert_eq!(apply_tx(&mut d.clone(), &transfer_tx(&a, "alice", &b.address, MIN_FEE, 1, NET), &cfg), None);
    d.height = end + 1;
    assert_eq!(apply_tx(&mut d, &transfer_tx(&a, "alice", &b.address, MIN_FEE, 1, NET), &cfg), Some("name-owner"), "in grace the owner can renew it, not hand it on");
    // the last block of the grace: a purchase by someone else is valid and changes nothing but its deposit, which burns
    d.height = end + grace;
    let mut early = d.clone();
    assert_eq!(buy(&mut early, &b, "alice", 0, &cfg), None);
    assert_eq!((early.names["alice"].owner.as_str(), early.balance[&b.address], early.supply), (a.address.as_str(), 10 * UNIT - UNIT / 10, d.supply - UNIT / 10));
    // the commitment has to be from after the grace too
    d.height = end + grace + 4;
    assert_eq!(buy(&mut d, &b, "alice", 0, &cfg), None);
    assert_eq!(d.names["alice"], Name { owner: b.address.clone(), expiry: d.height + NAME_YEAR, reg: d.height, prev_end: end + grace }, "a fresh registration counts from the current height");
    assert_eq!(apply_tx(&mut d, &name_tx(&a, "alice", 1, NET), &cfg), Some("name-commit"), "the former owner lost it");

    // the former owner re-registering their own expired name gets a fresh year, not old expiry + year
    let mut d = state_with(10, &[(&a, 10 * UNIT)]);
    assert_eq!(buy(&mut d, &a, "alice", 0, &cfg), None);
    d.height = end + grace + 5;
    assert_eq!(buy(&mut d, &a, "alice", 1, &cfg), None);
    assert_eq!(d.names["alice"].expiry, end + grace + 5 + NAME_YEAR);
}

// ---------------------------------------------------------------- 4. invalid names
#[test]
fn invalid_names_rejected_with_name_format() {
    let a = acct(1);
    let cfg = config(json!({}));
    let bad = ["", "Alice", "ALICE", "aLice", "al ice", " alice", "alice ", "-alice", "alice-", "-", "a_b", "a.b", "a/b", "a@b", "al\u{e7}e", "\u{430}lice",
        "alice\n", "a\u{0}b", "\u{1F600}", "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa" /* 33 */];
    for n in bad {
        let mut d = state_with(1, &[(&a, 1000 * UNIT)]);
        assert_eq!(apply_tx(&mut d, &name_tx(&a, n, 0, NET), &cfg), Some("name-format"), "name {n:?}");
        assert!(d.names.is_empty() && d.seq.is_empty() && d.balance[&a.address] == 1000 * UNIT, "rejected name {n:?} changed the state");
    }
    // a name that is not a text, or no name field at all
    for v in [json!(12), Value::Null, json!(["alice"])] {
        let t = signed(&a, vec![("tur", json!("isim")), ("gon", json!(a.address)), ("isim", v.clone()), ("sira", json!(0))]);
        assert_eq!(apply_tx(&mut state_with(1, &[(&a, 1000 * UNIT)]), &t, &cfg), Some("name-format"), "isim {v}");
    }
    let t = signed(&a, vec![("tur", json!("isim")), ("gon", json!(a.address)), ("sira", json!(0))]);
    assert_eq!(apply_tx(&mut state_with(1, &[(&a, 1000 * UNIT)]), &t, &cfg), Some("name-format"));
    // edge cases that ARE valid: 1 and 32 characters, digits, inner and double hyphens
    for n in ["a", "0", "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa", "a-b", "a--b", "9lives", "xn--e1afmkfd"] {
        let mut d = state_with(10, &[(&a, 1000 * UNIT)]);
        assert_eq!(buy(&mut d, &a, n, 0, &cfg), None, "name {n:?} should be valid");
    }
}

// ---------------------------------------------------------------- 5. price by length, charged and burned
#[test]
fn name_price_by_length_charged_and_burned() {
    let a = acct(1);
    let cfg = config(json!({}));
    let table = [("a", 500), ("ab", 100), ("abc", 20), ("abcd", 5), ("abcde", 1), ("abcdef", 1), ("aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa", 1)];
    for (n, jj) in table {
        let price = jj * UNIT;
        assert_eq!(name_price(n), price, "{n}");
        // one unit short: rejected, nothing changes
        let mut d = state_with(10, &[(&a, price - 1)]);
        assert_eq!(buy(&mut d, &a, n, 0, &cfg), Some("balance"), "{n}");
        assert!(d.names.is_empty() && d.supply == price - 1);
        // exactly the price: the whole balance is burned (removed from supply, paid to nobody)
        let mut d = state_with(10, &[(&a, price)]);
        assert_eq!(buy(&mut d, &a, n, 0, &cfg), None, "{n}");
        assert_eq!((d.balance[&a.address], d.supply), (0, 0), "{n}");
        assert_eq!(d.balance.values().sum::<i64>(), d.supply);
    }
}

// ---------------------------------------------------------------- 6. name transfer (devir): only by the owner
#[test]
fn name_transfer_only_by_owner() {
    let (a, b, c) = (acct(1), acct(2), acct(3));
    let cfg = config(json!({}));
    let mut d = state_with(50, &[(&a, 10 * UNIT), (&b, 10 * UNIT)]);
    assert_eq!(buy(&mut d, &a, "alice", 0, &cfg), None);
    let expiry = d.names["alice"].expiry;
    d.height = 100;
    assert_eq!(apply_tx(&mut d, &transfer_tx(&b, "alice", &c.address, MIN_FEE, 0, NET), &cfg), Some("name-owner"), "not the owner");
    assert_eq!(apply_tx(&mut d, &transfer_tx(&a, "nobody", &c.address, MIN_FEE, 1, NET), &cfg), Some("name-owner"), "unregistered name");
    assert_eq!(apply_tx(&mut d, &transfer_tx(&a, "alice", &c.address, MIN_FEE - 1, 1, NET), &cfg), Some("fee"), "devir always pays minFee");
    assert_eq!(apply_tx(&mut d, &transfer_tx(&a, "alice", "not-an-address", MIN_FEE, 1, NET), &cfg), Some("format"));
    assert_eq!(apply_tx(&mut d, &transfer_tx(&a, "alice", &b.address, MIN_FEE, 1, NET), &cfg), None);
    assert_eq!(d.names["alice"], Name { owner: b.address.clone(), expiry, reg: 50, prev_end: -1 }, "owner changes, expiry does not");
    assert_eq!(d.balance[&a.address], 9 * UNIT - MIN_FEE);
    assert_eq!(apply_tx(&mut d, &transfer_tx(&a, "alice", &c.address, MIN_FEE, 2, NET), &cfg), Some("name-owner"), "the old owner cannot transfer it again");
    // the new owner can renew it
    assert_eq!(apply_tx(&mut d, &name_tx(&b, "alice", 0, NET), &cfg), None);
    assert_eq!(d.names["alice"].expiry, expiry + NAME_YEAR);
}

// ---------------------------------------------------------------- 7. reorg: the losing fork's registration disappears
#[test]
fn reorg_moves_name_to_winning_fork_owner() {
    let (a, b, m) = (acct(1), acct(2), acct(3));
    let mut z = chain(json!({}));
    mine(&mut z, &a.address, vec![]);
    mine(&mut z, &b.address, vec![]);
    mine(&mut z, &m.address, [&a, &b].map(|x| name_commit_tx(x, "alpha", SALT, UNIT, MIN_FEE, 0, NET)).to_vec());
    mine(&mut z, &m.address, vec![]);
    let fork_point = mine(&mut z, &m.address, vec![]);                              // 5
    let ta = name_reveal_tx(&a, "alpha", SALT, 1, NET);
    let x6 = add_on(&mut z, &fork_point, &a.address, vec![ta.clone()]);
    assert_eq!((z.tip.clone(), owner(z.state(), "alpha")), (x6.clone(), Some(a.address.as_str())));
    // competing fork: same height first (equal work, the smaller hash is the tip), then one block longer
    let y6 = add_on(&mut z, &fork_point, &b.address, vec![name_reveal_tx(&b, "alpha", SALT, 1, NET)]);
    assert_eq!(z.tip, x6.min(y6.clone()), "equal work: the smaller hash");
    let y7 = add_on(&mut z, &y6, &b.address, vec![]);
    assert_eq!(z.tip, y7, "heavier fork wins");
    let d = z.state();
    assert_eq!(owner(d, "alpha"), Some(b.address.as_str()));
    assert_eq!(d.balance[&a.address], 4 * UNIT - MIN_FEE, "on this fork A's deposit is still locked");
    assert_eq!(d.balance[&b.address], 3 * 5 * UNIT - UNIT - MIN_FEE);
    assert_eq!(d.supply, d.balance.values().sum::<i64>() + UNIT);
    // A's reveal went back to the queue. Here it has lost the race, so it brings the deposit back and not the name
    assert!(z.pending.iter().any(|t| t["imza"] == ta["imza"]));
    mine(&mut z, &m.address, vec![ta]);
    assert_eq!((owner(z.state(), "alpha"), z.state().balance[&a.address]), (Some(b.address.as_str()), 5 * UNIT - MIN_FEE));
}

// ---------------------------------------------------------------- 8. name front-running (TEST-PLAN 0, #1)
// Threat: a registration carries the name in clear and waits in the public queue (/pending). Whoever sees it could send their own for the same name,
// and the block's miner chooses which txs enter and in what order. So a registration needs a commitment (hash of name + salt + sender, with a
// deposit) mined K blocks earlier, as Namecoin's name_new + name_firstupdate: a name seen in the queue cannot be taken by someone without an older
// commitment. Accepted risk: a miner that already holds an older commitment for the same name can put its reveal first; holding such a commitment
// costs a burned deposit (>= price / 10) per N blocks.
#[test]
fn name_front_running_should_not_be_possible() {
    let (victim, attacker, honest) = (acct(1), acct(2), acct(3));
    let (salt, attacker_salt) = (SALT, "fedcba9876543210fedcba9876543210");
    let price = name_price("myshop");
    let mut z = chain(json!({}));
    mine(&mut z, &victim.address, vec![]);                                                              // 1
    mine(&mut z, &attacker.address, vec![]);                                                            // 2
    let commitment = name_commit_tx(&victim, "myshop", salt, price, MIN_FEE, 0, NET);
    assert!(!commitment.to_string().contains("myshop"), "the commitment does not show the name");
    mine(&mut z, &honest.address, vec![commitment]);                                                    // 3
    mine(&mut z, &honest.address, vec![]);                                                              // 4
    mine(&mut z, &honest.address, vec![]);                                                              // 5
    let wanted = name_reveal_tx(&victim, "myshop", salt, 1, NET);
    assert_eq!(z.add_tx(&wanted), None, "victim's reveal (commitment 3 blocks deep) is valid and public in the queue");
    let seen = z.pending.iter().find_map(|t| t["isim"].as_str()).unwrap().to_string();
    // copying the name without a commitment fails
    assert_eq!(z.add_tx(&name_tx(&attacker, &seen, 0, NET)), Some("name-commit"));
    // a fresh commitment is K blocks too young: the victim's reveal is in the next block
    let late = name_commit_tx(&attacker, &seen, attacker_salt, price, MIN_FEE, 0, NET);
    mine(&mut z, &honest.address, vec![late, wanted]);                                                  // 6
    assert_eq!(owner(z.state(), "myshop"), Some(victim.address.as_str()));
    mine(&mut z, &honest.address, vec![]);                                                              // 7
    mine(&mut z, &honest.address, vec![]);                                                              // 8
    // the attacker's reveal is still valid but registers nothing; its commitment is not older than the victim's registration
    // (same block: c == reg counts as not an honestly lost race), so its deposit is burned
    mine(&mut z, &honest.address, vec![name_reveal_tx(&attacker, &seen, attacker_salt, 1, NET)]);      // 9
    let d = z.state();
    assert_eq!(owner(d, "myshop"), Some(victim.address.as_str()));
    assert_eq!(d.balance[&attacker.address], 5 * UNIT - MIN_FEE - price);
    assert_eq!(d.balance[&victim.address], 5 * UNIT - MIN_FEE - price);
    assert_eq!(d.supply, d.balance.values().sum::<i64>() + d.commits.values().map(|c| c.deposit).sum::<i64>());
}

// Accepted risk: a miner holding an older (or equally old) commitment for the same name puts its own reveal first in the block it mines.
#[test]
fn name_front_running_by_miner_with_older_commitment_is_accepted_risk() {
    let (victim, attacker) = (acct(1), acct(2));
    let (salt, attacker_salt) = (SALT, "fedcba9876543210fedcba9876543210");
    let price = name_price("myshop");
    let mut z = chain(json!({}));
    mine(&mut z, &victim.address, vec![]);                                                              // 1
    mine(&mut z, &attacker.address, vec![]);                                                            // 2
    // 3: the attacker's ambush commitment (minimum deposit, a tenth of the price) is at least as old as the victim's
    mine(&mut z, &attacker.address, vec![name_commit_tx(&attacker, "myshop", attacker_salt, price / 10, MIN_FEE, 0, NET), name_commit_tx(&victim, "myshop", salt, price, MIN_FEE, 0, NET)]);
    mine(&mut z, &attacker.address, vec![]);                                                            // 4
    mine(&mut z, &attacker.address, vec![]);                                                            // 5
    let wanted = name_reveal_tx(&victim, "myshop", salt, 1, NET);
    assert_eq!(z.add_tx(&wanted), None);
    mine(&mut z, &attacker.address, vec![name_reveal_tx(&attacker, "myshop", attacker_salt, 1, NET), wanted]);   // 6
    let d = z.state();
    assert_eq!(owner(d, "myshop"), Some(attacker.address.as_str()), "the first valid reveal in the block wins");
    assert_eq!(d.balance[&victim.address], 5 * UNIT - MIN_FEE, "the victim's reveal is valid: deposit refunded, only the fee lost");
    assert_eq!(d.supply, d.balance.values().sum::<i64>() + d.commits.values().map(|c| c.deposit).sum::<i64>());
}
