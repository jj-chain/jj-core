// The scores that the probers' records give (CONSENSUS-FIXES section 2). Every prober has its own score column per (work kind, node); its record updates only its
// own column (0.9 of the old value, and 0.1 for a good result). The effective score is the lower median over the columns of the probers allowed at the height; a
// prober that has not reported a node counts with the start value. The prober list can change at a height (`proberSchedule`); a prober that joins starts from the
// effective score of the previous height. The record itself, its list of nodes and its refusals: prober_records.rs.
// Run: cargo test --release --test prober_rules
use jj_core::chain::{all_scores, compute_payouts, probers_at, reward, scores, Chain, START_SCORE as FIRST, THRESHOLD};
use jj_core::wallet::{account_from_seed, Account};
use serde_json::{json, Value};
use std::collections::BTreeMap;
#[path = "common/net.rs"]
mod net;
use net::{block_on, chain, record};

fn acct(n: u8) -> Account { account_from_seed([n; 32]) }
/// what one prober says about one node: the prober, the node, the kind of work, good or not
type Said<'a> = (&'a Account, &'a str, &'static str, bool);
/// one record of each prober that has something to say in the block after `parent`
fn records(z: &Chain, parent: &str, said: &[Said]) -> Vec<Value> {
    let mut who: Vec<&Account> = Vec::new();
    for (p, ..) in said { if !who.iter().any(|x| x.address == p.address) { who.push(p); } }
    who.into_iter().map(|p| record(z, parent, p, &said.iter().filter(|s| s.0.address == p.address).map(|s| (s.1, s.2, s.3)).collect::<Vec<_>>())).collect()
}
/// the next block, with those records
fn say(z: &mut Chain, miner: &Account, said: &[Said]) -> Result<(), &'static str> {
    let b = block_on(z, &z.tip, &miner.address, records(z, &z.tip, said));
    z.add_block(&b, i64::MAX)
}
/// effective score at the tip (the one reader)
fn score(z: &Chain, work: &str, node: &str) -> Option<f64> { scores(z.state(), &z.config, work).get(node).copied() }
/// raw column of one prober at the tip
fn column(z: &Chain, work: &str, node: &str, prober: &str) -> Option<f64> {
    z.state().prober_score.get(work).and_then(|m| m.get(node)).and_then(|c| c.get(prober)).copied()
}
fn close(a: f64, b: f64) -> bool { (a - b).abs() < 1e-12 }
/// the payout list of the next block (what the reward split gives each address)
fn next_payouts(z: &Chain, miner: &str) -> BTreeMap<String, i64> { compute_payouts(z.state(), &z.config, z.height_at(&z.tip) + 1, miner, 0) }

fn rules3(p: &[&Account]) -> Value { json!({ "probers": p.iter().map(|x| x.address.as_str()).collect::<Vec<_>>() }) }

#[test]
fn each_prober_updates_only_its_own_column() {
    let (p1, p2, p3, n, m) = (acct(1), acct(2), acct(3), acct(9), acct(8));
    let mut z = chain(rules3(&[&p1, &p2, &p3]));
    let node = n.address.as_str();
    say(&mut z, &m, &[(&p1, node, "mesaj", true), (&p2, node, "mesaj", true), (&p3, node, "mesaj", false)]).unwrap();
    say(&mut z, &m, &[(&p1, node, "mesaj", true)]).unwrap();
    assert_eq!(FIRST, 0.5);
    assert_eq!(column(&z, "mesaj", node, &p1.address), Some((FIRST * 0.9 + 0.1) * 0.9 + 0.1));
    assert_eq!(column(&z, "mesaj", node, &p2.address), Some(FIRST * 0.9 + 0.1));
    assert_eq!(column(&z, "mesaj", node, &p3.address), Some(FIRST * 0.9));
    assert_eq!(score(&z, "mesaj", node), Some(FIRST * 0.9 + 0.1), "median of (0.45, 0.55, 0.595) is 0.55");
}

