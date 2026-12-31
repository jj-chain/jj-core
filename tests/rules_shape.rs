// Malformed values in a rules file are refused at start, with the key and what it needs (docs/SPECIFICATION.md 9.1), and the rules key `difficulty`.
// Run: cargo test --release --test rules_shape
use jj_core::chain::{Chain, Config};
use serde_json::{json, Value};

fn refused(r: &Value) -> Option<String> { Config::from_rules(r, 16).check_params().err() }
fn address(c: char) -> String { format!("302a300506032b6570032100{}", c.to_string().repeat(64)) }
/// every key with a value that is right, and no H (it has demands of its own)
fn whole() -> Value {
    json!({ "network": "n", "networkSigHeight": 1, "difficulty": 12, "futureLimit": 1000, "blockTime": 60000, "window": 20, "initialWork": 4096, "randomxHeight": 9, "randomxVersion": 2, "randomxEpoch": 2048, "randomxLag": 64, "randomxInitialWork": 10,
        "feeHeight": 1, "minFee": 100000, "transferHeight": 1, "nameCommitHeight": 1, "scoreHeight": 1, "probers": [address('a')], "proberSchedule": [{ "height": 5, "probers": [] }, { "height": 9, "probers": [address('b')] }], "proberSetHeight": 1, "proberRecordHeight": 1,
        "stateDepth": 300, "finalityMin": 3, "seeds": ["http://127.0.0.1:1"], "params": [], "p2pEncryption": "require" })
}
#[test]
fn a_malformed_value_names_its_key_and_what_it_needs() {
    assert_eq!(refused(&whole()), None);
    let with = |k: &str, v: Value| { let mut r = whole(); r[k] = v; r };
    let heights: Vec<String> = whole().as_object().unwrap().keys().filter(|k| k.ends_with("Height")).cloned().chain(["finalityV2Height".into(), "bondHeight".into()]).collect();
    assert_eq!(heights.len(), 10);
    for k in &heights {
        for v in [json!("5000"), json!(5000.0), json!(-1), json!(true), json!([1])] { let e = refused(&with(k, v.clone())).unwrap_or_else(|| panic!("{} {}", k, v)); assert!(e.contains(&format!("{} must be an integer from 0", k)) && e.contains(&v.to_string()), "{}", e); }
    }
    for (k, good, bad) in [("difficulty", vec![0, 52], vec![-1, 53]), ("initialWork", vec![1], vec![0]), ("randomxInitialWork", vec![1], vec![0]), ("blockTime", vec![1], vec![0]), ("window", vec![1], vec![0]), ("randomxVersion", vec![1, 2], vec![0, 3]), ("minFee", vec![0], vec![-1]),
        ("futureLimit", vec![0], vec![-1]), ("randomxEpoch", vec![0], vec![-1]), ("randomxLag", vec![0], vec![-1]), ("stateDepth", vec![0], vec![-1]), ("finalityMin", vec![0], vec![-1])] {
        for v in good { assert_eq!(refused(&with(k, json!(v))), None, "{} {}", k, v); }
        for v in bad.into_iter().map(|x| json!(x)).chain([json!("1"), json!(1.0), json!(1.5), json!(9_007_199_254_740_992i64)]) { let e = refused(&with(k, v.clone())).unwrap_or_else(|| panic!("{} {}", k, v)); assert!(e.contains(k) && e.contains("must be an integer from"), "{}", e); }
    }
    for (k, v, want) in [("network", json!(5), "a text"), ("probers", json!("x"), "a list of addresses"), ("probers", json!([address('a'), 5]), "a list of addresses"), ("probers", json!([address('A')]), "a list of addresses"), ("probers", json!(["a".repeat(88)]), "a list of addresses"), ("seeds", json!("http://x:1"), "a list"),
        ("proberSchedule", json!({}), "a list"), ("proberSchedule", json!([{ "probers": [] }]), "entry 0"), ("proberSchedule", json!([{ "height": "5", "probers": [] }]), "entry 0"), ("proberSchedule", json!([{ "height": 5, "probers": [] }, { "height": 6, "prober": [] }]), "entry 1"),
        ("proberSchedule", json!([{ "height": 5, "probers": [], "x": 1 }]), "entry 0"), ("proberSchedule", json!([{ "height": 5, "probers": [] }, { "height": 5, "probers": [] }]), "two entries at height 5")] {
        let e = refused(&with(k, v.clone())).unwrap_or_else(|| panic!("{} {}", k, v));
        assert!(e.contains(k) && e.contains(want), "{}", e);
    }
    // the start checkpoint
    let v2 = |s: Value| { let mut r = whole(); r["finalityV2Height"] = json!(10); r["finalityV2Start"] = s; refused(&r) };
    assert_eq!(v2(json!({ "height": 5, "hash": "a".repeat(64) })), None);
    for s in [json!("x"), json!({ "height": "5", "hash": "a".repeat(64) }), json!({ "height": 5.0, "hash": "a".repeat(64) }), json!({ "height": 5, "hash": "A".repeat(64) }), json!({ "height": 5 }), json!({ "height": 5, "hash": "a".repeat(64), "x": 1 })] { assert!(v2(s.clone()).map_or(false, |e| e.contains("finalityV2Start must be")), "{}", s); }
    // null is absent, but not for a key that this program does not know: that is a typing mistake, or a rule that it would not follow
    for k in whole().as_object().unwrap().keys().filter(|k| !["network", "scoreHeight", "proberSetHeight", "feeHeight"].contains(&k.as_str())) { assert_eq!(refused(&with(k, Value::Null)), None, "{}", k); }
    for (k, v) in [("somethingNew", json!({ "x": "y" })), ("somethingNew", Value::Null), ("TimedHeight", json!(1)), ("zamanliBoy", json!(1)), ("", json!(1))] {
        assert_eq!(refused(&with(k, v)), Some(format!("rules: unknown key '{k}': a typing mistake, or the file is for a newer program")));
    }
    assert!(refused(&with(&"x".repeat(5000), json!(1))).unwrap().len() < 200, "a long key is cut");
    for v in [json!("prefer"), json!("Require"), json!(""), json!(1), json!(true)] { assert_eq!(refused(&with("p2pEncryption", v.clone())), Some(format!("rules: p2pEncryption must be \"require\" or \"off\", not {v}"))); }
    let long = refused(&with("network", json!(["x".repeat(5000)]))).unwrap();
    assert!(long.len() < 200, "a long value is cut");
}
/// a network has a name, and the fee rule from block 1 on
#[test]
fn a_network_needs_a_name_and_the_fee_rule_from_its_first_block() {
    let with = |k: &str, v: Value| { let mut r = json!({ "network": "n", "feeHeight": 1 }); r[k] = v; r };
    assert_eq!(refused(&with("network", json!("m"))), None);
    let no_name = Some("these rules name no network, so they are of a network of jjnet 0.2. This program does not open it; use jjnet 0.2 for that network".to_string());
    for r in [json!({}), json!({ "blockTime": 60000, "feeHeight": 5000 }), with("network", Value::Null), with("network", json!(""))] { assert_eq!(refused(&r), no_name, "{r}"); }
    for (v, is) in [(Value::Null, "not set"), (json!(0), "not set"), (json!(2), "2"), (json!(1_000_000), "1000000")] {
        assert_eq!(refused(&with("feeHeight", v)), Some(format!("a network needs feeHeight 1 (it is {is})")));
    }
}
/// A key of jjnet 0.2 says that the file is of a network of that program. It is said before anything else that is wrong with the file, whatever the value is
#[test]
fn a_key_of_jjnet_0_2_is_refused_with_its_name() {
    for k in ["timedHeight", "timeHeight", "strictBlockHeight", "blockLimitHeight"] {
        let says = Some(format!("these rules are of a network of jjnet 0.2 (they have {k}). This program does not open it; use jjnet 0.2 for that network"));
        for v in [json!(1), json!(0), Value::Null, json!(5000), json!("1"), json!(1.5)] {
            let mut r = whole();
            r[k] = v;
            assert_eq!(refused(&r), says, "{r}");
            r["somethingNew"] = json!(1);
            r["network"] = Value::Null;
            assert_eq!(refused(&r), says, "{r}");
        }
    }
    // the first network of all had rules like these
    assert!(refused(&json!({ "timedHeight": 3000, "blockTime": 60000, "feeHeight": 5000 })).unwrap().contains("(they have timedHeight)"));
}
#[test]
fn the_start_difficulty_comes_from_the_rules_if_they_have_it() {
    assert_eq!([Config::start_difficulty(&json!({}), None), Config::start_difficulty(&json!({}), Some(8)), Config::start_difficulty(&json!({ "difficulty": 12 }), None), Config::start_difficulty(&json!({ "difficulty": 12 }), Some(12)), Config::start_difficulty(&json!({ "difficulty": 0 }), None)].map(|x| x.unwrap()), [16, 8, 12, 12, 0]);
    assert!(Config::start_difficulty(&json!({ "difficulty": 12 }), Some(16)).unwrap_err().contains("the rules say difficulty 12, the command line 16"));
    assert_ne!(jj_core::rules::hash(&json!({ "difficulty": 12 })), jj_core::rules::hash(&json!({ "difficulty": 13 })));
    // every block states it, and 2 to it is the first work if no initialWork is set; the first work of RandomX is a value of its own
    let chain = |r: Value| Chain::new_(Config::from_rules(&r, 16));
    let mut z = chain(json!({ "difficulty": 3 }));
    let b = z.decode_("m", 1, 0);
    assert_eq!((b["zorluk"].as_i64(), b["is"].as_i64(), z.add_block(&b, i64::MAX), z.work_at(&z.tip)), (Some(3), Some(8), Ok(()), 8.0));
    let first = |r: Value| { let z = chain(r); z.next_work(&z.root) };
    assert_eq!(first(json!({ "difficulty": 3 })), 8.0);
    assert_eq!(first(json!({ "difficulty": 3, "initialWork": 100 })), 100.0);
    assert_eq!(first(json!({ "difficulty": 3, "initialWork": 100, "randomxHeight": 1 })), 1000.0);
    assert_eq!(first(json!({ "difficulty": 3, "randomxHeight": 1, "randomxInitialWork": 7 })), 7.0);
}

