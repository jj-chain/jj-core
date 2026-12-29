// Finality v2 wired into Chain (CONSENSUS-FIXES.md section 4, part 3): real blocks with proof of work on a small named network (tests/common/net.rs: every
// block adds the same work, so "heavier" means "longer"). The start of a network with and without first members: first_members.rs.
//
// The rules name the four members as the first ones (`firstMembers`), and the prober (rules "probers") writes a record with a good result for each of them into each of
// the first three blocks of every branch, so that they stay members from epoch 2 on: that gives score 0.6355 >= 0.6. E = 8, L = 16, K = 3, stateDepth = 7 (E > stateDepth, L >= E).
//
// Run: cargo test --release --test finality_v2_chain
use jj_core::chain::{block_hash, Chain};
use jj_core::finality::{self as fin, evidence_record, vote_record, Checkpoint, Evidence, Link, Lock, Vote, RECORDS_FIELD};
use jj_core::wallet::{account_from_seed, Account};
use serde_json::{json, Value};
#[path = "common/net.rs"]
mod net;
use net::work;
use net::root;

fn acct(n: u8) -> Account { account_from_seed([n; 32]) }
fn prober() -> Account { acct(9) }
fn members() -> Vec<Account> { (100..104).map(acct).collect() }
fn miner() -> String { acct(1).address }

