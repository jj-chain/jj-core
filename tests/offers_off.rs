//! A node that carries no offers (`--offers 0`), as a program among others: it is a peer like any other, no offer passes through it, and nobody goes on asking
//! it for any. That a swap goes on through it is in take_run.rs.
use jj_core::client::request;
use jj_core::deal::Ask;
use jj_core::nimiq::{self, Nimiq};
use jj_core::offers::{Offer, OFFER_BITS};
use jj_core::takes::{Take, TAKE_MS};
use jj_core::wallet::account_from_seed;
use serde_json::{json, Value};
use std::io::{BufRead, BufReader, Read, Write};
use std::path::PathBuf;
use std::process::{Child, Command, Stdio};
use std::sync::atomic::{AtomicBool, Ordering::SeqCst};
use std::sync::{Arc, Mutex};
use std::time::{Duration, Instant};
mod common;
use common::node_port;

const UNIT: i64 = 100_000_000;
struct Net { dir: PathBuf, nodes: Vec<Option<Child>>, ports: Vec<u16> }
impl Drop for Net { fn drop(&mut self) {
    for n in self.nodes.iter_mut().flatten() { let _ = n.kill(); let _ = n.wait(); }
    if std::thread::panicking() { for i in 0..self.nodes.len() { println!("node {i}:\n{}", self.log(i)); } }
    let _ = std::fs::remove_dir_all(&self.dir);
} }
fn rules() -> Value { json!({ "network": "offers-test", "networkSigHeight": 1, "difficulty": 8, "blockTime": 3000, "window": 20, "initialWork": 2000, "feeHeight": 1, "swapHeight": 1 }) }
impl Net {
    fn new(name: &str) -> Net { let dir = std::env::temp_dir().join(format!("jj-offers-off-{}-{}", name, std::process::id())); let _ = std::fs::remove_dir_all(&dir); std::fs::create_dir_all(&dir).unwrap(); Net { dir, nodes: (0..3).map(|_| None).collect(), ports: (0..3).map(|_| node_port()).collect() } }
    fn log(&self, i: usize) -> String { std::fs::read_to_string(self.dir.join(format!("node{i}.txt"))).unwrap_or_default() }
    fn url(&self, i: usize) -> String { format!("http://127.0.0.1:{}", self.ports[i]) }
    fn get(&self, i: usize, p: &str) -> Value { request("GET", &format!("{}{}", self.url(i), p), None, 5000).and_then(|(_, b)| serde_json::from_slice(&b).ok()).unwrap_or_default() }
    /// starts node i, or starts it again
    fn start(&mut self, i: usize, peers: &str, more: &[&str]) {
        if let Some(mut n) = self.nodes[i].take() { let _ = n.kill(); let _ = n.wait(); }
        let d = self.dir.join(format!("node{i}"));
        std::fs::create_dir_all(&d).unwrap();
        std::fs::write(d.join("rules.json"), rules().to_string()).unwrap();
        let log = std::fs::File::options().create(true).append(true).open(self.dir.join(format!("node{i}.txt"))).unwrap();
        let mut c = Command::new(env!("CARGO_BIN_EXE_jjnet"));
        c.args(["node", "--port", &self.ports[i].to_string(), "--data"]).arg(&d).args(["--mine", "0", "--discovery", "0", "--peer-interval", "1"]).args(more).env_remove("JJ_INPUT").stdin(Stdio::null()).stdout(log.try_clone().unwrap()).stderr(log);
        if !peers.is_empty() { c.args(["--peers", peers]); }
        self.nodes[i] = Some(c.spawn().unwrap());
        until("the node answers", 60, || self.get(i, "/tip")["tepe"].is_string());
    }
    fn wallet(&self, i: usize, args: &[&str], data: bool) -> (bool, String, String) {
        let mut c = Command::new(env!("CARGO_BIN_EXE_jjnet"));
        c.args(args).args(["--node", &self.url(i)]).env("JJ_DATA", &self.dir).env_remove("JJ_INPUT").stdin(Stdio::null());
        if data { c.args(["--data", "1"]); }
        let o = c.output().unwrap();
        (common::went_well(o.status), String::from_utf8_lossy(&o.stdout).into(), String::from_utf8_lossy(&o.stderr).into())
    }
}
fn until(what: &str, seconds: u64, f: impl Fn() -> bool) { let t = Instant::now(); while !f() { assert!(t.elapsed().as_secs() < seconds, "waited {seconds} s for: {what}"); std::thread::sleep(Duration::from_millis(200)); } }
fn now() -> i64 { std::time::SystemTime::now().duration_since(std::time::UNIX_EPOCH).unwrap().as_millis() as i64 }
/// an offer to buy: that one needs no JJ
fn offer() -> Value { let a = account_from_seed([7; 32]); Offer { network: "offers-test".into(), maker: a.address.clone(), slot: 0, sells: false, jj: UNIT, least: UNIT, coin: "NIM-test".into(), other: 7_000_000, made: now(), until: now() + 3_600_000 }.post(&a, OFFER_BITS).json() }
fn post_to(url: &str, v: &Value) -> Value { request("POST", url, Some(&v.to_string()), 5000).map(|(_, b)| serde_json::from_slice(&b).unwrap()).unwrap() }

