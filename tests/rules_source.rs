// Where a node's rules come from (src/rules.rs): a local file, --rules-hash, the options of a new chain; never unchecked from a
// peer. The node uses exactly these calls at start (load) and in its network check and discovery (compare, may_admit).
// Run: cargo test --release --test rules_source
use jj_core::rules::{canonical, compare, hash, load, may_admit, Given, Notes, Start, Verdict};
use serde_json::{json, Value};

fn named() -> Value { json!({ "blockTime": 1000, "p2pEncryption": "require", "network": "test-1", "feeHeight": 1 }) }
/// the rules of a network of jjnet 0.2 without a name
fn unnamed() -> Value { json!({ "blockTime": 60000 }) }
fn peers() -> Vec<String> { vec!["http://a:1".into(), "http://b:1".into()] }
/// load with every peer serving `served`; also how often a peer was asked
fn run(g: Given, served: Option<Value>) -> (Result<Start, String>, usize) {
    let mut asked = 0;
    let r = load(&g, |_| { asked += 1; served.clone() }, || ());
    (r, asked)
}

#[test]
fn hash_is_sha256_of_the_compact_json_in_file_order() {
    let k: Value = serde_json::from_str("{\n  \"blockTime\" : 1000,\n  \"network\": \"t\u{e9}st\" }").unwrap();
    assert_eq!(canonical(&k), "{\"blockTime\":1000,\"network\":\"t\u{e9}st\"}", "no spaces, file order, UTF-8 as it is");
    // the published SHA-256 of "{}" and of the canonical text above, computed outside this code base
    assert_eq!(hash(&json!({})), "44136fa355b3678a1146ad16f7e8649e94fb4fc21fe77e8310c060f61caaff8a");
    assert_ne!(hash(&serde_json::from_str("{\"a\":1,\"b\":2}").unwrap()), hash(&serde_json::from_str("{\"b\":2,\"a\":1}").unwrap()), "key order is part of the file");
    // what a peer serves and what is written to disk hash the same
    assert_eq!(hash(&serde_json::from_str(&canonical(&named())).unwrap()), hash(&named()));
}

#[test]
fn a_chain_without_its_rules_file_is_refused() {
    let p = peers();
    let g = || Given { has_chain: true, peers: &p, rounds: 2, ..Given::default() };
    // whatever a peer serves, or with no peer at all; nobody is asked
    for served in [Some(named()), Some(unnamed()), None] {
        let (r, asked) = run(g(), served);
        let e = r.unwrap_err();
        assert!(e.starts_with("RULES MISSING") && e.contains("has a chain") && e.contains("rules.json") && e.contains("--rules-hash") && asked == 0, "{e}");
    }
    // with the file, or with the hash, it starts as before
    let text = canonical(&named());
    assert_eq!(run(Given { file: Some(&text), ..g() }, None).0, Ok(Start::File(named())));
    assert_eq!(run(Given { hash: Some(&hash(&named())), ..g() }, Some(named())).0, Ok(Start::Verified(named())));
}

#[test]
fn joining_without_rules_or_hash_is_refused_and_names_both_options() {
    let p = peers();
    for network in [Some("test-1"), None] {
        for served in [Some(named()), Some(unnamed()), Some(json!({})), Some(json!([1])), None] {
            let (r, asked) = run(Given { network, peers: &p, rounds: 6, ..Given::default() }, served);
            let e = r.unwrap_err();
            assert!(e.starts_with("RULES MISSING") && e.contains("rules.json") && e.contains("--rules-hash"), "{e}");
            assert_eq!(asked, 0, "no peer is even asked");
        }
    }
    // a node with nothing at all is told how a network of its own starts
    let e = run(Given { rounds: 1, ..Given::default() }, None).0.unwrap_err();
    assert!(e.starts_with("RULES MISSING") && e.contains("--network <name> --block-time <seconds>"), "{e}");
}

