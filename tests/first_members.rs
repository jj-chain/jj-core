// The start of finality: the root is the start checkpoint of every branch, and the rules name the first members (`firstMembers`), whose votes count for two epochs. So an
// ordinary fork among the first blocks is settled by the ordinary fork choice, and only votes decide after that. Without the key a network starts with nobody.
//
// E = 8, L = 16, K = 3, stateDepth 7. Run: cargo test --release --test first_members
#[path = "common/net.rs"]
mod net;
use jj_core::chain::{block_hash, find_work, payouts_sorted, rx_blob, tx_fee, work_enough, Chain};
use jj_core::finality::{self as fin, Checkpoint, ConflictCase, Link, Vote};
use jj_core::rules::{compare, Verdict};
use jj_core::wallet::{account_from_seed, Account};
use serde_json::{json, Map, Value};

const E: i64 = 8;
fn acct(n: u8) -> Account { account_from_seed([n; 32]) }
fn group(n: u8) -> Vec<Account> { (100..100 + n).map(acct).collect() }
fn addresses(m: &[Account]) -> Vec<String> { m.iter().map(|a| a.address.clone()).collect() }
/// `first`: the first members, if the rules name any
fn rules(first: Option<&[Account]>) -> Value {
    let mut r = json!({ "probers": [acct(9).address], "stateDepth": 7, "blockTime": 1, "initialWork": 16, "params": [{ "height": 0, "values": { "finalityEpochBlocks": E, "finalityInactivityBlocks": 2 * E } }] });
    if let Some(l) = first { r["firstMembers"] = addresses(l).into(); }
    r
}
fn chain(first: Option<&[Account]>) -> Chain { net::chain(rules(first)) }
/// the prober's record for the block after `parent`: these nodes are good
fn probed(z: &Chain, parent: &str, m: &[Account]) -> Vec<Value> { vec![net::good(z, parent, &acct(9), m)] }
fn block(z: &Chain, parent: &str, txs: Vec<Value>, who: u8) -> Value {
    let (h, who) = (z.height_at(parent) + 1, acct(who).address);
    let fees: i64 = txs.iter().map(tx_fee).sum();
    let pay: Map<String, Value> = payouts_sorted(&z.states[parent], &z.config, h, &who, fees).into_iter().map(|(k, v)| (k, json!(v))).collect();
    let mut b = json!({ "yukseklik": h, "onceki": parent, "kazan": who, "zorluk": 1, "txler": txs, "odeme": pay, "nonce": 0, "zaman": z.next_time(parent, 0), "is": z.next_work(parent) as i64 });
    let work = b["is"].as_i64();
    find_work(&mut b, work, 1, 0, u64::MAX).unwrap();
    b
}
fn id(b: &Value) -> &str { b["hash"].as_str().unwrap() }
fn add(z: &mut Chain, b: &Value) -> Result<(), &'static str> { z.add_block(b, i64::MAX) }
/// `n` empty blocks on the tip
fn grow(z: &mut Chain, n: usize, who: u8) -> Vec<Value> { (0..n).map(|_| { let b = block(z, &z.tip, vec![], who); add(z, &b).unwrap(); b }).collect() }
/// `n` rounds: the voters vote for the chain's choice as `honest_vote` allows, then one block
fn rounds(z: &mut Chain, n: usize, voters: &[Account], log: &mut Vec<Vote>, who: u8) -> Vec<Value> {
    (0..n).map(|_| {
        if let Some(x) = z.vote_choice() {
            let (tip, j) = x.unwrap();
            let t = Checkpoint::new(z.height_at(&tip), &tip);
            for a in voters {
                let own: Vec<Link> = log.iter().filter(|v| v.voter == a.address).map(|v| v.link.clone()).collect();
                if let Some(link) = fin::honest_vote(&z.root, &own, &t, &j) {
                    let v = Vote { voter: a.address.clone(), sig: a.sign_(link.text().as_bytes()), link };
                    log.push(v.clone());
                    let _ = z.add_vote(v);
                }
            }
        }
        let b = z.decode_(&acct(who).address, 50, 0);
        add(z, &b).unwrap();
        b
    }).collect()
}
/// the same, and each of the first three of these blocks has a record that calls the nodes in `scored` good: then they are candidates
fn rounds_with_records(z: &mut Chain, scored: &[Account], n: usize, voters: &[Account], log: &mut Vec<Vote>, who: u8) {
    for i in 0..n {
        if i < net::TO_COUNT as usize && !scored.is_empty() { let t = net::good(z, &z.tip, &acct(9), scored); assert_eq!(z.add_tx(&t), None); }
        rounds(z, 1, voters, log, who);
    }
}
fn halt(z: &Chain) -> Option<ConflictCase> { match z.vote_choice() { Some(Err(c)) => Some(c.case), _ => None } }
fn branch(z: &Chain) -> &fin::BranchState { &z.finality_v2_tip().unwrap().branch }
/// the first final that came from votes
fn voted(z: &Chain) -> Option<(Checkpoint, fin::FinalMark)> { branch(z).first_final_above(0) }
/// the set that a vote for the block at `h` on the tip's chain is counted with
fn set(z: &Chain, h: i64) -> Vec<String> {
    use fin::BlockTree;
    let t = z.ancestor_at(&z.tip, h).unwrap().to_string();
    // the chain's own data at that height was pruned with the state; the sets of the last K + 2 epochs are still in the tip's
    z.finality_v2_tip().unwrap().epoch_set_for(z, &Checkpoint::new(h, &t), &fin::Rules::at(&z.config, h)).0.into_iter().collect()
}
fn sorted(mut l: Vec<String>) -> Vec<String> { l.sort(); l }
/// a chain with these first members and `n` blocks. The records in the first three make the members candidates, so they stay
fn begun(m: &[Account], n: usize) -> Chain {
    let mut z = chain(Some(m));
    for _ in 0..n { let b = block(&z, &z.tip, net::first_records(&z, &z.tip, &acct(9), m), 1); add(&mut z, &b).unwrap(); }
    z
}
fn blocks(z: &Chain) -> Vec<Value> { z.path_(&z.tip).iter().rev().map(|h| z.block(h).unwrap().into_owned()).collect() }
fn copy(z: &Chain) -> Chain { let mut c = Chain::new_(z.config.clone()); for b in blocks(z) { add(&mut c, &b).unwrap(); } c }

