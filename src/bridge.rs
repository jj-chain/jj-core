//! NAME BRIDGE: binds a name from another network to a JJ address. Networks: Ethereum (.eth, ENS) and Base (.base.eth, Basenames).
//! Names of any other network (.sol, .kaia, those of Unstoppable Domains and so on) are recognized, but not read and not used, see `is_closed_name`.
//! Scheme (same pattern as the mailbox signature):
//!   1) the name owner signs this text with their own wallet: "JJ baglama / isim / adres / zaman" (the wallet's "sign message" dialog, EIP-191);
//!   2) the node recovers the signer address from the signature and reads on the other network who holds the name NOW; if they match, the binding is valid;
//!   3) if the name changes hands the binding drops (the owner is re-read periodically).
//! To hold a name means: to own its token at the registrar (for a wrapped .eth name: at the NameWrapper), as long as the name has not ended.
//! Only the registered name itself is taken, not a name below it (`pay.ayse.eth`): whoever holds the registered one can take that back at any time.
//! Every read goes to all configured endpoints of that network; an answer counts only when a majority of them agree (`majority`).
//! A failed, malformed or unexpected reply is "unreadable" (unknown), never "no such name": the node keeps the binding and counts the failure.
//! Nothing is written to the chain, no Ethereum gas is paid, no money moves. The same signature method works for every name system
//! with Ethereum-style addresses; only the "read the name's address" part is written separately for each.
use crate::services::read_address;
use secp256k1::ecdsa::{RecoverableSignature, RecoveryId};
use secp256k1::{Message, PublicKey, Secp256k1, SecretKey};
use serde_json::{json, Value};
use sha3::{Digest, Keccak256};
use std::io::{Read, Write};
use std::net::{TcpStream, ToSocketAddrs};
use std::time::Duration;

/// ENS registry (Ethereum mainnet; for the test tool, see `ens_style_check`). Source: docs.ens.domains/learn/deployments
pub const ENS_REGISTRY: &str = "0x00000000000C2E074eC69A0dFb2997BA6C7d2e1e";
/// Basenames registry (Base mainnet; same layout as ENS). Source: github.com/base/basenames README, "Base Mainnet"
pub const BASE_REGISTRY: &str = "0xb94704422c2a1e396835a571837aa5ae53285a95";
/// ENS .eth base registrar (ERC-721, `nameExpires(uint256 labelhash)`) and NameWrapper (ERC-1155, `ownerOf(uint256 node)`), Ethereum mainnet.
/// Source: docs.ens.domains/learn/deployments; checked on chain 12.12.2026: ENS registry `owner(namehash("eth"))` is the base registrar,
/// `nameExpires(labelhash("vitalik"))` answers a date in 2049, the NameWrapper's `name()` is "NameWrapper".
pub const ENS_BASE_REGISTRAR: &str = "0x57f1887a8BF19b14fC0dF6Fd9B2acc9Af147eA85";
pub const ENS_NAME_WRAPPER: &str = "0xD4416b13d2b3a9aBae7AcD5D6C2BbDBE25686401";
/// ENS version 2: the registry of .eth names (Ethereum mainnet, `getState(uint256 labelhash)`). Names registered since it opened, and those whose holders moved
/// them, are only there. Source: docs.ens.domains/learn/deployments, read on 29.12.2026; its code there is verified as `PermissionedRegistry` of github.com/ensdomains/contracts-v2.
pub const ENS_ETH_REGISTRY: &str = "0xf60aba43e1f7f3dab1186ff03b561401c9df85e2";
/// Basenames base registrar (Base mainnet; ENS-style `nameExpires(uint256 labelhash)`). Source: github.com/base/basenames README, "Base Mainnet";
/// checked on chain 12.12.2026: Basenames registry `owner(namehash("base.eth"))` is this contract and `nameExpires(labelhash("jesse"))` answers a date.
/// Basenames has no NameWrapper: the registry owner is the holder.
pub const BASE_REGISTRAR: &str = "0x03c4738Ee98aE44591e1A4A4F3CaB6641d95DD9a";
/// An answer that cannot be trusted (network error, malformed or unexpected reply, endpoints disagree): the binding is NOT dropped.
pub const UNREADABLE: &str = "unreadable";

pub fn keccak(v: &[u8]) -> [u8; 32] {
    Keccak256::digest(v).into()
}
/// Hash signed in a wallet's "sign message" dialog (EIP-191): keccak("\x19Ethereum Signed Message:\n" + length + message)
pub fn eth_message_hash(message: &str) -> [u8; 32] {
    let mut v = format!("\x19Ethereum Signed Message:\n{}", message.len()).into_bytes();
    v.extend_from_slice(message.as_bytes());
    keccak(&v)
}
fn public_address(a: &PublicKey) -> String {
    format!("0x{}", hex::encode(&keccak(&a.serialize_uncompressed()[1..])[12..]))
}
/// Signer's Ethereum address recovered from the signature (0x + 40 lowercase hex). Signature: 65 bytes (r, s, v), hex with or without 0x.
/// Half the secp256k1 group order. A signature with s above it is the "high-S" twin of a valid one (EIP-2); wallets never make it, so it is refused.
const SECP256K1_HALF_N: [u8; 32] = [0x7f, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
                                    0x5d, 0x57, 0x6e, 0x73, 0x57, 0xa4, 0x50, 0x1d, 0xdf, 0xe9, 0x2f, 0x46, 0x68, 0x1b, 0x20, 0xa0];