#[test]
fn the_hash_takes_exactly_that_file() {
    let (p, h) = (peers(), hash(&named()));
    let g = |h| Given { hash: Some(h), network: Some("test-1"), peers: &p, rounds: 3, ..Given::default() };
    assert_eq!(run(g(&h), Some(named())).0, Ok(Start::Verified(named())));
    // a wrong hash, and altered rules under the right hash
    let zeros = "0".repeat(64);
    assert!(run(g(&zeros), Some(named())).0.unwrap_err().starts_with("RULES HASH MISMATCH"));
    let mut weaker = named(); weaker["p2pEncryption"] = json!("off");
    let (r, asked) = run(g(&h), Some(weaker.clone()));
    assert!(r.unwrap_err().contains(&hash(&weaker)), "the message says what the peer served");
    assert_eq!(asked, 6, "every peer, every round");
    // one lying peer does not stop the honest one
    let r = load(&g(&h), |e| Some(if e == "http://a:1" { weaker.clone() } else { named() }), || ());
    assert_eq!(r, Ok(Start::Verified(named())));
    assert!(run(g(&h), None).0.unwrap_err().starts_with("RULES NOT FOUND"));
    for bad in ["", "abc", &h.to_uppercase()] { assert!(run(g(bad), Some(named())).0.unwrap_err().starts_with("RULES HASH INVALID"), "{bad}"); }
    // the hash wins over --block-time
    assert_eq!(run(Given { hash: Some(&h), create: true, peers: &p, rounds: 1, ..Given::default() }, Some(named())).0, Ok(Start::Verified(named())));
}

#[test]
fn a_local_file_or_a_new_chain_asks_nobody() {
    let (p, text, h) = (peers(), canonical(&named()), hash(&named()));
    let (r, asked) = run(Given { file: Some(&text), create: true, peers: &p, rounds: 6, ..Given::default() }, Some(unnamed()));
    assert_eq!((r, asked), (Ok(Start::File(named())), 0));
    assert!(run(Given { file: Some(&text), hash: Some(&h), ..Given::default() }, None).0.is_ok());
    let wrong = "1".repeat(64);
    assert!(run(Given { file: Some(&text), hash: Some(&wrong), peers: &p, rounds: 1, ..Given::default() }, Some(named())).0.unwrap_err().starts_with("RULES HASH MISMATCH"));
    // a broken file is never replaced by what a peer says
    for broken in ["", "{", "[]", "1"] { let (r, asked) = run(Given { file: Some(broken), hash: Some(&h), peers: &p, rounds: 1, ..Given::default() }, Some(named())); assert!(r.unwrap_err().starts_with("RULES FILE BROKEN")); assert_eq!(asked, 0); }
    assert_eq!(run(Given { create: true, network: Some("test-1"), peers: &p, rounds: 6, ..Given::default() }, Some(unnamed())), (Ok(Start::Create), 0));
    let (r, asked) = run(Given { create: true, peers: &p, rounds: 6, ..Given::default() }, Some(named()));
    assert!(r.unwrap_err().starts_with("NETWORK NAME MISSING") && asked == 0, "a new network has a name");
}

const TIP: i64 = 100;
fn drops(ours: &Value, theirs: &Value, tip: i64) -> bool {
    let d = matches!(compare(ours, theirs, tip), Verdict::Drop(_));
    assert_eq!(d, matches!(compare(theirs, ours, tip), Verdict::Drop(_)), "both sides judge alike");
    assert_eq!(d, !may_admit(ours, theirs, tip), "discovery and the running check judge alike");
    d
}
fn with(key: &str, v: Value) -> Value { let mut k = named(); k[key] = v; k }