// ---------------------------------------------------------------- with first members

#[test]
fn block_1_is_final_as_soon_as_block_3_has_the_votes_for_block_2() {
    let m = group(4);
    let mut z = chain(Some(&m));
    let mut log = Vec::new();
    // nobody has a score: the rules name who counts
    assert!(fin::candidates(z.state(), &z.config).is_empty() && m.iter().all(|a| z.v2_may_vote(&a.address)) && !z.v2_may_vote(&acct(50).address));
    assert_eq!((z.v2_start_warning(), z.first_members_missing().map(|(l, n)| (l.len(), n))), (None, Some((4, 4))));
    rounds(&mut z, 2, &m[..3], &mut log, 1);
    assert_eq!((voted(&z), z.first_members_missing()), (None, Some((vec![&m[3].address], 4))));
    rounds(&mut z, 1, &m[..3], &mut log, 1);
    let (v, mark) = voted(&z).unwrap();
    assert_eq!((v.height, mark.recovery, z.first_members_missing()), (1, false, None));
    assert!(log.iter().filter(|v| v.link.source.height == 0).all(|v| v.link.source == Checkpoint::new(0, &z.root)), "the first votes come from the root");
}

/// More than two thirds are needed: with one of three missing nothing is final, and the node can say who it is
#[test]
fn a_first_member_that_does_not_vote_is_named() {
    let m = group(3);
    let mut z = chain(Some(&m));
    rounds(&mut z, 2 * E as usize - 1, &m[..2], &mut Vec::new(), 1);
    assert_eq!((voted(&z), z.first_members_missing()), (None, Some((vec![&m[2].address], 3))));
}

#[test]
fn an_ordinary_fork_among_the_first_blocks_is_settled_by_work_and_then_by_votes() {
    let m = group(4);
    // the branches have different blocks from f + 1 on
    for f in 0..=4 {
        let mut a = begun(&m, f);
        let mut b = copy(&a);
        let la = grow(&mut a, 5 - f, 1);
        let lb = grow(&mut b, 6 - f, 2);
        for x in &lb { add(&mut a, x).unwrap(); }
        assert!(halt(&a).is_none() && a.tip == id(lb.last().unwrap()), "fork {f}: the heavier branch, no halt");
        let x = block(&a, id(la.last().unwrap()), vec![], 1);
        add(&mut a, &x).unwrap();
        let y = block(&a, id(&x), vec![], 1);
        add(&mut a, &y).unwrap();
        assert!(halt(&a).is_none() && a.tip == id(&y), "fork {f}: and back by work");
        let mut log = Vec::new();
        rounds(&mut a, 4, &m, &mut log, 1);
        let (v, mark) = voted(&a).expect("a final from votes");
        assert!(v.height >= 5 && !mark.recovery, "fork {f}: the first voted final is normal");
        // from now on only chains with that block count, however heavy the other one is
        let tip = a.tip.clone();
        let mut p = id(lb.last().unwrap()).to_string();
        for _ in 0..12 { let x = block(&a, &p, vec![], 2); if add(&mut a, &x).is_err() { break; } p = id(&x).into(); }
        assert!(a.work_at(&p) > a.work_at(&tip) && a.tip == tip && halt(&a).is_none(), "fork {f}");
    }
}