#[test]
fn even_count_takes_the_lower_middle_and_silent_probers_count_at_the_start_value() {
    let (p1, p2, n, m) = (acct(1), acct(2), acct(9), acct(8));
    let mut z = chain(rules3(&[&p1, &p2]));
    say(&mut z, &m, &[(&p1, &n.address, "site", true)]).unwrap();
    // p1: 0.55, p2 has not reported: 0.5 -> lower middle 0.5
    assert_eq!(score(&z, "site", &n.address), Some(FIRST));
    assert_eq!(column(&z, "site", &n.address, &p2.address), None);
    let other = acct(10).address;
    assert_eq!(score(&z, "site", &other), None, "a node no allowed prober has reported has no score at all");
}

#[test]
fn result_does_not_depend_on_tx_order() {
    let (p1, p2, p3, n, m) = (acct(1), acct(2), acct(3), acct(9), acct(8));
    let rules = json!({ "probers": [p1.address, p2.address, p3.address] });
    let said: [Said; 3] = [(&p1, &n.address, "mesaj", true), (&p2, &n.address, "mesaj", false), (&p3, &n.address, "mesaj", true)];
    let mut a = chain(rules.clone());
    say(&mut a, &m, &said).unwrap();
    let mut b = chain(rules);
    say(&mut b, &m, &said.into_iter().rev().collect::<Vec<_>>()).unwrap();
    // all of the state but the part of finality, which names the tip: the two blocks have different hashes
    let state = |z: &Chain| { let mut s = z.state().clone(); s.finality = None; format!("{:?}", s) };
    assert_eq!(state(&a), state(&b));
}

// ---------------------------------------------------------------- 3 probers, 1 malicious: it cannot decide membership
#[test]
fn one_malicious_of_three_cannot_make_a_non_member_a_member() {
    let (p1, p2, bad, n, m) = (acct(1), acct(2), acct(3), acct(9), acct(8));
    let mut z = chain(rules3(&[&p1, &p2, &bad]));
    // the malicious prober reports success alone, block after block; the honest ones stay silent
    for _ in 0..40 {
        say(&mut z, &m, &[(&bad, &n.address, "mesaj", true)]).unwrap();
        assert!(score(&z, "mesaj", &n.address).unwrap() < THRESHOLD);
        assert!(!next_payouts(&z, &m.address).contains_key(&n.address), "not paid as a member");
    }
    assert!(column(&z, "mesaj", &n.address, &bad.address).unwrap() > 0.98, "its own column is near 1");
    assert_eq!(score(&z, "mesaj", &n.address), Some(FIRST), "median of (0.5, 0.5, ~1) is the start value");
}

#[test]
fn one_malicious_of_three_cannot_drop_an_honest_member() {
    let (p1, p2, bad, n, m) = (acct(1), acct(2), acct(3), acct(9), acct(8));
    let mut z = chain(rules3(&[&p1, &p2, &bad]));
    for _ in 0..10 {
        say(&mut z, &m, &[(&p1, &n.address, "mesaj", true), (&p2, &n.address, "mesaj", true), (&bad, &n.address, "mesaj", false)]).unwrap();
    }
    let honest = 1.0 - 0.5 * 0.9f64.powi(10);
    assert!(close(score(&z, "mesaj", &n.address).unwrap(), honest));
    // whatever it reports, alone, for many blocks: failure ...
    for _ in 0..40 {
        say(&mut z, &m, &[(&bad, &n.address, "mesaj", false)]).unwrap();
        assert!(score(&z, "mesaj", &n.address).unwrap() >= THRESHOLD);
        assert!(next_payouts(&z, &m.address).contains_key(&n.address));
    }
    assert!(column(&z, "mesaj", &n.address, &bad.address).unwrap() < 0.01);
    // ... or success: the median stays the honest value
    say(&mut z, &m, &[(&bad, &n.address, "mesaj", true)]).unwrap();
    assert!(close(score(&z, "mesaj", &n.address).unwrap(), honest));
}

