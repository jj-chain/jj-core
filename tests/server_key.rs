// Checks how a peer's address becomes a server key.
// Run: cargo test --release --test server_key
use jj_core::names::server;

fn check(cases: &[(&str, &str)]) {
    for &(address, key) in cases {
        assert_eq!(server(address), key, "address: {address:?}");
    }
}

#[test]
fn the_scheme_and_the_path_do_not_belong_to_the_key() {
    check(&[
        ("peer.example:7801", "peer.example:7801"),
        ("http://peer.example:7801", "peer.example:7801"),
        ("http://peer.example:7801/", "peer.example:7801"),
        ("http://peer.example:7801/tip", "peer.example:7801"),
        ("peer.example:7801/tip", "peer.example:7801"),
    ]);
}

#[test]
fn capital_letters_and_zeros_before_the_port_make_no_difference() {
    check(&[
        ("http://PEER.Example:7801", "peer.example:7801"),
        ("http://peer.example:07801", "peer.example:7801"),
        ("PEER.EXAMPLE:0007801", "peer.example:7801"),
        ("http://[2001:DB8::1]:07801", "[2001:db8::1]:7801"),
    ]);
}

#[test]
fn an_ip_address_is_kept_as_it_is_written() {
    check(&[
        ("http://192.0.2.1:7801", "192.0.2.1:7801"),
        ("http://[2001:db8::1]:7801/", "[2001:db8::1]:7801"),
    ]);
}

#[test]
fn a_text_without_a_usable_port_keeps_what_stands_there() {
    check(&[
        ("http://peer.example", "peer.example"),
        ("http://peer.example:", "peer.example:"),
        ("http://peer.example:65535", "peer.example:65535"),
        ("http://peer.example:65536", "peer.example:65536"),
        ("http://peer.example:065536", "peer.example:065536"),
        ("http://peer.example:port", "peer.example:port"),
        ("http://[2001:db8::1]", "[2001:db8::1]"),
        ("", ""),
    ]);
}
