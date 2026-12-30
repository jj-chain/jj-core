// The prober's side of compact records (src/probes.rs): rounds reach the chain once each and in order, in both forms, over the height between them and
// with nodes that lose their queue, lose an answer or are behind. The chain, the queue and the rules are the real ones; only the
// network between prober and node is played here.
// Run: cargo test --release --test prober_outbox
use jj_core::chain::{find_work, Chain, Config};
use jj_core::probes::{self, Answer, Outbox, Outcome, View, WORKS};
use jj_core::wallet::{account_from_seed, Account};
use serde_json::{json, Value};
use std::collections::BTreeMap;

fn acct(n: u8) -> Account { account_from_seed([n; 32]) }
fn node(n: usize) -> String { format!("302a300506032b6570032100{:064x}", n * 7919 + 1) }
fn chain(h: i64, p: &Account) -> Chain {
    let c = Config::from_rules(&json!({ "network": "box", "blockTime": 1, "initialWork": 16, "scoreHeight": 1, "proberSetHeight": 1, "proberRecordHeight": h, "probers": [p.address] }), 1);
    c.check_params().unwrap();
    Chain::new_(c)
}
fn next_block(z: &Chain, limit: usize) -> Value { block_of(z, 9, limit) }
fn block_of(z: &Chain, miner: u8, limit: usize) -> Value { let (mut b, w) = z.candidate(&acct(miner).address, limit, 0); find_work(&mut b, w, 1, 0, u64::MAX).unwrap(); b }
struct Rng(u64);
impl Rng {
    fn chance(&mut self, percent: u64) -> bool { self.next() % 100 < percent }
    fn next(&mut self) -> u64 { self.0 ^= self.0 << 13; self.0 ^= self.0 >> 7; self.0 ^= self.0 << 17; self.0 }
}
/// the results in the chain, per node and kind in the order of the chain; read without src/probes.rs's parser
fn in_chain(z: &Chain) -> BTreeMap<(String, usize), Vec<bool>> {
    let (mut out, mut list): (BTreeMap<(String, usize), Vec<bool>>, Vec<String>) = Default::default();
    for h in z.path_(&z.tip).iter().rev() {
        for t in z.block(h).unwrap()["txler"].as_array().unwrap() {
            if t["tur"] == "deneme" { out.entry((t["dugum"].as_str().unwrap().into(), WORKS.iter().position(|w| t["is"] == *w).unwrap())).or_default().push(t["basari"] == true); continue; }
            let (numbers, new) = (t["sonuc"].as_str().unwrap(), t["yeni"].as_str().unwrap());
            let mut l: Vec<(String, u8)> = (0..numbers.len() / 2).map(|i| (list[i].clone(), u8::from_str_radix(&numbers[2 * i..2 * i + 2], 16).unwrap())).collect();
            for i in 0..new.len() / 90 { let x = &new[90 * i..90 * i + 90]; list.push(x[..88].into()); l.push((x[..88].into(), u8::from_str_radix(&x[88..], 16).unwrap())); }
            for (n, b) in l { for (w, shift) in [6, 4, 2, 0].into_iter().enumerate() { match b >> shift & 3 { 0 => {} v => out.entry((n.clone(), w)).or_default().push(v == 2) } } }
        }
    }
    out
}

type Results = BTreeMap<(String, usize), Vec<bool>>;
fn add(l: &mut Results, round: &[Outcome]) { for o in round { l.entry((o.address.clone(), WORKS.iter().position(|w| *w == o.work).unwrap())).or_default().push(o.success); } }
fn count(l: &Results) -> usize { l.values().map(|x| x.len()).sum() }
/// single results all the time, records all the time, or the height in between
fn form(seed: u64) -> i64 { match seed % 3 { 0 => 10_000, 1 => 1, _ => 8 + (seed % 9) as i64 } }

