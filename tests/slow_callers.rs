// A caller that sends a byte now and then: the node ends the connection when the time for that part is over, however the bytes come. And an honest caller on
// a slow line still gets the time that a part has. A node runs for each test, some seconds on free ports of 127.0.0.1, in a temporary folder.
// Run: cargo test --release --test slow_callers   (about 50 s)
use jj_core::p2p;
use jj_core::services::Identity;
use std::io::{Read, Write};
use std::net::{TcpListener, TcpStream};
use std::path::PathBuf;
use std::process::{Child, Command, Stdio};
use std::sync::atomic::{AtomicU16, Ordering};
use std::time::{Duration, Instant};

struct Node { p: Child, dir: PathBuf, port: u16, public: u16 }
impl Drop for Node { fn drop(&mut self) { let _ = self.p.kill(); let _ = self.p.wait(); let _ = std::fs::remove_dir_all(&self.dir); } }
impl Node {
    fn said(&self) -> String { std::fs::read_to_string(self.dir.join("node.txt")).unwrap_or_default() }
}
fn node() -> Node { node_with(&[]) }
fn node_with(more: &[&str]) -> Node {
    static NEXT: AtomicU16 = AtomicU16::new(0);
    let no = NEXT.fetch_add(1, Ordering::SeqCst);
    let dir = std::env::temp_dir().join(format!("jj-slow-{}-{}", std::process::id(), no));
    let _ = std::fs::remove_dir_all(&dir);
    std::fs::create_dir_all(&dir).unwrap();
    // ports of this process and this test, below the range from which the system takes ports for connections; the gateway takes the one ten above
    let base = 24_000 + (std::process::id() % 200) as u16 * 40;
    let (port, public) = (base + 20 + no % 10, base + no % 10);
    for p in [port, port + 10, public] { assert!(TcpListener::bind(("127.0.0.1", p)).is_ok(), "port {p} is taken"); }
    let out = std::fs::File::create(dir.join("node.txt")).unwrap();
    let p = Command::new(env!("CARGO_BIN_EXE_jjnet")).args(["node", "--p2p-encryption", "require", "--difficulty", "8", "--discovery", "0", "--network", "slow-1", "--block-time", "1", "--public-ip", "127.0.0.1"])
        .args(["--public-port", &public.to_string(), "--port", &port.to_string(), "--data"]).arg(dir.join("d")).args(more)
        .env("LOCALAPPDATA", &dir).env("XDG_STATE_HOME", &dir).stdin(Stdio::null()).stdout(out.try_clone().unwrap()).stderr(out).spawn().unwrap();
    let mut n = Node { p, dir, port, public };
    let t = Instant::now();
    while upgrade(port).is_none() || upgrade(public).is_none() {
        let ended = n.p.try_wait().unwrap();
        assert!(ended.is_none() && t.elapsed() < Duration::from_secs(60), "the node did not open ({:?}):\n{}", ended, n.said());
        std::thread::sleep(Duration::from_millis(300));
    }
    n
}
/// connects and asks for the node-to-node upgrade; the socket once the node has said yes
fn upgrade(port: u16) -> Option<TcpStream> {
    let mut s = TcpStream::connect_timeout(&([127, 0, 0, 1], port).into(), Duration::from_secs(2)).ok()?;
    s.set_read_timeout(Some(Duration::from_secs(3))).ok()?;
    s.write_all(p2p::upgrade_request("x").as_bytes()).ok()?;
    let (mut head, mut one) = (Vec::new(), [0u8; 1]);
    while !head.ends_with(b"\r\n\r\n") { if s.read(&mut one).ok()? == 0 { return None; } head.push(one[0]); }
    (p2p::classify_upgrade_answer(&String::from_utf8_lossy(&head)) == p2p::Answer::Upgraded).then_some(s)
}
/// how long the node keeps a connection on which `bytes` come, one every `gap`; None: longer than `most`
fn kept(mut s: TcpStream, bytes: &[u8], gap: Duration, most: Duration) -> Option<Duration> {
    s.set_read_timeout(Some(Duration::from_millis(50))).unwrap();
    let (t, mut sent, mut next) = (Instant::now(), 0, Instant::now());
    while t.elapsed() < most {
        if sent < bytes.len() && Instant::now() >= next {
            if s.write_all(&bytes[sent..sent + 1]).is_err() { return Some(t.elapsed()); }
            sent += 1;
            next += gap;
        }
        match s.read(&mut [0u8; 64]) {
            Ok(0) => return Some(t.elapsed()),
            Ok(_) => {}
            Err(e) if matches!(e.kind(), std::io::ErrorKind::WouldBlock | std::io::ErrorKind::TimedOut) => {}
            Err(_) => return Some(t.elapsed()),
        }
    }
    None
}

