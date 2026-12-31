// Name bridge rules that need no network (issues #15, #16, #17, #25, #26): majority of several endpoints, how RPC replies are classified
// (malformed = unknown, never "no such name"), expiry, binding freshness (tombstones, optional age), signed shared tombstones (who may sign one,
// scope, forward only), the verified / unverified / suspended state and high-S EIP-191 signatures. Reading real or mock networks is covered by tests/e2e/bridge-*.mjs.
// Run: cargo test --release --test bridge_rules
use jj_core::bridge::*;
use jj_core::services::write_address;
use jj_core::wallet::account_from_seed;
use serde_json::{json, Value};

const UNR: Result<u32, &str> = Err("unreadable");

// ---------------------------------------------------------------- several endpoints: majority
#[test]
fn majority_of_all_configured_endpoints() {
    assert_eq!(majority(&[Ok(1u32)]), Ok(1), "a single endpoint decides alone");
    assert_eq!(majority(&[UNR]), UNR);
    assert_eq!(majority(&[Ok(1u32), Ok(1)]), Ok(1));
    assert_eq!(majority(&[Ok(1u32), Ok(2)]), UNR, "two endpoints that disagree: unknown");
    assert_eq!(majority(&[Ok(1u32), UNR]), UNR, "two endpoints, one down: no majority");
    assert_eq!(majority(&[Ok(1u32), Ok(2), Ok(1)]), Ok(1), "two of three agree");
    assert_eq!(majority(&[Ok(1u32), UNR, UNR]), UNR, "one answer of three is not a majority");
    assert_eq!(majority(&[Ok(1u32), Ok(2), Ok(3)]), UNR);
    assert_eq!(majority(&[Ok(1u32), Ok(1), Ok(2), Ok(2)]), UNR, "a tie is not a majority");
    assert_eq!(majority(&[Ok(None::<String>), Ok(None), Ok(Some("x".to_string()))]), Ok(None), "\"nothing\" is an answer like any other");
    assert_eq!(majority::<u32>(&[]), UNR);
}

#[test]
fn endpoint_option_parsing_and_single_endpoint_warning() {
    assert_eq!(endpoints("https://a.example, http://127.0.0.1:7990 ,https://a.example,ftp://x,,junk"), vec!["https://a.example".to_string(), "http://127.0.0.1:7990".to_string()]);
    assert!(endpoints("").is_empty());
    let c = BridgeConfig { eth_rpc: endpoints("https://a,https://b,https://c"), base_rpc: endpoints("https://s") };
    assert!(c.open_());
    let w = c.warnings();
    assert_eq!(w.len(), 1, "{:?}", w);
    assert!(w[0].contains("--base-rpc") && w[0].contains("single endpoint"));
    assert!(!BridgeConfig::default().open_() && BridgeConfig::default().warnings().is_empty());
}

#[test]
fn network_off_and_unknown_names_need_no_read() {
    let c = BridgeConfig::default();
    let signer = "0x0000000000000000000000000000000000000001";
    for name in ["test.eth", "x.base.eth", "x.kaia", "x.sol", "x.polygon"] { assert_eq!(check_owner(&c, name, signer), Err("bridge-off"), "{}", name); }
    assert_eq!(check_owner(&c, "alice.jj", signer), Err("name"));
    // names of other networks that are not in use: known as such, but nobody is asked whose they are, whatever endpoints there are
    let there = || endpoints("http://127.0.0.1:1");
    let all = BridgeConfig { eth_rpc: there(), base_rpc: there() };
    for (name, why) in [("x.sol", "bridge-off"), ("x.kaia", "bridge-off"), ("x.polygon", "bridge-off"), ("a.x.crypto", "bridge-off"), ("a.x.eth", "sub-name"), ("a.x.base.eth", "sub-name"), ("a.b.x.eth", "sub-name")] {
        assert!(is_bridge_name(name) && is_closed_name(name));
        assert_eq!(check_owner(&all, name, signer), Err(why), "{name}");
        // refused before a signature is looked at
        assert_eq!(bind_decode(&json!({ "isim": name })).err(), Some(why));
        assert_eq!(tomb_decode(&json!({ "isim": name })).err(), Some(why));
    }
    for name in ["x.eth", "x.base.eth"] { assert!(!is_closed_name(name)); assert_eq!(check_owner(&all, name, signer), Err("unreadable"), "{name} is asked for"); }
}

