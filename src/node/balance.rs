//! `GET /balance/<address>`: the balance and the next sequence number of one address. Its size does not depend on the number of addresses,
//! unlike the lists in `/status` and `/confirmed`. `GET /pending/<address>`: what of this address waits here.
use super::*;

impl Node {
    /// The last final state, as /confirmed reports it: its height, and the state if it is still kept. With finality v2 that is the highest
    /// block marked kilit on the tip's chain; a RECOVERY final does not count.
    pub(super) fn confirmed_state(&self) -> (Option<i64>, Option<&Arc<State>>) {
        match self.z.finality_v2_tip() {
            Some(f) => { let k = f.branch.highest_kilit(); (k.as_ref().map(|k| k.height), k.and_then(|k| self.z.states.get(&k.hash))) }
            None => (Some(self.z.finalized_height), self.z.finality_tip.as_ref().and_then(|k| self.z.states.get(k))),
        }
    }
    /// An address without an entry has 0. `kesin` is null while there is no last final state to read (none yet, or no longer kept).
    /// `own_only` for every address: page_refused in node.rs says why.
    pub(super) fn balance_of(&self, address: &str) -> Reply {
        if !is_address(address) { return error("address"); }
        let has = |d: &State| d.balance.get(address).copied().unwrap_or(0);
        let (height, last) = self.confirmed_state();
        own_only(j(200, json!({ "yukseklik": self.height(), "bakiye": has(self.z.state()), "sira": self.seq(address), "kilitYuksekligi": height, "kesin": last.map(|d| has(d)) })))
    }
    /// All waiting transactions that this address has signed, in the order of the queue; `/pending` shows the first 500 of everybody's
    pub(super) fn waiting_of(&self, address: &str) -> Reply {
        if !is_address(address) { return error("address"); }
        j(200, json!(self.z.pending.iter().filter(|t| t["gon"].as_str() == Some(address)).collect::<Vec<_>>()))
    }
}

#[cfg(test)]
mod tests {
    use super::super::tests::{http, test_node};
    use super::*;
    use crate::finality::{Checkpoint, Link, Vote};

    fn get(d: &mut Node, path_: &str) -> (u16, Value) { let r = d.request("GET", path_, b""); (r.code_, serde_json::from_slice(&r.body).unwrap()) }
    fn of(d: &mut Node, address: &str) -> Value { let (code_, v) = get(d, &format!("/balance/{}", address)); assert_eq!(code_, 200, "{}", v); v }
    /// mines the next block on the tip, with what waits in the pools
    fn mine(d: &mut Node, who: &str) -> Checkpoint {
        let (mut b, work) = d.z.candidate(who, 200, local_time());
        find_work(&mut b, work, 1, 0, u64::MAX).unwrap();
        if let Some(s) = d.z.config.finality_v2_start.as_mut().filter(|s| s.1 == "0".repeat(64) && b["yukseklik"] == s.0) { s.1 = b["hash"].as_str().unwrap().into(); }
        d.z.add_block(&b, i64::MAX).unwrap();
        Checkpoint::new(d.height(), &d.z.tip)
    }
    /// /balance says for this address what the lists of /status and /confirmed say
    fn agrees(d: &mut Node, address: &str) -> Value {
        let (one, all, last) = (of(d, address), get(d, "/status").1, get(d, "/confirmed").1);
        assert_eq!((&one["yukseklik"], one["bakiye"].as_i64()), (&all["yukseklik"], Some(all["bakiye"][address].as_i64().unwrap_or(0))));
        assert_eq!((&one["kilitYuksekligi"], one["kesin"].as_i64()), (&last["yukseklik"], last["bakiye"].as_object().map(|b| b.get(address).map_or(0, |x| x.as_i64().unwrap()))));
        assert_eq!(one["sira"], get(d, &format!("/seq/{}", address)).1["sira"]);
        one
    }