// ---------------------------------------------------------------- 3 probers, 2 malicious: they can (the boundary is a majority)
#[test]
fn two_malicious_of_three_decide_membership() {
    let (p1, b1, b2, n, h, m) = (acct(1), acct(2), acct(3), acct(9), acct(10), acct(8));
    let mut z = chain(rules3(&[&p1, &b1, &b2]));
    // lift: n is never reported by the honest prober; two malicious reports per block make it a member
    for _ in 0..5 { say(&mut z, &m, &[(&b1, &n.address, "mesaj", true), (&b2, &n.address, "mesaj", true)]).unwrap(); }
    assert!(close(score(&z, "mesaj", &n.address).unwrap(), 1.0 - 0.5 * 0.9f64.powi(5)));
    assert!(score(&z, "mesaj", &n.address).unwrap() >= THRESHOLD);
    assert!(next_payouts(&z, &m.address).contains_key(&n.address));
    // drop: h is reported up by the honest prober, the two malicious ones report failure
    for _ in 0..5 { say(&mut z, &m, &[(&p1, &h.address, "mesaj", true), (&b1, &h.address, "mesaj", false), (&b2, &h.address, "mesaj", false)]).unwrap(); }
    assert!(column(&z, "mesaj", &h.address, &p1.address).unwrap() >= THRESHOLD);
    assert!(score(&z, "mesaj", &h.address).unwrap() < THRESHOLD);
    assert!(!next_payouts(&z, &m.address).contains_key(&h.address));
}

// ---------------------------------------------------------------- schedule changes
#[test]
fn schedule_change_moves_the_effective_score_on_leave_and_keeps_it_on_join() {
    let (a, b, c, d, n, m) = (acct(1), acct(2), acct(3), acct(4), acct(9), acct(8));
    let rules = json!({ "probers": [a.address, b.address, c.address],
                        "proberSchedule": [{ "height": 6, "probers": [a.address, b.address] }, { "height": 10, "probers": [a.address, b.address, d.address] }] });
    let mut z = chain(rules);
    for _ in 1..=4 { say(&mut z, &m, &[(&a, &n.address, "mesaj", true), (&b, &n.address, "mesaj", false), (&c, &n.address, "mesaj", true)]).unwrap(); }
    let (up, down) = (1.0 - 0.5 * 0.9f64.powi(4), 0.5 * 0.9f64.powi(4));
    say(&mut z, &m, &[]).unwrap();                                                                      // height 5
    assert!(close(score(&z, "mesaj", &n.address).unwrap(), up), "height 5: (down, up, up) -> up, a member");
    say(&mut z, &m, &[]).unwrap();                                                                      // height 6: c leaves
    assert!(close(score(&z, "mesaj", &n.address).unwrap(), down), "height 6: (down, up) -> lower middle, no longer a member");
    assert_eq!(column(&z, "mesaj", &n.address, &c.address), None, "the leaving prober's column is pruned");
    for _ in 7..=9 { say(&mut z, &m, &[]).unwrap(); }
    assert!(close(score(&z, "mesaj", &n.address).unwrap(), down));
    say(&mut z, &m, &[]).unwrap();                                                                      // height 10: d joins
    assert!(close(column(&z, "mesaj", &n.address, &d.address).unwrap(), down), "the joining prober starts from the effective score");
    assert!(close(score(&z, "mesaj", &n.address).unwrap(), down), "height 10: (down, down, up) -> unchanged by the join");
}

