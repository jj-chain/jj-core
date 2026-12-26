//! The only way out of the node to another node. The plain socket code (`exchange_plain`) is private to this module, so a peer
//! call in node.rs cannot bypass the encrypted channel: it has `peer_http` / `peer_json` / `peer_binary`, which go through
//! p2p.rs (Noise; plain HTTP only to an old peer and only where the mode allows it) and send NOTHING while the transport is not
//! installed yet, and `read_rules_plain`, which can read one thing only: a peer's public /rules.
use super::{parse_parts, private_address, trusted, INCOMING, OUTGOING, PUBLIC_MODE};
use crate::names::{Missing, Names};
use crate::p2p::{self, Context, Outcome, Plan, Span};
use serde_json::Value;
use std::io::{Read, Write};
use std::net::{SocketAddr, TcpStream};
use std::sync::atomic::Ordering;
use std::time::{Duration, Instant};

const HTTP_RESPONSE_LIMIT: usize = 32 * 1024 * 1024;

/// `http://host:port/path` -> (host:port, path)
fn parts(url: &str) -> Option<(&str, &str)> {
    let remaining = url.strip_prefix("http://")?;
    Some(match remaining.find('/') { Some(i) => (&remaining[..i], &remaining[i..]), None => (remaining, "/") })
}
/// `http://host:port/path` -> (host:port, path, address). A name is looked up for `duration` at most (names.rs)
fn target<'a>(names: &Names, url: &'a str, duration: Duration) -> Option<(&'a str, &'a str, SocketAddr)> {
    let (server, path_) = parts(url)?;
    Some((server, path_, peer_address(names, url, duration).ok()?))
}
/// The address behind a peer's URL: of one that this node took in always the one it was judged by (discovery.rs)
pub(super) fn peer_address(names: &Names, url: &str, duration: Duration) -> Result<SocketAddr, Missing> {
    let address = names.look_up(parts(url).ok_or(Missing::None)?.0, duration)?;
    if PUBLIC_MODE.load(Ordering::SeqCst) && private_address(&address.ip()) && !trusted(url) { return Err(Missing::None); }      // announced address points into the internal network: not followed
    Ok(address)
}
fn request_text(method: &str, server: &str, path_: &str, body: &str) -> String {
    format!("{} {} HTTP/1.0\r\nHost: {}\r\nContent-Type: application/json\r\nContent-Length: {}\r\nConnection: close\r\n\r\n{}", method, path_, server, body.len(), body)
}
/// One plain HTTP exchange. Callers: `send` (an old peer, when the mode allows it) and `read_rules_plain`; nothing else.
fn exchange_plain(address: &SocketAddr, request: &str, duration: Duration, span: Span) -> Option<(u16, Vec<u8>)> {
    exchange_within(address, request, duration, p2p::time_to_send(request.len(), duration * 2), span)
}
/// `sending`: for the whole request, as between nodes that speak encrypted (`p2p::request`). `p2p::SLOWEST_LINE` holds for this part only: the answer has
/// its own time from the moment the system has the last piece, not from the moment the peer has it.
fn exchange_within(address: &SocketAddr, request: &str, duration: Duration, sending: Duration, span: Span) -> Option<(u16, Vec<u8>)> {
    let within = |d: Duration| span.within(d);
    let mut b = p2p::Timed::new(TcpStream::connect_timeout(address, within(duration).saturating_duration_since(Instant::now())).ok()?, duration, within(sending));
    b.write_all(request.as_bytes()).ok()?;
    OUTGOING.fetch_add(request.len() as u64, Ordering::Relaxed);
    // response: total time limit (twice the requested duration) and 32 MB limit. A server that trickles or never ends the response cannot hold the thread.
    let (mut response, mut part) = (Vec::new(), [0u8; 65536]);
    span.answer(&mut b, duration, duration * 2);
    loop {
        if response.len() > span.bytes(HTTP_RESPONSE_LIMIT) { return None; }
        match b.read(&mut part) { Ok(0) => break, Ok(n) => response.extend_from_slice(&part[..n]), Err(_) => return None }
    }
    INCOMING.fetch_add(response.len() as u64, Ordering::Relaxed);
    parse_response(&response)
}
/// status and body of a raw HTTP response. None if it was cut off: the connection of a plain answer can end anywhere
fn parse_response(response: &[u8]) -> Option<(u16, Vec<u8>)> {
    let separator = response.windows(4).position(|w| w == b"\r\n\r\n")?;
    let start = String::from_utf8_lossy(&response[..separator]).to_string();
    let code_: u16 = start.split_whitespace().nth(1)?.parse().ok()?;
    let mut body = response[separator + 4..].to_vec();
    let start = start.to_ascii_lowercase();
    if start.contains("transfer-encoding: chunked") { body = parse_parts(&body)?; }
    else if let Some(n) = start.lines().filter_map(|l| l.strip_prefix("content-length:")?.trim().parse::<usize>().ok()).max() {
        if body.len() < n { return None; }
        body.truncate(n);
    }
    Some((code_, body))
}
fn json_of(reply: Option<(u16, Vec<u8>)>) -> Option<Value> {
    let (code_, body) = reply?;
    if (200..300).contains(&code_) { serde_json::from_slice(&body).ok() } else { None }
}
/// the /p2p upgrade first; plain HTTP only when the downgrade rules (p2p.rs) say so. No context: nothing is sent.
fn send(ctx: Option<&Context>, method: &str, url: &str, body: Option<&str>, duration_ms: u64) -> Option<(u16, Vec<u8>)> {
    let ctx = ctx?;         // before the name is looked up: that is a packet too
    let duration = Duration::from_millis(duration_ms);
    send_at(ctx, target(&ctx.names, url, duration)?.2, method, url, body, duration, Span::Parts)
}
/// `send` to an address that was looked up before
fn send_at(ctx: &Context, address: SocketAddr, method: &str, url: &str, body: Option<&str>, duration: Duration, span: Span) -> Option<(u16, Vec<u8>)> {
    let (server, path_) = parts(url)?;
    let request = request_text(method, server, path_, body.unwrap_or(""));
    let base = format!("http://{}", server);
    let plan = ctx.pins.lock().unwrap().plan(&base, ctx.mode, super::local_time());
    if plan == Plan::Noise {
        match p2p::request_until(ctx, &address, server, &base, request.as_bytes(), duration, span) {
            Outcome::Response(r) => {
                OUTGOING.fetch_add(request.len() as u64, Ordering::Relaxed);
                INCOMING.fetch_add(r.len() as u64, Ordering::Relaxed);
                return parse_response(&r);
            }
            Outcome::Refused => return None,
            Outcome::Plain => {}
        }
    }
    exchange_plain(&address, &request, duration, span)
}

