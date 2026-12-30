// Check the text signed for a site and the names that keep the site and text apart.
// Run: cargo test --release --test site_text
use jj_core::chain::{is_site, site_sig_message};

#[test]
fn the_text_that_is_signed_for_a_site() {
    assert_eq!(site_sig_message("alice", "Log in"), "JJ site imzasi\nsite: alice\nLog in");
    assert_eq!(site_sig_message("my-site.2", "one\ntwo"), "JJ site imzasi\nsite: my-site.2\none\ntwo");
    assert_eq!(site_sig_message("alice", ""), "JJ site imzasi\nsite: alice\n");
}

#[test]
fn the_names_that_a_site_can_have() {
    for name in ["a", "alice", "my-site.2", "0", "-", "."] {
        assert!(is_site(name), "{name:?} should be a site name");
    }
    assert!(is_site(&"a".repeat(62)));
    for name in ["", "Alice", "my_site", "my site", "alice/", "alice:80", "alice\n", "\u{e7}ay"] {
        assert!(!is_site(name), "{name:?} should not be a site name");
    }
    assert!(!is_site(&"a".repeat(63)));
}

#[test]
fn a_name_with_a_line_break_cannot_put_words_into_the_text() {
    assert_eq!(site_sig_message("alice\nPay", "now"), site_sig_message("alice", "Pay\nnow"));
    assert!(!is_site("alice\nPay"));
}