/// Rules files had other keys once. When a key goes, its name goes from the program, the desktop program and the tools as well: a node refuses a file
/// with a key that it does not read
#[test]
fn no_old_key_is_used_anywhere() {
    const OLD: [&str; 17] = ["zamanliBoy", "blokSuresi", "puanBoyu", "ucretBoyu", "enAzUcret", "devirBoyu", "zamanBoyu", "ileriSinir", "randomxBoyu", "randomxSurum", "randomxDonem", "randomxGecikme", "randomxIlkIs", "kilitUyeleri",
        "durumDerinligi", "agImzaBoyu", "deneyiciler"];
    fn files(dir: &std::path::Path, out: &mut Vec<std::path::PathBuf>) {
        for e in std::fs::read_dir(dir).unwrap() { let p = e.unwrap().path(); if p.is_dir() { files(&p, out) } else { out.push(p) } }
    }
    let root = std::path::Path::new(env!("CARGO_MANIFEST_DIR"));
    let mut l = Vec::new();
    for d in ["src", "picture", "ops", "scripts", "assets", "tests/e2e"] { files(&root.join(d), &mut l); }
    assert!(l.len() > 100, "the folders are there");
    for p in l {
        let text = String::from_utf8_lossy(&std::fs::read(&p).unwrap()).into_owned();
        for k in OLD { assert!(!text.contains(k), "{} has the old key {k}", p.display()); }
    }
    for k in OLD { assert!(refused(&json!({ "network": "n", "feeHeight": 1, k: 1 })).unwrap().starts_with("rules: unknown key"), "{k}"); }
}