#[test]
fn pruning_removes_columns_of_probers_that_left_and_a_returning_prober_gets_a_fresh_column() {
    let (a, b, n, m) = (acct(1), acct(2), acct(9), acct(8));
    let rules = json!({ "probers": [a.address, b.address],
                        "proberSchedule": [{ "height": 3, "probers": [a.address] }, { "height": 4, "probers": [a.address, b.address] }] });
    let mut z = chain(rules);
    for _ in 1..=2 { say(&mut z, &m, &[(&a, &n.address, "mesaj", true), (&b, &n.address, "mesaj", true)]).unwrap(); }
    let two = (FIRST * 0.9 + 0.1) * 0.9 + 0.1;
    assert_eq!(score(&z, "mesaj", &n.address), Some(two));
    say(&mut z, &m, &[]).unwrap();                                                                      // height 3: b out
    assert_eq!(column(&z, "mesaj", &n.address, &b.address), None);
    assert_eq!(score(&z, "mesaj", &n.address), Some(two));
    say(&mut z, &m, &[]).unwrap();                                                                      // height 4: b back
    assert_eq!(column(&z, "mesaj", &n.address, &b.address), Some(two), "b's fresh column is the effective score");
    assert_eq!(score(&z, "mesaj", &n.address), Some(two));
    // a node left with no columns at all is pruned as a whole
    let lone = acct(11).address;
    say(&mut z, &m, &[(&b, &lone, "site", true)]).unwrap();                                            // height 5
    assert!(z.state().prober_score["site"].contains_key(&lone));
    let rules = json!({ "probers": [a.address, b.address], "proberSchedule": [{ "height": 2, "probers": [a.address] }] });
    let mut z = chain(rules);
    say(&mut z, &m, &[(&b, &lone, "site", true)]).unwrap();                                           // height 1
    say(&mut z, &m, &[]).unwrap();                                                                      // height 2: b out
    assert!(!z.state().prober_score["site"].contains_key(&lone));
    assert_eq!(score(&z, "site", &lone), None);
}

// ---------------------------------------------------------------- the reward split reads the effective score
#[test]
fn reward_split_uses_the_effective_score() {
    let (p1, p2, p3, n1, n2, m) = (acct(1), acct(2), acct(3), acct(9), acct(10), acct(8));
    let mut z = chain(rules3(&[&p1, &p2, &p3]));
    // p3 stays silent (counts 0.5). n1: p1 and p2 report success 12 times. n2: p1 12 times, p2 only 6 times.
    for i in 0..12 {
        let mut said: Vec<Said> = vec![(&p1, &n1.address, "mesaj", true), (&p2, &n1.address, "mesaj", true), (&p1, &n2.address, "mesaj", true)];
        if i < 6 { said.push((&p2, &n2.address, "mesaj", true)); }
        say(&mut z, &m, &said).unwrap();
    }
    let (e1, e2) = (score(&z, "mesaj", &n1.address).unwrap(), score(&z, "mesaj", &n2.address).unwrap());
    assert!(e1 >= THRESHOLD && e2 >= THRESHOLD && e1 != e2);
    assert_eq!(Some(e1), column(&z, "mesaj", &n1.address, &p1.address));
    assert_eq!(Some(e2), column(&z, "mesaj", &n2.address, &p2.address), "n2: the median is p2's column");
    assert!(column(&z, "mesaj", &n2.address, &p1.address).unwrap() > e2, "not the highest column");
    let height = z.height_at(&z.tip) + 1;
    let pool = (reward(height) * 2000.0 / 10000.0).floor();
    let sum = e1 + e2;
    let pay = next_payouts(&z, &m.address);
    assert_eq!(pay[&n1.address], (pool * e1 / sum).floor() as i64);
    assert_eq!(pay[&n2.address], (pool * e2 / sum).floor() as i64);
}