pub fn eth_signer(message: &str, sig_hex: &str) -> Option<String> {
    let b = hex::decode(sig_hex.strip_prefix("0x").unwrap_or(sig_hex)).ok()?;
    if b.len() != 65 { return None; }
    if b[32..64] > SECP256K1_HALF_N[..] { return None; }         // high-S (malleable) signature
    let v = match b[64] { 27 | 28 => b[64] - 27, 0 | 1 => b[64], _ => return None };
    let sig = RecoverableSignature::from_compact(&b[..64], RecoveryId::from_i32(v as i32).ok()?).ok()?;
    let hash_ = Message::from_slice(&eth_message_hash(message)).ok()?;
    Some(public_address(&Secp256k1::new().recover_ecdsa(&hash_, &sig).ok()?))
}
/// (for tests) Ethereum address of a secret key
pub fn eth_address(secret_hex: &str) -> Option<String> {
    let g = SecretKey::from_slice(&hex::decode(secret_hex.strip_prefix("0x").unwrap_or(secret_hex)).ok()?).ok()?;
    Some(public_address(&PublicKey::from_secret_key(&Secp256k1::new(), &g)))
}
/// (for tests) signs a message the way a wallet does: 0x + r + s + v (27/28)
pub fn eth_sign(secret_hex: &str, message: &str) -> Option<String> {
    let g = SecretKey::from_slice(&hex::decode(secret_hex.strip_prefix("0x").unwrap_or(secret_hex)).ok()?).ok()?;
    let (no, rs) = Secp256k1::new().sign_ecdsa_recoverable(&Message::from_slice(&eth_message_hash(message)).ok()?, &g).serialize_compact();
    Some(format!("0x{}{:02x}", hex::encode(rs), 27 + no.to_i32()))
}

// ---------------------------------------------------------------- .eth names (ENS)
fn parts_ok(parts: &[&str]) -> bool {
    parts.iter().all(|p| (1..=63).contains(&p.len()) && p.bytes().all(|c| c.is_ascii_lowercase() || c.is_ascii_digit() || c == b'-'))
}
/// The labels before `.root`, if there are any and all are of the accepted form: lowercase letters, digits, hyphen; the whole name at most 100 characters
fn labels_before<'a>(name_: &'a str, root: &str) -> Option<Vec<&'a str>> {
    let l: Vec<&str> = name_.strip_suffix(root)?.strip_suffix('.')?.split('.').collect();
    (name_.len() <= 100 && parts_ok(&l)).then_some(l)
}
/// A name registered in ENS: one label and `.eth`. (.base.eth is read separately.)
pub fn is_eth_name(name_: &str) -> bool { registrar_label(name_, "eth").is_some() }
/// A name registered in Basenames: one label and `.base.eth`; read on Base
pub fn is_base_name(name_: &str) -> bool { registrar_label(name_, "base.eth").is_some() }
/// The label that is registered: `ayse` of `ayse.eth`. None for a name below a registered one
pub fn registrar_label<'a>(name_: &'a str, root: &str) -> Option<&'a str> { labels_before(name_, root).filter(|l| l.len() == 1).map(|l| l[0]) }
/// The name's node hash in ENS (EIP-137 "namehash")
pub fn ens_namehash(name_: &str) -> [u8; 32] {
    let mut d = [0u8; 32];
    for tag in name_.rsplit('.').filter(|e| !e.is_empty()) {
        let mut v = d.to_vec();
        v.extend_from_slice(&keccak(tag.as_bytes()));
        d = keccak(&v);
    }
    d
}
fn selector(sig: &str) -> String {
    hex::encode(&keccak(sig.as_bytes())[..4])
}