#[test]
fn a_handshake_that_comes_slowly_does_not_keep_its_connection() {
    let n = node();
    let (five, s) = (p2p::HANDSHAKE_TIMEOUT, Duration::from_secs);
    // The first message of the handshake: 32 bytes are announced, and one comes every second. No single read of the node runs out (5 s each);
    // with an end for single reads only, the connection stays for the 34 s that the bytes take
    let mut first = vec![0u8, 32];
    first.extend([7u8; 32]);
    let took = kept(upgrade(n.port).expect("the node takes the upgrade"), &first, s(1), s(20));
    assert!(took.map_or(false, |t| t > five - s(1) && t < five + s(3)), "kept for {:?}; the handshake has {:?}\n{}", took, five, n.said());
    // one that sends nothing at all goes as before
    let took = kept(upgrade(n.port).expect("the node takes the upgrade"), &[], s(1), s(20));
    assert!(took.map_or(false, |t| t > five - s(1) && t < five + s(3)), "a silent caller was kept for {:?}", took);
    // and the node is still there for the next caller
    assert!(upgrade(n.port).is_some(), "{}", n.said());
}
#[test]
fn a_request_has_its_own_time_and_no_more() {
    let n = node();
    let me = p2p::Local::new(&Identity::new_(), [9; 32], &jj_core::chain::root_hash("slow-1"));
    let s = Duration::from_secs;
    // An honest caller on a slow line: the handshake at once, the request six seconds later. That is past the time of the handshake and within the time
    // of a request (20 s on the public port): it is answered
    let mut c = upgrade(n.public).expect("the node takes the upgrade on its public port");
    let (mut ch, _) = p2p::initiate(&mut c, &me).unwrap_or_else(|e| panic!("handshake: {e}\n{}", n.said()));
    std::thread::sleep(s(6));
    ch.send_message(&mut c, b"GET /tip HTTP/1.0\r\nHost: x\r\n\r\n").expect("the connection is still there");
    c.set_read_timeout(Some(s(10))).unwrap();
    let answer = ch.recv_message(&mut c, 1 << 20, Instant::now() + s(10)).unwrap_or_else(|e| panic!("no answer to a request that came after 6 s: {e}\n{}", n.said()));
    assert!(String::from_utf8_lossy(&answer).contains("\"tepe\""), "{}", String::from_utf8_lossy(&answer));
    // A caller whose request comes one byte a second (a frame of 1000 bytes is announced): gone when the time of a request is over, not when the bytes are
    let mut c = upgrade(n.public).unwrap();
    p2p::initiate(&mut c, &me).unwrap();
    let mut frame = vec![3u8, 232];
    frame.extend([0u8; 1000]);
    let took = kept(c, &frame, s(1), s(40));
    assert!(took.map_or(false, |t| t > s(16) && t < s(26)), "kept for {:?}; a request on the public port has 20 s\n{}", took, n.said());
}
/// Waits before the first piece that it writes
struct Late(TcpStream, Duration);
impl Read for Late { fn read(&mut self, b: &mut [u8]) -> std::io::Result<usize> { self.0.read(b) } }
impl Write for Late {
    fn write(&mut self, b: &[u8]) -> std::io::Result<usize> { std::thread::sleep(std::mem::take(&mut self.1)); self.0.write(b) }
    fn flush(&mut self) -> std::io::Result<()> { Ok(()) }
}
/// A peer for the node to ask. Before the upgrade answer and before its handshake message it waits for `wait`. `answer`: what it says to a path, and how many milliseconds pass
/// after each 100 bytes of it (0: all at once; nothing to say: 404). `over`: each request that has ended, with its beginning and its end
fn peer(wait: Duration, answer: impl Fn(&str) -> (String, u64) + Send + Sync + 'static) -> (String, std::sync::mpsc::Receiver<(String, Instant, Instant)>) {
    let l = TcpListener::bind("127.0.0.1:0").unwrap();
    let url = format!("http://{}", l.local_addr().unwrap());
    let (tell, over) = std::sync::mpsc::channel();
    let (local, answer) = (std::sync::Arc::new(p2p::Local::new(&Identity::new_(), [8; 32], &jj_core::chain::root_hash("slow-1"))), std::sync::Arc::new(answer));
    std::thread::spawn(move || for mut c in l.incoming().flatten() { let (tell, local, answer) = (tell.clone(), local.clone(), answer.clone()); std::thread::spawn(move || {
        let begin = Instant::now();
        let (mut head, mut one) = (Vec::new(), [0u8; 1]);
        while !head.ends_with(b"\r\n\r\n") { if c.read(&mut one).unwrap_or(0) == 0 { return; } head.push(one[0]); }
        std::thread::sleep(wait);
        let _ = c.write_all(p2p::UPGRADE_RESPONSE.as_bytes());
        let mut c = Late(c, wait);
        let Ok((mut ch, _)) = p2p::respond(&mut c, &local) else { return };
        let Ok(q) = ch.recv_message(&mut c, 1 << 16, Instant::now() + Duration::from_secs(5)) else { return };
        let path = String::from_utf8_lossy(&q).split(' ').nth(1).unwrap_or("").to_string();
        // the rules above all are not there: whoever has other ones is no peer
        let (body, pause) = answer(&path);
        let mut sealed = Vec::new();
        ch.send_message(&mut sealed, format!("HTTP/1.1 {}\r\ncontent-length: {}\r\n\r\n{body}", if body.is_empty() { "404 Status" } else { "200 OK" }, body.len()).as_bytes()).unwrap();
        for p in sealed.chunks(if pause > 0 { 100 } else { 1 << 20 }) { if c.0.write_all(p).is_err() { break; } std::thread::sleep(Duration::from_millis(pause)); }
        let _ = tell.send((path, begin, Instant::now()));
    }); });
    (url, over)
}
/// A hash that was not there before, beginning with `first`
fn new(first: &str) -> String { static N: AtomicU16 = AtomicU16::new(0); format!("{first}{:063x}", N.fetch_add(1, Ordering::SeqCst)) }
fn slow_block() -> (String, u64) { (format!("{{\"x\":\"{}\"}}", "x".repeat(20_000)), 200) }
/// A peer that is slow in each part of an exchange, but within the time of that part, and names one block after the other that it then gives a little at a time. It
/// is the only peer, so no pause helps. The thread for the tips has 6 s for a block, the one for the votes 10 s for list and blocks together; with an end for each
/// part alone it is 9 s for each request. That no request is over sooner than it can be is what a slow computer cannot change, so one that was is enough
#[test]
fn a_peer_that_gives_its_block_slowly_does_not_hold_the_node() {
    let (url, over) = peer(Duration::from_millis(1500), |path| match path {
        "/tip" => (format!("{{\"tepe\":\"{}\",\"yukseklik\":1}}", new("a")), 0),
        p if p.starts_with("/finality-votes") => (format!("[{{\"ozet\":\"{}\",\"yukseklik\":1,\"imzalar\":[]}}]", new("b")), 0),
        p if p.starts_with("/block/") => slow_block(),
        _ => (String::new(), 0),
    });
    let n = node_with(&["--peers", &url]);
    let (end, mut seen, mut quick) = (Instant::now() + Duration::from_secs(180), std::collections::HashSet::new(), [false; 2]);
    let (mut all, mut list) = (Vec::new(), Instant::now());
    while quick != [true; 2] {
        let Ok((path, from, to)) = over.recv_timeout(end.saturating_duration_since(Instant::now())) else { panic!("{quick:?} {all:?}\n{}", n.said()) };
        if path.starts_with("/finality-votes") { list = from; }
        // a block that was not here in time is asked for again, by a thread of its own that may wait
        let Some(h) = path.strip_prefix("/block/").filter(|h| seen.insert(h.to_string())) else { continue };
        let took = to - from;
        if h.starts_with('a') { quick[0] |= took < Duration::from_millis(7_500); } else { quick[1] |= took < Duration::from_millis(8_500) && to - list < Duration::from_secs(11); }
        all.push((h[..1].to_string(), took, to - list));
    }
}
/// Beside a quick peer that gives votes, a slow one is not asked for them again for a minute
#[test]
fn a_slow_peer_for_votes_rests_beside_a_quick_one() {
    let votes = |path: &str| -> String {
        if !path.starts_with("/finality-votes") { return String::new(); }
        let (hash, who) = (new("c"), jj_core::wallet::account_from_seed([3; 32]));
        format!("[{{\"ozet\":\"{hash}\",\"yukseklik\":1,\"imzalar\":[{{\"adres\":\"{}\",\"imza\":\"{}\"}}]}}]", who.address, who.sign_(format!("kilit|{hash}").as_bytes()))
    };
    let (slow, over) = peer(Duration::from_millis(1500), move |p| if p.starts_with("/block/") { slow_block() } else { (votes(p), 0) });
    let (quick, over2) = peer(Duration::ZERO, move |p| (votes(p), 0));
    let n = node_with(&["--peers", &format!("{slow},{quick}")]);
    let lists = |l: &std::sync::mpsc::Receiver<(String, Instant, Instant)>| l.try_iter().filter(|x| x.0.starts_with("/finality-votes")).count();
    // each has been asked once: from here on the slow one rests, for what is left of its minute. The node chooses by chance, and a turn of the slow one takes about 12 s:
    // 120 s would be ten turns, and all ten go to the slow one in one run of a thousand; 300 s are 25
    let (t, mut had) = (Instant::now(), [0; 2]);
    let mut blocks = 0;
    while had[1] == 0 || blocks == 0 {
        assert!(t.elapsed() < Duration::from_secs(300), "{had:?} {blocks}\n{}", n.said());
        for x in over.try_iter() { had[0] += x.0.starts_with("/finality-votes") as usize; blocks += x.0.starts_with("/block/c") as usize; }
        had[1] += lists(&over2);
        std::thread::sleep(Duration::from_millis(50));
    }
    // a list that it was asked for just before the quick one gave its first votes
    std::thread::sleep(Duration::from_secs(12));
    let _ = (lists(&over), lists(&over2));
    std::thread::sleep(Duration::from_secs(25));
    let l = (lists(&over), lists(&over2));
    assert!(l.0 == 0 && l.1 >= 4, "{l:?}\n{}", n.said());
}
#[test]
fn a_plain_request_that_comes_slowly_does_not_keep_its_connection() {
    let (n, s) = (node(), Duration::from_secs);
    // one byte a second, the last one after 19 s, and then nothing: the read that waits for the next one ends with the time of the request (20 s),
    // not with its own five seconds
    let c = TcpStream::connect(("127.0.0.1", n.public)).unwrap();
    let took = kept(c, &b"GET /tip HTTP/1.0\r\nHost: x\r\n\r\n"[..20], s(1), s(40));
    assert!(took.map_or(false, |t| t > s(16) && t < s(23)), "kept for {:?}; a request on the public port has 20 s\n{}", took, n.said());
}
