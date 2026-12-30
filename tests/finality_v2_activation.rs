// Finality v2 switched on at a height of a running chain, and the handover from the votes of version 1. This exists only on the first, unnamed
// chain: its blocks have no times and carry difficulty 1. The rules of finality v2 themselves: finality_v2_chain.rs, on a named network.
// Run: cargo test --release --test finality_v2_activation
use jj_core::chain::{block_hash, block_hash_legacy, find_work, payouts_sorted, tx_fee, Chain, Config};
use jj_core::finality::{self as fin, vote_record, Checkpoint, Link, Vote, RECORDS_FIELD};
use jj_core::wallet::{account_from_seed, Account};
use serde_json::{json, Map, Value};

const DIFF: i64 = 1;
fn acct(n: u8) -> Account { account_from_seed([n; 32]) }
fn prober() -> Account { acct(9) }
fn members() -> Vec<Account> { (100..104).map(acct).collect() }
fn miner() -> String { acct(1).address }

/// rules: the prober, E = 8, L = 16, stateDepth 7, and finalityV2Height = `h` if given; `extra` is merged in
fn rules(h: Option<i64>, extra: Value) -> Value {
    let mut r = json!({ "probers": [prober().address], "stateDepth": 7,
        "params": [{ "height": 0, "values": { "finalityEpochBlocks": 8, "finalityInactivityBlocks": 16 } }] });
    // the start checkpoint is block 2; `put` fills its hash in
    if let Some(h) = h { r["finalityV2Height"] = json!(h); r["strictBlockHeight"] = json!(h); if h > 1 { r["finalityV2Start"] = json!({ "height": 2, "hash": "0".repeat(64) }); } }
    if let Some(o) = extra.as_object() { for (k, v) in o { r[k] = v.clone(); } }
    r
}
/// `add_block`; the first block at the start checkpoint's height is made the one the rules name (a real network knows it beforehand)
fn put(z: &mut Chain, b: &Value) -> Result<(), &'static str> {
    if let Some(s) = z.config.finality_v2_start.as_mut().filter(|s| s.1 == "0".repeat(64) && b["yukseklik"] == s.0) { s.1 = hash_of(b); }
    z.add_block(b, i64::MAX)
}
fn chain(r: &Value) -> Chain {
    let c = Config::from_rules(r, DIFF);
    assert!(c.check_params().is_ok(), "{:?}", c.check_params());
    Chain::new_(c)
}
fn probe(seq: i64, node: &str) -> Value {
    let p = prober();
    p.signed(vec![("tur", json!("deneme")), ("gon", json!(p.address)), ("dugum", json!(node)), ("is", json!("mesaj")), ("basari", json!(true)), ("sira", json!(seq))])
}
/// a block on `parent` with `txs` and, if given, the records field; proof of work found
fn block(z: &Chain, parent: &str, txs: Vec<Value>, records: Option<Vec<Value>>, who: &str) -> Value {
    let height = z.height_at(parent) + 1;
    let fees: i64 = txs.iter().map(tx_fee).sum();
    let payouts: Map<String, Value> = payouts_sorted(&z.states[parent], &z.config, height, who, fees).into_iter().map(|(k, v)| (k, json!(v))).collect();
    let mut b = Map::new();
    b.insert("yukseklik".into(), json!(height));
    b.insert("onceki".into(), json!(parent));
    b.insert("kazan".into(), json!(who));
    b.insert("zorluk".into(), json!(z.config.difficulty));
    b.insert("txler".into(), Value::Array(txs));
    b.insert("odeme".into(), Value::Object(payouts));
    b.insert("nonce".into(), json!(0));
    if let Some(r) = records { b.insert(RECORDS_FIELD.into(), Value::Array(r)); }
    let mut b = Value::Object(b);
    find_work(&mut b, None, z.config.difficulty, 0, u64::MAX).expect("pow");
    b
}
fn hash_of(b: &Value) -> String { b["hash"].as_str().unwrap().to_string() }
fn add(z: &mut Chain, parent: &str, records: Option<Vec<Value>>) -> Result<String, &'static str> {
    add_by(z, parent, records, &miner())
}
fn add_by(z: &mut Chain, parent: &str, records: Option<Vec<Value>>, who: &str) -> Result<String, &'static str> {
    let b = block(z, parent, vec![], records, who);
    z.add_block(&b, i64::MAX).map(|_| hash_of(&b))
}
fn cp(z: &Chain, h: &str) -> Checkpoint { Checkpoint::new(z.height_at(h), h) }
fn vote(a: &Account, s: &Checkpoint, t: &Checkpoint) -> Vote {
    let l = Link::new("0", s.clone(), t.clone());
    Vote { voter: a.address.clone(), sig: a.sign_(l.text().as_bytes()), link: l }
}
fn votes(who: &[&Account], s: &Checkpoint, t: &Checkpoint) -> Vec<Value> { who.iter().map(|a| vote_record(&vote(a, s, t))).collect() }
/// block 1 carries the probes that make the four members candidates; returns [b1, b2] (b2 is the start block when H = 3)
fn base(z: &mut Chain) -> Vec<String> {
    let m = members();
    let txs: Vec<Value> = m.iter().enumerate().map(|(i, a)| probe(i as i64, &a.address)).collect();
    let root = z.root.clone();
    let b1 = block(z, &root, txs, None, &miner());
    z.add_block(&b1, i64::MAX).expect("b1");
    let b2 = block(z, &hash_of(&b1), vec![], None, &miner());
    put(z, &b2).expect("b2");
    vec![hash_of(&b1), hash_of(&b2)]
}
/// `n` empty blocks on `parent`
fn grow(z: &mut Chain, parent: &str, n: usize) -> Vec<String> {
    let mut out = Vec::new();
    let mut p = parent.to_string();
    for _ in 0..n { p = add(z, &p, None).unwrap(); out.push(p.clone()); }
    out
}
/// `n` empty blocks on `parent` by another miner (so they differ from blocks of the main miner)
fn grow_by(z: &mut Chain, parent: &str, n: usize, who: &str) -> Vec<String> {
    let mut out = Vec::new();
    let mut p = parent.to_string();
    for _ in 0..n { p = add_by(z, &p, None, who).unwrap(); out.push(p.clone()); }
    out
}
fn fin_of<'a>(z: &'a Chain, h: &str) -> &'a fin::ChainFinality { z.finality_v2(h).expect("v2 data") }