// ---------------------------------------------------------------- reading Ethereum (JSON-RPC, eth_call)
fn parse_parts(v: &[u8]) -> Option<Vec<u8>> {
    let (mut o, mut i) = (Vec::new(), 0usize);
    loop {
        let last_ = v.get(i..)?.windows(2).position(|w| w == b"\r\n")? + i;
        let height = usize::from_str_radix(String::from_utf8_lossy(&v[i..last_]).split(';').next()?.trim(), 16).ok()?;
        if height == 0 { return Some(o); }
        let start = last_ + 2;
        o.extend_from_slice(v.get(start..start + height)?);
        i = start + height + 2;
    }
}
/// sends JSON to an http:// or https:// URL (empty body = read only: GET), returns the response body
pub(crate) fn send_json(url: &str, body: &str, duration_ms: u64) -> Option<Vec<u8>> {
    let (safe, remaining) = match (url.strip_prefix("https://"), url.strip_prefix("http://")) { (Some(k), _) => (true, k), (_, Some(k)) => (false, k), _ => return None };
    let (server, path_) = match remaining.find('/') { Some(i) => (&remaining[..i], &remaining[i..]), None => (remaining, "/") };
    let name = server.split(':').next()?;
    let target = if server.contains(':') { server.to_string() } else { format!("{}:{}", server, if safe { 443 } else { 80 }) };
    let duration = Duration::from_millis(duration_ms);
    let tcp = TcpStream::connect_timeout(&target.to_socket_addrs().ok()?.next()?, duration).ok()?;
    tcp.set_read_timeout(Some(duration)).ok()?;
    tcp.set_write_timeout(Some(duration)).ok()?;
    let request = format!("{} {} HTTP/1.1\r\nHost: {}\r\nContent-Type: application/json\r\nAccept: application/json\r\nUser-Agent: jj-node\r\nContent-Length: {}\r\nConnection: close\r\n\r\n{}", if body.is_empty() { "GET" } else { "POST" }, path_, server, body.len(), body);
    let mut response = Vec::new();
    let mut buffer = [0u8; 8192];
    if safe {
        let mut b = native_tls::TlsConnector::new().ok()?.connect(name, tcp).ok()?;
        b.write_all(request.as_bytes()).ok()?;
        loop { match b.read(&mut buffer) { Ok(0) | Err(_) => break, Ok(n) => response.extend_from_slice(&buffer[..n]) } }
    } else {
        let mut b = tcp;
        b.write_all(request.as_bytes()).ok()?;
        loop { match b.read(&mut buffer) { Ok(0) | Err(_) => break, Ok(n) => response.extend_from_slice(&buffer[..n]) } }
    }
    let separator = response.windows(4).position(|w| w == b"\r\n\r\n")?;
    let start = String::from_utf8_lossy(&response[..separator]).to_ascii_lowercase();
    let body = response[separator + 4..].to_vec();
    if start.contains("transfer-encoding: chunked") { parse_parts(&body) } else { Some(body) }
}
/// Classifies one JSON-RPC `eth_call` answer. Ok(Some(hex)): a result (lowercase hex without 0x) · Ok(None): the call reverted ·
/// Err: anything else (an error that is not a revert, no result, a result that is not hex): unknown, never "no such name".
pub fn parse_eth_call(v: &Value) -> Result<Option<String>, &'static str> {
    if let Some(r) = v.get("result").filter(|r| !r.is_null()) {
        let h = r.as_str().and_then(|r| r.strip_prefix("0x")).ok_or(UNREADABLE)?;
        if h.len() % 2 != 0 || !h.bytes().all(|c| c.is_ascii_hexdigit()) { return Err(UNREADABLE); }
        return Ok(Some(h.to_ascii_lowercase()));
    }
    let e = &v["error"];
    let reverted = e["code"].as_i64() == Some(3) || e["message"].as_str().map(|m| m.to_lowercase().contains("revert")).unwrap_or(false);
    if reverted { Ok(None) } else { Err(UNREADABLE) }
}
/// Reads a contract from ONE endpoint (spends nothing). Same answers as `parse_eth_call`; Err also when the endpoint cannot be reached.
fn eth_read_one(rpc: &str, to: &str, data: &str) -> Result<Option<String>, &'static str> {
    let request = json!({ "jsonrpc": "2.0", "id": 1, "method": "eth_call", "params": [{ "to": to, "data": format!("0x{}", data) }, "latest"] }).to_string();
    let v: Value = send_json(rpc, &request, 8000).and_then(|g| serde_json::from_slice(&g).ok()).ok_or(UNREADABLE)?;
    parse_eth_call(&v)
}
/// Majority of the endpoints' answers: an answer counts only when MORE than half of ALL configured endpoints gave exactly that answer
/// (one endpoint: its answer; two: both must agree; three: two of three). Failed answers count against the majority. Otherwise "unreadable".
pub fn majority<T: PartialEq + Clone>(answers: &[Result<T, &'static str>]) -> Result<T, &'static str> {
    let n = answers.len();
    for a in answers.iter().flatten() {
        if answers.iter().filter(|b| b.as_ref().ok() == Some(a)).count() * 2 > n { return Ok(a.clone()); }
    }
    Err(UNREADABLE)
}
/// Runs the same read against every endpoint of a network (in parallel, so one hanging endpoint costs one timeout) and takes the majority.
fn ask_all<T: PartialEq + Clone + Send>(rpcs: &[String], read: impl Fn(&str) -> Result<T, &'static str> + Sync) -> Result<T, &'static str> {
    match rpcs.len() {
        0 => Err("bridge-off"),
        1 => majority(&[read(&rpcs[0])]),
        _ => {
            let answers: Vec<Result<T, &'static str>> = std::thread::scope(|s| {
                let read = &read;
                let handles: Vec<_> = rpcs.iter().map(|r| s.spawn(move || read(r))).collect();
                handles.into_iter().map(|h| h.join().unwrap_or(Err(UNREADABLE))).collect()
            });
            majority(&answers)
        }
    }
}
/// Reads a contract from all endpoints of a network; the majority answer (see `parse_eth_call` for its meaning).
fn eth_read(rpcs: &[String], to: &str, data: &str) -> Result<Option<String>, &'static str> {
    ask_all(rpcs, |r| eth_read_one(r, to, data))
}
/// A 32-byte word holding an address. Ok(Some(0x + 40 lowercase hex)) · Ok(None): zero (no address) · Err: not a 32-byte word, or its upper 12 bytes are set
pub fn word_address(w: &str) -> Result<Option<String>, &'static str> {
    if w.len() != 64 || !w.bytes().all(|c| c.is_ascii_hexdigit()) || !w[..24].bytes().all(|x| x == b'0') { return Err(UNREADABLE); }
    if w[24..].bytes().all(|x| x == b'0') { Ok(None) } else { Ok(Some(format!("0x{}", w[24..].to_ascii_lowercase()))) }
}
/// A 32-byte word holding a number (an expiry time in seconds). Larger than u64: u64::MAX. Err: not a 32-byte word.
pub fn word_u64(w: &str) -> Result<u64, &'static str> {
    if w.len() != 64 || !w.bytes().all(|c| c.is_ascii_hexdigit()) { return Err(UNREADABLE); }
    if !w[..48].bytes().all(|x| x == b'0') { return Ok(u64::MAX); }
    u64::from_str_radix(&w[48..], 16).map_err(|_| UNREADABLE)
}
/// Reads an address-valued function. `revert_is_none`: a revert means "nothing" (ERC-721 ownerOf of a token that does not exist, a resolver without
/// an address); otherwise a revert is unexpected (registries and the NameWrapper never revert on these reads) and counts as unreadable.
fn read_address_call(rpcs: &[String], to: &str, data: &str, revert_is_none: bool) -> Result<Option<String>, &'static str> {
    match eth_read(rpcs, to, data)? { Some(w) => word_address(&w), None if revert_is_none => Ok(None), None => Err(UNREADABLE) }
}
/// Outcome of checking whether a name belongs to a signer today
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Verdict {
    /// the signer holds the name
    Owner,
    /// the name exists but someone else holds it
    NotOwner,
    /// no such name
    NoName,
    /// the name's registration has ended (ENS-style names only)
    Expired,
    /// the name has ended, and for a time (`GRACE_SECS`, `GRACE_SECS_V2`) only its holder can renew it. Nobody can bind it, and a binding is not used until it is renewed;
    /// nothing is removed
    Unsettled,
}
/// An ENS-style name system: base registrar (tokens and their end) and, for ENS, the NameWrapper and the registry of version 2 (`after`), which is asked first.
pub struct EnsStyle { pub registrar: &'static str, pub wrapper: Option<&'static str>, pub after: Option<&'static str>, pub root: &'static str }
pub const ENS: EnsStyle = EnsStyle { registrar: ENS_BASE_REGISTRAR, wrapper: Some(ENS_NAME_WRAPPER), after: Some(ENS_ETH_REGISTRY), root: "eth" };
pub const BASENAMES: EnsStyle = EnsStyle { registrar: BASE_REGISTRAR, wrapper: None, after: None, root: "base.eth" };
/// Whether an expiry time (seconds) has passed
pub fn is_expired(expires: u64, now_secs: u64) -> bool { expires <= now_secs }
pub fn now_secs() -> u64 { std::time::SystemTime::now().duration_since(std::time::UNIX_EPOCH).map(|d| d.as_secs()).unwrap_or(0) }
/// So long after its end a name can still be renewed by its holder and by nobody else: 90 days in the registrars of .eth and .base.eth,
/// 28 in version 2 of ENS (`GRACE_PERIOD` of its ETHRegistrar)
pub const GRACE_SECS: u64 = 90 * 86_400;
pub const GRACE_SECS_V2: u64 = 28 * 86_400;
/// `getState` in version 2 of ENS: status, end and latest owner of a name (the last two words, token and access numbers, are not needed)
pub fn ens_state(words: &str) -> Result<(u64, u64, Option<String>), &'static str> {
    if words.len() != 5 * 64 { return Err(UNREADABLE); }
    let status = word_u64(&words[..64])?;
    if status > 2 { return Err(UNREADABLE); }
    Ok((status, word_u64(&words[64..128])?, word_address(&words[128..192])?))
}
/// What the contracts say of a registered name: whose it is, and when it ends at the contract that decides
#[derive(Clone, Debug, PartialEq, Eq)]
pub struct Found {
    pub whose: Whose,
    pub end: u64,
    /// the registry of version 2 decides
    pub second: bool,
}
#[derive(Clone, Debug, PartialEq, Eq)]
pub enum Whose { Held(String), NoName, Expired, Unsettled }
/// Who holds a registered name: the owner of its token at the registrar (`ownerOf`), through the NameWrapper if that holds the token.
/// The whole rule, step by step: PROTOCOL.md, "Names of other networks".
/// A sale moves the token and nothing else. The registry's owner follows only when the new holder takes the entry over, which only they can do, and the address
/// record says where the name points, not whose it is: neither is asked.
/// A definite "no" is returned as soon as it is known; any unreadable step makes the whole answer unreadable.
pub fn ens_style_find(rpcs: &[String], system: &EnsStyle, name_: &str, now: u64) -> Result<Found, &'static str> {
    let id = hex::encode(keccak(registrar_label(name_, system.root).ok_or("name")?.as_bytes()));
    let found = |whose: Whose, end: u64, second: bool| Ok(Found { whose, end, second });
    let held = |owner: Option<String>| owner.map_or(Whose::NoName, Whose::Held);
    let gone = |end: u64, grace: u64| if is_expired(end.saturating_add(grace), now) { Whose::Expired } else { Whose::Unsettled };
    // version 2 of ENS first: it knows every name. Reserved: the name has not moved, and the contracts of version 1 say whose it is
    if let Some(registry) = system.after {
        let state = eth_read(rpcs, registry, &format!("{}{}", selector("getState(uint256)"), id))?.ok_or(UNREADABLE)?;
        match ens_state(&state)? {
            (2, _, None) => return Err(UNREADABLE),
            (2, end, owner) => return found(held(owner), end, true),
            (0, 0, _) => return found(Whose::NoName, 0, true),
            // with an owner or without one: a name that had not moved is renewed in this time as well, its end here is 62 days behind the one in version 1
            (0, end, _) => return found(gone(end, GRACE_SECS_V2), end, true),
            _ => {}
        }
    }
    // the end first: after it the registrar names no owner
    let expires = match eth_read(rpcs, system.registrar, &format!("{}{}", selector("nameExpires(uint256)"), id))? { Some(w) => word_u64(&w)?, None => return Err(UNREADABLE) };
    if expires == 0 { return found(Whose::NoName, 0, false); }
    if is_expired(expires, now) { return found(gone(expires, GRACE_SECS), expires, false); }
    // a name that has not ended has a token: a revert is unexpected
    let mut owner = read_address_call(rpcs, system.registrar, &format!("{}{}", selector("ownerOf(uint256)"), id), false)?;
    // the NameWrapper holds a wrapped name for its owner (0 when the wrapped name has ended)
    if let Some(w) = system.wrapper.filter(|w| owner.as_ref().is_some_and(|o| w.eq_ignore_ascii_case(o))) {
        owner = read_address_call(rpcs, w, &format!("{}{}", selector("ownerOf(uint256)"), hex::encode(ens_namehash(name_))), false)?;
    }
    found(held(owner), expires, false)
}
/// Whether the signer holds the name (`ens_style_find`)
pub fn ens_style_check(rpcs: &[String], system: &EnsStyle, name_: &str, signer: &str, now: u64) -> Result<Verdict, &'static str> {
    Ok(match ens_style_find(rpcs, system, name_, now)?.whose {
        Whose::Held(o) if o == signer => Verdict::Owner,
        Whose::Held(_) => Verdict::NotOwner,
        Whose::NoName => Verdict::NoName,
        Whose::Expired => Verdict::Expired,
        Whose::Unsettled => Verdict::Unsettled,
    })
}
/// Ethereum address a .eth name points to (0x + 40 lowercase hex): its address record only (for the test tool; binding uses `check_owner`).
/// Ok(None): no such name or no address set · Err: unreadable (network error or malformed reply; the binding is NOT dropped in this case)
pub fn ens_address(rpcs: &[String], name_: &str) -> Result<Option<String>, &'static str> {
    ens_like_address(rpcs, ENS_REGISTRY, name_)
}
/// address a .base.eth name points to (read from Base)
pub fn base_address(rpcs: &[String], name_: &str) -> Result<Option<String>, &'static str> {
    ens_like_address(rpcs, BASE_REGISTRY, name_)
}
/// A name's address from an ENS-style registry: the registry gives the resolver, the resolver gives the address.
pub fn ens_like_address(rpcs: &[String], registry: &str, name_: &str) -> Result<Option<String>, &'static str> {
    let node_ = hex::encode(ens_namehash(name_));
    let resolver = match read_address_call(rpcs, registry, &format!("{}{}", selector("resolver(bytes32)"), node_), false)? { Some(c) => c, None => return Ok(None) };
    read_address_call(rpcs, &resolver, &format!("{}{}", selector("addr(bytes32)"), node_), true)
}