    #[test]
    fn existing_missing_and_malformed_addresses() {
        let mut d = test_node(mpsc::channel().0);
        let (a, b) = (crate::wallet::account_from_seed([1; 32]), Identity::new_());
        assert_eq!(of(&mut d, &a.address), json!({ "yukseklik": 0, "bakiye": 0, "sira": 0, "kilitYuksekligi": 0, "kesin": null }), "an empty chain");
        mine(&mut d, &a.address);
        let mined = d.z.state().balance[&a.address];
        assert_eq!(of(&mut d, &a.address), json!({ "yukseklik": 1, "bakiye": mined, "sira": 0, "kilitYuksekligi": 0, "kesin": null }), "nothing is final yet");
        assert_eq!(of(&mut d, &b.address), json!({ "yukseklik": 1, "bakiye": 0, "sira": 0, "kilitYuksekligi": 0, "kesin": null }), "no entry");
        // a waiting payment counts for the next sequence number (as in /seq), not for the balance
        let tx = a.signed(vec![("tur", json!("para")), ("gon", json!(a.address)), ("al", json!(b.address)), ("miktar", json!(5)), ("ucret", json!(MIN_FEE)), ("sira", json!(0))]);
        assert_eq!(d.z.add_tx(&tx), None);
        let waiting = agrees(&mut d, &a.address);
        assert_eq!((&waiting["bakiye"], &waiting["sira"]), (&json!(mined), &json!(1)));
        mine(&mut d, &"0".repeat(88));
        assert_eq!((agrees(&mut d, &b.address)["bakiye"].as_i64(), agrees(&mut d, &a.address)["sira"].as_i64()), (Some(5), Some(1)));
        let jj = write_address(&a.address).unwrap();
        for bad in ["", "x", &a.address[1..], &a.address.to_uppercase(), &format!("{}0", a.address), &"0".repeat(88), &format!("{}/", a.address), &jj] {
            assert_eq!(get(&mut d, &format!("/balance/{}", bad)), (400, json!({ "hata": "address" })), "{:?}", bad);
        }
        assert_eq!(get(&mut d, &format!("/balance/{}?x=1", a.address)).0, 200);
    }
    /// The block after `parent` with these transactions, built by a node that has nothing else
    fn block(d: &Node, parent: &str, list: &[Value]) -> Value {
        let mut z = Chain::new_(d.z.config.clone());
        let mut path_ = Vec::new();
        let mut h = parent.to_string();
        while h != d.z.root { let b = d.z.block(&h).unwrap(); h = b["onceki"].as_str().unwrap().into(); path_.push(b); }
        for b in path_.iter().rev() { z.add_block(b, i64::MAX).unwrap(); }
        for t in list { assert_eq!(z.add_tx(t), None); }
        let (mut b, work) = z.candidate(&"0".repeat(88), 200, local_time());
        find_work(&mut b, work, 1, 0, u64::MAX).unwrap();
        b
    }
    /// The votes of the members bring the tip back to a block that was left for a heavier branch, and another transaction has come into the place of the waiting one: what is handed in
    /// next is held against the state after that one, not against the one of before
    #[test]
    fn a_tip_that_comes_back_does_not_bring_back_what_was_counted() {
        let mut d = test_node(mpsc::channel().0);
        let (a, b, m) = (crate::wallet::account_from_seed([1; 32]), Identity::new_(), Identity::new_());
        d.z.config.finality_members = vec![m.address.clone()];
        let pay = |amount: i64, seq: i64| a.signed(vec![("tur", json!("para")), ("gon", json!(a.address)), ("al", json!(b.address)), ("miktar", json!(amount)), ("ucret", json!(MIN_FEE)), ("sira", json!(seq))]);
        for _ in 0..2 { mine(&mut d, &a.address); }
        let (fork, has) = (d.z.tip.clone(), d.z.state().balance[&a.address]);
        let first = block(&d, &fork, &[]);
        d.z.add_block(&first, i64::MAX).unwrap();
        let (small, large) = (pay(1, 0), pay(has - 10 * MIN_FEE, 0));
        assert_eq!(d.z.add_tx(&small), None);
        let mut top = fork;
        for list in [vec![large.clone()], vec![]] {
            let x = block(&d, &top, &list);
            d.z.add_block(&x, i64::MAX).unwrap();
            top = x["hash"].as_str().unwrap().into();
        }
        assert_eq!((&d.z.tip, d.z.pending.len()), (&top, 0));
        let h = first["hash"].as_str().unwrap();
        assert!(d.z.finality(h, &json!([{ "adres": m.address, "imza": m.sign_(format!("kilit|{}", h).as_bytes()) }])));
        assert_eq!((d.z.tip.as_str(), &d.z.pending), (h, &vec![large]));
        assert_eq!(d.z.add_tx(&pay(20 * MIN_FEE, 1)), Some("balance"));
        assert_eq!(d.z.add_tx(&pay(MIN_FEE, 1)), None);
    }
    /// Another transaction takes the number of a waiting one, in a block on the tip and in a heavier branch: at once, without anything new being handed in, the waiting
    /// one is in no list and does not count for the next number
    #[test]
    fn a_waiting_transaction_whose_number_is_used_is_gone_with_the_block() {
        let mut d = test_node(mpsc::channel().0);
        let (a, b) = (crate::wallet::account_from_seed([1; 32]), Identity::new_());
        let pay = |amount: i64, seq: i64| a.signed(vec![("tur", json!("para")), ("gon", json!(a.address)), ("al", json!(b.address)), ("miktar", json!(amount)), ("ucret", json!(MIN_FEE)), ("sira", json!(seq))]);
        let shows = |d: &mut Node| {
            let (all, own, seq) = (get(d, "/pending").1, get(d, &format!("/pending/{}", a.address)).1, get(d, &format!("/seq/{}", a.address)).1["sira"].as_i64().unwrap());
            assert_eq!(all, own);
            assert_eq!(of(d, &a.address)["sira"], seq);
            (own.as_array().unwrap().clone(), seq)
        };
        for _ in 0..2 { mine(&mut d, &a.address); }
        let (first, second, third, other) = (pay(5, 0), pay(6, 1), pay(7, 2), pay(9, 0));
        for t in [&first, &second, &third] { assert_eq!(d.z.add_tx(t), None); }
        assert_eq!(shows(&mut d), (vec![first.clone(), second.clone(), third.clone()], 3));
        let fork = d.z.tip.clone();
        // the tip grows by a block with another transaction of the first number
        let grown = block(&d, &fork, &[other.clone()]);
        d.z.add_block(&grown, i64::MAX).unwrap();
        assert_eq!(shows(&mut d), (vec![second.clone(), third.clone()], 3));
        // a heavier branch without it: it comes back, before those that follow it
        let empty = block(&d, &fork, &[]);
        d.z.add_block(&empty, i64::MAX).unwrap();
        let next = block(&d, empty["hash"].as_str().unwrap(), &[]);
        d.z.add_block(&next, i64::MAX).unwrap();
        assert_eq!(d.z.tip, next["hash"]);
        assert_eq!(shows(&mut d), (vec![other.clone(), second.clone(), third.clone()], 3));
        // and one with the first and another second in its blocks: only the third still has a number of its own
        let mut top = fork;
        for list in [vec![first], vec![pay(8, 1)], vec![]] {
            let b = block(&d, &top, &list);
            d.z.add_block(&b, i64::MAX).unwrap();
            top = b["hash"].as_str().unwrap().into();
        }
        assert_eq!(d.z.tip, top);
        assert_eq!(shows(&mut d), (vec![third], 3));
    }
    #[test]
    fn what_waits_of_one_address_is_shown_whole() {
        let mut d = test_node(mpsc::channel().0);
        let (a, b, none) = (crate::wallet::account_from_seed([1; 32]), crate::wallet::account_from_seed([2; 32]), Identity::new_().address);
        for x in [&a, &b] { mine(&mut d, &x.address); }
        let pay = |x: &crate::wallet::Account, seq: i64| x.signed(vec![("tur", json!("para")), ("gon", json!(x.address)), ("al", json!(none)), ("miktar", json!(1)), ("ucret", json!(MIN_FEE)), ("sira", json!(seq))]);
        for i in 0..500 { assert_eq!(d.z.add_tx(&pay(&a, i)), None); }
        let own = [pay(&b, 0), pay(&b, 1)];
        for t in &own { assert_eq!(d.z.add_tx(t), None); }
        assert!(get(&mut d, "/pending").1.as_array().unwrap().iter().all(|t| t["gon"] == a.address.as_str()), "the list for everybody ends before them");
        assert_eq!(get(&mut d, &format!("/pending/{}", b.address)), (200, json!(own)));
        assert_eq!(get(&mut d, &format!("/pending/{}", a.address)).1.as_array().unwrap().len(), 500);
        assert_eq!(get(&mut d, &format!("/pending/{}", none)), (200, json!([])), "one who only receives");
        for bad in ["", "x", &a.address.to_uppercase()] { assert_eq!(get(&mut d, &format!("/pending/{}", bad)), (400, json!({ "hata": "address" })), "{:?}", bad); }
        for port in ["main", "public"] { assert_eq!(http(port, "GET", &format!("/pending/{}", none), &[("Host", "127.0.0.1:7801")], "").0, 200, "{}", port); }
    }
    #[test]
    fn the_answer_does_not_grow_with_the_number_of_addresses() {
        let mut d = test_node(mpsc::channel().0);
        let (a, tip) = (Identity::new_(), d.z.tip.clone());
        let mut state = (*d.z.states[&tip]).clone();
        for i in 0..10_000 { state.balance.insert(format!("{:088x}", i), 1); }
        state.balance.insert(a.address.clone(), i64::MAX);
        d.z.states.insert(tip, Arc::new(state));
        assert!(d.request("GET", "/status", b"").body.len() > 900_000);
        let v = of(&mut d, &a.address);
        assert!(v["bakiye"] == i64::MAX && v.to_string().len() < 200, "{}", v);
    }
    #[test]
    fn the_balance_at_the_last_final_block_without_finality_v2() {
        let mut d = test_node(mpsc::channel().0);
        let (a, m) = (Identity::new_(), Identity::new_());
        d.z.config.finality_members = vec![m.address.clone()];
        mine(&mut d, &a.address);
        let first = d.z.state().balance[&a.address];
        let h = d.z.tip.clone();
        mine(&mut d, &a.address);
        assert_eq!(agrees(&mut d, &a.address)["kesin"], Value::Null);
        assert!(d.z.finality(&h, &json!([{ "adres": m.address, "imza": m.sign_(format!("kilit|{}", h).as_bytes()) }])));
        let v = agrees(&mut d, &a.address);
        assert_eq!((v["kilitYuksekligi"].as_i64(), v["kesin"].as_i64(), v["bakiye"].as_i64().unwrap() > first), (Some(1), Some(first), true));
        assert_eq!(agrees(&mut d, &m.address)["kesin"], 0, "an address without an entry, once something is final");
    }
    /// With finality v2 "final" means the highest block marked kilit: a RECOVERY final does not count, as in /confirmed.
    #[test]
    fn with_finality_v2_a_recovery_final_does_not_count() {
        let mut d = test_node(mpsc::channel().0);
        let rules = json!({ "stateDepth": 7, "finalityV2Height": 3, "strictBlockHeight": 3, "finalityV2Start": { "height": 2, "hash": "0".repeat(64) },
            "params": [{ "height": 0, "values": { "finalityEpochBlocks": 8, "finalityInactivityBlocks": 16 } }] });
        d.z = Chain::new_(Config::from_rules(&rules, 1));
        let (a, members): (Identity, Vec<Identity>) = (Identity::new_(), (0..4).map(|_| Identity::new_()).collect());
        let root = d.z.root.clone();
        let on = root.clone();
        let mut state = (*d.z.states[&root]).clone();
        for m in &members { state.score.entry("mesaj").or_default().insert(m.address.clone(), 1.0); }
        d.z.states.insert(root, Arc::new(state));
        let vote = |d: &mut Node, s: &Checkpoint, t: &Checkpoint| for m in &members[..3] {
            let l = Link::new(&on, s.clone(), t.clone());
            d.z.add_vote(Vote { voter: m.address.clone(), sig: m.sign_(l.text().as_bytes()), link: l }).unwrap();
        };
        let mut at = vec![Checkpoint::new(0, &d.z.tip)];          // at[h]: the block at height h
        let mut had = vec![0];                                    // had[h]: a's balance there
        let mut step = |d: &mut Node, at: &mut Vec<Checkpoint>| {
            at.push(mine(d, &a.address));
            had.push(d.z.state().balance[&a.address]);
            // the direct reading of the newest mark against the one over all marks of the branch
            if let Some(f) = d.z.finality_v2_tip() { assert_eq!(d.v2_kilit_height(), f.branch.marks().iter().filter(|(_, m)| !m.recovery).map(|(h, _)| *h).max()); }
            let v = agrees(d, &a.address);
            (v["kilitYuksekligi"].as_i64(), v["kesin"].as_i64().map(|k| had.iter().position(|x| *x == k).unwrap()))
        };
        let mut seen = Vec::new();
        for _ in 1..=12 { seen.push(step(&mut d, &mut at)); }
        assert_eq!((seen[0], seen[1]), ((Some(0), None), (Some(2), Some(2))), "before v2, and at its start block");
        assert_eq!(seen[11], (Some(2), None), "block 2 is still the last final one, but its state is no longer kept: no balance rather than a wrong one");
        // 12 is more than an epoch above 2: RECOVERY. 13 after it is an ordinary final.
        vote(&mut d, &at[2], &at[12]); step(&mut d, &mut at);
        vote(&mut d, &at[12], &at[13]);
        assert_eq!(step(&mut d, &mut at), (Some(2), None));
        assert_eq!(get(&mut d, "/confirmed?h=12").1["finalityV2"], json!({ "final": 12, "kilit": 2, "lock": "recovery", "h": 12 }));
        vote(&mut d, &at[13], &at[14]);
        assert_eq!(step(&mut d, &mut at), (Some(13), Some(13)));
    }
    #[test]
    fn both_ports_answer_and_web_pages_cannot_read_it() {
        let a = Identity::new_().address;
        for port in ["main", "public"] {
            let (code_, head, reached) = http(port, "GET", &format!("/balance/{}", a), &[("Host", "127.0.0.1:7801"), ("Origin", "http://page.example")], "");
            assert_eq!((code_, reached, head.contains("access-control-allow-origin")), (200, 1, false), "{}", port);
            assert_eq!(http(port, "GET", "/balance/x", &[("Host", "127.0.0.1:7801")], "").0, 400, "{}", port);
        }
        assert_eq!(http("main", "GET", &format!("/balance/{}", a), &[("Host", "page.example:7801")], "").0, 403, "DNS rebinding");
        assert_eq!(http("public", "GET", &format!("/balance/{}", a), &[("Host", "node.example:7981")], "").0, 200);
    }
}
