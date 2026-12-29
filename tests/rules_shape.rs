// Malformed values in a rules file are refused at start, with the key and what it needs (docs/SPECIFICATION.md 9.1).
// Run: cargo test --release --test rules_shape
use jj_core::chain::Config;
use serde_json::{json, Value};

fn refused(r: &Value) -> Option<String> { Config::from_rules(r).check_params().err() }
fn address(c: char) -> String { format!("302a300506032b6570032100{}", c.to_string().repeat(64)) }
/// every key with a value that is right
fn whole() -> Value {
    json!({ "network": "n", "futureLimit": 1000, "blockTime": 60000, "window": 20, "randomxVersion": 2, "randomxEpoch": 2048, "randomxLag": 64, "randomxInitialWork": 10,
        "minFee": 100000, "probers": [address('a')], "proberSchedule": [{ "height": 5, "probers": [] }, { "height": 9, "probers": [address('b')] }],
        "stateDepth": 300, "seeds": ["http://127.0.0.1:1"], "params": [], "p2pEncryption": "require", "bondHeight": 9, "firstMembers": [address('c'), address('d'), address('e')] })
}
#[test]
fn a_malformed_value_names_its_key_and_what_it_needs() {
    assert_eq!(refused(&whole()), None);
    let with = |k: &str, v: Value| { let mut r = whole(); r[k] = v; r };
    let heights: Vec<String> = whole().as_object().unwrap().keys().filter(|k| k.ends_with("Height")).cloned().collect();
    assert_eq!(heights.len(), 1);
    for k in &heights {
        for v in [json!("5000"), json!(5000.0), json!(-1), json!(true), json!([1])] { let e = refused(&with(k, v.clone())).unwrap_or_else(|| panic!("{} {}", k, v)); assert!(e.contains(&format!("{} must be an integer from 0", k)) && e.contains(&v.to_string()), "{}", e); }
    }
    for (k, good, bad) in [("randomxInitialWork", vec![1], vec![0]), ("blockTime", vec![1], vec![0]), ("window", vec![1], vec![0]), ("randomxVersion", vec![1, 2], vec![0, 3]), ("minFee", vec![0], vec![-1]),
        ("futureLimit", vec![0], vec![-1]), ("randomxEpoch", vec![0], vec![-1]), ("randomxLag", vec![0], vec![-1]), ("stateDepth", vec![0], vec![-1])] {
        for v in good { assert_eq!(refused(&with(k, json!(v))), None, "{} {}", k, v); }
        for v in bad.into_iter().map(|x| json!(x)).chain([json!("1"), json!(1.0), json!(1.5), json!(9_007_199_254_740_992i64)]) { let e = refused(&with(k, v.clone())).unwrap_or_else(|| panic!("{} {}", k, v)); assert!(e.contains(k) && e.contains("must be an integer from"), "{}", e); }
    }
    for (k, v, want) in [("network", json!(5), "a text"), ("probers", json!("x"), "a list of addresses"), ("probers", json!([address('a'), 5]), "a list of addresses"), ("probers", json!([address('A')]), "a list of addresses"), ("probers", json!(["a".repeat(88)]), "a list of addresses"), ("firstMembers", json!("x"), "a list of addresses"), ("firstMembers", json!([address('a'), address('b'), "x"]), "a list of addresses"), ("seeds", json!("http://x:1"), "a list"),
        ("proberSchedule", json!({}), "a list"), ("proberSchedule", json!([{ "probers": [] }]), "entry 0"), ("proberSchedule", json!([{ "height": "5", "probers": [] }]), "entry 0"), ("proberSchedule", json!([{ "height": 5, "probers": [] }, { "height": 6, "prober": [] }]), "entry 1"),
        ("proberSchedule", json!([{ "height": 5, "probers": [], "x": 1 }]), "entry 0"), ("proberSchedule", json!([{ "height": 5, "probers": [] }, { "height": 5, "probers": [] }]), "two entries at height 5")] {
        let e = refused(&with(k, v.clone())).unwrap_or_else(|| panic!("{} {}", k, v));
        assert!(e.contains(k) && e.contains(want), "{}", e);
    }
    // null is absent, but not for a key that this program does not know: that is a typing mistake, or a rule that it would not follow
    for k in whole().as_object().unwrap().keys().filter(|k| !["network", "randomxInitialWork"].contains(&k.as_str())) { assert_eq!(refused(&with(k, Value::Null)), None, "{}", k); }
    for (k, v) in [("somethingNew", json!({ "x": "y" })), ("somethingNew", Value::Null), ("TimedHeight", json!(1)), ("zamanliBoy", json!(1)), ("", json!(1))] {
        assert_eq!(refused(&with(k, v)), Some(format!("rules: unknown key '{k}': a typing mistake, or the file is for a newer program")));
    }
    assert!(refused(&with(&"x".repeat(5000), json!(1))).unwrap().len() < 200, "a long key is cut");
    for v in [json!("prefer"), json!("Require"), json!(""), json!(1), json!(true)] { assert_eq!(refused(&with("p2pEncryption", v.clone())), Some(format!("rules: p2pEncryption must be \"require\" or \"off\", not {v}"))); }
    let long = refused(&with("network", json!(["x".repeat(5000)]))).unwrap();
    assert!(long.len() < 200, "a long value is cut");
}
#[test]
fn a_network_needs_a_name() {
    let with = |k: &str, v: Value| { let mut r = json!({ "network": "n", "randomxInitialWork": 1 }); r[k] = v; r };
    assert_eq!(refused(&with("network", json!("m"))), None);
    let no_name = Some("these rules name no network, so they are of a network of jjnet 0.2. This program does not open it; use jjnet 0.2 for that network".to_string());
    for r in [json!({}), json!({ "blockTime": 60000 }), with("network", Value::Null), with("network", json!(""))] { assert_eq!(refused(&r), no_name, "{r}"); }
}
#[test]
fn a_network_needs_the_work_of_its_first_blocks() {
    let says = Some("a network needs randomxInitialWork, the work of its first blocks (an integer from 1)".to_string());
    for r in [json!({ "network": "n" }), json!({ "network": "n", "randomxInitialWork": null, "blockTime": 60000 })] { assert_eq!(refused(&r), says, "{r}"); }
}
/// a height of 0 means "never", as in the JavaScript prototype
#[test]
fn zero_height_means_unset() { assert_eq!(Config::from_rules(&json!({ "network": "n", "swapHeight": 0 })).swap_height, None); }
/// A key of jjnet 0.2 says that the file is of a network of that program. It is said before anything else that is wrong with the file, whatever the value is
#[test]
fn a_key_of_jjnet_0_2_is_refused_with_its_name() {
    for k in ["timedHeight", "timeHeight", "strictBlockHeight", "blockLimitHeight", "feeHeight", "networkSigHeight", "transferHeight", "nameCommitHeight", "finalityMembers", "finalityMin", "finalityV2Height", "finalityV2Start", "scoreHeight", "proberSetHeight", "proberRecordHeight", "randomxHeight", "difficulty", "initialWork"] {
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
    for k in OLD { assert!(refused(&json!({ "network": "n", k: 1 })).unwrap().starts_with("rules: unknown key"), "{k}"); }
}