// ---------------------------------------------------------------- which names, whose
// Deliberately absent: names that will live natively on the JJ network are not bridged from their old contract
// (that would only move them from one pocket to the other). The bridge is only for names on OTHER networks.
/// Endings of names that are not names of another network here: JJ's own, and others that were never recognized (`.klay` is an old spelling of `.kaia`)
const NOT_BRIDGED: [&str; 8] = ["jj", "nim", "near", "btc", "ton", "lens", "base", "klay"];
/// Names of other networks: .eth and .base.eth, which are read, and the ones that are not (`is_closed_name`)
pub fn is_bridge_name(name_: &str) -> bool { is_eth_name(name_) || is_base_name(name_) || is_closed_name(name_) }
/// A name of another network that is not in use: .sol, .kaia, the many endings of Unstoppable Domains, and names below a registered one (`closed_why`).
/// No binding of one is taken, sent on or read from the disk, and nothing is sent to one. It is still recognized, so that it is never looked up as a name of this network.
pub fn is_closed_name(name_: &str) -> bool { closed_why(name_).is_some() }
/// "sub-name": below a name that is registered itself (`pay.ayse.eth`) · "bridge-off": of a network that is not read · None: in use, or no name of another network
pub fn closed_why(name_: &str) -> Option<&'static str> {
    if is_eth_name(name_) || is_base_name(name_) { return None; }
    if labels_before(name_, "eth").is_some() { return Some("sub-name"); }
    let parts: Vec<&str> = name_.split('.').collect();
    let end = parts.last().unwrap_or(&"");
    (name_.len() <= 100 && parts.len() >= 2 && *end != "eth" && !NOT_BRIDGED.contains(end) && parts_ok(&parts)).then_some("bridge-off")
}
/// The bridge's read endpoints, several per network allowed (`--eth-rpc a,b,c`). A network with none counts as off; the node never queries it.
/// `eth_rpc`: Ethereum (.eth names) · `base_rpc`: Base (.base.eth names)
#[derive(Clone, Default)]
pub struct BridgeConfig { pub eth_rpc: Vec<String>, pub base_rpc: Vec<String> }
impl BridgeConfig {
    pub fn open_(&self) -> bool { !self.eth_rpc.is_empty() || !self.base_rpc.is_empty() }
    /// Startup warnings: a network read through a single endpoint trusts that endpoint alone (it can lie or be down).
    pub fn warnings(&self) -> Vec<String> {
        [("eth-rpc", &self.eth_rpc), ("base-rpc", &self.base_rpc)].iter()
            .filter(|(_, l)| l.len() == 1)
            .map(|(o, _)| format!("WARNING name bridge: --{} has a single endpoint; this node trusts it alone for those names (a lying or broken endpoint decides). Give several, comma-separated: a result counts when most of them agree.", o))
            .collect()
    }
}
/// Parses an endpoint option value: comma-separated http:// or https:// URLs (others are ignored), duplicates removed, order kept.
pub fn endpoints(value: &str) -> Vec<String> {
    let mut o: Vec<String> = Vec::new();
    for u in value.split(',').map(str::trim).filter(|u| u.starts_with("http://") || u.starts_with("https://")) {
        if !o.iter().any(|x| x == u) { o.push(u.to_string()); }
    }
    o
}
/// Whether the name belongs to this signer today (see `Verdict`).
/// Err("bridge-off") no read endpoint given for that network, or a name of a network that is not read · Err("sub-name") a name below a registered one · Err("unreadable") network error, malformed reply
/// or endpoints disagree (the binding is NOT dropped in this case) · Err("name") not a bridge name.
pub fn check_owner(config: &BridgeConfig, name_: &str, signer: &str) -> Result<Verdict, &'static str> {
    let (rpcs, system) = if is_base_name(name_) { (&config.base_rpc, &BASENAMES) } else if is_eth_name(name_) { (&config.eth_rpc, &ENS) }
        else { return Err(closed_why(name_).unwrap_or("name")) };
    if rpcs.is_empty() { return Err("bridge-off"); }
    ens_style_check(rpcs, system, name_, signer, now_secs())
}