// ---------------------------------------------------------------- reorg across blocks that change columns
#[test]
fn reorg_gives_the_same_state_as_a_chain_that_only_saw_the_winning_fork() {
    let (p1, p2, p3, n, m) = (acct(1), acct(2), acct(3), acct(9), acct(8));
    let rules = json!({ "probers": [p1.address, p2.address, p3.address],
                        "proberSchedule": [{ "height": 3, "probers": [p1.address, p2.address] }] });
    let mut z = chain(rules.clone());
    let a1 = block_on(&z, &z.root, &m.address, records(&z, &z.root, &[(&p1, &n.address, "mesaj", true), (&p3, &n.address, "mesaj", true)]));
    z.add_block(&a1, i64::MAX).unwrap();
    // fork A: one block; fork B: two blocks (crosses the schedule change at 3, prunes p3) -> B wins
    let next = |z: &Chain, parent: &Value, said: &[Said]| { let h = parent["hash"].as_str().unwrap(); block_on(z, h, &m.address, records(z, h, said)) };
    let a2 = next(&z, &a1, &[(&p2, &n.address, "mesaj", false)]);
    z.add_block(&a2, i64::MAX).unwrap();
    let b2 = next(&z, &a1, &[(&p2, &n.address, "mesaj", true), (&p1, &n.address, "site", true)]);
    z.add_block(&b2, i64::MAX).unwrap();
    let b3 = next(&z, &b2, &[(&p1, &n.address, "mesaj", false)]);
    z.add_block(&b3, i64::MAX).unwrap();
    assert_eq!(z.tip, b3["hash"].as_str().unwrap());
    // back to A: two more blocks on a2
    let a3 = next(&z, &a2, &[(&p1, &n.address, "mesaj", true)]);
    z.add_block(&a3, i64::MAX).unwrap();
    let a4 = next(&z, &a3, &[(&p2, &n.address, "mesaj", true)]);
    z.add_block(&a4, i64::MAX).unwrap();
    assert_eq!(z.tip, a4["hash"].as_str().unwrap());
    let mut only_a = chain(rules.clone());
    for b in [&a1, &a2, &a3, &a4] { only_a.add_block(b, i64::MAX).unwrap(); }
    assert_eq!(format!("{:?}", z.state()), format!("{:?}", only_a.state()));
    let mut only_b = chain(rules);
    for b in [&a1, &b2, &b3] { only_b.add_block(b, i64::MAX).unwrap(); }
    assert_eq!(format!("{:?}", z.states[b3["hash"].as_str().unwrap()]), format!("{:?}", only_b.state()));
    assert!(only_b.state().prober_score["mesaj"][&n.address].get(&p3.address).is_none(), "p3 pruned on fork B");
    assert!(only_a.state().prober_score["mesaj"][&n.address].get(&p3.address).is_none(), "p3 pruned on fork A too");
}

#[test]
fn prober_schedule_changes_who_may_probe_at_a_height() {
    let (old, new_, n, m) = (acct(1), acct(2), acct(9), acct(8));
    let mut z = chain(json!({ "probers": [old.address], "proberSchedule": [{ "height": 3, "probers": [new_.address] }] }));
    assert_eq!(probers_at(&z.config, 2), &[old.address.clone()][..]);
    assert_eq!(probers_at(&z.config, 3), &[new_.address.clone()][..]);
    say(&mut z, &m, &[(&old, &n.address, "mesaj", true)]).unwrap();                       // height 1: old key
    assert_eq!(say(&mut z, &m, &[(&new_, &n.address, "mesaj", true)]), Err("tx-auth"), "height 2: the new key is not a prober yet");
    say(&mut z, &m, &[]).unwrap();                                                                  // height 2
    assert_eq!(say(&mut z, &m, &[(&old, &n.address, "mesaj", true)]), Err("tx-auth"), "height 3: the old key is no longer a prober");
    say(&mut z, &m, &[(&new_, &n.address, "mesaj", true)]).unwrap();                       // height 3: new key
}

#[test]
fn schedule_entries_are_sorted_and_the_last_one_at_or_below_wins() {
    let (a, b, c) = (acct(1), acct(2), acct(3));
    let z = chain(json!({ "probers": [a.address], "proberSchedule": [{ "height": 20, "probers": [c.address] }, { "height": 10, "probers": [b.address] }] }));
    assert_eq!(probers_at(&z.config, 9), &[a.address.clone()][..]);
    assert_eq!(probers_at(&z.config, 10), &[b.address.clone()][..]);
    assert_eq!(probers_at(&z.config, 19), &[b.address.clone()][..]);
    assert_eq!(probers_at(&z.config, 25), &[c.address.clone()][..]);
}