/// Two branches of the same work: the smaller hash, from the first block on, so all nodes that know both are on the same one
#[test]
fn two_equal_branches_have_one_tip_whichever_came_first() {
    let m = group(4);
    let z = chain(Some(&m));
    let (x, y) = (block(&z, &z.root, vec![], 1), block(&z, &z.root, vec![], 2));
    let tips: Vec<String> = [[&x, &y], [&y, &x]].iter().map(|l| { let mut z = chain(Some(&m)); for b in l { add(&mut z, b).unwrap(); } z.tip.clone() }).collect();
    assert_eq!(tips, vec![id(&x).min(id(&y)).to_string(); 2]);
}

#[test]
fn branches_have_the_same_sets_in_epochs_0_and_1_and_their_own_ones_from_epoch_2_on() {
    // on branch B four more nodes get scores: they differ from A's, but epochs 0 and 1 use the first members on both
    let m = group(8);
    let mut a = begun(&m[..4], 3);
    let mut b = copy(&a);
    let want = sorted(addresses(&m[..4]));
    let (mut la, mut lb) = (Vec::new(), Vec::new());
    rounds(&mut a, 3 * E as usize - 3, &m, &mut la, 1);
    rounds_with_records(&mut b, &m[4..], 3 * E as usize - 3, &m, &mut lb, 2);
    for h in [1, E, 1 + E, 2 * E] { assert_eq!((set(&a, h), set(&b, h)), (want.clone(), want.clone()), "height {h}"); }
    assert!(set(&b, 1 + 2 * E).len() > 4 && set(&a, 1 + 2 * E).len() == 4, "epoch 2 uses each branch's own block at 1 + E");
    // the same four voted on both sides: two normal finals, and the evidence names them
    assert!(!voted(&a).unwrap().1.recovery && !voted(&b).unwrap().1.recovery);
    let who = fin::evidence_per_voter(la.iter().chain(&lb));
    assert!(m[..4].iter().all(|a| who.iter().any(|e| e.voter() == a.address)), "{}", who.len());
}

/// Being named counts for two epochs. Whoever has no score at the first snapshot leaves like any other member, one per epoch, and those who have one join
#[test]
fn the_first_members_stay_only_with_a_score() {
    let m = group(8);
    // scored: the first four, the last four, nobody
    for (who, sizes) in [(&m[..4], [4, 4, 4, 4, 4]), (&m[4..], [4, 4, 4, 4, 4]), (&m[..0], [4, 4, 3, 2, 1])] {
        let mut z = chain(Some(&m[..4]));
        rounds_with_records(&mut z, who, 1 + 4 * E as usize, &m, &mut Vec::new(), 1);
        let got: Vec<Vec<String>> = (0..5).map(|e| set(&z, 1 + e * E)).collect();
        assert_eq!((got.iter().map(|s| s.len()).collect::<Vec<_>>(), &got[1]), (sizes.to_vec(), &sorted(addresses(&m[..4]))), "{}", who.len());
        let named = |e: usize| got[e].iter().filter(|a| m[..4].iter().any(|x| x.address == **a)).count();
        if who.first().map(|a| &a.address) == Some(&m[4].address) { assert_eq!((2..5).map(named).collect::<Vec<_>>(), [3, 2, 1], "one of the four goes and another one comes"); }
    }
}