/// 0 stands between 1 and 2, which do not know each other. Without offers it passes nothing on; started again with them, it does
#[test]
fn nothing_passes_through_it() {
    let mut n = Net::new("between");
    // kept in the folder, as the setup would write it
    std::fs::create_dir_all(n.dir.join("node0")).unwrap();
    std::fs::write(n.dir.join("node0/join.json"), json!({ "node": { "offers": "0" } }).to_string()).unwrap();
    let (middle, ends) = (n.url(0), format!("{},{}", n.url(1), n.url(2)));
    n.start(0, &ends, &[]);
    for i in 1..3 { n.start(i, &middle, &[]); }
    assert_eq!((n.get(0, "/status")["offers"].clone(), n.get(1, "/status")["offers"].clone()), (json!(false), json!(true)));
    for i in 1..3 { until("they have heard of each other", 30, || { let v = n.get(i, "/offers"); v["peers"] == 1 && v["carrying"] == 0 && v["notHeard"] == 0 }); }
    assert_eq!(post_to(&format!("{}/offer", n.url(1)), &offer()), json!({ "tamam": true }));
    std::thread::sleep(Duration::from_secs(6));
    assert_eq!((n.get(1, "/offers")["offers"].as_array().unwrap().len(), n.get(2, "/offers")["offers"].as_array().unwrap().len()), (1, 0));
    assert_eq!(n.get(0, "/offers"), json!({ "hata": "no-offers" }));
    for i in 1..3 { let s = n.get(i, "/status"); assert!(s["esSayisi"] == 1 && s["peerWarnings"].is_null() && !n.log(i).contains("PEER"), "a peer like any other: {s}"); }

    // what the wallet says: at the node without a board, and at one that is alone with its board
    let hand = "this node carries no offers: agree by hand (swap-ask, swap-lock, swap-pay), or use another node";
    let maker = jj_core::services::write_address(&account_from_seed([7; 32]).address).unwrap();
    for c in [&["offers"][..], &["offer-take", &maker]] { let (ok, out, err) = n.wallet(0, c, false); assert!(!ok && err.contains(hand), "{c:?}: {out}{err}"); }
    let (ok, out, _) = n.wallet(2, &["offers"], false);
    assert!(ok && out.contains("There are no offers") && out.contains("None of the nodes this one talks to carries offers."), "{out}");
    let data = |i: usize| { let (ok, out, err) = n.wallet(i, &["offers"], true); assert!(ok, "{err}"); serde_json::from_str::<Value>(&out).unwrap() };
    assert_eq!((data(0), data(2)), (json!({ "type": "offers", "offers": [], "why": "no-offers" }), json!({ "type": "offers", "offers": [], "why": "none-carries" })));
    assert!(data(1)["why"] == "none-carries" && data(1)["offers"].as_array().unwrap().len() == 1);

    n.start(0, &ends, &["--offers", "1"]);
    until("the offer comes through", 60, || n.get(2, "/offers")["offers"].as_array().map_or(false, |l| l.len() == 1));
    // the offer is sent without being asked for, and can be here before the next tip of the one that sent it
    until("its tip says so too", 60, || { let v = n.get(2, "/offers"); v["peers"] == 1 && v["carrying"] == 1 });
}

/// A peer that writes down what it is asked, method and path
struct Stub { url: String, asked: Arc<Mutex<Vec<String>>>, carries: Arc<AtomicBool> }
impl Stub {
    fn new(carries: bool) -> Stub {
        let server = std::net::TcpListener::bind("127.0.0.1:0").unwrap();
        let s = Stub { url: format!("http://{}", server.local_addr().unwrap()), asked: Default::default(), carries: Arc::new(AtomicBool::new(carries)) };
        let (a, c) = (s.asked.clone(), s.carries.clone());
        std::thread::spawn(move || for s in server.incoming().flatten() {
            let (a, c) = (a.clone(), c.clone());
            std::thread::spawn(move || { let _ = answer(s, &a, c.load(SeqCst)); });
        });
        s
    }
    fn times(&self, what: &str) -> usize { self.asked.lock().unwrap().iter().filter(|x| x.starts_with(what)).count() }
    fn board(&self) -> usize { ["GET /offer", "GET /take", "POST /offer", "POST /take"].iter().map(|w| self.times(w)).sum() }
    fn tips(&self, n: usize) { let from = self.times("GET /tip"); until("it goes on being asked for its tip", 20 + 10 * n as u64, || self.times("GET /tip") >= from + n); }
}
/// An offer to buy, and a take of it that the maker has answered: such a one needs no JJ either
fn offer_and_take(slot: i64) -> (Value, Value) {
    let (maker, taker) = (account_from_seed([7; 32]), account_from_seed([8; 32]));
    let p = Offer { network: "offers-test".into(), maker: maker.address.clone(), slot, sells: false, jj: UNIT, least: UNIT, coin: "NIM-test".into(), other: 7_000_000, made: now(), until: now() + 3_600_000 }.post(&maker, OFFER_BITS);
    let (key, t) = (Nimiq::key(&[7; 64], 0).unwrap(), now());
    let ask = Ask { network: "offers-test".into(), buyer: maker.address.clone(), jj: UNIT, coin: "NIM-test".into(), other: 7_000_000, pays_from: nimiq::write_address(&nimiq::address_of(key.verifying_key().as_bytes())), until: t + TAKE_MS, nonce: jj_core::chain::sha(&format!("nonce {slot}")) };
    let take = Take::new(&p, UNIT, String::new(), String::new(), &taker, t).unwrap().answer(ask.text(&maker), jj_core::other::proof(&key, &ask.id()), &maker, t);
    (p.json(), take.json())
}

