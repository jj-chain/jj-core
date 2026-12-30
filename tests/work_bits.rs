// Fixed hashes check the leading zero bits counted by both work checks.
// Run: cargo test --release --test work_bits

use jj_core::chain::{work_ok, work_ok_bytes};

fn hash_bytes(hash: &str) -> [u8; 32] {
    hex::decode(hash).unwrap().try_into().unwrap()
}

fn check_boundary(hash: &str, bits: i64) {
    let bytes = hash_bytes(hash);
    for (difficulty, expected) in [(bits, true), (bits + 1, false)] {
        assert_eq!(
            work_ok(hash, difficulty),
            expected,
            "work_ok({hash}, {difficulty})"
        );
        assert_eq!(
            work_ok_bytes(&bytes, difficulty),
            expected,
            "work_ok_bytes({hash}, {difficulty})"
        );
    }
}

#[test]
fn as_many_zero_bits_as_the_hash_has_and_not_one_more() {
    for (prefix, bits) in [
        ("8", 0),
        ("7", 1),
        ("4", 1),
        ("3", 2),
        ("1", 3),
        ("08", 4),
        ("07", 5),
        ("01", 7),
        ("008", 8),
        ("001", 11),
        ("00001", 19),
        ("000008", 20),
        ("0000000000000001", 63),
        ("00000000000000008", 64),
    ] {
        let hash = format!("{prefix:f<64}");
        check_boundary(&hash, bits);
    }
}

#[test]
fn zero_bits_after_the_first_one_do_not_count() {
    let hash = format!("1{}", "0".repeat(63));
    check_boundary(&hash, 3);
}

#[test]
fn the_smallest_hashes() {
    check_boundary(&format!("{}1", "0".repeat(63)), 255);
    check_boundary(&"0".repeat(64), 256);
}