/// The set of the first epochs travels with the states: nothing above is lost when the state of the root is gone, and a restart arrives at the same finality
#[test]
fn a_long_wait_for_the_first_vote_changes_nothing() {
    let m = group(4);
    let mut z = begun(&m, 2 * E as usize - 4);
    assert!(!z.states.contains_key(&z.root), "the state of the root itself is gone");
    assert_eq!((branch(&z).start.height, z.finality_v2_tip().unwrap().sets.init.len(), branch(&z).highest_final().height), (0, 4, 0));
    let mut log = Vec::new();
    rounds(&mut z, 3 * E as usize, &m, &mut log, 1);
    let (v, mark) = voted(&z).unwrap();
    assert!(v.height == 2 * E - 4 && mark.recovery, "more than an epoch above the root: {} {mark:?}", v.height);
    assert!(branch(&z).marks().range(v.height + 1..).all(|(_, m)| !m.recovery));
    let again = copy(&z);
    assert_eq!((again.tip.clone(), branch(&again).finals()), (z.tip.clone(), branch(&z).finals()));
}

#[test]
fn what_the_rules_can_name() {
    let m = group(4);
    let l = addresses(&m);
    let check = |v: Value, more: Value| { let mut r = rules(None); r["firstMembers"] = v; for (k, x) in more.as_object().unwrap() { r[k] = x.clone(); } net::unchecked(r).check_params() };
    assert_eq!((check(json!(l), json!({})), check(json!(l[..3]), json!({})), check(Value::Null, json!({}))), (Ok(()), Ok(()), Ok(())));
    for (v, part) in [(json!([]), "firstMembers has 0 members, finalityMinMembers is 3"), (json!(l[..2]), "firstMembers has 2 members, finalityMinMembers is 3"), (json!([l[0], l[1], l[2], l[1]]), " twice")] {
        let e = check(v, json!({})).unwrap_err();
        assert!(e.contains(part), "{e}");
    }
    for v in [json!("x"), json!({}), json!(4), json!([1, 2, 3]), json!([l[0], l[1], "x"]), json!([l[0], l[1], l[2].to_uppercase()]), json!([l[0], l[1], null])] {
        let e = check(v.clone(), json!({})).unwrap_err();
        assert!(e.contains("firstMembers"), "{v}: {e}");
    }
    // the least size holds as it is in force while they are the set: up to the end of epoch 1
    let least = |h: i64, n: i64| json!({ "params": [{ "height": 0, "values": { "finalityEpochBlocks": E, "finalityInactivityBlocks": 2 * E } }, { "height": h, "values": { "finalityMinMembers": n } }] });
    for (h, fine) in [(1, false), (2 * E, false), (2 * E + 1, true)] { assert_eq!(check(json!(l), least(h, 5)).is_ok(), fine, "{h}"); }
}

/// Two nodes with other first members are on two networks: at every height, not from one on
#[test]
fn other_first_members_are_other_rules_from_the_first_block_on() {
    let named = |first: Option<&[Account]>| { let mut r = rules(first); r["network"] = json!("n"); r };
    let m = group(5);
    let (a, b, none) = (named(Some(&m[..4])), named(Some(&m[1..])), named(None));
    for tip in [0, 1, 1_000_000] { for (x, y) in [(&a, &b), (&a, &none), (&none, &a)] { assert!(matches!(compare(x, y, tip), Verdict::Drop(_)), "{tip}"); } }
    assert_eq!(compare(&a, &a.clone(), 0), Verdict::Same);
}

// ---------------------------------------------------------------- without first members

#[test]
fn a_new_network_with_early_forks_does_not_halt() {
    let m = group(4);
    let mut z = chain(None);
    let root = z.root.clone();
    assert_eq!(branch(&z).start, Checkpoint::new(0, &root));
    // three miners find block 1 at once, two of them block 2
    let first: Vec<Value> = (1..4).map(|w| block(&z, &root, probed(&z, &root, &m), w)).collect();
    for b in &first { add(&mut z, b).unwrap(); }
    for (b, w) in first[1..].iter().zip([2, 3]) { let x = block(&z, id(b), vec![], w); add(&mut z, &x).unwrap(); }
    assert!(halt(&z).is_none() && z.height_at(&z.tip) == 2);
    let x = block(&z, &z.tip, vec![], 1);
    add(&mut z, &x).unwrap();
    assert_eq!(z.tip, id(&x), "work decides");
}

