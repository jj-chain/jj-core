// The form of a block (issues #22, #23): it has only the fields the block hash covers, all of them, with exact types. A fractional `zorluk`, extra
// fields outside the hash (changeable in transit) and a block without its time are rejected, from block 1 on.
// Run: cargo test --release --test strict_block
#[path = "common/net.rs"]
mod net;
use jj_core::chain::{block_hash, Chain};
use net::{chain, seal};
use serde_json::{json, Value};

/// an empty block on the tip; `edit` changes it before the proof of work is searched (so fields inside the hash stay valid)
fn block(z: &Chain, edit: impl Fn(&mut Value)) -> Value {
    let mut b = net::block_on(z, &z.tip, &jj_core::wallet::account_from_seed([3; 32]).address, vec![]);
    edit(&mut b);
    seal(&mut b);
    b
}
fn plain(z: &Chain) -> Value { block(z, |_| {}) }

#[test]
fn ordinary_blocks_are_accepted() {
    let mut z = chain(json!({}));
    for _ in 0..3 { let b = plain(&z); assert_eq!(z.add_block(&b, i64::MAX), Ok(())); }
    let mut keys: Vec<String> = z.block(&z.tip).unwrap().as_object().unwrap().keys().cloned().collect();
    keys.sort();
    assert_eq!(keys, ["hash", "is", "kazan", "nonce", "odeme", "onceki", "txler", "yukseklik", "zaman", "zorluk"]);
}

#[test]
fn a_field_outside_the_hash_is_rejected() {
    let mut z = chain(json!({}));
    let mut b = plain(&z);
    b["ek"] = json!("x".repeat(100_000));          // not covered by the hash: the hash stays valid
    assert_eq!(z.add_block(&b, i64::MAX), Err("format"));
    b.as_object_mut().unwrap().remove("ek");
    assert_eq!(z.add_block(&b, i64::MAX), Ok(()), "the same block without the extra field is fine");
}

/// jjnet 0.2 knew blocks without a time, whose work was a number of zero bits
#[test]
fn a_block_without_its_time_or_its_work_is_rejected() {
    let mut z = chain(json!({}));
    for gone in [&["zaman"][..], &["is"], &["zaman", "is"]] {
        let b = block(&z, |b| for k in gone { b.as_object_mut().unwrap().remove(*k); });
        assert_eq!(z.add_block(&b, i64::MAX), Err("format"), "without {gone:?}");
    }
    assert!(z.blocks.is_empty());
}

#[test]
fn field_types_are_exact() {
    let mut z = chain(json!({}));
    let list: &[(&str, Value)] = &[
        ("txler", json!({})), ("txler", json!({ "blob": "x" })), ("txler", json!("x")), ("txler", Value::Null), ("kazan", json!(5)), ("kazan", Value::Null), ("odeme", json!([])), ("odeme", Value::Null),
        ("zorluk", json!("1")), ("zorluk", json!(1.99)), ("zorluk", json!(1.0)), ("zorluk", Value::Null), ("zaman", json!("1")), ("zaman", json!(1.5)), ("zaman", Value::Null), ("is", json!("16")), ("is", json!(16.0)), ("is", Value::Null),
    ];
    for (k, v) in list {
        let b = block(&z, |b| b[*k] = v.clone());
        assert_eq!(z.add_block(&b, i64::MAX), Err("format"), "{k} = {v}");
    }
    // the work search writes a plain nonce, so these get theirs, and the hash that fits, afterwards
    let good = plain(&z);
    for n in [json!(good["nonce"].to_string()), json!(good["nonce"].as_u64().unwrap() as f64), json!(-1), json!(9_007_199_254_740_992u64), Value::Null] {
        let mut b = good.clone();
        b["nonce"] = n;
        b["hash"] = json!(block_hash(&b));
        assert_eq!(z.add_block(&b, i64::MAX), Err("format"), "nonce {}", b["nonce"]);
    }
    // a field that is not there at all
    for k in ["txler", "kazan", "odeme", "zorluk", "nonce"] {
        let mut b = good.clone();
        b.as_object_mut().unwrap().remove(k);
        b["hash"] = json!(block_hash(&b));
        assert_eq!(z.add_block(&b, i64::MAX), Err("format"), "without {k}");
    }
    assert_eq!(z.add_block(&good, i64::MAX), Ok(()));
}

#[test]
fn an_inflated_copy_arriving_first_does_not_block_the_original() {
    // a copy with an extra field is rejected and leaves no trace under the block hash; one of more than 1 MB for its size
    for (more, why) in [(10_000, "format"), (1_100_000, "too-large")] {
        let mut z = chain(json!({}));
        let original = plain(&z);
        let mut inflated = original.clone();
        inflated["ek"] = json!("x".repeat(more));
        assert_eq!(z.add_block(&inflated, i64::MAX), Err(why));
        assert!(!z.blocks.contains_key(original["hash"].as_str().unwrap()), "the rejected copy is not stored under the hash");
        assert_eq!(z.add_block(&original, i64::MAX), Ok(()), "the honest copy is accepted afterwards");
    }
}
