// The search for a RandomX proof of work: the first good nonce, the number of tries, and the limit of tries. A few hashes, one machine of 256 MB.
// Run: cargo test --release --test randomx_search
use jj_core::chain::{block_hash, rx_blob, rx_enough, Chain, Config};
use serde_json::json;

#[test]
fn randomx_search_returns_the_first_good_nonce_and_its_try_count() {
    const WORK: i64 = 8;
    let z = Chain::new_(Config::from_rules(&json!({ "network": "search", "randomxInitialWork": WORK })));
    let b = z.candidate("m", 0, 0).0;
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