/// The peer says that it carries no offers: from then on nobody sends it an offer or a take, or asks for one, until it says otherwise
#[test]
fn it_is_not_asked_again() {
    let peer = Stub::new(false);
    let mut n = Net::new("asked");
    n.start(0, &peer.url, &["--p2p-encryption", "off"]);
    until("the node has heard it", 30, || n.get(0, "/offers")["notHeard"] == 0);
    // what was on its way before that has arrived
    peer.tips(2);
    let before = peer.board();
    let post = |path: &str, v: &Value| assert_eq!(post_to(&format!("{}{path}", n.url(0)), v), json!({ "tamam": true }), "{path}");
    let (offer, take) = offer_and_take(0);
    post("/offer", &offer);
    post("/take", &take);
    peer.tips(4);
    assert_eq!(peer.board(), before, "{:?}", peer.asked.lock().unwrap());
    let s = n.get(0, "/status");
    assert!(s["esSayisi"] == 1 && s["peerWarnings"].is_null(), "{s}");
    let asked = || (peer.times("GET /offers-trace"), peer.times("GET /takes-trace"));
    let (offers, takes) = asked();
    peer.carries.store(true, SeqCst);
    until("it is asked again for its offers and its takes", 60, || asked().0 > offers && asked().1 > takes);
    assert_eq!((peer.times("POST /offer"), peer.times("POST /take")), (0, 0));
    let (offer, take) = offer_and_take(1);
    post("/offer", &offer);
    post("/take", &take);
    until("and both are sent to it", 30, || peer.times("POST /offer") > 0 && peer.times("POST /take") > 0);
}
/// A node without offers has no use for those of others
#[test]
fn it_asks_nobody_itself() {
    let peer = Stub::new(true);
    let mut n = Net::new("asks");
    n.start(0, &peer.url, &["--p2p-encryption", "off", "--offers", "0"]);
    assert_eq!(post_to(&format!("{}/offer", n.url(0)), &offer()), json!({ "hata": "no-offers" }));
    peer.tips(4);
    assert_eq!(peer.board(), 0, "{:?}", peer.asked.lock().unwrap());
}
fn answer(s: std::net::TcpStream, asked: &Mutex<Vec<String>>, carries: bool) -> Option<()> {
    let mut r = BufReader::new(&s); // no clone: on Windows a program that is started meanwhile would get it and keep the connection open
    let (mut first, mut length) = (String::new(), 0usize);
    r.read_line(&mut first).ok()?;
    loop { let mut l = String::new(); if r.read_line(&mut l).ok()? == 0 || l.trim().is_empty() { break; } if let Some((k, v)) = l.split_once(':') { if k.eq_ignore_ascii_case("content-length") { length = v.trim().parse().ok()?; } } }
    r.read_exact(&mut vec![0; length]).ok()?;
    let (method, path_) = first.split_once(' ').map(|(m, p)| (m.to_string(), p.split(' ').next().unwrap_or("").to_string()))?;
    let (code, v) = match path_.as_str() {
        "/tip" => { let mut t = json!({ "tepe": "0".repeat(64), "yukseklik": 0 }); if !carries { t["offers"] = json!(false); } (200, t) }
        "/rules" => (200, rules()),
        p if p.starts_with("/offer") || p.starts_with("/take") => (400, json!({ "hata": "no-offers" })),
        _ => (404, json!({ "hata": "none" })),
    };
    asked.lock().unwrap().push(format!("{method} {path_}"));
    let v = v.to_string();
    write!(&s, "HTTP/1.1 {code} X\r\ncontent-type: application/json\r\ncontent-length: {}\r\nconnection: close\r\n\r\n{v}", v.len()).ok()
}