// ---------------------------------------------------------------- joins and leaves through proberSchedule
/// several nodes with different scores from prober `a` alone (heights 1-5), so some are members and some are not
fn seed_nodes(z: &mut Chain, a: &Account, m: &Account) -> Vec<String> {
    let nodes: Vec<String> = (30..36).map(|i| acct(i).address).collect();
    for h in 0..5 {
        say(z, m, &nodes.iter().enumerate().filter(|(i, _)| *i <= h + 1).map(|(i, node)| (a, node.as_str(), "mesaj", i % 3 != 0)).collect::<Vec<_>>()).unwrap();
    }
    nodes
}
fn members(z: &Chain, hash: &str) -> Vec<String> {
    scores(&z.states[hash], &z.config, "mesaj").into_iter().filter(|(_, p)| *p >= THRESHOLD).map(|(a, _)| a).collect()
}
/// the block at the tip changes nothing in the effective scores or the member set compared with its parent
fn assert_unchanged_at_tip(z: &Chain, what: &str) {
    let tip = z.tip.clone();
    let parent = z.blocks[&tip].prev.text();
    assert_eq!(all_scores(&z.states[&tip], &z.config), all_scores(&z.states[&parent], &z.config), "{what}: effective scores");
    assert_eq!(members(z, &tip), members(z, &parent), "{what}: member set");
}

#[test]
fn joins_keep_every_effective_score_one_to_two_to_three() {
    let (a, b, c, m) = (acct(1), acct(2), acct(3), acct(8));
    let rules = json!({ "probers": [a.address],
                        "proberSchedule": [{ "height": 6, "probers": [a.address, b.address] }, { "height": 9, "probers": [a.address, b.address, c.address] }] });
    let mut z = chain(rules);
    let nodes = seed_nodes(&mut z, &a, &m);
    let before = scores(z.state(), &z.config, "mesaj");
    assert!(before.values().any(|&p| p >= THRESHOLD) && before.values().any(|&p| p < THRESHOLD), "members and non-members");
    say(&mut z, &m, &[]).unwrap();                                                                      // height 6: 1 -> 2
    assert_unchanged_at_tip(&z, "1 -> 2");
    for n in &nodes { assert_eq!(column(&z, "mesaj", n, &b.address), before.get(n).copied(), "b starts from the effective score"); }
    // b's own reports move only b's column
    let (n0, n1) = (nodes[0].clone(), nodes[1].clone());
    let a_before = column(&z, "mesaj", &n1, &a.address);
    say(&mut z, &m, &[(&b, &n1, "mesaj", false), (&b, &n0, "mesaj", true)]).unwrap();               // height 7
    assert_eq!(column(&z, "mesaj", &n1, &a.address), a_before);
    assert_eq!(column(&z, "mesaj", &n1, &b.address), Some(before[&n1] * 0.9));
    say(&mut z, &m, &[(&a, &n1, "mesaj", true), (&b, &n1, "mesaj", false)]).unwrap();               // height 8: columns differ
    assert_ne!(column(&z, "mesaj", &n1, &a.address), column(&z, "mesaj", &n1, &b.address));
    say(&mut z, &m, &[]).unwrap();                                                                      // height 9: 2 -> 3
    assert_unchanged_at_tip(&z, "2 -> 3");
    let parent = z.blocks[&z.tip].prev.text();
    for (n, p) in scores(&z.states[&parent], &z.config, "mesaj") { assert_eq!(column(&z, "mesaj", &n, &c.address), Some(p)); }
    say(&mut z, &m, &[(&c, &n1, "mesaj", true)]).unwrap();                                            // height 10
    assert_eq!(column(&z, "mesaj", &n1, &a.address), z.states[&z.blocks[&z.tip].prev.text()].prober_score["mesaj"][&n1].get(&a.address).copied());
}

#[test]
fn the_seeds_of_joiners_do_not_depend_on_their_order() {
    let (a, b, c, m) = (acct(1), acct(2), acct(3), acct(8));
    // b and c join in the same block; the rules list them in both orders
    let mk = |order: [&Account; 3]| json!({ "probers": [a.address], "proberSchedule": [{ "height": 6, "probers": order.map(|p| p.address.as_str()) }] });
    let (mut x, mut y) = (chain(mk([&a, &b, &c])), chain(mk([&a, &c, &b])));
    seed_nodes(&mut x, &a, &m);
    seed_nodes(&mut y, &a, &m);
    say(&mut x, &m, &[]).unwrap();
    say(&mut y, &m, &[]).unwrap();
    assert_unchanged_at_tip(&x, "1 -> 3");
    assert_eq!(format!("{:?}", x.state()), format!("{:?}", y.state()));
}