// ---------------------------------------------------------------- without the key: byte for byte the same
fn snapshot(z: &Chain) -> Value {
    let d = z.state();
    json!({ "tip": z.tip, "height": z.height_at(&z.tip), "work": z.work_at(&z.tip), "supply": d.supply, "balance": d.balance.json(), "seq": d.seq.json(),
        "score": jj_core::chain::all_scores(d, &z.config), "names": d.names.keys().collect::<Vec<_>>(), "blocks": z.blocks.len() })
}

#[test]
fn byte_identical_without_the_key_and_old_blocks_valid_after_activation() {
    // a chain built without the key: probes, empty blocks, a fork, and one block carrying a junk `oylar` field (outside the hash)
    let mut z0 = chain(&rules(None, json!({})));
    let b = base(&mut z0);
    let main = grow(&mut z0, &b[1], 6);
    let side = grow_by(&mut z0, &main[1], 2, &acct(2).address);
    let mut junk = block(&z0, &main[5], vec![], None, &miner());
    junk[RECORDS_FIELD] = json!([{ "tur": "oy", "anything": 1 }]);
    assert_eq!(block_hash(&junk) == hash_of(&junk), false, "the v2 hash would differ");
    assert_eq!(block_hash_legacy(&junk), hash_of(&junk), "the old hash ignores the field");
    z0.add_block(&junk, i64::MAX).expect("without the key the field is ignored, as before");
    let all: Vec<Value> = { let mut v: Vec<(i64, String)> = z0.blocks.iter().map(|(h, x)| (x.height_field, h.clone())).collect(); v.sort(); v.into_iter().map(|(_, h)| z0.block(&h).unwrap().into_owned()).collect() };
    let _ = side;
    for x in &all { if x.get(RECORDS_FIELD).is_none() { assert_eq!(block_hash(x), block_hash_legacy(x), "blocks without records hash as before"); } }
    let replay = |r: Value, skip_junk: bool| {
        let mut z = chain(&r);
        let mut rejected = Vec::new();
        for x in &all {
            if skip_junk && x.get(RECORDS_FIELD).is_some() { continue; }
            if let Err(e) = put(&mut z, x) { rejected.push(e); }
        }
        (z, rejected)
    };
    let (z1, r1) = replay(rules(None, json!({})), false);
    assert!(r1.is_empty());
    assert_eq!(snapshot(&z1), snapshot(&z0), "no key: same tip, same state");
    let (z4, _) = replay(rules(None, json!({})), true);
    // key set above the tip: every block without the field behaves as without the key; a block carrying the (unhashed) field
    // is refused once the rules know finality v2 is coming (no block of the live chain carries it)
    let (z2, r2) = replay(rules(Some(1000), json!({})), false);
    assert_eq!(r2, vec!["oylar-height"]);
    assert_eq!(snapshot(&z2), snapshot(&z4), "key above the tip: same tip, same state");
    assert!(z1.finality_v2_tip().is_none() && z2.finality_v2_tip().is_none());
    // activation at a past height (the live-chain rehearsal): old blocks carry no records, so all stay valid; the junk block,
    // which a v2 node never builds, is the only one refused (its field is now hashed and refused before H)
    let (z3, r3) = replay(rules(Some(3), json!({})), true);
    assert!(r3.is_empty(), "every old block without records stays valid: {:?}", r3);
    assert_eq!(snapshot(&z3), snapshot(&z4), "activated in the past: same tip and state as without the key");
    let (_, r3j) = replay(rules(Some(3), json!({})), false);
    assert_eq!(r3j, vec!["hash"], "the junk block (height 9 >= H): from H on its records field is hashed, and its hash ignores it");
    assert!(z3.finality_v2_tip().is_some(), "v2 data from the start block on");
}