// ---------------------------------------------------------------- RPC replies: malformed or unexpected = unknown
#[test]
fn eth_call_replies_are_classified() {
    let word = "0x000000000000000000000000c0c0c0c0c0c0c0c0c0c0c0c0c0c0c0c0c0c0c0c0";
    assert_eq!(parse_eth_call(&json!({ "jsonrpc": "2.0", "id": 1, "result": word })), Ok(Some(word[2..].to_string())));
    assert_eq!(parse_eth_call(&json!({ "result": "0xABCD" })), Ok(Some("abcd".into())), "lowercased");
    assert_eq!(parse_eth_call(&json!({ "error": { "code": 3, "message": "execution reverted: ERC721: invalid token ID" } })), Ok(None), "a revert is a definite answer");
    assert_eq!(parse_eth_call(&json!({ "error": { "code": -32000, "message": "evm: execution reverted" } })), Ok(None), "Kaia's revert wording");
    assert_eq!(parse_eth_call(&json!({ "error": { "code": -32000, "message": "internal error" } })), Err("unreadable"));
    assert_eq!(parse_eth_call(&json!({ "jsonrpc": "2.0", "id": 1 })), Err("unreadable"), "no result");
    assert_eq!(parse_eth_call(&json!({ "result": null })), Err("unreadable"));
    assert_eq!(parse_eth_call(&json!({ "result": 5 })), Err("unreadable"));
    assert_eq!(parse_eth_call(&json!({ "result": "1234" })), Err("unreadable"), "no 0x");
    assert_eq!(parse_eth_call(&json!({ "result": "0x12g4" })), Err("unreadable"), "not hex");
    assert_eq!(parse_eth_call(&json!({ "result": "0x123" })), Err("unreadable"), "odd length");
}

#[test]
fn address_and_number_words() {
    assert_eq!(word_address(&format!("{}{}", "0".repeat(24), "ab".repeat(20))), Ok(Some(format!("0x{}", "ab".repeat(20)))));
    assert_eq!(word_address(&"0".repeat(64)), Ok(None), "zero address = nothing");
    assert_eq!(word_address("1234"), Err("unreadable"), "too short (\"short\" mock reply) is unknown, not \"no such name\"");
    assert_eq!(word_address(""), Err("unreadable"), "empty result (\"0x\") is unknown");
    assert_eq!(word_address(&"0".repeat(128)), Err("unreadable"), "too long");
    assert_eq!(word_address(&format!("{}{}", "1".repeat(24), "ab".repeat(20))), Err("unreadable"), "upper bytes set");
    assert_eq!(word_u64(&format!("{}{:016x}", "0".repeat(48), 0x94fbfbfdu64)), Ok(0x94fbfbfd));
    assert_eq!(word_u64(&format!("1{}", "0".repeat(63))), Ok(u64::MAX), "beyond u64: far future");
    assert_eq!(word_u64("1234"), Err("unreadable"));
}

#[test]
fn expiry_and_registrar_label() {
    assert_eq!(registrar_label("vitalik.eth", "eth"), Some("vitalik"));
    assert_eq!(registrar_label("pay.vitalik.eth", "eth"), None, "below a registered name");
    assert_eq!(registrar_label("jesse.base.eth", "base.eth"), Some("jesse"));
    assert_eq!((registrar_label("a.jesse.base.eth", "base.eth"), registrar_label("jesse.base.eth", "eth")), (None, None));
    assert_eq!(registrar_label("eth", "eth"), None);
    assert_eq!(registrar_label("xeth", "eth"), None);
    let now = 1_800_000_000u64;
    assert!(is_expired(0, now), "never registered at the registrar");
    assert!(is_expired(now, now) && is_expired(now - 1, now));
    assert!(!is_expired(now + 1, now) && !is_expired(u64::MAX, now));
}