// ---------------------------------------------------------------- binding freshness and state (node service data, not consensus)
/// Default largest age of a NEW binding record: 0 = off. An age limit would make nodes disagree (a node that has held a binding for months keeps it,
/// a node joining later refuses it) and would force honest owners to re-sign. Replays are stopped by shared signed tombstones instead (see below).
/// The node option --bind-max-age D (days) can still turn a limit on.
pub const BIND_MAX_AGE_MS: i64 = 0;
/// A record may be dated at most this far in the future (a future-dated record must not lock out later changes).
pub const BIND_FUTURE_MS: i64 = 600_000;
/// Consecutive failed re-checks after which a binding is suspended (with the default 600 s re-check interval about one hour).
pub const BIND_FAIL_LIMIT: u32 = 6;
/// Whether a binding record with signed time `time_` may replace what the node holds for that name.
/// `current`: time of the binding held now · `tombstone`: the latest tombstone covering this record (local automatic drop, signed owner tombstone
/// for the name, or signed JJ tombstone for the name and this record's JJ address; the caller takes the largest).
/// `clock`: Some((now, max_age_ms)) for records arriving now (from a wallet or a peer); None when reloading the node's own file (no clock checks).
/// Errors: "time" (dated in the future) · "old-version" (not newer than the binding held) · "tombstone" (not newer than the last removal) · "too-old".
pub fn bind_fresh(time_: i64, current: Option<i64>, tombstone: Option<i64>, clock: Option<(i64, i64)>) -> Result<(), &'static str> {
    if let Some((now, _)) = clock { if time_ > now + BIND_FUTURE_MS { return Err("time"); } }
    if current.map(|c| c >= time_).unwrap_or(false) { return Err("old-version"); }
    if tombstone.map(|t| t >= time_).unwrap_or(false) { return Err("tombstone"); }
    if let Some((now, max_age)) = clock { if max_age > 0 && time_ < now - max_age { return Err("too-old"); } }
    Ok(())
}
/// State of a held binding from its count of consecutive failed re-checks
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum BindState {
    /// the last check read the owner and it matched
    Verified,
    /// the last check(s) could not read the network, an earlier one since the node's start did; still resolved and shown
    Unverified,
    /// read from this node's disk and not verified since its start: not resolved, sends refused, record kept; Verified when a read succeeds
    Unchecked,
    /// `limit` checks in a row failed: not resolved, sends refused, record kept; back to Verified when a read succeeds
    Suspended,
}
pub fn bind_state(failures: u32, limit: u32) -> BindState {
    if failures == 0 { BindState::Verified } else if failures < limit.max(1) { BindState::Unverified } else { BindState::Suspended }
}
impl BindState {
    /// code used in the node's JSON answers
    pub fn code(&self) -> &'static str { match self { BindState::Verified => "dogrulandi", BindState::Unverified => "dogrulanamiyor", BindState::Unchecked => "denetlenmedi", BindState::Suspended => "askida" } }
}

