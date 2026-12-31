// The proof of work of a test: SHA-256 stands in for RandomX (`Config::test_work`), so that a test can make hundreds of blocks. All the rest is as in a network.
// A test that hands its blocks to a running node needs the real one: `Config::from_rules` and `Chain::rx_find`.
// Use: `#[path = "common/work.rs"] mod work;`, or with tests/common/net.rs `use net::work;`
#![allow(dead_code)]
use jj_core::chain::{block_hash, rx_blob, rx_enough, Config, RX_NONCE_OFFSET};
use serde_json::{json, Value};
use sha2::{Digest, Sha256};

/// these rules as the program reads them, and this proof of work. Rules that do not say the work of the first blocks get 2
pub fn by(rules: &Value) -> Config {
    let c = Config::from_rules(rules);
    Config { test_work: true, randomx_initial_work: if c.randomx_initial_work == 0 { 2 } else { c.randomx_initial_work }, ..c }
}
/// is this nonce enough for the work that the block states?
pub fn enough(b: &Value, nonce: u32, work: i64) -> bool { rx_enough(&Sha256::digest(rx_blob(b, false, nonce)).into(), work) }
/// Finds the nonce for the work that the block states, and writes the hash. It looks at nothing but the block, so it also does it for one that a test has broken. (`randomxVersion` 1)
pub fn find(b: &mut Value) {
    b.as_object_mut().expect("a block").remove("hash");
    let (work, mut blob) = (b["is"].as_i64().unwrap_or(1).max(1), rx_blob(b, false, 0));
    let nonce = (0u32..).find(|n| { blob[RX_NONCE_OFFSET..RX_NONCE_OFFSET + 4].copy_from_slice(&n.to_le_bytes()); rx_enough(&Sha256::digest(blob).into(), work) }).unwrap();
    b["nonce"] = json!(nonce);
    b["hash"] = json!(block_hash(b));
}