/// sends a request to a peer, `http://host:port/path`; returns (status code, body)
pub(super) fn peer_http(method: &str, url: &str, body: Option<&str>, duration_ms: u64) -> Option<(u16, Vec<u8>)> { send(p2p::context(), method, url, body, duration_ms) }
pub(super) fn peer_json(url: &str, duration_ms: u64) -> Option<Value> { json_of(peer_http("GET", url, None, duration_ms)) }
/// GET from a peer whose address is known (`peer_address`)
pub(super) fn json_at(ctx: &Context, address: SocketAddr, url: &str, duration_ms: u64) -> Option<Value> { json_of(send_at(ctx, address, "GET", url, None, Duration::from_millis(duration_ms), Span::Parts)) }
/// The tip a peer names, and whether it took long over it (`SLOW_TIP`). One thread asks all peers for it, one after the other: with the name, the connection and
/// the handshake it takes `TIP_MOST` at most. `all_slow`: every peer is slow or silent, so it is the own line, and each has `TIP_ALONE`: else none of them would
/// count as answering, and all would be dropped
pub(super) fn peer_tip(peer: &str, all_slow: bool) -> Option<(Value, bool)> { tip_of(p2p::context()?, peer, if all_slow { TIP_ALONE } else { TIP_MOST }) }
pub(super) const TIP_MOST: Duration = Duration::from_secs(6);
const TIP_ALONE: Duration = Duration::from_secs(15);
const SLOW_TIP: Duration = Duration::from_secs(3);
pub(super) fn tip_of(ctx: &Context, peer: &str, most: Duration) -> Option<(Value, bool)> {
    let (begin, url, duration) = (Instant::now(), format!("{}/tip", peer), Duration::from_secs(3));
    let answer = json_of(send_at(ctx, target(&ctx.names, &url, duration)?.2, "GET", &url, None, duration, Span::Whole(begin + most)))?;
    Some((answer, begin.elapsed() > SLOW_TIP))
}
/// GET over Noise only, with the identity that answered (None: no Noise answer, whatever the mode allows otherwise)
pub(super) fn peer_json_noise(url: &str, duration_ms: u64) -> Option<(Value, String)> { json_noise(p2p::context()?, url, duration_ms) }
fn json_noise(ctx: &Context, url: &str, duration_ms: u64) -> Option<(Value, String)> {
    if ctx.mode == p2p::Mode::Off { return None; }
    let duration = Duration::from_millis(duration_ms);
    let (server, path_, address) = target(&ctx.names, url, duration)?;
    let base = format!("http://{}", server);
    let request = request_text("GET", server, path_, "");
    let Outcome::Response(r) = p2p::request(ctx, &address, server, &base, request.as_bytes(), duration) else { return None };
    OUTGOING.fetch_add(request.len() as u64, Ordering::Relaxed);
    INCOMING.fetch_add(r.len() as u64, Ordering::Relaxed);
    // the handshake of this very request has just pinned the identity, or proved that it is the pinned one
    let id = ctx.pins.lock().unwrap().pinned_id(&base)?.to_string();
    Some((json_of(parse_response(&r))?, id))
}
pub(super) fn peer_binary(url: &str, duration_ms: u64) -> Option<Vec<u8>> {
    let (code_, body) = peer_http("GET", url, None, duration_ms)?;
    if (200..300).contains(&code_) { Some(body) } else { None }
}
/// GET of blocks: the answer goes on as long as bytes come at the rate of the slowest line, up to the time that a block of `block` bytes needs
pub(super) fn peer_bytes(url: &str, duration: Duration, block: usize, limit: usize) -> Option<Vec<u8>> { bytes_of(p2p::context()?, url, duration, Span::Grows { block, limit }) }
fn bytes_of(ctx: &Context, url: &str, duration: Duration, span: Span) -> Option<Vec<u8>> {
    let (code_, body) = send_at(ctx, target(&ctx.names, url, duration)?.2, "GET", url, None, duration, span)?;
    (200..300).contains(&code_).then_some(body)
}
/// The one plain read of a peer: its public /rules, as any client reads them. Needed because the network root is in the Noise
/// prologue: a node joining for the first time does not know the root before it has the rules, and a node of another network
/// can never complete our handshake, so the network check could not recognise it. What is read is checked against --rules-hash or
/// only compared (rules.rs; the legacy network is the exception).
pub(super) fn read_rules_plain(peer: &str, duration_ms: u64) -> Option<Value> {
    let url = format!("{}/rules", peer);
    let duration = Duration::from_millis(duration_ms);
    let (server, path_, address) = target(&crate::names::system(), &url, duration)?;
    if path_ != "/rules" { return None; }
    json_of(exchange_plain(&address, &request_text("GET", server, path_, ""), duration, Span::Parts))
}
/// The same read for the setup (setup.rs), which checks the rules against a hash, or shows theirs, before a node exists
pub fn read_rules(peer: &str) -> Option<Value> { read_rules_plain(peer, 3000) }
/// A peer's /rules for the running check (rules.rs compare), over Noise. A plain answer counts only for a peer that never
/// completed a handshake (and is not pinned by the operator): otherwise someone on the path could block Noise, fake a plain
/// answer and get a good peer dropped. None: nothing to compare now. The flag: it counts for everything (`PeerSet::only_warned`), because
/// it came encrypted, or the mode is not "require": then a peer may speak plain, and its word counts like all it says
pub(super) fn rules_to_compare(peer: &str, duration_ms: u64) -> Option<(Value, bool)> { compare_rules(p2p::context()?, peer, duration_ms) }
fn compare_rules(ctx: &Context, peer: &str, duration_ms: u64) -> Option<(Value, bool)> {
    let url = format!("{}/rules", peer);
    let base = format!("http://{}", parts(&url)?.0);
    let pinned = || ctx.pins.lock().unwrap().pinned(&base, super::local_time());
    if ctx.mode == p2p::Mode::Off && pinned() { return None; }          // "off" has no Noise answer to offer
    if let Some(k) = json_of(send(Some(ctx), "GET", &url, None, duration_ms)) { return Some((k, ctx.mode != p2p::Mode::Require || pinned())); }
    // asked again after the attempt: it may just have completed the first handshake
    if pinned() { None } else { read_rules_plain(peer, duration_ms).map(|k| (k, ctx.mode != p2p::Mode::Require)) }
}