/// rules: the prober, the four first members, E = 8, L = 16, stateDepth 7; `extra` is merged in
fn rules(extra: Value) -> Value {
    let first: Vec<String> = members().into_iter().map(|a| a.address).collect();
    let mut r = json!({ "probers": [prober().address], "firstMembers": first, "stateDepth": 7,
        "params": [{ "height": 0, "values": { "finalityEpochBlocks": 8, "finalityInactivityBlocks": 16 } }] });
    if let Some(o) = extra.as_object() { for (k, v) in o { r[k] = v.clone(); } }
    net::rules(r)
}
fn chain(r: &Value) -> Chain {
    let c = work::by(r);
    assert!(c.check_params().is_ok(), "{:?}", c.check_params());
    Chain::new_(c)
}
/// a block on `parent` with `txs` and, if given, the records field; proof of work found. The first three blocks have the prober's records about the members
fn block(z: &Chain, parent: &str, txs: Vec<Value>, records: Option<Vec<Value>>, who: &str) -> Value {
    let txs = if txs.is_empty() { net::first_records(z, parent, &prober(), &members()) } else { txs };
    net::block_with(z, parent, who, txs, records)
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
    let l = Link::new(&root(), s.clone(), t.clone());
    Vote { voter: a.address.clone(), sig: a.sign_(l.text().as_bytes()), link: l }
}
fn votes(who: &[&Account], s: &Checkpoint, t: &Checkpoint) -> Vec<Value> { who.iter().map(|a| vote_record(&vote(a, s, t))).collect() }
/// the first two blocks
fn base(z: &mut Chain) -> Vec<String> {
    let root = z.root.clone();
    grow(z, &root, 2)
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

/// the root: justified and final without votes, the source of the first vote
fn start(z: &Chain) -> Checkpoint { Checkpoint::new(0, &z.root) }

// ---------------------------------------------------------------- the start

#[test]
fn the_root_is_the_start_and_the_rules_name_the_first_members() {
    let mut z = chain(&rules(json!({})));
    let b = base(&mut z);
    let mut m: Vec<String> = members().iter().map(|a| a.address.clone()).collect();
    m.sort();
    for h in [&z.root, &b[0], &b[1]] {
        let f = fin_of(&z, h);
        assert_eq!(f.branch.start, start(&z));
        assert!(f.branch.is_final(&start(&z)) && f.branch.is_justified(&start(&z)));
        assert_eq!(f.sets.init.0.iter().cloned().collect::<Vec<_>>(), m);
    }
}

// ---------------------------------------------------------------- records in blocks

#[test]
fn records_accepted_and_refused() {
    let m = members();
    let r: Vec<&Account> = m.iter().collect();
    let mut z = chain(&rules(json!({})));
    let b = base(&mut z);
    let b3 = add(&mut z, &b[1], None).unwrap();
    let (s, t) = (start(&z), cp(&z, &b3));
    let outsider = acct(77);
    let good = vote_record(&vote(r[0], &s, &t));
    let mut bad_sig = good.clone();
    bad_sig["imza"] = json!(r[1].sign_(b"other text"));
    let mut extra_field = good.clone();
    extra_field["fazla"] = json!("x");
    let carrier_target = vote_record(&vote(r[0], &s, &Checkpoint::new(4, &"0".repeat(64))));
    let not_slashable = evidence_record(&Evidence { first: vote(r[1], &s, &t), second: vote(r[1], &s, &t) });
    let table: Vec<(&str, Vec<Value>, Result<(), &str>)> = vec![
        ("valid vote", vec![good.clone()], Ok(())),
        ("non-member", vec![vote_record(&vote(&outsider, &s, &t))], Err("oy-member")),
        ("bad signature", vec![bad_sig], Err("oy-signature")),
        ("extra field", vec![extra_field], Err("oylar-format")),
        ("unknown kind", vec![json!({ "tur": "x", "adres": r[0].address, "oy": "", "imza": "" })], Err("oylar-format")),
        ("target not an ancestor", vec![carrier_target], Err("oy-target")),
        ("same voter and target height twice", vec![good.clone(), good.clone()], Err("oy-repeat")),
        ("evidence that is not slashable", vec![not_slashable], Err("kanit-not-slashable")),
    ];
    for (name, recs, want) in table {
        let blk = block(&z, &b3, vec![], Some(recs), &miner());
        let got = z.add_block(&blk, i64::MAX);
        assert_eq!(got, want, "{}", name);
        if want.is_err() { assert!(!z.blocks.contains_key(&hash_of(&blk)), "{}: an invalid block is not stored", name); }
    }
    let empty = block(&z, &b3, vec![], Some(vec![]), &miner());
    assert_eq!(z.add_block(&empty, i64::MAX), Err("oylar-format"), "an empty records field");
}

#[test]
fn records_are_covered_by_the_block_hash() {
    let m = members();
    let r: Vec<&Account> = m.iter().collect();
    let mut z = chain(&rules(json!({})));
    let b = base(&mut z);
    let b3 = add(&mut z, &b[1], None).unwrap();
    let mut blk = block(&z, &b3, vec![], Some(votes(&r[..3], &start(&z), &cp(&z, &b3))), &miner());
    let without = { let mut b = blk.clone(); b.as_object_mut().unwrap().remove(RECORDS_FIELD); b };
    assert_ne!(block_hash(&blk), block_hash(&without), "the records enter the hash");
    // a relay that drops or swaps a record changes the hash: the block no longer matches its own `hash` field
    blk[RECORDS_FIELD].as_array_mut().unwrap().pop();
    assert_eq!(z.add_block(&blk, i64::MAX), Err("hash"));
}

// ---------------------------------------------------------------- justified and final through add_block

#[test]
fn justified_and_final_advance_through_add_block() {
    let m = members();
    let r: Vec<&Account> = m.iter().collect();
    let mut z = chain(&rules(json!({})));
    let b = base(&mut z);
    let b3 = add(&mut z, &b[1], None).unwrap();
    let (s, t3) = (start(&z), cp(&z, &b3));
    let b4 = add(&mut z, &b3, Some(votes(&r[..2], &s, &t3))).unwrap();
    assert!(!fin_of(&z, &b4).branch.is_justified(&t3), "2 of 4 is not more than 2/3");
    let b5 = add(&mut z, &b4, Some(votes(&r[2..3], &s, &t3))).unwrap();
    assert!(fin_of(&z, &b5).branch.is_justified(&t3), "the third vote, a block later");
    let t4 = cp(&z, &b4);
    let b6 = add(&mut z, &b5, Some(votes(&r[..3], &t3, &t4))).unwrap();
    let f = &fin_of(&z, &b6).branch;
    assert!(f.is_final(&t3) && f.is_justified(&t4) && f.highest_final() == t3);
    assert_eq!((f.lock(3), f.lock(4), f.lock(2)), (Lock::Final, Lock::Open, Lock::Final));
    assert_eq!(z.tip, b6);
    assert_eq!(fin_of(&z, &z.tip.clone()).branch.highest_final(), t3, "through the Chain API");
}

#[test]
fn a_recovery_final_is_visible_through_the_chain_api() {
    // E = 8: 12 is more than E above the start, so its finalization is RECOVERY; 13 then is normal
    let m = members();
    let r: Vec<&Account> = m.iter().collect();
    let mut z = chain(&rules(json!({})));
    let b = base(&mut z);
    let up = grow(&mut z, &b[1], 10);                                     // heights 3..12
    let (s, t12) = (start(&z), cp(&z, &up[9]));
    let b13 = add(&mut z, &up[9], Some(votes(&r[..3], &s, &t12))).unwrap();
    let t13 = cp(&z, &b13);
    let b14 = add(&mut z, &b13, Some(votes(&r[..3], &t12, &t13))).unwrap();
    let f = &fin_of(&z, &b14).branch;
    assert!(f.mark(12).unwrap().recovery && f.lock(12) == Lock::Recovery && f.lock(5) == Lock::Recovery);
    let t14 = cp(&z, &b14);
    let b15 = add(&mut z, &b14, Some(votes(&r[..3], &t13, &t14))).unwrap();
    let f = &fin_of(&z, &b15).branch;
    assert!(!f.mark(13).unwrap().recovery);
    assert_eq!((f.lock(12), f.lock(13), f.lock(14)), (Lock::Recovery, Lock::Final, Lock::Open));
    assert!(f.recovery_after(2) && !f.recovery_after(14));
}

// ---------------------------------------------------------------- reorgs and the depth rule

#[test]
fn a_reorg_across_a_finalization_restores_the_state() {
    // Main: 3 final, 4 justified (votes in b4 and b5). Fork F from b4 carries the same (3 -> 4) votes (so it is equal in
    // finality) and is heavier: the tip moves to F, whose own state has 3 final. Then main finalizes 4 ((4 -> 5) in b6): main
    // has the higher final and the higher justified block, the tip moves back, and the state is main's again.
    let m = members();
    let r: Vec<&Account> = m.iter().collect();
    let mut z = chain(&rules(json!({})));
    let b = base(&mut z);
    let b3 = add(&mut z, &b[1], None).unwrap();
    let (s, t3) = (start(&z), cp(&z, &b3));
    let b4 = add(&mut z, &b3, Some(votes(&r[..3], &s, &t3))).unwrap();
    let t4 = cp(&z, &b4);
    let b5 = add(&mut z, &b4, Some(votes(&r[..3], &t3, &t4))).unwrap();
    assert!(fin_of(&z, &b5).branch.is_final(&t3));
    let f5 = add_by(&mut z, &b4, Some(votes(&r[..3], &t3, &t4)), &acct(2).address).unwrap();
    let f = grow_by(&mut z, &f5, 2, &acct(2).address);                                    // heights 6, 7
    assert_eq!(z.tip, f[1], "equal in finality, heavier: the fork");
    let ft = &fin_of(&z, &f[1]).branch;
    assert!(ft.is_final(&t3) && ft.is_justified(&t4) && !ft.is_final(&t4));
    let t5 = cp(&z, &b5);
    let b6 = add(&mut z, &b5, Some(votes(&r[..3], &t4, &t5))).unwrap();                    // 4 final on main, lighter than F
    assert_eq!(z.tip, b6, "the higher final wins over work: back to main");
    let mt = &fin_of(&z, &b6).branch;
    assert!(mt.is_final(&t4) && mt.highest_final() == t4, "main's own state again");
}

#[test]
fn a_fork_without_the_final_block_is_never_the_tip() {
    // 3 is final on main; a heavier fork from block 2 does not contain it: never chosen, with or without
    // --allow-deep-reorg (the override lifts the depth rule only, not the fork choice's "contains the highest final")
    let m = members();
    let r: Vec<&Account> = m.iter().collect();
    for allow in [false, true] {
        let mut z = chain(&rules(json!({})));
        z.allow_deep_reorg = allow;
        let b = base(&mut z);
        let b3 = add(&mut z, &b[1], None).unwrap();
        let (s, t3) = (start(&z), cp(&z, &b3));
        let b4 = add(&mut z, &b3, Some(votes(&r[..3], &s, &t3))).unwrap();
        let t4 = cp(&z, &b4);
        let b5 = add(&mut z, &b4, Some(votes(&r[..3], &t3, &t4))).unwrap();
        let fork = grow_by(&mut z, &b[1], 6, &acct(2).address);
        assert_eq!(z.tip, b5, "allow = {}", allow);
        assert!(z.blocks.contains_key(&fork[5]), "its blocks are stored, only not followed");
    }
}

#[test]
fn the_depth_rule_without_a_final_block_refuses_a_fork_below_tip_minus_e() {
    // no votes at all, so the highest final is the root. The fork from block 5 is followed block by block (its states are
    // kept, each block within stateDepth of the tip), then becomes heavier when the tip is at 14: 5 < 14 - E = 6: refused.
    let build = |allow: bool| {
        let mut z = chain(&rules(json!({})));
        z.allow_deep_reorg = allow;
        let b = base(&mut z);
        let main = grow(&mut z, &b[1], 3);                                     // 3, 4, 5
        let (mut pm, mut pf) = (main[2].clone(), main[2].clone());
        for _ in 6..=14 {
            pm = add(&mut z, &pm, None).unwrap();
            pf = add_by(&mut z, &pf, None, &acct(2).address).unwrap();         // another miner: different blocks
        }
        if allow { assert_eq!(&z.tip, pm.as_str().min(&pf), "equal work, and no depth rule: the smaller hash"); }
        else { assert_eq!(z.tip, pm, "equal work, whatever the hashes are: at 14 the fork is too deep already"); }
        let deep = add_by(&mut z, &pf, None, &acct(2).address).unwrap();       // 15 on the fork: heavier
        (z, pm, deep)
    };
    let (z, pm, _) = build(false);
    assert_eq!(z.tip, pm, "fork point 5 is below tip 14 - E 8");
    let (z, _, deep) = build(true);
    assert_eq!(z.tip, deep, "override");
    // within E it is allowed: a fork from 10 while the tip is 14
    let mut z = chain(&rules(json!({})));
    let b = base(&mut z);
    let main = grow(&mut z, &b[1], 12);                                        // 3..14
    let mut pf = main[7].clone();                                              // block 10
    for _ in 11..=15 { pf = add_by(&mut z, &pf, None, &acct(2).address).unwrap(); }
    assert_eq!(z.tip, pf, "fork point 10 >= 14 - 8");
}

#[test]
fn the_depth_limit_also_holds_after_finality() {
    // 3 is final on main; a fork from 5 (it contains 3) is followed block by block and becomes heavier when the tip is at 14:
    // 5 < 14 - E = 6. Before review #47 any finality lifted the tip - E limit; now the limit is max(last final, tip - E).
    let m = members();
    let r: Vec<&Account> = m.iter().collect();
    let build = |allow: bool| {
        let mut z = chain(&rules(json!({})));
        z.allow_deep_reorg = allow;
        let b = base(&mut z);
        let b3 = add(&mut z, &b[1], None).unwrap();
        let (s, t3) = (start(&z), cp(&z, &b3));
        let b4 = add(&mut z, &b3, Some(votes(&r[..3], &s, &t3))).unwrap();
        let t4 = cp(&z, &b4);
        let b5 = add(&mut z, &b4, Some(votes(&r[..3], &t3, &t4))).unwrap();   // 3 final, 4 justified
        let (mut pm, mut pf) = (b5.clone(), b5.clone());
        for _ in 6..=14 {
            pm = add(&mut z, &pm, None).unwrap();
            pf = add_by(&mut z, &pf, None, &acct(2).address).unwrap();
        }
        let deep = add_by(&mut z, &pf, None, &acct(2).address).unwrap();
        (z, pm, deep)
    };
    let (z, pm, _) = build(false);
    assert_eq!(z.tip, pm, "fork point 5 is below tip 14 - E 8, although the fork contains the final block");
    let (z, _, deep) = build(true);
    assert_eq!(z.tip, deep, "override");
}

/// A partition longer than E: this node's side (main) grew to 14 without finality; the other side (fork from 5) finalized.
/// States are kept here (stateDepth 1000) so that the rule itself shows; a running node loads such a fork through a resync.
/// `fork_finals`: the fork's votes either finalize 6 and 7 normally, or only 12, which is more than E above the start (RECOVERY).
fn deep_partition(recovery: bool, allow: bool) -> (Chain, String) {
    let m = members();
    let r: Vec<&Account> = m.iter().collect();
    let mut z = chain(&rules(json!({})));
    z.config.state_depth = Some(1000);
    z.allow_deep_reorg = allow;
    let b = base(&mut z);
    let main = grow(&mut z, &b[1], 3);                                         // 3, 4, 5
    grow(&mut z, &main[2], 9);                                                 // 6..14, no votes
    let s = start(&z);
    let w = acct(2).address;
    let mut p = main[2].clone();
    if !recovery {
        let f6 = add_by(&mut z, &p, None, &w).unwrap();
        let t6 = cp(&z, &f6);
        let f7 = add_by(&mut z, &f6, Some(votes(&r[..3], &s, &t6)), &w).unwrap();
        let t7 = cp(&z, &f7);
        let f8 = add_by(&mut z, &f7, Some(votes(&r[..3], &t6, &t7)), &w).unwrap();   // 6 final
        let t8 = cp(&z, &f8);
        p = add_by(&mut z, &f8, Some(votes(&r[..3], &t7, &t8)), &w).unwrap();        // 7 final
    } else {
        let f = grow_by(&mut z, &p, 7, &w);                                    // 6..12
        let t12 = cp(&z, &f[6]);
        let f13 = add_by(&mut z, &f[6], Some(votes(&r[..3], &s, &t12)), &w).unwrap();
        let t13 = cp(&z, &f13);
        p = add_by(&mut z, &f13, Some(votes(&r[..3], &t12, &t13)), &w).unwrap();     // 12 final, RECOVERY
    }
    let last = grow_by(&mut z, &p, 2, &w).pop().unwrap();
    (z, last)
}

#[test]
fn the_lagging_side_of_a_long_partition_follows_the_finalized_side() {
    // the fork shares main only below 14 - 8 = 6, but contains main's final (the root), has a higher final (7) and no
    // RECOVERY above it: followed without the override
    let (z, last) = deep_partition(false, false);
    let f = &fin_of(&z, &last).branch;
    assert!(f.highest_final().height == 7 && !f.mark(6).unwrap().recovery && !f.mark(7).unwrap().recovery);
    assert_eq!(z.tip, last);
}

#[test]
fn a_deep_fork_whose_extra_finality_is_recovery_is_refused() {
    let (z, last) = deep_partition(true, false);
    let f = &fin_of(&z, &last).branch;
    assert!(f.highest_final().height == 12 && f.mark(12).unwrap().recovery);
    assert_ne!(z.tip, last, "only RECOVERY finality above our final: not followed");
    let (z, last) = deep_partition(true, true);
    assert_eq!(z.tip, last, "the operator override follows it");
}

#[test]
fn a_candidate_without_our_final_is_refused() {
    // main: 3 final. A fork from block 2 (it lacks block 3) is refused by the depth rule itself, whatever its work
    // or finality (with a final of its own it would also be a CONFLICTING FINALITY).
    let m = members();
    let r: Vec<&Account> = m.iter().collect();
    let mut z = chain(&rules(json!({})));
    let b = base(&mut z);
    let b3 = add(&mut z, &b[1], None).unwrap();
    let (s, t3) = (start(&z), cp(&z, &b3));
    let b4 = add(&mut z, &b3, Some(votes(&r[..3], &s, &t3))).unwrap();
    let t4 = cp(&z, &b4);
    let b5 = add(&mut z, &b4, Some(votes(&r[..3], &t3, &t4))).unwrap();
    let fork = grow_by(&mut z, &b[1], 6, &acct(2).address);
    let rl = fin::Rules::at(&z.config, 5);
    let (cur, cand) = (&fin_of(&z, &b5).branch, &fin_of(&z, &fork[5]).branch);
    assert!(!fin::reorg_allowed(&z, cur, &cp(&z, &fork[5]), cand, &rl, false));
    assert!(fin::reorg_allowed(&z, cur, &cp(&z, &fork[5]), cand, &rl, true), "only the override");
    assert_eq!(z.tip, b5);
}

// ---------------------------------------------------------------- pool and candidate

#[test]
fn pool_and_candidate_blocks() {
    let m = members();
    let r: Vec<&Account> = m.iter().collect();
    let mut z = chain(&rules(json!({})));
    let b = base(&mut z);
    let b3 = add(&mut z, &b[1], None).unwrap();
    let (s, t) = (start(&z), cp(&z, &b3));
    for a in &r[..3] { assert_eq!(z.add_vote(vote(a, &s, &t)), Ok(false)); }
    assert_eq!(z.add_vote(vote(r[0], &s, &t)), Err("exists"));
    assert_eq!(z.add_vote(vote(&acct(77), &s, &t)), Err("oy-member"));
    let ev = Evidence { first: vote(r[3], &s, &t), second: vote(r[3], &s, &Checkpoint::new(3, &"1".repeat(64))) };
    assert_eq!(z.add_evidence(ev.clone()), Ok(()), "evidence is branch-independent");
    let blk = z.decode_(&miner(), 50, 0);
    let recs = blk[RECORDS_FIELD].as_array().unwrap();
    assert_eq!(recs.len(), 4, "three votes and the evidence");
    let voters: Vec<&str> = recs[..3].iter().map(|x| x["adres"].as_str().unwrap()).collect();
    let mut sorted = voters.clone();
    sorted.sort();
    assert_eq!(voters, sorted, "deterministic order");
    assert_eq!(recs[3]["tur"], "kanit");
    z.add_block(&blk, i64::MAX).expect("the candidate is a valid block");
    let tip = z.tip.clone();
    assert!(fin_of(&z, &tip).branch.is_justified(&t) && fin_of(&z, &tip).branch.excluded().contains(&r[3].address));
    assert!(z.pending_votes.is_empty() && z.pending_evidence.is_empty(), "included records leave the pools");
    // byte budget: blockMaxBytes / 16; with the smallest allowed block (10 000 bytes) only one vote record fits (625 bytes). A quarter of the block must have room
    // for the longest record of the prober, 2 bytes per node and 2,000 more
    let mut zb = chain(&rules(json!({ "params": [{ "height": 0, "values": { "finalityEpochBlocks": 8, "finalityInactivityBlocks": 16, "blockMaxBytes": 10000, "proberNodesMax": 250 } }] })));
    let b = base(&mut zb);
    let b3 = add(&mut zb, &b[1], None).unwrap();
    let (s, t) = (start(&zb), cp(&zb, &b3));
    for a in &r[..3] { zb.add_vote(vote(a, &s, &t)).unwrap(); }
    let blk = zb.decode_(&miner(), 50, 0);
    assert_eq!(blk[RECORDS_FIELD].as_array().unwrap().len(), 1, "the budget keeps records from crowding out txs");
}

// ---------------------------------------------------------------- partition and merge on two chains

#[test]
fn partition_and_merge_conflicting_finals_are_detected() {
    // m1 and m2 vote on both sides of a partition (rule breakers: 2 of 4, more than 1/3); A finalizes a3, B finalizes c3.
    let m = members();
    let r: Vec<&Account> = m.iter().collect();
    let mut a = chain(&rules(json!({})));
    let common = base(&mut a);
    let mut bz = chain(&rules(json!({})));
    for h in &common { bz.add_block(&a.block(h).unwrap().into_owned(), i64::MAX).unwrap(); }
    let s = start(&a);
    let a3 = add(&mut a, &common[1], None).unwrap();
    let ta3 = cp(&a, &a3);
    let a4 = add(&mut a, &a3, Some(votes(&r[..3], &s, &ta3))).unwrap();
    let ta4 = cp(&a, &a4);
    let a5 = add(&mut a, &a4, Some(votes(&r[..3], &ta3, &ta4))).unwrap();
    let c3 = add_by(&mut bz, &common[1], None, &acct(2).address).unwrap();
    let tc3 = cp(&bz, &c3);
    let c4 = add_by(&mut bz, &c3, Some(votes(&r[1..4], &s, &tc3)), &acct(2).address).unwrap();
    let tc4 = cp(&bz, &c4);
    let c5 = add_by(&mut bz, &c4, Some(votes(&r[1..4], &tc3, &tc4)), &acct(2).address).unwrap();
    assert!(fin_of(&a, &a5).branch.is_final(&cp(&a, &a3)) && fin_of(&bz, &c5).branch.is_final(&cp(&bz, &c3)));
    assert!(matches!(a.vote_choice(), Some(Ok(_))), "before the merge each side sees one branch");
    // merge: A receives B's blocks
    for h in [&c3, &c4, &c5] { a.add_block(&bz.block(h).unwrap().into_owned(), i64::MAX).unwrap(); }
    match a.vote_choice() {
        Some(Err(c)) => assert!(fin::conflicting(&a, &c.ours.first_final, &c.theirs.first_final) && c.case == fin::ConflictCase::Neither, "CONFLICTING FINALITY detected"),
        other => panic!("conflicting finals not detected: {:?}", other.map(|r| r.map(|x| x.0))),
    }
    // the double votes are evidence, and the evidence enters A's next block
    let ev = Evidence { first: vote(r[1], &s, &cp(&a, &a3)), second: vote(r[1], &s, &cp(&a, &c3)) };
    assert_eq!(a.add_evidence(ev), Ok(()));
    let blk = a.decode_(&miner(), 50, 0);
    a.add_block(&blk, i64::MAX).unwrap();
    assert!(fin_of(&a, &hash_of(&blk)).branch.excluded().contains(&r[1].address));
    // with conflicting finals known the fork choice gives no tip: the chain keeps its tip (the node halts, part 4)
    assert_eq!(a.tip, a5);
}

// ---------------------------------------------------------------- review #47: the tip follows the finality fork choice

/// One round of an honest network: every member votes for `vote_choice` (honest_vote: one vote per target height, no
/// surround of its own votes) into the pool, then one block is built on the tip (`decode_`) and added.
fn honest_round(z: &mut Chain, m: &[Account], own: &mut [Vec<Link>]) {
    if let Some(Ok((tip, j))) = z.vote_choice() {
        let t = cp(z, &tip);
        for (a, log) in m.iter().zip(own.iter_mut()) {
            if let Some(l) = fin::honest_vote(&z.root, log, &t, &j) {
                log.push(l.clone());
                let v = Vote { voter: a.address.clone(), sig: a.sign_(l.text().as_bytes()), link: l };
                let _ = z.add_vote(v);
            }
        }
    }
    let blk = z.decode_(&miner(), 50, 0);
    z.add_block(&blk, i64::MAX).expect("own block");
}

/// "A heavier branch that does not see the justified block." b3 is justified on branch X (the votes are in b4). Branch Y
/// forks from b3 without those votes and is heavier (y4, y5). Honest members vote on X's tip (the only branch whose own
/// state has b3 justified); a vote can only enter descendants of its target.
/// - old tip rule (most work): the tip, and so every new block, is on Y; the votes for X never enter a block, and X does not
///   grow. Finality stalls at the root.
/// - v2 fork choice: the tip is X's (justification before work); the votes enter, finality advances every round.
#[test]
fn a_heavier_branch_that_does_not_see_the_justified_block() {
    let m = members();
    let run = |old_rule: bool| {
        let r: Vec<&Account> = m.iter().collect();
        let mut z = chain(&rules(json!({})));
        z.old_tip_rule = old_rule;
        let b = base(&mut z);
        let b3 = add(&mut z, &b[1], None).unwrap();
        let (s, t3) = (start(&z), cp(&z, &b3));
        let b4 = add(&mut z, &b3, Some(votes(&r[..3], &s, &t3))).unwrap();              // X: b3 justified here
        let y = grow_by(&mut z, &b3, 2, &acct(2).address);                                // Y: heavier, without the votes
        assert!(z.work_at(&y[1]) > z.work_at(&b4));
        let mut own: Vec<Vec<Link>> = m.iter().map(|_| vec![vote(r[0], &s, &t3).link]).collect();   // members 0..2 voted (0 -> 3)
        own[3].clear();
        for _ in 0..6 { honest_round(&mut z, &m, &mut own); }
        let tip = z.tip.clone();
        (fin_of(&z, &tip).branch.highest_final().height, z.is_ancestor(&b4, &tip), z.is_ancestor(&y[1], &tip))
    };
    let (old_final, old_on_x, old_on_y) = run(true);
    println!("old tip rule: highest final {}, tip on X {}, on Y {}", old_final, old_on_x, old_on_y);
    assert!(old_on_y && !old_on_x && old_final == 0, "RED: with the tip chosen by work, finality stalls at the root");
    let (new_final, new_on_x, _) = run(false);
    println!("v2 fork choice: highest final {}, tip on X {}", new_final, new_on_x);
    assert!(new_on_x && new_final >= 8, "GREEN: the tip follows the justified branch and finality keeps advancing");
}

// ---------------------------------------------------------------- part 4: halt and the operator checkpoint, who may vote

#[test]
fn conflicting_finals_halt_until_an_operator_checkpoint() {
    // the partition of `partition_and_merge_conflicting_finals_are_detected`: A finalized a3, B finalized c3, A gets B's blocks
    let m = members();
    let r: Vec<&Account> = m.iter().collect();
    let build = |checkpoint_on_c: bool| {
        let mut a = chain(&rules(json!({})));
        let common = base(&mut a);
        let s = start(&a);
        let a3 = add(&mut a, &common[1], None).unwrap();
        let ta3 = cp(&a, &a3);
        let a4 = add(&mut a, &a3, Some(votes(&r[..3], &s, &ta3))).unwrap();
        let ta4 = cp(&a, &a4);
        let a5 = add(&mut a, &a4, Some(votes(&r[..3], &ta3, &ta4))).unwrap();
        let w = acct(2).address;
        let c3b = block(&a, &common[1], vec![], None, &w);
        let c3 = hash_of(&c3b);
        if checkpoint_on_c { a.checkpoint = Some(c3.clone()); }
        a.add_block(&c3b, i64::MAX).unwrap();
        let tc3 = cp(&a, &c3);
        let c4 = add_by(&mut a, &c3, Some(votes(&r[1..4], &s, &tc3)), &w).unwrap();
        let tc4 = cp(&a, &c4);
        let c5 = add_by(&mut a, &c4, Some(votes(&r[1..4], &tc3, &tc4)), &w).unwrap();
        let c6 = add_by(&mut a, &c5, None, &w).unwrap();
        (a, a5, c6)
    };
    let (a, a5, _) = build(false);
    assert!(matches!(a.vote_choice(), Some(Err(_))), "CONFLICTING FINALITY: the node halts (no vote target, no tip change)");
    assert_eq!(a.tip, a5);
    // the operator restarts with --finality-checkpoint <a block of B>: only chains with it count, the conflict is gone
    let (a, _, c6) = build(true);
    assert!(matches!(a.vote_choice(), Some(Ok(_))));
    assert_eq!(a.tip, c6, "the chosen chain is followed");
}

/// Under the rule before v2 a second final block moved the tip, at the height of the first one or above it. Here the node keeps its tip, whatever the work, and halts; those
/// who voted on both sides have signed the evidence against themselves
#[test]
fn a_second_final_block_never_moves_the_tip() {
    let m = members();
    let r: Vec<&Account> = m.iter().collect();
    for above in [false, true] {
        let mut z = chain(&rules(json!({})));
        let b = base(&mut z);
        let s = start(&z);
        let a3 = add(&mut z, &b[1], None).unwrap();
        let t3 = cp(&z, &a3);
        let a4 = add(&mut z, &a3, Some(votes(&r[..3], &s, &t3))).unwrap();
        let t4 = cp(&z, &a4);
        let a5 = add(&mut z, &a4, Some(votes(&r[..3], &t3, &t4))).unwrap();         // block 3 is final here
        // the other branch: its first final is its block 3 as well, or its block 4
        let w = acct(2).address;
        let c = grow_by(&mut z, &b[1], if above { 2 } else { 1 }, &w);
        let t = cp(&z, c.last().unwrap());
        let next = add_by(&mut z, &t.hash, Some(votes(&r[1..4], &s, &t)), &w).unwrap();
        let tn = cp(&z, &next);
        let decided = add_by(&mut z, &next, Some(votes(&r[1..4], &t, &tn)), &w).unwrap();
        let end = grow_by(&mut z, &decided, 2, &w).pop().unwrap();
        assert_eq!((fin_of(&z, &a5).branch.highest_final(), fin_of(&z, &end).branch.highest_final()), (t3, t.clone()));
        assert!(t.height == if above { 4 } else { 3 } && z.work_at(&end) > z.work_at(&a5));
        assert_eq!(z.tip, a5);
        let Some(Err(conflict)) = z.vote_choice() else { panic!("no halt") };
        let mut both: Vec<String> = z.conflict_evidence(&conflict).iter().map(|e| e.voter().to_string()).collect();
        both.sort();
        let mut want = vec![m[1].address.clone(), m[2].address.clone()];
        want.sort();
        assert_eq!(both, want);
    }
}
#[test]
fn who_may_vote() {
    // members of the epoch set may; a scored candidate outside the set may (activity vote); an unknown key may not
    let mut z = chain(&rules(json!({})));
    let b = base(&mut z);
    let newcomer = acct(77);
    let mut tip = b[1].clone();
    for _ in 0..net::TO_COUNT {
        assert!(!z.v2_may_vote(&newcomer.address));
        let x = block(&z, &tip, vec![net::good(&z, &tip, &prober(), &[acct(77)])], None, &miner());
        z.add_block(&x, i64::MAX).unwrap();
        tip = hash_of(&x);
    }
    assert!(z.v2_may_vote(&members()[0].address));
    assert!(z.v2_may_vote(&newcomer.address), "a candidate: its vote is an activity record");
    assert!(!z.v2_may_vote(&acct(78).address));
}

/// The rules name no first members, so the first epoch set is empty. Every node then votes as a candidate, blocks go on and all agree, but nothing above the root is final
/// until enough candidates have joined, one per epoch here (delta). /status has to say so (`votelog::no_count_reason`).
#[test]
fn without_first_members_the_first_sets_are_empty_and_the_reason_is_named() {
    use jj_core::votelog::no_count_reason;
    let mut z = chain(&rules(json!({ "firstMembers": null })));
    let m = members();
    let root = z.root.clone();
    assert!(z.v2_start_warning().is_some(), "allowed, with a warning");
    let b1 = add(&mut z, &root, None).unwrap();
    let start = add(&mut z, &b1, None).unwrap();
    let reason = |z: &Chain, a: &Account| {
        let f = z.finality_v2_tip().unwrap();
        let r = fin::Rules::at(&z.config, z.height_at(&z.tip) + 1);
        let set = f.epoch_set_for(z, &cp(z, &z.tip), &r);
        (set.len(), no_count_reason(set.contains(&a.address), fin::candidates(z.state(), &z.config).contains(&a.address), set.len(), r.min_members))
    };
    let (n, why) = reason(&z, &m[0]);
    assert!(n == 0 && !z.v2_may_vote(&m[0].address) && why.as_deref().unwrap().contains("has 0 members") && why.unwrap().contains("neither"));
    add(&mut z, &start, None).unwrap();          // the third record: from here on they are candidates
    let mut own: Vec<Link> = vec![];
    let mut back = None;
    for _ in 4..60 {
        let (tip, j) = z.vote_choice().unwrap().unwrap();
        assert!(m.iter().all(|a| z.v2_may_vote(&a.address)), "candidates do vote");
        let l = fin::honest_vote(&root, &own, &cp(&z, &tip), &j).unwrap();
        own.push(l.clone());
        // the records a miner takes (a candidate's activity counts once per epoch)
        let r = fin::Rules::at(&z.config, z.height_at(&tip) + 1);
        let signed: Vec<Vote> = m.iter().map(|a| vote(a, &l.source, &l.target)).collect();
        let (taken, _) = fin_of(&z, &tip).select(&z, &signed, &[], &r, &fin::candidates(z.state(), &z.config), &|_| false);
        let recs: Vec<Value> = taken.iter().map(vote_record).collect();
        add(&mut z, &tip, if recs.is_empty() { None } else { Some(recs) }).unwrap();
        let f = z.finality_v2_tip().unwrap().branch.highest_final().height;
        let (n, why) = reason(&z, &m[0]);
        if n < 3 { assert!(f == 0 && why.unwrap().contains("finality cannot advance"), "finals stay at the root"); }
        else if f > 0 && back.is_none() { back = Some(z.height_at(&z.tip)); }
    }
    // sets of 1, 2 and 3 from the snapshots 9, 17 and 25: the first that counts is epoch 4's, from height 33 on
    assert!(back.map_or(false, |h| (33..41).contains(&h)), "finality starts with the first set of three: {:?}", back);
    assert_eq!(reason(&z, &m[0]).1, None);
}