/// `n` blocks of a network without first members in which everyone votes: the set size of each epoch and the first voted final
fn young(m: &[Account], n: usize, who: u8) -> (Chain, Vec<usize>, Vec<Vote>) {
    let mut z = chain(None);
    let (mut log, mut sizes) = (Vec::new(), Vec::new());
    for _ in 0..n {
        for t in net::first_records(&z, &z.tip, &acct(9), m) { assert_eq!(z.add_tx(&t), None); }
        rounds(&mut z, 1, m, &mut log, who);
        let h = z.height_at(&z.tip);
        let r = fin::Rules::at(&z.config, h);
        if h > 1 && (h - 1) % E == 0 || h == 2 { sizes.push(z.finality_v2_tip().unwrap().epoch_set_for(&z, &Checkpoint::new(h, &z.tip), &r).len()); }
    }
    (z, sizes, log)
}
#[test]
fn without_first_members_the_set_grows_by_one_per_epoch_and_the_first_final_is_recovery() {
    // Sets grow by delta = 1 per epoch from the first snapshot, 1 + E.
    let m = group(12);
    let (z, sizes, _) = young(&m, 8 * E as usize, 1);
    let (v, mark) = voted(&z).unwrap();
    println!("set sizes by epoch {:?}; first voted final {} decided at {}, RECOVERY {}", sizes, v.height, mark.decided_at, mark.recovery);
    assert_eq!(sizes[..7], [0, 0, 1, 2, 3, 4, 5]);
    assert!(mark.recovery && v.height >= 1 + 4 * E && v.height <= 1 + 4 * E + 2, "in epoch 4");
    assert!(branch(&z).marks().range(v.height + 1..).all(|(_, m)| !m.recovery), "normal afterwards");
    // who comes first is decided by each snapshot block (1 + E, 1 + 2E, 1 + 3E), not by the address
    let path = z.path_(&z.tip);
    let mut set: Vec<String> = Vec::new();
    for k in 1..=3 {
        let snapshot = &path[(z.height_at(&z.tip) - (1 + k * E)) as usize];
        let waiting: Vec<String> = m.iter().map(|a| a.address.clone()).filter(|a| !set.contains(a)).collect();
        set.push(fin::change_order(snapshot, &waiting, &|_| 0)[0].clone());
    }
    set.sort();
    assert_eq!(z.finality_v2_tip().unwrap().sets.sets[&4].0.iter().cloned().collect::<Vec<_>>(), set);
}
#[test]
fn two_young_branches_that_both_reach_their_first_final_halt() {
    // forked at the root; three members vote on each side only: both first finals are RECOVERY
    let m = group(6);
    let ((a, _, la), (b, _, lb)) = (young(&m[..3], 6 * E as usize, 1), young(&m[3..], 6 * E as usize, 2));
    let mut z = chain(None);
    for (x, y) in blocks(&a).iter().zip(&blocks(&b)) { add(&mut z, x).unwrap(); add(&mut z, y).unwrap(); }
    assert_eq!(halt(&z), Some(ConflictCase::Both));
    assert!(fin::evidence_per_voter(la.iter().chain(&lb)).is_empty());
}

#[test]
fn the_operator_is_warned_about_a_start_without_first_members_until_a_block_is_final() {
    let w = chain(None).v2_start_warning().expect("it runs, with a warning");
    for part in ["firstMembers", "around block 33", "RECOVERY", "can stop the network"] { assert!(w.contains(part), "{part}: {w}"); }
    let (z, _, _) = young(&group(4), 8 * E as usize, 1);
    assert!(voted(&z).is_some() && z.v2_start_warning().is_none() && z.first_members_missing().is_none());
    assert!(chain(Some(&group(3))).v2_start_warning().is_none());
}

#[test]
fn two_spellings_of_one_nonce_are_not_both_accepted() {
    // `n` and `n.0` are the same nonce: equal RandomX blobs, so one proof of work, but two block hashes.
    for height in 1..=3 {
        let mut z = begun(&group(4), height - 1);
        let mut b = block(&z, &z.tip, vec![], 3);
        // here (no RandomX) the hash is the proof of work, so take a nonce for which both hashes are good enough
        let (int, float) = (0u32..).find_map(|n| {
            let mut spell = |v: Value| { b["nonce"] = v; let h = block_hash(&b); b["hash"] = json!(h); b.clone() };
            let (x, y) = (spell(json!(n)), spell(json!(n as f64)));
            (work_enough(id(&x), 16) && work_enough(id(&y), 16)).then_some((x, y))
        }).unwrap();
        assert_ne!(id(&int), id(&float));
        let n = int["nonce"].as_u64().unwrap() as u32;
        assert_eq!(float["nonce"].as_f64(), Some(n as f64));
        for v2 in [false, true] { assert_eq!(rx_blob(&int, v2, n), rx_blob(&float, v2, n)); }
        assert_eq!((add(&mut z, &float), add(&mut z, &int)), (Err("format"), Ok(())), "height {height}");
    }
}