// ---------------------------------------------------------------- signed tombstones (removal of a binding; node service data, not consensus)
// A tombstone says "bindings for this name with a time up to T are invalid". It is stored in hizmet.jsonl and spread exactly like binding
// records (broadcast POST /unbind, peers poll GET /bind-tombs, a node joining later receives them with the bindings). Per key, tombstones only move
// forward: an older one never replaces a newer one. A binding record is accepted only if its time is newer than every tombstone that covers it.
// WHO MAY CREATE ONE (forging one must not drop someone else's binding):
//  1) the name's CURRENT external owner: signs unbind_text(name, T) with the same wallet scheme as the bind (EIP-191).
//     Every node that receives it verifies on the external network, at acceptance, that the signer holds the name now (check_owner == Owner:
//     see `Verdict`). Covers every binding of the name up to T, whatever JJ address it points to. Key: the name.
//     That owner could rebind or re-point the name anyway, so this gives them nothing new over other people's bindings; an old owner's tombstone
//     presented after a transfer fails the owner check. T may be at most BIND_FUTURE_MS ahead (it can delay a later owner by at most that long).
//     Unverifiable (network down, malformed reply, endpoints disagree) = unknown: the node keeps it PENDING, does not apply or spread it, and retries.
//  2) the JJ address a binding points to: signs unbind_text_jj(name, jj1, T) with its JJ key and attaches the binding record it removes (`bag`:
//     same name, pointing to that JJ address, time <= T). It is SCOPED: it covers only bindings of that name that point to that same JJ address
//     (key: "name|address"), so a JJ key holder can refuse to be the target of a name (its own binding) but never drop or block a binding that
//     points elsewhere. (An unscoped JJ form would let a former target, or anyone who signs a record for a name pointing at itself, wipe the owner's
//     current binding to another address.) Acceptance also needs the attached record to be genuine NOW: either the node holds exactly that binding
//     (already verified), or the record's signer is verified as the name's current owner on the external network (unreadable -> pending).
//     Without that rule anyone could mint unlimited JJ keys and flood every node with tombstones for arbitrary names; with it, a tombstone
//     exists only for a binding a real owner actually made to that JJ address.
// The node's own automatic drop (a definite "no" on re-check) stays a LOCAL tombstone: it is not signed, not spread; every peer re-verifies itself.
/// Text the name's external owner signs to remove its bindings up to `time_`
pub fn unbind_text(name_: &str, time_: i64) -> String {
    format!("JJ bag-sil\nisim: {}\nzaman: {}", name_, time_)
}
/// Text the bound JJ address signs (JJ key, ed25519 over these bytes) to remove the bindings of `name_` that point to it, up to `time_`
pub fn unbind_text_jj(name_: &str, jj1: &str, time_: i64) -> String {
    format!("JJ bag-sil\nisim: {}\nadres: {}\nzaman: {}", name_, jj1, time_)
}
/// Who signed a tombstone: the external owner (0x address; must be verified as the current owner on the external
/// network before the tombstone is applied) or a JJ address (88 hex; already verified by its signature, scoped to bindings pointing to it)
#[derive(Clone, Debug, PartialEq, Eq)]
pub enum TombBy {
    /// signer: the external owner's address (must be the current owner)
    Owner(String),
    /// address: the JJ address that signed (88 hex) · bind_signer, bind_time: the attached binding record's external signer and time
    Jj { address: String, bind_signer: String, bind_time: i64 },
}
pub struct Tomb { pub name_: String, pub time_: i64, pub by: TombBy }
impl Tomb {
    /// storage key: the name (owner tombstone) or "name|JJ address" (JJ tombstone)
    pub fn key(&self) -> String { match &self.by { TombBy::Owner(_) => self.name_.clone(), TombBy::Jj { address, .. } => tomb_key_jj(&self.name_, address) } }
    /// whether this tombstone covers a binding of its name with this time pointing to this JJ address
    pub fn covers(&self, bind_time: i64, bind_address: &str) -> bool {
        bind_time <= self.time_ && match &self.by { TombBy::Owner(_) => true, TombBy::Jj { address, .. } => address == bind_address }
    }
}
pub fn tomb_key_jj(name_: &str, address: &str) -> String { format!("{}|{}", name_, address) }
/// Decodes a tombstone record and checks its signature. Owner form: { isim, zaman, imza }.
/// JJ form: { isim, adres: "jj1...", zaman, imza (JJ key), bag: the binding record it removes }. Whether an Owner signer (or, JJ form, the attached
/// record's signer) holds the name now is checked SEPARATELY (`check_owner`).
pub fn tomb_decode(log: &Value) -> Result<Tomb, &'static str> {
    let name_ = log["isim"].as_str().filter(|i| is_bridge_name(i)).ok_or("name")?;
    if let Some(why) = closed_why(name_) { return Err(why); }
    let time_ = log["zaman"].as_f64().filter(|z| z.fract() == 0.0 && *z > 0.0 && *z < 9e15).ok_or("time")? as i64;
    let sig = log["imza"].as_str().unwrap_or("");
    let by = if let Some(jj1) = log.get("adres").filter(|a| !a.is_null()) {
        let jj1 = jj1.as_str().ok_or("address")?;
        let address = read_address(jj1).ok_or("address")?;
        if !crate::chain::sig_valid(&address, sig, unbind_text_jj(name_, jj1, time_).as_bytes()) { return Err("sig"); }
        let b = bind_decode(&log["bag"]).map_err(|_| "bind")?;
        if b.name_ != name_ || b.address != address || b.time_ > time_ { return Err("bind"); }
        TombBy::Jj { address, bind_signer: b.signer, bind_time: b.time_ }
    } else {
        let text = unbind_text(name_, time_);
        TombBy::Owner(eth_signer(&text, sig).ok_or("sig")?)
    };
    Ok(Tomb { name_: name_.to_string(), time_, by })
}
/// Whether a tombstone with time `time_` may be stored under its key. `current`: time of the tombstone held under that key (forward only).
/// `now`: Some for tombstones arriving now (not more than BIND_FUTURE_MS ahead); None when reloading the node's own file.
/// Errors: "time" (dated in the future) · "old-version" (not newer than the one held).
pub fn tomb_fresh(time_: i64, current: Option<i64>, now: Option<i64>) -> Result<(), &'static str> {
    if let Some(now) = now { if time_ > now + BIND_FUTURE_MS { return Err("time"); } }
    if current.map(|c| c >= time_).unwrap_or(false) { return Err("old-version"); }
    Ok(())
}