#[test]
fn binding_freshness() {
    let now = 1_800_000_000_000i64;
    const MONTH: i64 = 30 * 86_400_000;
    assert_eq!(BIND_MAX_AGE_MS, 0, "no age limit by default: nodes must not disagree about old but valid bindings");
    let clock = Some((now, MONTH));
    assert_eq!(bind_fresh(now, None, None, clock), Ok(()));
    assert_eq!(bind_fresh(now + BIND_FUTURE_MS + 1, None, None, clock), Err("time"));
    assert_eq!(bind_fresh(now + BIND_FUTURE_MS, None, None, clock), Ok(()));
    assert_eq!(bind_fresh(now - 5, Some(now - 5), None, clock), Err("old-version"), "same time as the binding held");
    assert_eq!(bind_fresh(now - 10, Some(now - 5), None, clock), Err("old-version"));
    assert_eq!(bind_fresh(now - 1, Some(now - 5), None, clock), Ok(()), "newer replaces");
    // replay after an unbind: the older (superseded) record and even the last one are refused; a record signed after the removal is taken
    let (older, latest, removed) = (now - 3_000_000, now - 2_000_000, now - 1_000_000);
    assert_eq!(bind_fresh(older, None, Some(removed), clock), Err("tombstone"));
    assert_eq!(bind_fresh(latest, None, Some(removed), clock), Err("tombstone"));
    assert_eq!(bind_fresh(removed, None, Some(removed), clock), Err("tombstone"));
    assert_eq!(bind_fresh(removed + 1, None, Some(removed), clock), Ok(()));
    // optional maximum age (--bind-max-age); off by default: a year-old valid record with no tombstone is taken
    assert_eq!(bind_fresh(now - MONTH - 1, None, None, clock), Err("too-old"));
    assert_eq!(bind_fresh(now - MONTH, None, None, clock), Ok(()));
    assert_eq!(bind_fresh(now - 12 * MONTH, None, None, Some((now, BIND_MAX_AGE_MS))), Ok(()), "default: old but valid binding accepted (node joining later)");
    // the node's own file: no clock checks, but order and tombstones still apply
    assert_eq!(bind_fresh(1, None, None, None), Ok(()));
    assert_eq!(bind_fresh(1, None, Some(2), None), Err("tombstone"));
    assert_eq!(bind_fresh(3, Some(4), None, None), Err("old-version"));
}

#[test]
fn binding_state_after_failed_checks() {
    assert_eq!(BIND_FAIL_LIMIT, 6);
    assert_eq!(bind_state(0, 6), BindState::Verified);
    for n in 1..6 { assert_eq!(bind_state(n, 6), BindState::Unverified, "{} failures", n); }
    assert_eq!(bind_state(6, 6), BindState::Suspended);
    assert_eq!(bind_state(40, 6), BindState::Suspended);
    assert_eq!(bind_state(1, 0), BindState::Suspended, "a limit of 0 behaves as 1");
    assert_eq!((BindState::Verified.code(), BindState::Unverified.code(), BindState::Suspended.code()), ("dogrulandi", "dogrulanamiyor", "askida"));
}

// ---------------------------------------------------------------- signatures (#15, #16)
/// secp256k1 group order n, big-endian
const N: [u8; 32] = [0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xfe,
                     0xba, 0xae, 0xdc, 0xe6, 0xaf, 0x48, 0xa0, 0x3b, 0xbf, 0xd2, 0x5e, 0x8c, 0xd0, 0x36, 0x41, 0x41];
fn n_minus(s: &[u8]) -> Vec<u8> {
    let mut o = vec![0u8; 32];
    let mut borrow = 0i16;
    for i in (0..32).rev() {
        let mut d = N[i] as i16 - s[i] as i16 - borrow;
        borrow = if d < 0 { d += 256; 1 } else { 0 };
        o[i] = d as u8;
    }
    o
}

#[test]
fn high_s_eip191_signature_is_refused() {
    let secret = "4c0883a69102937d6231471b5dbb6204fe5129617082792ae468d01a3f362318";
    let address = eth_address(secret).unwrap();
    let text = bind_text("test.eth", "jj1example", 1_800_000_000_000);
    let sig = hex::decode(eth_sign(secret, &text).unwrap().trim_start_matches("0x")).unwrap();
    assert_eq!(eth_signer(&text, &hex::encode(&sig)).as_deref(), Some(address.as_str()), "the wallet's (low-S) signature is accepted");
    // the malleable twin: s' = n - s with the recovery bit flipped recovers the same key; it must be refused
    let mut twin = sig[..32].to_vec();
    twin.extend(n_minus(&sig[32..64]));
    twin.push(if sig[64] == 27 { 28 } else { 27 });
    assert_eq!(eth_signer(&text, &hex::encode(&twin)), None, "high-S signature refused");
    // known example (web3.js docs) still recovers
    let known = "0xb91467e570a6466aa9e9876cbcd013baba02900b8979d43fe208a4a4f339f5fd6007e74cd82e037b800186422fc2da167c747ef045e5d18a5f5d4300f8e1a0291c";
    assert_eq!(eth_signer("Some data", known).as_deref(), Some("0x2c7536e3605d9c16a7a3d7b1898e529396a65c23"));
}