#[test]
fn rehearsal_on_old_blocks_then_new_blocks_with_votes_advance() {
    // the shape of the live-chain rehearsal: blocks made without the key, replayed with finalityV2Height in the past, then new
    // blocks with votes of members whose keys we hold
    let m = members();
    let r: Vec<&Account> = m.iter().collect();
    let mut old = chain(&rules(None, json!({})));
    let b = base(&mut old);
    grow(&mut old, &b[1], 4);
    let mut list: Vec<(i64, Value)> = old.blocks.iter().map(|(h, x)| (x.height_field, old.block(&h).unwrap().into_owned())).collect();
    list.sort_by_key(|x| x.0);
    let mut z = chain(&rules(Some(3), json!({})));
    for (_, x) in &list { put(&mut z, x).expect("old block valid after activation"); }
    let tip = z.tip.clone();
    let f = fin_of(&z, &tip);
    assert_eq!((f.branch.start.height, f.branch.highest_final().height), (2, 2));
    let (s, t) = (f.branch.start.clone(), cp(&z, &tip));
    let n1 = add(&mut z, &tip, Some(votes(&r[..3], &s, &t))).unwrap();
    let t1 = cp(&z, &n1);
    let n2 = add(&mut z, &n1, Some(votes(&r[..3], &t, &t1))).unwrap();
    let f = &fin_of(&z, &n2).branch;
    assert!(f.is_final(&t), "justification and finality advance on the appended blocks");
}

// ---------------------------------------------------------------- V1 handover

#[test]
fn v1_handover() {
    let v1: Vec<Account> = (120..123).map(acct).collect();
    let list: Vec<String> = v1.iter().map(|a| a.address.clone()).collect();
    let mut z = chain(&rules(Some(5), json!({ "finalityMembers": list })));
    let sigs = |h: &str| Value::Array(v1.iter().map(|a| json!({ "adres": a.address, "imza": a.sign_(format!("kilit|{}", h).as_bytes()) })).collect());
    let b = base(&mut z);
    let f3 = block(&z, &b[1], vec![], None, &acct(2).address);                 // a fork block on 2, kept for later
    let b3 = add(&mut z, &b[1], None).unwrap();
    assert!(z.finality(&b3, &sigs(&b3)), "before the tip reaches the start block (4), V1 works as before");
    assert_eq!(z.finalized_height, 3);
    let up = grow(&mut z, &b3, 4);                                            // 4..7: the tip has v2 data
    assert!(!z.finality(&up[0], &sigs(&up[0])), "a block below H, but the tip is in v2: ignored");
    assert!(!z.finality(&up[2], &sigs(&up[2])), "a block at or above H: ignored");
    assert_eq!(z.finalized_height, 3);
    // the V1 final block 3 stays respected after activation, also with the v2 override: below it no state is kept, so a fork
    // from 2 cannot even be added, and `is_finalized` refuses any chain without block 3
    z.allow_deep_reorg = true;
    assert_eq!(z.add_block(&f3, i64::MAX), Err("unknown-parent"));
    assert!(!z.is_finalized(&hash_of(&f3)) || !z.blocks.contains_key(&hash_of(&f3)));
    assert_eq!(z.tip, up[3]);
}

#[test]
fn v1_can_never_change_the_tip_after_h() {
    // tip 7 (v2 data from 4 on); a lighter fork f3 from 2. Before the fix, V1 votes for f3 (height 3 < H = 5) would have made
    // f3 the V1 final AND switched the tip to it (`finality` switches to a final block that is not an ancestor of the tip).
    let v1: Vec<Account> = (120..123).map(acct).collect();
    let list: Vec<String> = v1.iter().map(|a| a.address.clone()).collect();
    let sigs = |h: &str| Value::Array(v1.iter().map(|a| json!({ "adres": a.address, "imza": a.sign_(format!("kilit|{}", h).as_bytes()) })).collect());
    let mut z = chain(&rules(Some(5), json!({ "finalityMembers": list.clone() })));
    let b = base(&mut z);
    let up = grow(&mut z, &b[1], 5);                                           // 3..7
    let f3 = add_by(&mut z, &b[1], None, &acct(2).address).unwrap();
    let tip = z.tip.clone();
    assert_eq!(tip, up[4]);
    assert!(!z.finality(&f3, &sigs(&f3)));
    assert_eq!((z.tip.clone(), z.finalized_height, z.finality_tip.clone()), (tip.clone(), 0, None), "tip, V1 final: unchanged");
    for h in &up { assert!(!z.finality(h, &sigs(h))); }
    assert_eq!((z.tip.clone(), z.finalized_height), (tip, 0));
    // without the key the same votes do switch the tip (V1 unchanged)
    let mut old = chain(&rules(None, json!({ "finalityMembers": list })));
    let b = base(&mut old);
    let up = grow(&mut old, &b[1], 5);
    let f3 = add_by(&mut old, &b[1], None, &acct(2).address).unwrap();
    assert!(old.finality(&f3, &sigs(&f3)));
    assert_eq!(old.tip, f3);
    let _ = up;
}