/// GET from a peer by its name, with the names of `ctx`
#[cfg(test)]
pub(super) fn peer_json_of(ctx: &Context, url: &str) -> Option<Value> { json_of(send(Some(ctx), "GET", url, None, 3000)) }
#[cfg(test)]
mod tests {
    use super::*;
    use crate::p2p::{Local, Mode, PinStore};
    use crate::services::Identity;
    use std::net::TcpListener;
    use std::sync::atomic::{AtomicBool, AtomicU64};
    use std::sync::{Arc, Mutex};

    fn ctx(mode: Mode) -> Context {
        Context { mode, local: Local::new(&Identity::new_(), [1; 32], "0"), pins: Mutex::new(PinStore::new(None)), names: Default::default(), name: "test".into(), encrypted: AtomicU64::new(0), plain: AtomicU64::new(0), refused: AtomicU64::new(0) }
    }
    /// an old node: 404 to /p2p, {} to anything else; records the request lines it sees
    fn old_node() -> (String, Arc<Mutex<Vec<String>>>) {
        let l = TcpListener::bind("127.0.0.1:0").unwrap();
        let url = format!("http://{}", l.local_addr().unwrap());
        let seen = Arc::new(Mutex::new(Vec::new()));
        let s2 = seen.clone();
        std::thread::spawn(move || for c in l.incoming() {
            let mut c = c.unwrap();
            let (mut head, mut one) = (Vec::new(), [0u8; 1]);
            while !head.ends_with(b"\r\n\r\n") { if c.read(&mut one).unwrap_or(0) == 0 { break; } head.push(one[0]); }
            let line = String::from_utf8_lossy(&head).lines().next().unwrap_or("").to_string();
            let answer: &[u8] = if line.starts_with("GET /p2p ") { b"HTTP/1.1 404 Status\r\ncontent-length: 2\r\n\r\n{}" } else { b"HTTP/1.1 200 OK\r\ncontent-length: 2\r\n\r\n{}" };
            s2.lock().unwrap().push(line);
            let _ = c.write_all(answer);
        });
        (url, seen)
    }
    const CALLS: [(&str, &str); 5] = [("GET", "/tip"), ("GET", "/rules"), ("GET", "/time"), ("POST", "/peer"), ("POST", "/block")];