// ---------------------------------------------------------------- binding record
/// Text signed by the name owner. Shown as-is in the wallet dialog.
pub fn bind_text(name_: &str, jj1: &str, time_: i64) -> String {
    format!("JJ baglama\nisim: {}\nadres: {}\nzaman: {}", name_, jj1, time_)
}
pub struct Bind { pub name_: String, pub address: String, pub time_: i64, pub signer: String }
/// Decodes a binding record ({ isim, adres: "jj1...", zaman, imza }) and finds the signer's Ethereum address.
/// Err("bridge-off") or Err("sub-name"): a name that is not in use (`closed_why`).
/// Whether the signer owns the name is checked SEPARATELY (`check_owner`).
pub fn bind_decode(log: &Value) -> Result<Bind, &'static str> {
    let name_ = log["isim"].as_str().filter(|i| is_bridge_name(i)).ok_or("name")?;
    if let Some(why) = closed_why(name_) { return Err(why); }
    let jj1 = log["adres"].as_str().ok_or("address")?;
    let address = read_address(jj1).ok_or("address")?;
    let time_ = log["zaman"].as_f64().filter(|z| z.fract() == 0.0 && *z > 0.0 && *z < 9e15).ok_or("time")? as i64;
    let (text, sig) = (bind_text(name_, jj1, time_), log["imza"].as_str().unwrap_or(""));
    let signer = eth_signer(&text, sig).ok_or("sig")?;
    Ok(Bind { name_: name_.to_string(), address, time_, signer })
}