#[test]
fn a_peer_serving_altered_rules_is_dropped() {
    let ours = named();
    assert_eq!(compare(&ours, &named(), TIP), Verdict::Same);
    // keys without a height are in force always, malformed ones too
    for (key, value) in [("blockTime", json!(2000)), ("p2pEncryption", json!("off")), ("extra", json!(1)), ("probers", json!(["x"])), ("feeHeight", json!("200")), ("params", json!([{ "values": {} }])), ("params", json!(7))] {
        let k = with(key, value);
        assert!(drops(&ours, &k, TIP), "{k}");
        let Verdict::Drop(why) = compare(&ours, &k, TIP) else { unreachable!() };
        assert!(why.starts_with("other rules") && why.contains(&hash(&k)), "{why}");
    }
    let mut missing = named(); missing.as_object_mut().unwrap().shift_remove("p2pEncryption");
    assert!(drops(&ours, &missing, TIP) && drops(&ours, &json!([]), TIP));
    assert!(matches!(compare(&ours, &with("network", json!("test-2")), TIP), Verdict::Drop(w) if w.starts_with("other network")));
    // rules without a name are never those of our network, and a peer without rules is none
    for k in [unnamed(), json!({}), with("network", json!("")), with("network", Value::Null)] { assert!(drops(&ours, &k, TIP), "{k}"); }
}

/// A peer can announce our own rules and follow others. That gives its blocks nothing: they are judged by our rules.
#[test]
fn what_a_peer_announces_does_not_make_its_blocks_valid() {
    use jj_core::chain::{Chain, Config, MIN_FEE};
    use jj_core::wallet::{account_from_seed, transfer_tx_};
    let limited = |n: i64| json!({ "network": "n", "feeHeight": 1, "params": [{ "height": 3, "values": { "blockMaxTxs": n } }] });
    let ours = limited(1);
    assert_eq!(compare(&ours, &ours.clone(), 10), Verdict::Same);
    let (mut z, mut theirs) = (Chain::new_(Config::from_rules(&ours, 1)), Chain::new_(Config::from_rules(&limited(1000), 1)));
    let a = account_from_seed([1; 32]);
    for height in 1..=3 {
        // two payments in each block from the second on: from height 3 on our rules have room for one, and theirs for a thousand
        for s in 0..if height == 1 { 0 } else { 2 } { assert_eq!(theirs.add_tx(&transfer_tx_(&a, &"0".repeat(88), 1, MIN_FEE, (height - 2) * 2 + s, None)), None); }
        let b = theirs.decode_(&a.address, 50, 0);
        assert_eq!(theirs.add_block(&b, i64::MAX), Ok(()), "their own node takes it at {height}");
        assert_eq!(z.add_block(&b, i64::MAX), if height < 3 { Ok(()) } else { Err("too-large") }, "{height}");
    }
    let b = z.decode_(&a.address, 50, 0);
    assert_eq!(z.add_block(&b, i64::MAX), Ok(()), "our chain goes on with a block of ours");
}

/// (rules with a change from height 200, the same rules without it)
fn future_changes() -> Vec<(Value, Value)> {
    let entry = |h: i64, n: i64| json!({ "height": h, "values": { "blockMaxTxs": n } });
    let probers = |h: i64, p: &str| json!({ "height": h, "probers": [p] });
    vec![
        (with("transferHeight", json!(200)), named()),
        (with("aRuleOfALaterReleaseHeight", json!(200)), named()),
        (with("params", json!([entry(10, 500), entry(200, 900)])), with("params", json!([entry(10, 500)]))),
        (with("params", json!([entry(200, 900)])), named()),
        (with("proberSchedule", json!([probers(200, "b"), probers(5, "a")])), with("proberSchedule", json!([probers(5, "a")]))),
    ]
}