    #[test]
    fn under_require_nothing_but_the_upgrade_reaches_a_plain_peer() {
        let (url, seen) = old_node();
        let c = ctx(Mode::Require);
        for (m, p) in CALLS { assert!(send(Some(&c), m, &format!("{url}{p}"), Some("{}"), 3000).is_none(), "{m} {p}"); }
        let l = seen.lock().unwrap();
        assert_eq!(l.len(), CALLS.len());
        assert!(l.iter().all(|x| x == "GET /p2p HTTP/1.1"), "{l:?}");
    }
    #[test]
    fn a_noise_only_read_never_falls_back_and_names_the_identity() {
        let (url, seen) = old_node();
        for mode in [Mode::Prefer, Mode::Require] { assert!(json_noise(&ctx(mode), &format!("{url}/tip"), 3000).is_none()); }
        assert!(seen.lock().unwrap().iter().all(|x| x == "GET /p2p HTTP/1.1"), "nothing in plain, also where the mode allows it");
        assert!(json_noise(&ctx(Mode::Off), &format!("{url}/tip"), 3000).is_none() && seen.lock().unwrap().len() == 2);
        let (url, _, plain) = peer_on_a_hostile_path(r#"{"tepe":"x"}"#, r#"{"tepe":"fake"}"#);
        let c = ctx(Mode::Prefer);
        let (v, id) = json_noise(&c, &format!("{url}/tip"), 3000).unwrap();
        assert!(v["tepe"] == "x" && Some(id.as_str()) == c.pins.lock().unwrap().pinned_id(&url) && plain.lock().unwrap().is_empty());
    }
    /// The name server does not answer: the request ends when its own time is over
    #[test]
    fn a_request_waits_for_a_name_as_long_as_it_may_take() {
        let c = Context { names: Names::new(|_| { std::thread::sleep(Duration::from_secs(20)); None }, Duration::ZERO), ..ctx(Mode::Off) };
        let t = Instant::now();
        assert!(send(Some(&c), "GET", "http://mute.example:1/tip", None, 300).is_none());
        assert!(json_noise(&Context { names: c.names.clone(), ..ctx(Mode::Require) }, "http://mute.example:1/tip", 300).is_none());
        assert!(t.elapsed() < Duration::from_secs(3), "{:?}", t.elapsed());
    }
    #[test]
    fn before_the_transport_is_installed_nothing_is_sent() {
        let (url, seen) = old_node();
        for (m, p) in CALLS { assert!(send(None, m, &format!("{url}{p}"), Some("{}"), 3000).is_none()); }
        assert!(seen.lock().unwrap().is_empty());
    }
    #[test]
    fn under_prefer_an_old_peer_is_asked_for_the_upgrade_first() {
        let (url, seen) = old_node();
        let c = ctx(Mode::Prefer);
        for p in ["/tip", "/time"] { assert_eq!(send(Some(&c), "GET", &format!("{url}{p}"), None, 3000).unwrap().0, 200); }
        assert_eq!(*seen.lock().unwrap(), ["GET /p2p HTTP/1.1", "GET /tip HTTP/1.0", "GET /time HTTP/1.0"]);
    }
    #[test]
    fn the_plain_read_can_only_read_rules() {
        let (url, seen) = old_node();
        assert!(read_rules_plain(&url, 3000).is_some());
        assert!(read_rules_plain(&format!("{url}/tip?x="), 3000).is_none());
        assert_eq!(*seen.lock().unwrap(), ["GET /rules HTTP/1.0"]);
    }
    /// speaks Noise while `noise` is set, serving `real`; otherwise blocks it (503 to /p2p); plain /rules always gets `fake`
    fn peer_on_a_hostile_path(real: &'static str, fake: &'static str) -> (String, Arc<std::sync::atomic::AtomicBool>, Arc<Mutex<Vec<String>>>) {
        let l = TcpListener::bind("127.0.0.1:0").unwrap();
        let url = format!("http://{}", l.local_addr().unwrap());
        let (noise, plain) = (Arc::new(std::sync::atomic::AtomicBool::new(true)), Arc::new(Mutex::new(Vec::new())));
        let (n2, p2) = (noise.clone(), plain.clone());
        let local = Local::new(&Identity::new_(), [2; 32], "0");
        let answer = |body: &str| format!("HTTP/1.1 200 OK\r\ncontent-length: {}\r\n\r\n{}", body.len(), body);
        std::thread::spawn(move || for c in l.incoming() {
            let mut c = c.unwrap();
            let (mut head, mut one) = (Vec::new(), [0u8; 1]);
            while !head.ends_with(b"\r\n\r\n") { if c.read(&mut one).unwrap_or(0) == 0 { break; } head.push(one[0]); }
            let line = String::from_utf8_lossy(&head).lines().next().unwrap_or("").to_string();
            if !line.starts_with("GET /p2p ") { p2.lock().unwrap().push(line); let _ = c.write_all(answer(fake).as_bytes()); continue; }
            if !n2.load(Ordering::SeqCst) { let _ = c.write_all(b"HTTP/1.1 503 Status\r\n\r\n"); continue; }
            let _ = c.write_all(p2p::UPGRADE_RESPONSE.as_bytes());
            let Ok((mut ch, _)) = p2p::respond(&mut c, &local) else { continue };
            if ch.recv_message(&mut c, 1 << 16, Instant::now() + Duration::from_secs(5)).is_ok() { let _ = ch.send_message(&mut c, answer(real).as_bytes()); }
        });
        (url, noise, plain)
    }
    #[test]
    fn a_plain_rules_answer_counts_only_for_a_peer_that_never_completed_a_handshake() {
        let (real, fake) = (serde_json::json!({ "network": "n" }), serde_json::json!({ "network": "evil" }));
        for mode in [Mode::Prefer, Mode::Require] {
            let (url, noise, plain) = peer_on_a_hostile_path(r#"{"network":"n"}"#, r#"{"network":"evil"}"#);
            // Noise blocked, no handshake so far: the plain answer counts (this is how a node of another network is recognised)
            noise.store(false, Ordering::SeqCst);
            let c = ctx(mode);
            assert_eq!(compare_rules(&c, &url, 3000), Some((fake.clone(), mode == Mode::Prefer)));
            assert_eq!(plain.lock().unwrap().len(), 1);
            // a handshake completes: the Noise answer counts and the peer is pinned
            noise.store(true, Ordering::SeqCst);
            assert_eq!(compare_rules(&c, &url, 3000), Some((real.clone(), true)));
            // Noise blocked again: the faked plain answer is not even asked for, so the peer cannot be dropped with it
            noise.store(false, Ordering::SeqCst);
            assert_eq!(compare_rules(&c, &url, 3000), None);
            assert_eq!(plain.lock().unwrap().len(), 1, "no plain read of a pinned peer");
        }
        // "off" never has a Noise answer: a peer pinned in an earlier run is not compared, any other one is, in plain
        let (url, _, plain) = peer_on_a_hostile_path("{}", r#"{"network":"evil"}"#);
        let c = ctx(Mode::Off);
        assert_eq!(compare_rules(&c, &url, 3000), Some((fake, true)));
        c.pins.lock().unwrap().record(&url, &Identity::new_().address, &[3; 32], super::super::local_time());
        assert_eq!(compare_rules(&c, &url, 3000), None);
        assert_eq!(plain.lock().unwrap().len(), 1);
    }
    /// It takes a little all the time, so that no single write waits for long: the end of the whole request (3 s) has to stop it, not that of one write (10 s)
    #[test]
    fn a_peer_that_takes_a_request_slowly_does_not_hold_the_node() {
        let l = TcpListener::bind("127.0.0.1:0").unwrap();
        let address = l.local_addr().unwrap();
        std::thread::spawn(move || { let (mut s, _) = l.accept().unwrap(); let mut part = vec![0u8; 1 << 17]; while let Ok(n) = s.read(&mut part) { if n == 0 { return; } std::thread::sleep(Duration::from_millis(100)); } });
        let request = request_text("POST", "x", "/block", &"x".repeat(24 << 20));
        let t = Instant::now();
        assert!(exchange_within(&address, &request, Duration::from_secs(10), Duration::from_secs(3), Span::Parts).is_none());
        assert!(t.elapsed() > Duration::from_millis(2500) && t.elapsed() < Duration::from_secs(8), "{:?}", t.elapsed());
    }
    /// 40 kB in two seconds: far longer than the 0.6 s for a small answer, and faster than the slowest line. Encrypted and in plain
    #[test]
    fn an_answer_with_blocks_goes_on_as_long_as_it_comes() {
        for mode in [Mode::Require, Mode::Off] {
            let c = ctx(mode);
            let other = Arc::new(Local::new(&Identity::new_(), [2; 32], "0"));
            let l = TcpListener::bind("127.0.0.1:0").unwrap();
            let url = format!("http://{}/block/x", l.local_addr().unwrap());
            // `x` pieces of `size` bytes, one each 200 ms, each connection in a thread of its own; `still`: before the third one it stands still for so long
            let (put, take) = std::sync::mpsc::channel::<(usize, usize, u64, Arc<AtomicBool>)>();
            std::thread::spawn(move || for (mut s, (x, size, still, begun)) in l.incoming().flatten().zip(take) { let other = other.clone(); std::thread::spawn(move || {
                let head = |s: &mut TcpStream| { let (mut h, mut one) = (Vec::new(), [0u8; 1]); while !h.ends_with(b"\r\n\r\n") { if s.read(&mut one).unwrap_or(0) == 0 { return; } h.push(one[0]); } };
                head(&mut s);
                let mut answer = [&b"HTTP/1.1 200 OK\r\n\r\n"[..], &vec![b'x'; x * size]].concat();
                if mode == Mode::Require {
                    let _ = s.write_all(p2p::UPGRADE_RESPONSE.as_bytes());
                    let Ok((mut ch, _)) = p2p::respond(&mut s, &other) else { return };
                    if ch.recv_message(&mut s, 1 << 16, Instant::now() + Duration::from_secs(5)).is_err() { return; }
                    let mut sealed = Vec::new();
                    ch.send_message(&mut sealed, &answer).unwrap();
                    answer = sealed;
                }
                begun.store(true, Ordering::SeqCst);
                for (i, p) in answer.chunks(size).enumerate() { if i == 2 { std::thread::sleep(Duration::from_millis(still)); } if s.write_all(p).is_err() { break; } std::thread::sleep(Duration::from_millis(200)); }
            }); });
            let c = &c;
            let ask = |x, size, still, step, span| {
                let begun = Arc::new(AtomicBool::new(false));
                put.send((x, size, still, begun.clone())).unwrap();
                let b = bytes_of(c, &url, Duration::from_millis(step), span).map(|b| b.len());
                assert!(begun.load(Ordering::SeqCst), "the question did not arrive");
                b
            };
            // a small answer has 2 s
            assert_eq!(ask(20, 4_000, 0, 1000, Span::Grows { block: 80_000, limit: 80_000 }), Some(80_000), "{}", mode.as_str());
            assert_eq!(ask(20, 4_000, 0, 1000, Span::Parts), None);
            // it stands still for longer than one read may take, but what came before makes up for it
            assert_eq!(ask(4, 40_000, 2000, 1000, Span::Grows { block: 160_000, limit: 160_000 }), Some(160_000));
            assert_eq!(ask(4, 40_000, 2000, 1000, Span::Parts), None);
            // not beyond the time that a block of that size needs; not if it only trickles; and not more than allowed
            assert_eq!(ask(40, 4_000, 0, 1000, Span::Grows { block: 8_000, limit: 160_000 }), None);
            assert_eq!(ask(20, 100, 0, 1000, Span::Grows { block: 1 << 20, limit: 1 << 20 }), None);
            assert_eq!(ask(1, 100_000, 0, 1000, Span::Grows { block: 1 << 20, limit: 1000 }), None);
        }
    }
    /// The connection of an answer without encryption can end anywhere: half an answer is none. What comes after its end is no part of it
    #[test]
    fn half_an_answer_is_none() {
        let with = |head: &str| parse_response(format!("HTTP/1.1 200 OK\r\n{head}\r\n12345").as_bytes()).map(|r| r.1.len());
        assert_eq!(["Content-Length: 5\r\n", "content-length:4\r\n", "content-length: 6\r\n", "Content-Length: 500\r\n", ""].map(with), [Some(5), Some(4), None, None, Some(5)]);
    }
    /// It gives a little all the time, so that no single read waits for long: in the answer to the upgrade, and in the one to the question itself
    #[test]
    fn a_tip_that_comes_slowly_has_one_end_for_everything() {
        // Nothing here asks how fast this computer is. A pause is never shorter than it says, so what must not come before an end cannot come, and that an answer
        // can come at all is asked more than once
        const ANSWER: &[u8] = b"HTTP/1.1 200 OK\r\ncontent-length: 12\r\n\r\n{\"tepe\":\"x\"}";
        /// Waits before the first piece that it writes
        struct Late(TcpStream, u64);
        impl Read for Late { fn read(&mut self, b: &mut [u8]) -> std::io::Result<usize> { self.0.read(b) } }
        impl Write for Late {
            fn write(&mut self, b: &[u8]) -> std::io::Result<usize> { std::thread::sleep(Duration::from_millis(std::mem::take(&mut self.1))); self.0.write(b) }
            fn flush(&mut self) -> std::io::Result<()> { Ok(()) }
        }
        #[derive(Clone, Copy, PartialEq)]
        enum Kind { Plain, Old, Noise }
        // In twelve pieces or a few more, with `pause` ms before each. The answer to the upgrade comes after 4 of them, that to the handshake after 5. The channel tells of each connection whether its
        // handshake was brought to its end
        let node = |kind: Kind, pause: u64| {
            let l = TcpListener::bind("127.0.0.1:0").unwrap();
            let url = format!("http://{}", l.local_addr().unwrap());
            let (tell, told) = std::sync::mpsc::channel();
            let local = Arc::new(Local::new(&Identity::new_(), [2; 32], "0"));
            std::thread::spawn(move || for mut c in l.incoming().flatten() { let (tell, local) = (tell.clone(), local.clone()); std::thread::spawn(move || {
                let drip = |c: &mut TcpStream, b: &[u8]| for p in b.chunks(b.len() / 12) { std::thread::sleep(Duration::from_millis(pause)); if c.write_all(p).is_err() { return; } };
                let (mut head, mut one) = (Vec::new(), [0u8; 1]);
                while !head.ends_with(b"\r\n\r\n") { if c.read(&mut one).unwrap_or(0) == 0 { return; } head.push(one[0]); }
                if !head.starts_with(b"GET /p2p ") { return drip(&mut c, ANSWER); }
                std::thread::sleep(Duration::from_millis(4 * pause));
                if kind == Kind::Old { let _ = c.write_all(b"HTTP/1.1 404 Status\r\ncontent-length: 2\r\n\r\n{}"); return; }
                let _ = c.write_all(p2p::UPGRADE_RESPONSE.as_bytes());
                let mut late = Late(c, 5 * pause);
                let done = p2p::respond(&mut late, &local);
                let _ = tell.send(done.is_ok());
                let Ok((mut ch, _)) = done else { return };
                if ch.recv_message(&mut late, 1 << 16, Instant::now() + Duration::from_secs(60)).is_err() { return; }
                let mut sealed = Vec::new();
                ch.send_message(&mut sealed, ANSWER).unwrap();
                drip(&mut late.0, &sealed);
            }); });
            (url, told)
        };
        let mode = |kind| match kind { Kind::Plain => Mode::Off, Kind::Old => Mode::Prefer, Kind::Noise => Mode::Require };
        let ask = |kind: Kind, url: &str, most: Duration| tip_of(&ctx(mode(kind)), url, most).map(|x| x.1);
        let far = Duration::from_secs(60);
        // with a far end it counts, as slow (3 s for the pieces alone); a quick one is not slow
        for kind in [Kind::Plain, Kind::Old, Kind::Noise] {
            let (slow, quick) = (node(kind, 250), node(kind, 0));
            assert!((0..10).any(|_| { let x = ask(kind, &slow.0, far); assert_ne!(x, Some(false)); x.is_some() }), "a slow answer never came");
            assert!((0..10).any(|_| ask(kind, &quick.0, far) == Some(false)), "a quick answer was always slow");
        }
        // the end falls into the answer, into the one after an old node's word (1 s), into the wait for the upgrade (1 s), for the handshake (1.25 s more), and into the encrypted answer
        for (kind, most, shaken) in [(Kind::Plain, 2000, None), (Kind::Old, 2500, None), (Kind::Noise, 500, Some(false)), (Kind::Noise, 1600, Some(false)), (Kind::Noise, 4000, None)] {
            let (url, told) = node(kind, 250);
            assert_eq!(ask(kind, &url, Duration::from_millis(most)), None, "{most}");
            // whoever has stopped does not go on with the handshake
            if shaken.is_some() { assert_eq!(told.recv().ok(), shaken, "{most}"); }
        }
        // the answer to the upgrade has 5 s of its own. A byte of it now and then does not hold whoever has to be done sooner
        let l = TcpListener::bind("127.0.0.1:0").unwrap();
        let url = format!("http://{}", l.local_addr().unwrap());
        std::thread::spawn(move || for mut c in l.incoming().flatten() { std::thread::spawn(move || while c.write_all(b"x").is_ok() { std::thread::sleep(Duration::from_millis(250)); }); });
        assert!((0..10).any(|_| { let t = Instant::now(); assert!(ask(Kind::Noise, &url, Duration::from_millis(500)).is_none()); t.elapsed() < Duration::from_secs(4) }));
        // the end that the loop over all peers uses, and the longer one for when all are slow
        assert!(SLOW_TIP < TIP_MOST && TIP_MOST < TIP_ALONE);
    }
    /// Somebody asks for something large and takes it as slowly as each single write allows
    #[test]
    fn a_slow_reader_does_not_keep_its_connection() {
        use crate::node::{connection_, Answer, Event, Reply, PLAIN_MOST};
        use std::sync::{atomic::AtomicBool, mpsc};
        const SIZE: usize = 24 << 20;       // more than the system takes from the node at once
        let run = |most: Duration, pause: Duration| {
            let l = TcpListener::bind("127.0.0.1:0").unwrap();
            let mut c = TcpStream::connect(l.local_addr().unwrap()).unwrap();
            let (main_, events) = mpsc::channel();
            std::thread::spawn(move || for e in events { if let Event::Request { response, .. } = e { let _ = response.send(Answer::Now(Reply { code_: 200, kind: "x".into(), body: vec![b'x'; SIZE], extra: vec![] })); } });
            c.write_all(b"GET /tip HTTP/1.0\r\n\r\n").unwrap();
            let (b, _) = l.accept().unwrap();
            let node = std::thread::spawn(move || { let t = Instant::now(); connection_(b, main_, false, true, 0, Arc::new(AtomicBool::new(true)), Default::default(), most); t.elapsed() });
            // it takes a little all the time, so that no single write waits for long
            let (mut got, mut part) = (0, vec![0u8; 1 << 17]);
            while let Ok(n) = c.read(&mut part) { if n == 0 { break; } got += n; std::thread::sleep(pause); }
            (node.join().unwrap(), got)
        };
        let (took, got) = run(Duration::from_secs(3), Duration::from_millis(100));
        assert!(took >= Duration::from_secs(2) && took < Duration::from_secs(8) && got < SIZE, "{took:?}, {got} bytes");
        // whoever reads as fast as it can gets everything
        assert!(run(PLAIN_MOST, Duration::ZERO).1 > SIZE);
    }
    /// A source-level guard: no other socket or HTTP client in node.rs, and no new caller of the plain exchange here.
    #[test]
    fn node_rs_has_no_other_way_to_reach_a_peer() {
        let node = include_str!("../node.rs");
        let discovery = include_str!("discovery.rs").split("#[cfg(test)]").next().unwrap();
        for way in ["TcpStream::connect", "crate::client", "client::request", "p2p::request("] { for (file, text) in [("node.rs", node), ("discovery.rs", discovery)] { assert!(!text.contains(way), "{file} uses {way}: peer calls go through peer_http"); } }
        assert_eq!(node.matches("read_rules_plain(").count(), 1, "plain /rules read in node.rs: before the start (rules.rs load), nothing else");
        let own = include_str!("peer_http.rs").split("#[cfg(test)]").next().unwrap();
        assert_eq!(own.matches("exchange_plain(").count(), 3, "exchange_plain: its definition, send and read_rules_plain");
        assert_eq!(own.matches("TcpStream::connect").count(), 1);
        // names: only where a lookup has an end
        for (file, text) in [("node.rs", node), ("peer_http.rs", own), ("discovery.rs", discovery), ("peers.rs", include_str!("../peers.rs"))] { assert!(!text.contains("to_socket_addrs"), "{file}: look_up in names.rs"); }
    }
}