#[test]
fn leave_three_to_two_gives_the_lower_of_the_remaining_columns() {
    let (a, b, c, m) = (acct(1), acct(2), acct(3), acct(8));
    let (agree_up, agree_down, split) = (acct(40).address, acct(41).address, acct(42).address);
    let rules = json!({ "probers": [a.address, b.address, c.address],
                        "proberSchedule": [{ "height": 8, "probers": [a.address, b.address] }] });
    let mut z = chain(rules);
    for _ in 1..=7 {
        say(&mut z, &m, &[
            (&a, &agree_up, "mesaj", true), (&b, &agree_up, "mesaj", true), (&c, &agree_up, "mesaj", false),
            (&a, &agree_down, "mesaj", false), (&b, &agree_down, "mesaj", false), (&c, &agree_down, "mesaj", true),
            (&a, &split, "mesaj", true), (&b, &split, "mesaj", false), (&c, &split, "mesaj", true),
        ]).unwrap();
    }
    let (up, down) = (1.0 - 0.5 * 0.9f64.powi(7), 0.5 * 0.9f64.powi(7));
    assert!(close(score(&z, "mesaj", &agree_up).unwrap(), up));
    assert!(close(score(&z, "mesaj", &agree_down).unwrap(), down));
    assert!(close(score(&z, "mesaj", &split).unwrap(), up), "split (up, down, up) -> up");
    say(&mut z, &m, &[]).unwrap();                                                                      // height 8: c leaves
    // the rule: the lower of a's and b's columns
    assert!(close(score(&z, "mesaj", &agree_up).unwrap(), up), "a and b agree up: still a member");
    assert!(close(score(&z, "mesaj", &agree_down).unwrap(), down), "a and b agree down: still not a member");
    assert!(close(score(&z, "mesaj", &split).unwrap(), down), "a and b disagree: the lower one, membership is lost");
    let tip = z.tip.clone();
    let parent = z.blocks[&tip].prev.text();
    let (now, before) = (members(&z, &tip), members(&z, &parent));
    assert!(now.contains(&agree_up) && before.contains(&agree_up));
    assert!(!now.contains(&agree_down) && !before.contains(&agree_down));
}

/// The rounds in docs/PROBERS.md, "Interval", with three probers that report once per round, and the default interval they are given for
#[test]
fn a_node_needs_three_good_rounds_to_count_and_five_failed_ones_to_stop_counting() {
    let (node, miner) = (acct(9).address, acct(8));
    let three = |first: u8| (first..first + 3).map(acct).collect::<Vec<_>>();
    let rules = |p: &[Account]| chain(json!({ "probers": p.iter().map(|p| p.address.as_str()).collect::<Vec<_>>() }));
    let one_round = |z: &mut Chain, p: &[Account], good: bool| {
        say(z, &miner, &p.iter().map(|p| (p, node.as_str(), "mesaj", good)).collect::<Vec<_>>()).unwrap();
        score(z, "mesaj", &node).unwrap() >= THRESHOLD
    };
    let p = three(1);
    let mut z = rules(&p);
    assert_eq!((1..=3).map(|_| one_round(&mut z, &p, true)).collect::<Vec<_>>(), [false, false, true], "a new node");
    let p = three(4);
    let mut z = rules(&p);
    let mut round = |good: bool, n: usize| (0..n).map(|_| one_round(&mut z, &p, good)).last().unwrap();
    assert!(round(true, 100) && round(false, 4) && !round(false, 1), "a node with a full score");
    assert!(!round(false, 100) && !round(true, 8) && round(true, 1), "a node that was away for long");
    assert_eq!(jj_core::prober::DEFAULT_INTERVAL, 900.0);
    for doc in ["docs/PROBERS.md", "README.md"] { let t = std::fs::read_to_string(std::path::Path::new(env!("CARGO_MANIFEST_DIR")).join(doc)).unwrap(); assert!(t.contains("75 minutes") && t.contains("25 minutes") && t.contains("300"), "{doc}"); }
}