// ---------------------------------------------------------------- signed tombstones (shared)
const ETH_SECRET: &str = "4c0883a69102937d6231471b5dbb6204fe5129617082792ae468d01a3f362318";
const ETH_OTHER: &str = "0101010101010101010101010101010101010101010101010101010101010101";
fn owner_tomb(secret: &str, name: &str, time: i64) -> serde_json::Value {
    json!({ "isim": name, "zaman": time, "imza": eth_sign(secret, &unbind_text(name, time)).unwrap() })
}

#[test]
fn owner_tombstone_signature_and_scope() {
    let owner = eth_address(ETH_SECRET).unwrap();
    let t = tomb_decode(&owner_tomb(ETH_SECRET, "test.eth", 5_000)).unwrap();
    assert_eq!((t.name_.as_str(), t.time_, t.by.clone()), ("test.eth", 5_000, TombBy::Owner(owner.clone())), "the signer is recovered; whether it owns the name is checked on the network");
    assert_eq!(t.key(), "test.eth");
    assert!(t.covers(5_000, "any") && t.covers(1, "other") && !t.covers(5_001, "any"), "covers every binding of the name up to its time, whatever JJ address");
    // a forged tombstone: signed by someone else -> decodes to that someone (then refused as not-owner on the network), never to the owner
    let forged = tomb_decode(&owner_tomb(ETH_OTHER, "test.eth", 5_000)).unwrap();
    assert_ne!(forged.by, TombBy::Owner(owner.clone()));
    // the owner's signature moved onto another name or another time does not verify as the owner
    let mut moved = owner_tomb(ETH_SECRET, "test.eth", 5_000);
    moved["isim"] = json!("other.eth");
    assert_ne!(tomb_decode(&moved).map(|t| t.by).ok(), Some(TombBy::Owner(owner.clone())));
    moved = owner_tomb(ETH_SECRET, "test.eth", 5_000);
    moved["zaman"] = json!(9_000);
    assert_ne!(tomb_decode(&moved).map(|t| t.by).ok(), Some(TombBy::Owner(owner.clone())));
    // a bind signature is not a tombstone signature (different text)
    let bind = json!({ "isim": "test.eth", "zaman": 5_000, "imza": eth_sign(ETH_SECRET, &bind_text("test.eth", "jj1x", 5_000)).unwrap() });
    assert_ne!(tomb_decode(&bind).map(|t| t.by).ok(), Some(TombBy::Owner(owner)));
    assert_eq!(tomb_decode(&json!({ "isim": "test.eth", "zaman": 5_000, "imza": "0x12" })).err(), Some("sig"));
    assert_eq!(tomb_decode(&json!({ "isim": "Test.eth", "zaman": 5_000, "imza": "" })).err(), Some("name"));
    assert_eq!(tomb_decode(&json!({ "isim": "test.eth", "zaman": 0, "imza": "" })).err(), Some("time"));
}