#[test]
fn a_future_only_difference_keeps_the_peer_and_shows_a_warning() {
    for (new, old) in future_changes() {
        for tip in [0, TIP, 199] {
            if tip == 0 && old != named() { continue; }          // at height 0 the older entries are still ahead too; equal on both sides
            assert!(!drops(&old, &new, tip), "{new} at {tip}");
            assert_eq!(compare(&old, &new, tip), Verdict::Future { theirs: Some(200), ours: None }, "{new} at {tip}");
            assert_eq!(compare(&new, &old, tip), Verdict::Future { theirs: None, ours: Some(200) }, "the reverse, {new} at {tip}");
        }
    }
    // the same key planned for two different heights: both sides have something the other lacks
    assert_eq!(compare(&with("transferHeight", json!(300)), &with("transferHeight", json!(200)), TIP), Verdict::Future { theirs: Some(200), ours: Some(300) });
    // the lowest future height counts; unset (0, null) and empty schedules are no difference
    let mut two = with("transferHeight", json!(400)); two["scoreHeight"] = json!(250);
    assert_eq!(compare(&named(), &two, TIP), Verdict::Future { theirs: Some(250), ours: None });
    for k in [with("transferHeight", json!(0)), with("transferHeight", Value::Null), with("params", json!([]))] { assert_eq!(compare(&named(), &k, TIP), Verdict::Same, "{k}"); }
    // the lines in the log and /status: logged once per peer, shown as long as it lasts
    let mut n = Notes::default();
    let v = compare(&named(), &with("transferHeight", json!(200)), TIP);
    let line = "http://a:1: peer announces rules from height 200 that this node does not have".to_string();
    assert_eq!(n.set("http://a:1", &v), [line.clone()]);
    assert!(n.set("http://a:1", &v).is_empty(), "not logged again");
    assert_eq!(n.lines(), [line.clone()]);
    let back = compare(&with("transferHeight", json!(200)), &named(), TIP);
    assert_eq!(n.set("http://b:1", &back), ["http://b:1: this node has rules from height 200 that the peer does not announce"]);
    assert_eq!(n.lines().len(), 2);
    n.keep(&["http://b:1".to_string()]);          // a left the peer list
    assert_eq!(n.lines().len(), 1);
    n.set("http://b:1", &Verdict::Same);          // b has the same rules now
    assert!(n.lines().is_empty());
}

/// Other rules that a peer of the operator showed in plain: one line in ten minutes for each, and in /status all the time
#[test]
fn a_difference_that_only_warns_is_said_now_and_then() {
    let mut n = Notes::default();
    let said = |n: &mut Notes, p: &str, t: i64| { n.set(p, &Verdict::Drop("x".into())); n.stays(p, "other network): network '', ours 'a'", t).is_some() };
    assert_eq!([("p", 0), ("p", 599_999), ("q", 599_999), ("p", 600_000), ("p", 5)].map(|(p, t)| said(&mut n, p, t)), [true, false, true, true, true]);
    assert!(n.lines().len() == 2 && n.lines()[0].starts_with("p shows other rules (other network): network '', ours 'a'. It said so in plain"), "{:?}", n.lines());
    n.keep(&["p".into()]);
    assert!(n.lines().len() == 1 && said(&mut n, "q", 600_001), "one that left and came back is said again");
    n.set("p", &Verdict::Same);
    assert!(n.lines().iter().all(|l| l.starts_with("q ")), "{:?}", n.lines());
}
#[test]
fn the_same_difference_drops_the_peer_once_the_tip_reaches_it() {
    for (new, old) in future_changes() {
        assert!(!drops(&old, &new, 199), "{new}");
        for tip in [200, 201, 10_000] { assert!(drops(&old, &new, tip), "{new} at {tip}"); }
    }
    // two different planned heights part at the lower one
    let (a, b) = (with("transferHeight", json!(300)), with("transferHeight", json!(200)));
    assert!(!drops(&a, &b, 199) && drops(&a, &b, 200));
    // the warning goes with the peer
    let mut n = Notes::default();
    n.set("p", &compare(&a, &b, 199));
    assert!(n.set("p", &compare(&a, &b, 200)).is_empty() && n.lines().is_empty());
}

#[test]
fn a_past_height_difference_drops_at_once() {
    assert!(drops(&named(), &with("feeHeight", json!(50)), TIP));
    assert!(drops(&with("feeHeight", json!(40)), &with("feeHeight", json!(50)), TIP), "both in force now, but since different heights");
    assert!(drops(&named(), &with("feeHeight", json!(TIP)), TIP), "at the tip counts as in force");
    assert!(drops(&named(), &with("params", json!([{ "height": 50, "values": { "blockMaxTxs": 500 } }])), TIP));
    assert!(drops(&named(), &with("proberSchedule", json!([{ "height": 50, "probers": ["a"] }])), TIP));
    // a past difference is not hidden by a future one
    let mut k = with("feeHeight", json!(50)); k["scoreHeight"] = json!(200);
    assert!(drops(&named(), &k, TIP));
}
