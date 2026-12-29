// Checks the fixed texts signed to remove a name binding and the rule for names.
// Run: cargo test --release --test unbind_texts
use jj_core::bridge::{is_bridge_name, tomb_decode, unbind_text, unbind_text_jj};
use serde_json::json;

#[test]
fn the_text_that_the_owner_of_the_name_signs() {
    assert_eq!(unbind_text("alice.eth", 42), "JJ bag-sil\nisim: alice.eth\nzaman: 42");
    assert_eq!(unbind_text("alice.base.eth", 1_765_500_000_000), "JJ bag-sil\nisim: alice.base.eth\nzaman: 1765500000000");
    assert_eq!(unbind_text("alice.sol", 1), "JJ bag-sil\nisim: alice.sol\nzaman: 1");
}

#[test]
fn the_text_that_the_jj_address_signs() {
    assert_eq!(unbind_text_jj("alice.eth", "jj1abc", 42), "JJ bag-sil\nisim: alice.eth\nadres: jj1abc\nzaman: 42");
    assert_eq!(unbind_text_jj("alice.sol", "jj1abc", 1_765_500_000_000), "JJ bag-sil\nisim: alice.sol\nadres: jj1abc\nzaman: 1765500000000");
}

#[test]
fn a_name_with_a_line_break_cannot_make_one_text_into_the_other() {
    let name = "alice.eth\nadres: jj1abc";
    assert_eq!(unbind_text(name, 42), unbind_text_jj("alice.eth", "jj1abc", 42));
    assert!(!is_bridge_name(name));
    assert_eq!(tomb_decode(&json!({ "isim": name, "zaman": 42, "imza": "" })).err(), Some("name"));
}
