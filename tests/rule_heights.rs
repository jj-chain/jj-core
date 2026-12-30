// Rule activation heights (TEST-PLAN.md section 3g): for every `*Height` key of rules.json, the old behaviour at H-1 and the new
// behaviour at exactly H. Tx rules are checked with apply_tx on a state whose height is set directly (add_block sets the state's
// height to the block's height before applying its txs, so this is the same code path); block rules use an in-memory chain.
// randomxHeight: the rule switch and the work schedule without hashing, and one nonce search with a few RandomX hashes (one 256 MB machine).
// RandomX mining across the boundary is covered by src/bin/rx-chain-test.rs and tests/e2e/mining-test.mjs.
// Run: cargo test --release --test rule_heights
use jj_core::chain::{apply_tx, block_hash, find_work, payouts_sorted, rx_blob, rx_enough, tx_fee, Chain, Config, State};
use jj_core::wallet::{account_from_seed, add_network, Account};
use serde_json::{json, Map, Value};

// ---------------------------------------------------------------- helpers (each integration test file is its own crate)
const DIFF: i64 = 1;
const NET: &str = "heights";
const T0: i64 = 1_800_000_000_000;

fn acct(n: u8) -> Account { account_from_seed([n; 32]) }
fn config(mut rules: Value) -> Config { rules["network"] = json!(NET); Config::from_rules(&rules, DIFF) }
fn chain(rules: Value) -> Chain { Chain::new_(config(rules)) }
fn state_with(height: i64, funded: &[(&Account, i64)]) -> State {
    let mut d = State::empty();
    d.height = height;
    for (a, m) in funded { d.balance.insert(a.address.clone(), *m); d.supply += m; }
    d
}
/// An empty block on `parent`
fn block_on(z: &Chain, parent: &str, miner: &str, time: i64) -> Value {
    let height = z.height_at(parent) + 1;
    let txs: Vec<Value> = vec![];
    let fees: i64 = txs.iter().map(tx_fee).sum();
    let payouts: Map<String, Value> = payouts_sorted(&z.states[parent], &z.config, height, miner, fees).into_iter().map(|(k, v)| (k, json!(v))).collect();
    let mut b = Map::new();
    b.insert("yukseklik".into(), json!(height));
    b.insert("onceki".into(), json!(parent));
    b.insert("kazan".into(), json!(miner));
    b.insert("zorluk".into(), json!(z.config.difficulty));
    b.insert("txler".into(), Value::Array(txs));
    b.insert("odeme".into(), Value::Object(payouts));
    b.insert("nonce".into(), json!(0));
    let work = z.next_work(parent) as i64;
    b.insert("zaman".into(), json!(time));
    b.insert("is".into(), json!(work));
    let mut b = Value::Object(b);
    find_work(&mut b, Some(work), z.config.difficulty, 0, u64::MAX).expect("pow");
    b
}
fn add(z: &mut Chain, time: i64, now: i64) -> Result<(), &'static str> {
    let tip = z.tip.clone();
    let b = block_on(z, &tip, &acct(9).address, time);
    z.add_block(&b, now)
}

// ---------------------------------------------------------------- scoreHeight: starting score of a newly probed node (0.7 -> 0.5)
#[test]
fn score_height_changes_first_probe_score() {
    let (p, node) = (acct(1), acct(2));
    let cfg = config(json!({ "scoreHeight": 10, "probers": [p.address] }));
    let probe = p.signed(add_network(vec![("tur", json!("deneme")), ("gon", json!(p.address)), ("dugum", json!(node.address)), ("is", json!("site")), ("basari", json!(true)), ("sira", json!(0))], NET));
    for (h, first) in [(9, 0.7f64), (10, 0.5f64)] {
        let mut d = state_with(h, &[]);
        assert_eq!(apply_tx(&mut d, &probe, &cfg), None);
        let score = jj_core::chain::scores(&d, &cfg, "site")[&node.address];
        assert!((score - (first * 0.9 + 0.1)).abs() < 1e-12, "height {h}: score {score}");
    }
    // consequence: before H one successful probe already crosses THRESHOLD (0.6): 0.73; from H it does not: 0.55
}

// ---------------------------------------------------------------- randomxHeight: rule switch and work schedule only (no RandomX hashing)
#[test]
fn randomx_height_switches_rule_and_initial_work() {
    let mut z = chain(json!({ "randomxHeight": 2, "initialWork": 4, "randomxInitialWork": 777 }));
    assert!(!z.rx_on(1) && z.rx_on(2));
    assert_eq!(z.next_work(&z.root), 4.0, "block 1 (H-1): SHA-256 work schedule");
    assert_eq!(add(&mut z, T0, T0), Ok(()), "block 1 mined with SHA-256");
    let tip = z.tip.clone();
    assert_eq!(z.next_work(&tip), 777.0, "block 2 (H): RandomX starts at randomxInitialWork");
}

// ---------------------------------------------------------------- RandomX nonce search: the first good nonce, the number of tries, the probe limit
#[test]
fn randomx_search_returns_the_first_good_nonce_and_its_try_count() {
    const WORK: i64 = 8;
    let z = chain(json!({ "randomxHeight": 1, "randomxInitialWork": WORK }));
    let b = block_on(&z, &z.root, &acct(1).address, T0);
    let key = z.rx_key(&z.root, 1).expect("the fixed first key");
    let good = |n: u32, work: i64| rx_enough(&z.rx_value(&key, &rx_blob(&b, z.config.randomx_version == 2, n), z.config.randomx_version == 2), work);
    // a start nonce whose own hash is not enough, and the distance to the first one that is
    let start = (0u32..).find(|n| !good(*n, WORK)).unwrap();
    let distance = (0u64..).find(|i| good(start + *i as u32, WORK)).unwrap();
    assert!(distance >= 1);
    let mut short = b.clone();
    assert_eq!(z.rx_find(&mut short, WORK, start, distance), None, "one try too few");
    assert_eq!(short, b, "nothing is written without a result");
    let mut found = b.clone();
    assert_eq!(z.rx_find(&mut found, WORK, start, distance + 1), Some(distance + 1), "the number of tries");
    assert_eq!(found["nonce"], json!(start as u64 + distance));
    assert_eq!(found["hash"], json!(block_hash(&found)));
    let mut first = b.clone();
    assert_eq!(z.rx_find(&mut first, 1, start, 1), Some(1), "work 1: every hash is enough, one try");
    assert_eq!(first["nonce"], json!(start));
    z.rx_release();
}

// ---------------------------------------------------------------- a height of 0 means "never", as in the JavaScript prototype
#[test]
fn zero_height_means_unset() {
    let cfg = config(json!({ "scoreHeight": 0, "randomxHeight": 0 }));
    assert_eq!((cfg.score_height, cfg.randomx_height), (None, None));
}