#[test]
fn every_round_reaches_the_chain_once_and_in_order() {
    let (mut given_up, mut nothing, mut unseen, mut behind, mut lost) = (0, 0, 0, 0, 0);
    for seed in 1..=300u64 {
        let (p, mut r, h) = (acct(1), Rng(0xb0c5 + seed * 104_729), form(seed));
        let (mut a, mut b) = (chain(h, &p), chain(h, &p));              // a mines; b gets its blocks late
        let (mut late, mut out, mut wanted, mut over, mut fresh, mut high): (Vec<Value>, Outbox, Results, usize, Vec<Outcome>, i64) = Default::default();
        for step in 0..if h > 100 { 600 } else { 200 } {   // single results: seven in a block take long
            if step < 60 && r.chance(60) {
                let round: Vec<Outcome> = (0..1 + step / 12).flat_map(|n| (0..4).map(move |w| (n, w))).filter_map(|(n, w)| if r.chance(85) { Some(Outcome { address: node(n), work: WORKS[w], success: r.chance(70) }) } else { None }).collect();
                add(&mut wanted, &round);
                fresh = round.clone();
                assert!(out.push(round), "seed {}", seed);
            }
            // like the program: it looks after each round, and otherwise only while something waits. So the height can pass unseen
            let looks = !fresh.is_empty() || !out.is_empty();
            // the prober asks one of the two nodes; its txs reach the other one most of the time
            let from_b = step < 150 && r.chance(25);
            let (asked, other) = if from_b { (&mut b, &mut a) } else { (&mut a, &mut b) };
            if asked.height_at(&asked.tip) < other.height_at(&other.tip) { behind += 1; }
            let view = View::from_json(&asked.probe_view(&p.address).json()).unwrap();
            let notes = if !looks { vec![] } else { out.step(&p, &view, Some("box"), |tx| {
                if r.chance(5) { return Answer::Unknown; }                                             // it never arrived
                let answer = asked.admit_tx(tx, 5000, 25);
                if answer.is_none() && r.chance(90) { other.admit_tx(tx, 5000, 25); }
                if r.chance(5) { return Answer::Unknown; }                                             // it did, but the answer was lost
                match answer { None => Answer::Taken, Some(why) => Answer::Refused(why.into()) }
            }) };
            // the last round is a new one until a node that is not behind has been looked at
            let new = if looks && view.height >= high { high = view.height; std::mem::take(&mut fresh) } else { vec![] };
            for n in notes {
                // the height: of the older rounds what is in no block is given up, and only that; every round from here on has to arrive
                let have = in_chain(asked);
                for (k, l) in &have { assert!(wanted[k].starts_with(l), "seed {}", seed); }
                let missing = count(&wanted) - count(&have) - new.len();
                assert!(view.compact && n.contains(&format!(": {} results", missing)), "seed {}: {} missing; {}", seed, missing, n);
                if missing > 0 { given_up += 1; } else { nothing += 1; }
                if !new.is_empty() { unseen += 1; }
                (wanted, over) = (have, over + 1);
                add(&mut wanted, &new);
            }
            if r.chance(6) { a.pending.clear(); b.pending.clear(); lost += 1; }                        // both nodes started again
            if r.chance(50) {
                let block = next_block(&a, if r.chance(30) { 0 } else { 7 });                           // some miners leave txs out, and 7 cuts a round into pieces
                a.add_block(&block, i64::MAX).unwrap();
                late.push(block);
            }
            while !late.is_empty() && (late.len() > 2 || r.chance(50)) { b.add_block(&late.remove(0), i64::MAX).unwrap(); }
        }
        assert!(out.is_empty(), "seed {}: something still waits", seed);
        assert_eq!((in_chain(&a), over), (wanted, usize::from(h > 1 && h < 100)), "seed {}", seed);
    }
    println!("{given_up} times something given up, {nothing} times nothing, {unseen} times with a new round");
    assert!(given_up > 50 && nothing > 0 && unseen > 10 && behind > 100 && lost > 100, "{} {} {} {} {}", given_up, nothing, unseen, behind, lost);
}
/// Another miner's longer branch takes the last blocks back. Miners leave waiting txs out, so that some of what the prober sent is in one branch and not in the other.
/// Now and then the branch that lost wins after all, when the prober has already written on the other one. In one form nothing may be missing. Where the height
/// lies in between, results around it may be; and in no case may one be there twice.
#[test]
fn after_a_reorg_the_node_brings_the_results_back() {
    let (mut reorgs, mut taken_back, mut second, mut across, mut lost, mut after, mut swapped, mut given_up) = (0, 0, 0, 0, 0, 0, 0, 0);
    for seed in 1..=150u64 {
        let (p, mut r, h) = (acct(1), Rng(0x5e0f + seed * 104_729), form(seed));
        // the prober asks a. b mines a branch of its own now and then; c stays on the branch that lost, and may go on there
        let (mut a, mut b, mut c) = (chain(h, &p), chain(h, &p), chain(h, &p));
        let (mut blocks, mut b_has, mut c_has, mut held): (Vec<Value>, usize, usize, Option<u64>) = (vec![], 0, 0, None);
        // each round tests a node of its own, too: so a result that is there twice is seen
        let (mut out, mut wanted, mut own, mut later): (Outbox, Results, Vec<String>, usize) = Default::default();
        let (mut stuck, over) = (false, h > 1 && h < 100);
        for step in 0..1500 {
            // Everything is in the chain at 400. Only over the height one round can wait longer: it was signed with a number of the lost branch, where single results
            // had taken many numbers, and the later rounds take one each. After `probes::WAITING` later ones it is given up
            if step >= 400 && (out.is_empty() || !over) { break; }
            // the rounds go on: one that is signed can wait for those after it, which take the numbers that became free before its own
            if step < 60 && r.chance(60) || step == 200 || step > 200 && (step < 390 || over) && stuck {
                own.push(node(1000 + own.len()));
                let l = (0..1 + step.min(60) / 12).map(node).chain([own.last().unwrap().clone()]).collect::<Vec<_>>();
                let round: Vec<Outcome> = l.into_iter().flat_map(|n| WORKS.map(|w| (n.clone(), w))).map(|(address, work)| Outcome { address, work, success: r.chance(70) }).collect();
                add(&mut wanted, &round);
                if !out.push(round) { assert!(over, "seed {}", seed); given_up += 1; }
            }
            let view = View::from_json(&a.probe_view(&p.address).json()).unwrap();
            let mut sent = false;
            let notes = out.step(&p, &view, Some("box"), |tx| {
                sent = true;
                let answer = a.admit_tx(tx, 5000, 100);
                for other in [&mut b, &mut c] { if answer.is_none() && r.chance(50) { other.admit_tx(tx, 5000, 100); } }
                match answer { None => Answer::Taken, Some(why) => Answer::Refused(why.into()) }
            });
            stuck = !sent && view.waiting == 0 && !out.is_empty();
            // from the first round after this one on nothing may be missing any more
            if !notes.is_empty() { later = own.len(); }
            if r.chance(50) {
                let block = next_block(&a, [0, 3, 7, 60][(r.next() % 4) as usize]);
                a.add_block(&block, i64::MAX).unwrap();
                blocks.push(block);
            }
            // what the longer branch of `from` does to a
            let mut overtake = |a: &mut Chain, from: &mut Chain, miner: u8, limit: usize, blocks: &mut Vec<Value>| {
                let (seen, height) = (count(&in_chain(a)), a.height_at(&a.tip));
                let (old, new) = (a.path_(&a.tip), from.path_(&from.tip));
                let common = old.iter().find(|x| new.contains(x)).map_or(0, |x| a.height_at(x));
                let below = common + 1 < h && height + 1 >= h;
                while a.tip != from.tip {
                    let block = block_of(from, miner, limit);
                    for z in [&mut *a, &mut *from] { z.add_block(&block, i64::MAX).unwrap(); }
                    blocks.push(block);
                }
                if count(&in_chain(a)) < seen { taken_back += 1; }
                if below { (across, later) = (across + 1, own.len()); }
            };
            match held {
                None if step < 100 && b_has < blocks.len() && r.chance(20) => {
                    let limit = [0, 3, 7, 60][(r.next() % 4) as usize];
                    for x in blocks.drain(c_has..) { c.add_block(&x, i64::MAX).unwrap(); }
                    overtake(&mut a, &mut b, 8, limit, &mut blocks);
                    (b_has, held) = (blocks.len(), Some(1 + r.next() % 6));
                    reorgs += 1;
                }
                // c either goes on where it is, or gives in
                Some(0) => {
                    if r.chance(50) { overtake(&mut a, &mut c, 7, 60, &mut blocks); second += 1; }
                    held = None;
                    // now everybody has every block
                    let path: Vec<Value> = a.path_(&a.tip).iter().rev().map(|x| a.block(x).unwrap().into_owned()).filter(|x| x["yukseklik"].as_i64() > Some(0)).collect();
                    for z in [&mut b, &mut c] { for x in &path { let _ = z.add_block(x, i64::MAX); } assert_eq!(z.tip, a.tip, "seed {}", seed); }
                    (b_has, c_has) = (blocks.len(), blocks.len());
                }
                Some(n) => held = Some(n - 1),
                None => {}
            }
            // b and c are up to four blocks late
            if held.is_none() { while blocks.len() > b_has + 4 { for z in [&mut b, &mut c] { let _ = z.add_block(&blocks[b_has], i64::MAX); } b_has += 1; c_has = b_has; } }
        }
        assert!(out.is_empty(), "seed {}, height {}: {} rounds still wait", seed, h, out.rounds());
        let have = in_chain(&a);
        if h == 1 || h > 100 { assert_eq!(have, wanted, "seed {}", seed); continue; }
        lost += count(&wanted) - count(&have);
        // of each round what is there is there once. The order of the rounds is another one only where a number became free before one that is signed already
        let order: Vec<usize> = a.path_(&a.tip).iter().rev().flat_map(|x| a.block(x).unwrap()["txler"].as_array().unwrap().clone())
            .filter_map(|t| { let s = t.to_string(); own.iter().position(|n| s.contains(n)) }).collect();
        let sorted = order.windows(2).all(|w| w[0] <= w[1]);
        for (k, l) in &have {
            let (mut all, of) = (wanted[k].iter(), |l: &[bool], x: bool| l.iter().filter(|y| **y == x).count());
            assert!(if sorted { l.iter().all(|x| all.any(|y| x == y)) } else { [true, false].iter().all(|x| of(l, *x) <= of(&wanted[k], *x)) }, "seed {}: twice, or in another order", seed);
        }
        if !sorted { swapped += 1; }
        // every round after the start-over and after the last reorg over the height is there
        for n in &own[later..] { assert!((0..4).all(|w| have.contains_key(&(n.clone(), w))), "seed {}", seed); }
        after += own.len() - later;
    }
    println!("{reorgs} reorgs, {second} second switches, {taken_back} took results back, {across} went below the height; {lost} results lost there, none of {after} rounds after it; {swapped} times in another order; {given_up} rounds waited too long there");
    assert!(reorgs > 1000 && second > 300 && taken_back > 300 && across > 10 && swapped < 10, "{reorgs} {second} {taken_back} {across} {swapped}");
}
/// a view made by hand: height, records or not, next number, waiting
fn seen(height: i64, compact: bool, mined: i64, waiting: i64) -> View { View { height, compact, mined, waiting, nodes_max: 5000, nodes: vec![] } }
fn rounds(n: usize) -> Vec<Vec<Outcome>> { (0..n).map(|i| WORKS.iter().map(|w| Outcome { address: node(i), work: w, success: true }).collect()).collect() }
#[test]
fn at_the_height_the_prober_starts_over_and_does_not_go_back() {
    let (p, mut out) = (acct(1), Outbox::default());
    let step = |out: &mut Outbox, v: View| { let mut l = Vec::new(); let notes = out.step(&p, &v, Some("box"), |t| { l.push((t["tur"].as_str().unwrap().to_string(), t["sira"].as_i64().unwrap())); Answer::Taken }); (l, notes) };
    for x in rounds(3) { out.push(x); }
    let singles = |l: std::ops::Range<i64>| l.map(|n| ("deneme".to_string(), n)).collect::<Vec<_>>();
    assert_eq!(step(&mut out, seen(18, false, 10, 0)), (singles(10..22), vec![]));
    // at the height five of the twelve are in the chain: the others are given up, with one line, and nothing of them is sent
    let (sent, notes) = step(&mut out, seen(20, true, 15, 0));
    assert!(sent.is_empty() && out.is_empty() && notes.len() == 1 && notes[0].ends_with("7 results of 2 rounds"), "{:?} {:?}", sent, notes);
    // the next round is a record with the next number
    let record = |n: i64| (vec![("denemeler".to_string(), n)], vec![]);
    out.push(rounds(1).remove(0));
    assert_eq!(step(&mut out, seen(21, true, 15, 0)), record(15));
    // another branch, below the height again: also when it is believed, nothing goes out until the height is back, whatever its numbers say
    let mut said = Vec::new();
    for i in 0..200 {
        if i == 100 { out.push(rounds(1).remove(0)); }
        let (sent, notes) = step(&mut out, seen(19, false, 14, 0));
        assert!(sent.is_empty());
        said.extend(notes);
    }
    // one line when the node is believed, and then one for each round
    assert!(said.len() == 3 && said[0].contains("names 19 as the next block, and 21 was seen before; it names 14 as the next number in the chain, and 15 was believed before: after 60 looks") && said[1..].iter().all(|n| n.contains("the node is 19, below the height")), "{:?}", said);
    assert_eq!(step(&mut out, seen(20, true, 15, 0)), record(15));
    assert_eq!(step(&mut out, seen(21, true, 16, 0)), record(16));
    assert_eq!(step(&mut out, seen(22, true, 17, 0)), (vec![], vec![]));
    assert!(out.is_empty());
    // the height passed while nothing waited: the first round after it is not given up
    let mut new = Outbox::default();
    for (view, n) in [(seen(18, false, 0, 0), 4), (seen(19, false, 4, 0), 0)] { if n > 0 { new.push(rounds(1).remove(0)); } assert_eq!(step(&mut new, view).0.len(), n); }
    new.push(rounds(1).remove(0));
    let (sent, notes) = step(&mut new, seen(24, true, 4, 0));
    assert!((sent, notes[0].ends_with("0 results of 0 rounds")) == (record(4).0, true), "{:?}", notes);
    // a run that begins with records has nothing to give up
    let mut new = Outbox::default();
    new.push(rounds(1).remove(0));
    assert_eq!(step(&mut new, seen(21, true, 15, 0)), record(15));
}
#[test]
fn one_wrong_height_stops_the_prober_for_a_while_only() {
    let (p, mut out) = (acct(1), Outbox::default());
    let look = |out: &mut Outbox, v: View| { let mut n = 0; let notes = out.step(&p, &v, Some("box"), |_| { n += 1; Answer::Taken }); (n, notes) };
    out.push(rounds(1).remove(0));
    // says that everything is in the chain, at a height that no chain has
    assert_eq!(look(&mut out, seen(1 << 50, true, 1 << 50, 0)), (1, vec![]));
    out.push(rounds(1).remove(0));
    let looks: Vec<_> = (0..61).map(|_| look(&mut out, seen(30, true, 5, 0))).collect();
    assert!(looks[..60].iter().all(|l| *l == (0, vec![])) && looks[60].0 == 1 && looks[60].1.len() == 1, "{:?}", looks);
    // a lower height alone is enough, and so is a lower number
    for lower in [seen(20, true, 5, 0), seen(30, true, 4, 0)] {
        let mut out = Outbox::default();
        assert_eq!(look(&mut out, seen(30, true, 5, 0)).0, 0);
        out.push(rounds(1).remove(0));
        assert_eq!(((0..60).map(|_| look(&mut out, View { nodes: vec![], ..lower }).0).sum::<usize>(), look(&mut out, View { nodes: vec![], ..lower }).0), (0, 1));
    }
    // numbers that no chain can have are no answer
    let with = |name: &str, n: i64| { let mut v = seen(30, true, 5, 0).json(); v[name] = json!(n); View::from_json(&v).is_some() };
    for name in ["height", "mined", "waiting", "nodesMax"] { assert_eq!([0, (1 << 53) - 1, 1 << 53, i64::MAX, -1].map(|n| with(name, n)), [true, true, false, false, false], "{name}"); }
}
/// A result is signed under one number only, whatever a node answers
#[test]
fn a_result_is_signed_under_one_number_only() {
    let p = acct(1);
    // under which numbers each result was signed. Every round has a node of its own
    let run = |compact: bool, falls: i64, answer: &dyn Fn(usize) -> Answer| {
        let (mut out, mut under, mut mined, mut n): (Outbox, BTreeMap<String, Vec<i64>>, i64, usize) = (Outbox::default(), BTreeMap::new(), 5000, 0);
        for look in 0..3000 {
            if look % 200 == 0 { out.push(rounds(look / 200 + 1).pop().unwrap()); }
            out.step(&p, &seen(100, compact, mined, 0), Some("box"), |t| {
                let whose = if compact { t["yeni"].as_str().unwrap()[..88].to_string() } else { format!("{} {}", t["dugum"], t["is"]) };
                let l = under.entry(whose).or_default();
                if l.last() != t["sira"].as_i64().as_ref() { l.push(t["sira"].as_i64().unwrap()); }
                n += 1;
                answer(n)
            });
            mined -= falls;
        }
        (under.len(), under.values().map(|l| l.len()).max().unwrap())
    };
    for falls in [0, 1] {
        for answer in [&(|_| Answer::Taken) as &dyn Fn(usize) -> Answer, &|n| if n % 2 == 0 { Answer::Unknown } else { Answer::Taken }, &|n| if n % 3 == 0 { Answer::Refused("sequence".into()) } else { Answer::Taken }] {
            let (records, singles) = (run(true, falls, answer), run(false, falls, answer));
            assert!(records.1 == 1 && singles.1 == 1, "{falls}: {records:?} {singles:?}");
            // and when the number falls, the rounds that have none yet go on
            assert!((falls == 0 || records.0 == 15 && singles.0 == 60), "{falls}: {records:?} {singles:?}");
        }
    }
}
/// One below a number that was seen is not believed at once, and neither is what it says the round is worth
#[test]
fn a_next_number_that_falls_is_believed_after_a_while_only() {
    let (p, mut out) = (acct(1), Outbox::default());
    let look = |out: &mut Outbox, mined: i64| { let mut l = Vec::new(); let notes = out.step(&p, &seen(30, true, mined, 0), Some("box"), |t| { l.push(t["sira"].as_i64().unwrap()); Answer::Taken }); (l, notes.len()) };
    out.push(rounds(1).remove(0));
    assert_eq!(look(&mut out, 7), (vec![7], 0));
    out.push(rounds(2).remove(1));
    for _ in 0..60 { assert_eq!(look(&mut out, 6), (vec![], 0)); }
    // the first round has its number, so the second one takes the one before it
    assert_eq!(look(&mut out, 6), (vec![6], 1));
    assert_eq!((look(&mut out, 7), look(&mut out, 8), out.is_empty()), ((vec![7], 0), (vec![], 0), true));
}
#[test]
fn a_round_with_many_new_nodes_takes_several_blocks_and_then_one() {
    let (p, mut z, mut out) = (acct(1), chain(1, &acct(1)), Outbox::default());
    let round = || (0..500).flat_map(|n| WORKS.iter().map(move |w| Outcome { address: node(n), work: w, success: n % 3 != 0 })).collect::<Vec<_>>();
    let mut blocks = Vec::new();
    for _ in 0..2 {
        out.push(round());
        for n in 1.. {
            let view = z.probe_view(&p.address);
            out.step(&p, &view, Some("box"), |tx| z.admit_tx(tx, 5000, 100).map_or(Answer::Taken, |w| panic!("{}", w)));
            if out.is_empty() { blocks.push(n - 1); break; }
            let b = next_block(&z, 200);
            z.add_block(&b, i64::MAX).unwrap();
        }
    }
    assert_eq!(blocks, vec![4, 1]);
    assert!(in_chain(&z).values().all(|l| l.len() == 2) && in_chain(&z).len() == 2000);
}
#[test]
fn a_round_that_can_never_enter_is_given_up_with_a_word() {
    let (p, mut z, mut out) = (acct(2), chain(1, &acct(1)), Outbox::default());          // not in the rules
    let one = |n: usize| vec![Outcome { address: node(n), work: "site", success: true }];
    out.push(one(0));
    let view = z.probe_view(&p.address);
    let notes = out.step(&p, &view, Some("box"), |tx| Answer::Refused(z.admit_tx(tx, 5000, 100).unwrap().into()));
    assert!(out.is_empty() && notes.len() == 1 && notes[0].contains("unauthorized"), "{:?}", notes);
    // a full list: the known nodes go on
    let full = View { height: 1, compact: true, mined: 0, waiting: 0, nodes_max: 1, nodes: vec![node(0)] };
    let (tx, later, dropped) = probes::write(&p, &full, &[one(0), one(1)].concat(), 0, None);
    assert_eq!((tx.unwrap()["sonuc"].as_str(), later.len(), dropped), (Some("20"), 0, one(1)));
    // two addresses of one node: it did the work at one of them
    let both = [Outcome { success: false, ..one(0)[0].clone() }, one(0)[0].clone()];
    for l in [both.to_vec(), vec![both[1].clone(), both[0].clone()]] { assert_eq!(probes::write(&p, &full, &l, 0, None).0.unwrap()["sonuc"], "20"); }
    // a chain that stands still: the newest rounds are kept
    for i in 0..probes::WAITING { assert!(out.push(one(i as usize))); }
    assert!(!out.push(one(0)));
}
/// A record was signed for a list that is shorter now. Under its number only what fits can go out again, and no result gets a second number
#[test]
fn what_has_no_room_any_more_is_given_up_with_a_line() {
    let (p, mut out) = (acct(1), Outbox::default());
    let list: Vec<String> = (0..4000).map(node).collect();
    out.push(list.iter().map(|a| Outcome { address: a.clone(), work: "mesaj", success: true }).collect());
    let look = |out: &mut Outbox, nodes: &[String], mined: i64| { let mut l = Vec::new(); let v = View { nodes: nodes.to_vec(), ..seen(20, true, mined, 0) }; let notes = out.step(&p, &v, Some("box"), |t| { l.push(t.clone()); Answer::Unknown }); (l, notes) };
    let (sent, notes) = look(&mut out, &list, 7);
    assert!(sent.len() == 1 && sent[0]["yeni"] == "" && notes.is_empty(), "{notes:?}");
    let (sent, notes) = look(&mut out, &[], 7);
    let written = sent[0]["yeni"].as_str().unwrap().len() / 90;
    assert!(sent.len() == 1 && sent[0]["sira"] == 7 && written > 100 && written < 4000, "{written}");
    assert!(notes.len() == 1 && notes[0].starts_with(&format!("{} results of a round", 4000 - written)), "{notes:?}");
    assert_eq!((look(&mut out, &[], 7).1, look(&mut out, &[], 8).0.len(), out.is_empty()), (vec![], 0, true));
}
/// Only addresses of the exact form come into a record
#[test]
fn what_is_no_identity_comes_into_no_record() {
    let p = acct(1);
    let of = |a: &str| Outcome { address: a.into(), work: "mesaj", success: true };
    let v = seen(20, true, 7, 0);
    for odd in ["x", "", &format!("{}02{}", node(1), node(1)), &node(1).to_uppercase()] {
        let (tx, later, full) = jj_core::probes::write(&p, &v, &[of(odd), of(&node(2))], 7, Some("box"));
        assert!(tx.unwrap()["yeni"] == format!("{}80", node(2)) && later.is_empty() && full.is_empty(), "{odd}");
        assert!(jj_core::probes::write(&p, &v, &[of(odd)], 7, Some("box")).0.is_none(), "{odd}");
        let mut out = Outbox::default();
        out.push(vec![of(odd)]);
        assert!(out.is_empty(), "{odd}");
    }
}