#[test]
fn jj_tombstone_is_scoped_to_its_own_binding() {
    let (target, stranger) = (account_from_seed([7; 32]), account_from_seed([8; 32]));
    let (jj_target, jj_stranger) = (write_address(&target.address).unwrap(), write_address(&stranger.address).unwrap());
    let bind = |jj: &str, time: i64| json!({ "isim": "test.eth", "adres": jj, "zaman": time, "imza": eth_sign(ETH_SECRET, &bind_text("test.eth", jj, time)).unwrap() });
    let tomb = |who: &jj_core::wallet::Account, jj: &str, time: i64, b: serde_json::Value| json!({ "isim": "test.eth", "adres": jj, "zaman": time, "imza": who.sign_(unbind_text_jj("test.eth", jj, time).as_bytes()), "bag": b });
    // the bound JJ address removes its own binding
    let t = tomb_decode(&tomb(&target, &jj_target, 9_000, bind(&jj_target, 8_000))).unwrap();
    assert_eq!(t.by, TombBy::Jj { address: target.address.clone(), bind_signer: eth_address(ETH_SECRET).unwrap(), bind_time: 8_000 });
    assert_eq!(t.key(), format!("test.eth|{}", target.address));
    assert!(t.covers(8_000, &target.address) && t.covers(9_000, &target.address));
    assert!(!t.covers(8_000, &stranger.address), "never covers a binding that points to another JJ address");
    assert!(!t.covers(9_001, &target.address));
    // forged: signed by another JJ key for the target's address -> sig
    assert_eq!(tomb_decode(&tomb(&stranger, &jj_target, 9_000, bind(&jj_target, 8_000))).err(), Some("sig"));
    // a stranger's own tombstone with a record pointing at the target (not at itself) -> bind
    assert_eq!(tomb_decode(&tomb(&stranger, &jj_stranger, 9_000, bind(&jj_target, 8_000))).err(), Some("bind"));
    // the attached record must be older than or equal to the tombstone, for the same name, and genuinely signed
    assert_eq!(tomb_decode(&tomb(&target, &jj_target, 7_000, bind(&jj_target, 8_000))).err(), Some("bind"));
    let mut other_name = bind(&jj_target, 8_000);
    other_name["isim"] = json!("other.eth");
    assert_eq!(tomb_decode(&tomb(&target, &jj_target, 9_000, other_name)).err(), Some("bind"));
    assert_eq!(tomb_decode(&tomb(&target, &jj_target, 9_000, json!(null))).err(), Some("bind"), "no attached record: refused (prevents flooding with tombstones for arbitrary names)");
    // the owner form and the JJ form never share a key
    assert_ne!(t.key(), tomb_decode(&owner_tomb(ETH_SECRET, "test.eth", 9_000)).unwrap().key());
}

#[test]
fn tombstones_only_move_forward() {
    let now = 1_800_000_000_000i64;
    assert_eq!(tomb_fresh(now, None, Some(now)), Ok(()));
    assert_eq!(tomb_fresh(now - 10, Some(now), Some(now)), Err("old-version"), "an older tombstone never replaces a newer one");
    assert_eq!(tomb_fresh(now, Some(now), Some(now)), Err("old-version"));
    assert_eq!(tomb_fresh(now + 1, Some(now), Some(now)), Ok(()));
    assert_eq!(tomb_fresh(now + BIND_FUTURE_MS + 1, None, Some(now)), Err("time"), "a far-future tombstone could lock a later owner out");
    assert_eq!(tomb_fresh(5, Some(9), None), Err("old-version"), "also when reloading the node's own file");
    // a binding is accepted only if newer than the latest tombstone covering it
    assert_eq!(bind_fresh(now - 1, None, Some(now), Some((now, 0))), Err("tombstone"), "replay of the deleted binding's old signature");
    assert_eq!(bind_fresh(now + 1, None, Some(now), Some((now + 1, 0))), Ok(()), "signed after the removal");
}

