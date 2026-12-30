// Checks the allowed forms of a network name and a rules or block hash.
// Run: cargo test --release --test network_names
use jj_core::join::{hash_ok, name_ok};

#[test]
fn the_names_that_a_network_can_have() {
    for name in ["a", "7", "-", "devnet-1", "jj-fable-test-1", &"a".repeat(32)] {
        assert!(name_ok(name), "{:?}", name);
    }
}

#[test]
fn what_is_no_name_of_a_network() {
    for name in ["", &"a".repeat(33), "Devnet-1", "devnet_1", "devnet.1", "devnet 1", " devnet", "devnet\n", "\u{e7}ay"] {
        assert!(!name_ok(name), "{:?}", name);
    }
}

#[test]
fn a_hash_has_64_lower_case_hex_digits() {
    for hash in ["0".repeat(64), "0123456789abcdef".repeat(4)] {
        assert!(hash_ok(&hash), "{:?}", hash);
    }
    for hash in [String::new(), "0".repeat(63), "0".repeat(65), "0123456789ABCDEF".repeat(4), "g".repeat(64), "0".repeat(63) + "\n", "0x".to_owned() + &"0".repeat(62)] {
        assert!(!hash_ok(&hash), "{:?}", hash);
    }
}
