// Fixed examples for the encoder and the tolerant decoder, including padding and skipped characters.
// Run: cargo test --release --test base64_forms
use jj_core::services::{base64_decode, base64_encode};

#[test]
fn bytes_have_one_text_and_come_back() {
    let cases: &[(&[u8], &str)] = &[
        (b"", ""),
        (b"f", "Zg=="),
        (b"fo", "Zm8="),
        (b"foo", "Zm9v"),
        (b"foob", "Zm9vYg=="),
        (b"fooba", "Zm9vYmE="),
        (b"foobar", "Zm9vYmFy"),
        (&[0xfb, 0xff, 0xbf], "+/+/"),
    ];
    for &(bytes, text) in cases {
        assert_eq!(base64_encode(bytes), text, "encoding {bytes:?} as {text:?}");
        assert_eq!(base64_decode(text), bytes, "decoding {text:?}");
    }
}

#[test]
fn the_url_alphabet_and_missing_padding_are_read() {
    let cases: &[(&str, &[u8])] = &[
        ("-_-_", &[0xfb, 0xff, 0xbf]),
        ("Zg", b"f"),
        ("Zm8", b"fo"),
        ("Zm9vYg", b"foob"),
    ];
    for &(text, bytes) in cases {
        assert_eq!(base64_decode(text), bytes, "decoding {text:?}");
    }
}

#[test]
fn the_reading_stops_at_the_first_equals_sign() {
    let cases: &[(&str, &[u8])] = &[
        ("Zg==Zm9v", b"f"),
        ("Zm9v=Zm9v", b"foo"),
        ("=Zm9v", b""),
    ];
    for &(text, bytes) in cases {
        assert_eq!(base64_decode(text), bytes, "decoding {text:?}");
    }
}

#[test]
fn other_characters_and_left_over_bits_are_skipped() {
    let cases: &[(&str, &[u8])] = &[
        ("Zm 9v", b"foo"),
        ("Zm9v\r\n", b"foo"),
        ("Zm!9.v", b"foo"),
        ("Zm\u{f6}9v", b"foo"),
        ("!!", b""),
        ("Z", b""),
        ("Zm9vY", b"foo"),
        ("Zh==", b"f"),
    ];
    for &(text, bytes) in cases {
        assert_eq!(base64_decode(text), bytes, "decoding {text:?}");
    }
}