// ---------------------------------------------------------------- who holds an ENS-style name
/// Another network as these contracts show it: "contract|function|argument" -> a 32-byte word. What is not there is answered with zero; "revert" reverts
struct OtherNetwork(std::sync::Arc<std::sync::Mutex<std::collections::HashMap<String, String>>>, String);
impl OtherNetwork {
    fn new() -> OtherNetwork {
        use std::io::{Read, Write};
        let l = std::net::TcpListener::bind("127.0.0.1:0").unwrap();
        let (url, table) = (format!("http://{}", l.local_addr().unwrap()), std::sync::Arc::new(std::sync::Mutex::new(std::collections::HashMap::<String, String>::new())));
        let there = table.clone();
        std::thread::spawn(move || for mut c in l.incoming().flatten() {
            let (mut q, mut part) = (Vec::new(), [0u8; 4096]);
            let body = loop {
                match c.read(&mut part) { Ok(n) if n > 0 => q.extend_from_slice(&part[..n]), _ => break None }
                let Some(i) = q.windows(4).position(|w| w == b"\r\n\r\n") else { continue };
                if let Ok(v) = serde_json::from_slice::<Value>(&q[i + 4..]) { break Some(v); }
            };
            let Some(body) = body else { continue };
            let (to, data) = (body["params"][0]["to"].as_str().unwrap().to_lowercase(), body["params"][0]["data"].as_str().unwrap().to_string());
            let answer = match there.lock().unwrap().get(&format!("{to}|{data}")).map(String::as_str) {
                Some("revert") => json!({ "error": { "code": 3, "message": "execution reverted" } }),
                // a whole answer of several words, or one word
                Some(w) if w.len() > 64 => json!({ "result": format!("0x{w}") }),
                w => json!({ "result": format!("0x{:0>64}", w.unwrap_or("0")) }),
            }.to_string();
            let _ = c.write_all(format!("HTTP/1.1 200 OK\r\nContent-Length: {}\r\nConnection: close\r\n\r\n{}", answer.len(), answer).as_bytes());
        });
        OtherNetwork(table, url)
    }
    fn set(&self, to: &str, function: &str, argument: [u8; 32], word: &str) {
        self.0.lock().unwrap().insert(format!("{}|0x{}{}", to.to_lowercase(), hex::encode(&keccak(function.as_bytes())[..4]), hex::encode(argument)), word.trim_start_matches("0x").to_string());
    }
    fn ends(&self, of: &EnsStyle, label: &str, at: u64) { self.set(of.registrar, "nameExpires(uint256)", keccak(label.as_bytes()), &format!("{at:x}")); }
    fn token(&self, of: &EnsStyle, label: &str, owner: &str) { self.set(of.registrar, "ownerOf(uint256)", keccak(label.as_bytes()), owner); }
    /// version 2 of ENS: status (0 available, 1 reserved, 2 registered), end, latest owner
    fn state(&self, label: &str, status: u64, end: u64, owner: &str) {
        let number = keccak(label.as_bytes());
        self.set(ENS_ETH_REGISTRY, "getState(uint256)", number, &format!("{status:064x}{end:064x}{:0>64}{}{}", owner.trim_start_matches("0x"), hex::encode(number), hex::encode(number)));
    }
    fn wrapped(&self, name: &str, owner: &str) { self.set(ENS_NAME_WRAPPER, "ownerOf(uint256)", ens_namehash(name), owner); }
    fn look(&self, of: &EnsStyle, name: &str, signer: &str) -> Result<Verdict, &'static str> { ens_style_check(&[self.1.clone()], of, name, signer, NOW) }
}
const NOW: u64 = 1_800_000_000;
const SELLER: &str = "0x1111111111111111111111111111111111111111";
const BUYER: &str = "0x2222222222222222222222222222222222222222";

/// A sale moves the token and nothing else: the registry, which still names the seller, is not asked (the stand-in would answer with nobody)
#[test]
fn after_a_plain_sale_the_buyer_holds_the_name_and_not_the_seller() {
    for of in [ENS, BASENAMES] {
        let (n, name) = (OtherNetwork::new(), format!("ayse.{}", of.root));
        n.state("ayse", 1, NOW + 5000, "");
        assert_eq!(n.look(&of, &name, SELLER), Ok(Verdict::NoName), "never registered");
        n.ends(&of, "ayse", NOW + 1000);
        n.token(&of, "ayse", SELLER);
        assert_eq!((n.look(&of, &name, SELLER), n.look(&of, &name, BUYER)), (Ok(Verdict::Owner), Ok(Verdict::NotOwner)));
        n.token(&of, "ayse", BUYER);
        assert_eq!((n.look(&of, &name, SELLER), n.look(&of, &name, BUYER)), (Ok(Verdict::NotOwner), Ok(Verdict::Owner)), "{name}");
    }
}
#[test]
fn a_wrapped_name_belongs_to_the_one_the_wrapper_names() {
    let n = OtherNetwork::new();
    n.state("ayse", 1, NOW + 5000, "");
    n.ends(&ENS, "ayse", NOW + 1000);
    n.token(&ENS, "ayse", ENS_NAME_WRAPPER);
    assert_eq!(n.look(&ENS, "ayse.eth", SELLER), Ok(Verdict::NoName), "the wrapper names nobody");
    n.wrapped("ayse.eth", SELLER);
    assert_eq!((n.look(&ENS, "ayse.eth", SELLER), n.look(&ENS, "ayse.eth", BUYER)), (Ok(Verdict::Owner), Ok(Verdict::NotOwner)));
}
/// After the end only the holder can renew for 90 days, and the registrar names nobody in that time
#[test]
fn an_ended_name_is_not_settled_for_ninety_days_and_then_gone() {
    let n = OtherNetwork::new();
    n.state("ayse", 1, NOW + 5000, "");
    n.token(&ENS, "ayse", "revert");
    for (at, is) in [(NOW, Verdict::Unsettled), (NOW - 90 * 86_400 + 1, Verdict::Unsettled), (NOW - 90 * 86_400, Verdict::Expired)] {
        n.ends(&ENS, "ayse", at);
        assert_eq!(n.look(&ENS, "ayse.eth", SELLER), Ok(is), "{at}");
    }
    n.ends(&ENS, "ayse", NOW + 1);
    assert_eq!(n.look(&ENS, "ayse.eth", SELLER), Err("unreadable"), "a name that has not ended has a token");
}
/// Version 2 of ENS: a name that moved there leaves a token behind in version 1, which says nothing about it any more
#[test]
fn a_name_in_the_second_version_of_ens_belongs_to_the_owner_there() {
    let n = OtherNetwork::new();
    n.ends(&ENS, "ayse", NOW + 1000);
    n.token(&ENS, "ayse", SELLER);
    n.state("ayse", 1, NOW + 5000, "");
    assert_eq!((n.look(&ENS, "ayse.eth", SELLER), n.look(&ENS, "ayse.eth", BUYER)), (Ok(Verdict::Owner), Ok(Verdict::NotOwner)), "not moved yet");
    n.state("ayse", 2, NOW + 5000, BUYER);
    assert_eq!((n.look(&ENS, "ayse.eth", SELLER), n.look(&ENS, "ayse.eth", BUYER)), (Ok(Verdict::NotOwner), Ok(Verdict::Owner)), "moved");
    // registered there and never known to version 1
    n.state("yeni", 2, NOW + 5000, BUYER);
    assert_eq!((n.look(&ENS, "yeni.eth", SELLER), n.look(&ENS, "yeni.eth", BUYER)), (Ok(Verdict::NotOwner), Ok(Verdict::Owner)));
    // available: what version 1 still says does not count
    n.state("ayse", 0, 0, "");
    assert_eq!(n.look(&ENS, "ayse.eth", SELLER), Ok(Verdict::NoName));
    for (end, owner, is) in [(NOW, BUYER, Verdict::Unsettled), (NOW - 28 * 86_400 + 1, BUYER, Verdict::Unsettled), (NOW - 28 * 86_400, BUYER, Verdict::Expired), (NOW, "", Verdict::Unsettled), (NOW - 28 * 86_400 + 1, "", Verdict::Unsettled), (NOW - 28 * 86_400, "", Verdict::Expired)] {
        n.state("ayse", 0, end, owner);
        for who in [SELLER, BUYER] { assert_eq!(n.look(&ENS, "ayse.eth", who), Ok(is), "{end} {owner}"); }
    }
    // Basenames has contracts of its own
    n.ends(&BASENAMES, "ayse", NOW + 1000);
    n.token(&BASENAMES, "ayse", SELLER);
    assert_eq!(n.look(&BASENAMES, "ayse.base.eth", SELLER), Ok(Verdict::Owner));
}
/// A contract as the owner is not asked whom it belongs to, whatever it would say
#[test]
fn a_contract_that_claims_an_owner_is_not_believed() {
    let (n, account) = (OtherNetwork::new(), "0x3333333333333333333333333333333333333333");
    n.0.lock().unwrap().insert(format!("{account}|0x{}", hex::encode(&keccak(b"owner()")[..4])), SELLER.trim_start_matches("0x").to_string());
    n.state("ayse", 2, NOW + 5000, account);
    assert_eq!(n.look(&ENS, "ayse.eth", SELLER), Ok(Verdict::NotOwner));
}
#[test]
fn an_unexpected_answer_of_the_second_version_is_unknown() {
    let word = |n: u64| format!("{n:064x}");
    assert_eq!(ens_state(&[word(2), word(7), format!("{:0>64}", &BUYER[2..]), word(0), word(0)].concat()), Ok((2, 7, Some(BUYER.to_string()))));
    for bad in [String::new(), word(1), [word(1), word(7), word(0), word(0)].concat(), [word(3), word(7), word(0), word(0), word(0)].concat(), [word(2), word(7), "f".repeat(64), word(0), word(0)].concat()] { assert_eq!(ens_state(&bad), Err("unreadable"), "{bad}"); }
    let n = OtherNetwork::new();
    n.ends(&ENS, "ayse", NOW + 1000);
    n.token(&ENS, "ayse", SELLER);
    assert_eq!(n.look(&ENS, "ayse.eth", SELLER), Err("unreadable"), "one word instead of five");
    n.state("ayse", 2, NOW + 5000, "");
    assert_eq!(n.look(&ENS, "ayse.eth", SELLER), Err("unreadable"), "registered to nobody");
}
