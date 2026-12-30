// Payments that a node was given and lost: `handed-over.json` next to the keystore (src/wallet_cli/handed.rs).
// Run: cargo test --release --test handed_over
//
// The real program runs against a real chain (jj_core::chain::Chain) behind a small node of our own: its queue can be lost, its last blocks can be left for
// others, and it can take a payment without an answer. The first trial runs against a real node that is killed.
mod common;
use common::{node_port, went_well};
use jj_core::chain::{find_work, full, Chain, Config, MIN_FEE, UNIT};
use jj_core::deal::{Ask, Deal};
use jj_core::services::write_address;
use jj_core::wallet::{account, account_from_seed, name_commit_tx, name_reveal_tx, seed, transfer_tx_, write_keystore, Account};
use serde_json::{json, Value};
use std::io::{Read, Write};
use std::net::{TcpListener, TcpStream};
use std::path::PathBuf;
use std::process::{Child, Command, Stdio};
use std::sync::atomic::{AtomicUsize, Ordering};
use std::sync::{Arc, Mutex};
use std::time::{Duration, Instant, SystemTime, UNIX_EPOCH};

const PASSWORD: &str = "throwaway password";
const NET: &str = "handed-test-1";
const DEPTH: i64 = 5;
const FUNDED: usize = 20;
const DAY: i64 = 86_400_000;
fn now() -> i64 { SystemTime::now().duration_since(UNIX_EPOCH).unwrap().as_millis() as i64 }

/// `holds`: a transaction is neither taken nor answered; `silent`: it is taken, and the answer never comes; `given`: how often one was handed over
struct World { z: Chain, rules: Value, blocks: Vec<Value>, miner: String, holds: bool, silent: bool, given: usize, asks: Vec<String>,
    /// what `/tx` says instead (nothing is taken); no block shows what is in it; the last final block; what happens before the so-manieth question for a number is answered.
    /// `over`: so much too high is the next number that it says, one less after each transaction (a waiting one that can no longer be paid is counted until then)
    /// `mute`: questions that begin like this get a 404; `lie`: what this node writes wherever a text of its own can stand
    mute: &'static str, lie: Option<String>, says: Option<(u16, Value)>, hides: bool, last: i64, last_tx: Value, over: i64, /** the next transaction that is handed in clears the queue first, as when what waits can no longer be paid */ clears: bool, then: Option<(usize, Box<dyn FnOnce(&mut World) + Send>)> }
// the only part of a chain that is not `Send` is the machine of RandomX, and this chain has none
unsafe impl Send for World {}
impl World {
    fn mine(&mut self, n: usize) {
        for _ in 0..n {
            let (mut b, work) = self.z.candidate(&self.miner, 200, now());
            find_work(&mut b, work, self.z.config.difficulty, 0, u64::MAX).expect("pow");
            self.z.add_block(&b, i64::MAX).expect("the block is accepted");
            self.blocks.push(b);
        }
    }
    /// the node starts again with so many of its blocks: what waited is gone
    fn restart(&mut self, blocks: usize) {
        self.z = Chain::new_(Config::from_rules(&self.rules, 1));
        self.blocks.truncate(blocks);
        for b in &self.blocks { self.z.add_block(b, i64::MAX).unwrap(); }
    }
    fn lose_queue(&mut self) { self.restart(self.blocks.len()); assert!(self.z.pending.is_empty()); }
    fn give(&mut self, t: &Value) { assert_eq!(self.z.admit_tx(t, 500, 64), None, "{t}"); }
    /// (number, amount, fee) of what this account has waiting
    fn waiting(&self, a: &Account) -> Vec<(i64, i64, i64)> { self.z.pending.iter().filter(|t| t["gon"] == a.address.as_str()).map(three).collect() }
    fn mined(&self, a: &Account) -> Vec<(i64, i64, i64)> { self.blocks.iter().flat_map(|b| b["txler"].as_array().unwrap()).filter(|t| t["gon"] == a.address.as_str()).map(three).collect() }
    fn answer(&mut self, path: &str, body: &[u8]) -> Option<Value> {
        self.asks.push(path.into());
        if !self.mute.is_empty() && path.starts_with(self.mute) { return None; }
        if path.starts_with("/seq/") { if let Some((n, f)) = self.then.take() { if n > 1 { self.then = Some((n - 1, f)); } else { f(self); } } }
        let path = path.split('?').next().unwrap();
        let last = |p: &str| path.strip_prefix(p).map(String::from);
        let height = self.z.height_at(&self.z.tip);
        if let Some(x) = &self.lie {
            let v = json!([{ "isim": x, "gon": x, "al": x, "sira": 0, "tur": x, "hash": x }, x]);
            if path.starts_with("/names/") || path.starts_with("/pending") { return Some(v); }
            if path.starts_with("/name/") { return Some(json!({ "isim": x, "bos": x, "sahip": x, "bitis": x })); }
        }
        match path {
            "/rules" => return Some(self.rules.clone()),
            "/tip" => return Some(json!({ "yukseklik": height, "tepe": self.z.tip })),
            "/pending" => return Some(json!(self.z.pending.iter().take(500).collect::<Vec<_>>())),
            "/offers" => return Some(json!({ "offers": [], "peers": 0, "carrying": 0, "notHeard": 0 })),
            "/confirmed" => return Some(json!({ "yukseklik": self.last })),
            "/tx" => {
                self.given += 1;
                self.over = (self.over - 1).max(0);
                if std::mem::take(&mut self.clears) { self.lose_queue(); }
                self.last_tx = serde_json::from_slice::<Value>(body).ok()?["tx"].clone();
                if self.holds { return Some(json!("nothing")); }
                if self.says.is_some() { return None; }
                let r = self.z.admit_tx(&serde_json::from_slice::<Value>(body).ok()?["tx"], 500, 64);
                return Some(if self.silent { json!("nothing") } else { json!({ "sonuc": r }) });
            }
            _ => {}
        }
        if last("/swap/").is_some() { return Some(json!({ "lock": null, "height": height, "time": now(), "final": false })); }
        if let Some(a) = last("/pending/") { return Some(json!(self.z.pending.iter().filter(|t| t["gon"] == a.as_str()).take(500).collect::<Vec<_>>())); }
        if let Some(a) = last("/seq/") { return Some(json!({ "sira": self.z.state().seq.get(a.as_str()).copied().unwrap_or(0) + self.z.pending.iter().filter(|t| t["gon"] == a.as_str()).count() as i64 + self.over })); }
        if let Some(a) = last("/balance/") { return Some(json!({ "yukseklik": height, "kilitYuksekligi": 0, "bakiye": self.z.state().balance.get(a.as_str()).copied().unwrap_or(0) })); }
        if let Some(n) = last("/name/") { return Some(self.z.state().names.get(n.as_str()).map_or(json!({ "isim": n, "bos": true }), |k| json!({ "isim": n, "sahip": k.owner, "bitis": k.expiry }))); }
        if last("/names/").is_some() { return Some(json!([])); }
        if let Some(h) = last("/block/") { return self.z.block(&h).map(|b| b.into_owned()); }
        let mut at = last("/blocks/")?;
        let mut l = Vec::new();
        while l.len() < 3 { let Some(mut b) = self.z.block(&at).map(|b| b.into_owned()) else { break }; if self.hides { b["txler"] = json!([]); } if let Some(x) = &self.lie { b["bulan"] = json!(x); b["note"] = json!(x); b["txler"] = json!([{ "tur": x, "gon": x, "al": x, "sira": x, "isim": x }]); } at = b["onceki"].as_str().unwrap_or("").to_string(); l.push(b); }
        (!l.is_empty()).then(|| json!(l))
    }
}
fn three(t: &Value) -> (i64, i64, i64) { let n = |k: &str| full(t.get(k)).unwrap_or(-1); (n("sira"), n("miktar"), n("ucret")) }
fn serve(mut s: TcpStream, w: &Mutex<World>) -> Option<()> {
    let (mut raw, mut part) = (Vec::new(), [0u8; 4096]);
    let (head, body) = loop {
        let n = s.read(&mut part).ok()?;
        if n == 0 { return None; }
        raw.extend_from_slice(&part[..n]);
        let Some(end) = raw.windows(4).position(|w| w == b"\r\n\r\n") else { continue };
        let head = String::from_utf8_lossy(&raw[..end]).to_string();
        let length: usize = head.lines().find_map(|l| l.strip_prefix("Content-Length: ")).and_then(|l| l.parse().ok()).unwrap_or(0);
        if raw.len() >= end + 4 + length { break (head, raw[end + 4..].to_vec()); }
    };
    let path = head.split_whitespace().nth(1)?;
    let (reply, holds, says) = { let mut w = w.lock().unwrap(); (w.answer(path, &body), w.holds, w.says.clone().filter(|_| path == "/tx")) };
    if reply == Some(json!("nothing")) { if holds { let _ = s.read(&mut part); } return None; }
    let (code, reply) = match reply { _ if says.is_some() => says.map(|(c, v)| (c, v.to_string())).unwrap(), Some(v) => (200, v.to_string()), None => (404, "{}".into()) };
    s.write_all(format!("HTTP/1.0 {} OK\r\nContent-Length: {}\r\n\r\n{}", code, reply.len(), reply).as_bytes()).ok()
}

struct Out { ok: bool, out: String, err: String }
struct Setup { dir: PathBuf, node: String, w: Arc<Mutex<World>>, me: Vec<Account>, to: String }
impl Drop for Setup { fn drop(&mut self) { let _ = std::fs::remove_dir_all(&self.dir); } }
fn keystore(name: &str, network: Option<&str>) -> (PathBuf, Vec<Account>) {
    static NO: AtomicUsize = AtomicUsize::new(0);
    let dir = std::env::temp_dir().join(format!("jj-handed-{}-{}-{}", name, std::process::id(), NO.fetch_add(1, Ordering::SeqCst)));
    std::fs::create_dir_all(&dir).unwrap();
    let words = jj_core::wallet::new_mnemonic();
    let mut k = write_keystore(&words, PASSWORD, 2).unwrap();
    if let Some(n) = network { k["network"] = json!(n); }
    std::fs::write(dir.join("k.json"), k.to_string()).unwrap();
    (dir, (0..2).map(|n| account(&seed(&words, ""), n)).collect())
}
fn recipient() -> String { write_address(&account_from_seed([7; 32]).address).unwrap() }
impl Setup {
    /// account 0 has the rewards of the first blocks
    fn new() -> Setup {
        let (dir, me) = keystore("w", Some(NET));
        // (with a window of 2 the required work never changes, however fast the blocks come)
        let rules = json!({ "network": NET, "networkSigHeight": 1, "window": 2, "nameCommitHeight": 1, "transferHeight": 1, "feeHeight": 1, "stateDepth": DEPTH });
        let mut w = World { z: Chain::new_(Config::from_rules(&rules, 1)), rules, blocks: Vec::new(), miner: me[0].address.clone(), holds: false, silent: false, given: 0, asks: Vec::new(), says: None, hides: false, last: 0, last_tx: Value::Null, mute: "", lie: None, over: 0, clears: false, then: None };
        w.mine(FUNDED);
        w.miner = account_from_seed([99; 32]).address;
        let (w, l) = (Arc::new(Mutex::new(w)), TcpListener::bind("127.0.0.1:0").unwrap());
        let (node, seen) = (format!("http://{}", l.local_addr().unwrap()), w.clone());
        std::thread::spawn(move || for s in l.incoming().flatten() { let w = seen.clone(); std::thread::spawn(move || serve(s, &w)); });
        Setup { dir, node, w, me, to: recipient() }
    }
    fn world(&self) -> std::sync::MutexGuard<'_, World> { self.w.lock().unwrap() }
    // each lets go of the world before the next one is asked
    fn waiting(&self) -> Vec<(i64, i64, i64)> { self.world().waiting(&self.me[0]) }
    fn mined(&self) -> Vec<(i64, i64, i64)> { self.world().mined(&self.me[0]) }
    /// takes the numbers 0 and 1
    fn owns_alice(&self) {
        let (mut w, a, salt) = (self.world(), &self.me[0], "ab".repeat(16));
        w.give(&name_commit_tx(a, "alice", &salt, 2 * UNIT, MIN_FEE, 0, Some(NET))); w.mine(12);
        w.give(&name_reveal_tx(a, "alice", &salt, 1, Some(NET))); w.mine(1);
    }
    fn given(&self) -> usize { self.world().given }
    fn file(&self) -> PathBuf { self.dir.join("handed-over.json") }
    fn kept(&self) -> Vec<Value> { std::fs::read(self.file()).map_or(Vec::new(), |b| serde_json::from_slice::<Value>(&b).unwrap()["payments"].as_array().unwrap().clone()) }
    fn open_(&self) -> Vec<Value> { self.kept().into_iter().filter(|e| e["closed"].is_null()).collect() }
    fn change(&self, f: impl Fn(&mut Value)) { let mut l = self.kept(); l.iter_mut().for_each(f); std::fs::write(self.file(), json!({ "payments": l }).to_string()).unwrap(); }
    fn start(&self, args: &[&str]) -> Child { self.start_typing(args, &format!("{PASSWORD}\n")) }
    fn start_typing(&self, args: &[&str], typed: &str) -> Child {
        let mut p = Command::new(env!("CARGO_BIN_EXE_jjnet")).args(args).args(["--node", &self.node, "--keystore"]).arg(self.dir.join("k.json"))
            .env("JJ_DATA", self.dir.join("elsewhere")).env_remove("JJ_INPUT").stdin(Stdio::piped()).stdout(Stdio::piped()).stderr(Stdio::piped()).spawn().unwrap();
        let _ = p.stdin.take().unwrap().write_all(typed.as_bytes());
        p
    }
    fn run(&self, args: &[&str]) -> Out { end(self.start(args)) }
    fn fine(&self, args: &[&str]) -> Out { let o = self.run(args); assert!(o.ok, "{args:?}: {}{}", o.out, o.err); o }
    /// as the desktop program calls it for a page
    fn page(&self, more: Value) -> Out {
        let mut sec = json!({ "expect-network": NET, "node": self.node, "keystore": self.dir.join("k.json"), "fee-exact": "0,001" });
        for (k, v) in more.as_object().unwrap() { sec[k] = v.clone(); }
        let job = json!({ "is": "ode", "kime": self.to, "miktar": "5" }).to_string();
        let mut p = Command::new(env!("CARGO_BIN_EXE_jjnet")).env("JJ_DATA", self.dir.join("elsewhere")).env("JJ_INPUT", "json").stdin(Stdio::piped()).stdout(Stdio::piped()).stderr(Stdio::piped()).spawn().unwrap();
        p.stdin.take().unwrap().write_all(json!({ "kalan": ["gateway-job", job, "alice.jj"], "sec": sec, "parola": PASSWORD }).to_string().as_bytes()).unwrap();
        end(p)
    }
    /// It is to end by itself. If it does what it is not to do (`wrong`), it is stopped, and what it said is there all the same
    fn ends(&self, mut p: Child, wrong: impl Fn() -> bool) -> Out {
        let mut over = false;
        self.until("an end", || { over = p.try_wait().unwrap().is_some(); over || wrong() });
        if over { end(p) } else { let _ = p.kill(); end_killed(p) }
    }
    /// An error of the first step says nothing of a commitment, and none was written down
    fn no_commitment(&self, o: &Out) { assert!(!o.ok && !format!("{}{}", o.out, o.err).contains("commitment is kept") && !self.dir.join("name-commits.json").exists(), "{}{}", o.out, o.err); }
    fn until(&self, what: &str, mut f: impl FnMut() -> bool) { let end = Instant::now() + Duration::from_secs(60); while !f() { assert!(Instant::now() < end, "{what}"); std::thread::sleep(Duration::from_millis(20)); } }
}
fn end(p: Child) -> Out { let o = p.wait_with_output().unwrap(); Out { ok: went_well(o.status), out: String::from_utf8_lossy(&o.stdout).into(), err: String::from_utf8_lossy(&o.stderr).into() } }
const AGAIN: &str = "handed over again: ";
const FIVE: (i64, i64, i64) = (0, 5 * UNIT, MIN_FEE);
const NIM: &str = "NQ7700000000000000000000000000000001";
fn ask(buyer: &Account) -> Ask { Ask { network: NET.into(), buyer: buyer.address.clone(), jj: 5 * UNIT, coin: "NIM-test".into(), other: 100_000, pays_from: NIM.into(), until: now() + 3_600_000, nonce: "c".repeat(64) } }

struct Node(Child);
impl Drop for Node { fn drop(&mut self) { let _ = self.0.kill(); let _ = self.0.wait(); } }
#[test]
fn a_node_that_is_killed_with_the_payment_in_its_queue_gets_it_again() {
    let (dir, me) = keystore("n", Some(NET));
    let (port, to) = (node_port(), recipient());
    let node = format!("http://127.0.0.1:{port}");
    let get = |path: &str| jj_core::client::get_json(&format!("{node}{path}"));
    let start = |mine: &str| {
        let log = std::fs::File::create(dir.join("node.log")).unwrap();
        let n = Node(Command::new(env!("CARGO_BIN_EXE_jjnet")).args(["node", "--network", NET, "--block-time", "1", "--difficulty", "8", "--discovery", "0", "--mine", mine, "--reward", &me[0].address, "--port", &port.to_string(), "--data"]).arg(dir.join("chain"))
            .env("LOCALAPPDATA", &dir).env("XDG_STATE_HOME", &dir).env_remove("JJ_INPUT").stdin(Stdio::null()).stdout(log.try_clone().unwrap()).stderr(log).spawn().unwrap());
        let end = Instant::now() + Duration::from_secs(60);
        while get("/tip").is_none() { assert!(Instant::now() < end, "{}", std::fs::read_to_string(dir.join("node.log")).unwrap()); std::thread::sleep(Duration::from_millis(100)); }
        n
    };
    let height = || get("/tip").and_then(|t| full(t.get("yukseklik"))).unwrap_or(0);
    let grow = |by: i64| { let (to, end) = (height() + by, Instant::now() + Duration::from_secs(120)); while height() < to { assert!(Instant::now() < end, "no block comes"); std::thread::sleep(Duration::from_millis(100)); } };
    // of the wallet: the node puts a record of its own there too, some time after it has started
    let waits = || get("/pending").unwrap().as_array().unwrap().iter().filter(|t| t["gon"] == me[0].address.as_str()).count();
    let wallet = |args: &[&str]| {
        let mut p = Command::new(env!("CARGO_BIN_EXE_jjnet")).args(args).args(["--node", &node, "--keystore"]).arg(dir.join("k.json")).env("JJ_DATA", &dir).env_remove("JJ_INPUT").stdin(Stdio::piped()).stdout(Stdio::piped()).stderr(Stdio::piped()).spawn().unwrap();
        let _ = p.stdin.take().unwrap().write_all(format!("{PASSWORD}\n").as_bytes());
        let o = end(p);
        assert!(o.ok, "{args:?}: {}{}", o.out, o.err);
        o
    };
    let n = start("1");
    grow(2);
    drop(n);
    let n = start("0");
    assert!(wallet(&["send", &to, "5"]).out.contains("sent: 5,00 JJ"));
    assert_eq!(waits(), 1);
    drop(n);
    let n = start("0");
    assert_eq!(waits(), 0, "the node has lost it");
    let o = wallet(&["history"]);
    assert!(o.out.lines().any(|l| l.starts_with("waiting  sent  -5,00 JJ") && l.contains(&to)), "{}", o.out);
    assert!(o.err.starts_with(AGAIN) && o.err.contains("not a new one") && o.err.contains(&to), "{}", o.err);
    assert!(wallet(&["history"]).err.is_empty(), "nothing is said when nothing is done");
    drop(n);
    let n = start("1");
    wallet(&["balance"]);
    grow(3);
    let o = wallet(&["history"]);
    assert_eq!(o.out.lines().filter(|l| l.contains("  sent  ")).count(), 1, "{}", o.out);
    assert!(!o.out.contains("waiting"), "{}", o.out);
    drop(n);
    let _ = std::fs::remove_dir_all(&dir);
}

#[test]
fn an_equal_payment_that_waits_is_not_made_twice_without_a_word() {
    let s = Setup::new();
    s.fine(&["send", &s.to, "5"]);
    // the first one waits at the node, and then only in the file
    for lost in [false, true] {
        if lost { s.world().lose_queue(); }
        let o = s.run(&["send", &s.to, "5"]);
        assert!(!o.ok && o.err.contains("the same payment waits already: the payment of 5,00 JJ to ") && o.err.contains(&s.to) && o.err.contains(", signed ") && o.err.contains("--second-payment"), "{}", o.err);
        assert_eq!((o.err.contains(AGAIN), s.waiting()), (lost, vec![FIVE]), "{}", o.err);
    }
    let o = s.page(json!({}));
    assert!(!o.ok && o.out.is_empty() && o.err.contains("the same payment waits already"), "{}{}", o.out, o.err);
    assert!(!s.run(&["send", &s.to, "5", "--second-payment", "--account", "1"]).err.contains("waits already"), "another account");
    // another amount is another payment: no question, and the next number
    s.world().lose_queue();
    let o = s.fine(&["send", &s.to, "6"]);
    assert!(o.err.starts_with(AGAIN), "{}", o.err);
    assert_eq!(s.waiting(), [FIVE, (1, 6 * UNIT, MIN_FEE)]);
    s.fine(&["send", &s.to, "5", "--second-payment"]);
    assert!(s.run(&["send", &s.to, "5", "--second-payment", "--fee", "0,002"]).ok);
    let o = s.page(json!({ "second-payment": "1" }));
    assert!(o.ok && serde_json::from_str::<Value>(o.out.lines().last().unwrap()).unwrap().as_object().unwrap().keys().eq(["tamam", "alici", "aliciJj", "miktar", "ucret"]), "a site hears of its own payment only: {}{}", o.out, o.err);
    assert_eq!(s.waiting().iter().map(|x| (x.0, x.1 / UNIT)).collect::<Vec<_>>(), [(0, 5), (1, 6), (2, 5), (3, 5), (4, 5)]);
    // in a block it does not wait any more
    s.world().mine(1);
    s.fine(&["send", &s.to, "5"]);
    assert_eq!((s.mined().len(), s.waiting().len()), (5, 1));
}
/// The question itself, at a pseudo-terminal: only "yes" pays a second time
#[cfg(unix)]
#[test]
fn at_a_terminal_the_wallet_asks_before_an_equal_payment() {
    use std::os::fd::FromRawFd;
    // `away`: the node has lost the first one, and a new one goes in its place. `comes`: it is there again after the question
    for (word, away, comes, waiting) in [("no", false, false, 1), ("yes", false, false, 2), ("no", true, false, 0), ("yes", true, false, 1), ("yes", true, true, 1)] {
        let s = Setup::new();
        s.fine(&["send", &s.to, "5"]);
        let t = s.world().z.pending[0].clone();
        if away { s.world().lose_queue(); s.change(|e| e["asked"] = json!(now() - DAY - 60_000)); }
        if comes { s.world().then = Some((2, Box::new(move |w| w.give(&t)))); }
        let (mut m, mut t) = (0, 0);
        assert_eq!(unsafe { libc::openpty(&mut m, &mut t, std::ptr::null_mut(), std::ptr::null_mut(), std::ptr::null_mut()) }, 0, "openpty");
        let (mut master, slave) = unsafe { (std::fs::File::from_raw_fd(m), std::fs::File::from_raw_fd(t)) };
        let mut c = Command::new(env!("CARGO_BIN_EXE_jjnet"));
        c.args(["send", &s.to, "5", "--node", &s.node, "--keystore"]).arg(s.dir.join("k.json")).env("JJ_DATA", s.dir.join("elsewhere")).env_remove("JJ_INPUT");
        c.stdin(slave.try_clone().unwrap()).stdout(slave.try_clone().unwrap()).stderr(slave);
        let mut child = c.spawn().unwrap();
        drop(c);       // the last copies of the terminal's other end: reading stops when the program ends
        let (mut screen, mut part, mut typed) = (String::new(), [0u8; 1024], 0);
        while let Ok(n) = master.read(&mut part) {
            if n == 0 { break; }
            screen.push_str(&String::from_utf8_lossy(&part[..n]));
            for (no, (question, reply)) in [(if away { "Type yes to make a new one: " } else { "Type yes to pay a second time: " }, word), ("Keystore password: ", PASSWORD)].iter().enumerate() {
                if typed == no && screen.contains(question) { master.write_all(format!("{reply}\n").as_bytes()).unwrap(); typed += 1; }
            }
        }
        assert_eq!(went_well(child.wait().unwrap()), word == "yes" && !comes, "{screen}");
        assert!(screen.contains("the payment of 5,00 JJ to ") && screen.contains(", signed ") && screen.contains("the node's answer changed") == comes, "{screen}");
        assert_eq!(s.waiting().len(), waiting, "{screen}");
        s.world().mine(1);
        assert_eq!(s.mined().len(), waiting, "{screen}");
    }
}

#[test]
fn a_raised_payment_goes_with_the_higher_fee_and_ends_with_either() {
    for lower in [false, true] {
        let s = Setup::new();
        s.fine(&["send", &s.to, "5"]);
        let first = s.world().z.pending[0].clone();
        s.fine(&["raise", "--fee", "0,008"]);
        assert_eq!((s.kept().len(), s.kept()[0]["txs"].as_array().unwrap().len()), (1, 2));
        s.world().lose_queue();
        let o = if lower { s.world().give(&first); s.fine(&["balance"]) } else { s.fine(&["balance"]) };
        assert_eq!((s.waiting(), o.err.is_empty()), (vec![(0, 5 * UNIT, if lower { MIN_FEE } else { UNIT * 8 / 1000 })], lower), "{}", o.err);
        s.world().mine(1 + DEPTH as usize);
        let o = s.fine(&["balance"]);
        assert!(o.err.is_empty() && s.open_().is_empty(), "{} {:?}", o.err, s.kept());
        assert_eq!(s.mined().len(), 1);
    }
    // the balance is gone for the higher fee, and the node takes the lower one
    let s = Setup::new();
    let all = s.world().z.state().balance[&s.me[0].address];
    s.fine(&["send", &s.to, "5"]);
    s.fine(&["raise", "--fee", "0,008"]);
    s.world().lose_queue();
    let t = json!({ "payments": s.kept().iter().map(|e| { let mut e = e.clone(); e["txs"][1] = s.me[0].with_fee(&e["txs"][1], all); e }).collect::<Vec<_>>() });
    std::fs::write(s.file(), t.to_string()).unwrap();
    s.fine(&["balance"]);
    assert_eq!(s.waiting(), [FIVE]);
    // a raise that is refused leaves what was there
    let before = s.kept();
    let o = s.run(&["raise", "--fee", "5000"]);
    assert!(!o.ok && o.err.contains("the balance does not cover the new fee") && s.kept() == before, "{}", o.err);
}

#[test]
fn a_payment_whose_number_was_used_stays_as_closed_for_a_week() {
    let s = Setup::new();
    s.fine(&["send", &s.to, "5"]);
    { let mut w = s.world(); w.lose_queue(); w.give(&transfer_tx_(&s.me[0], &s.me[1].address, 3 * UNIT, MIN_FEE, 0, Some(NET))); }
    // the other one waits: that is said, and nothing is handed over
    let given = s.given();
    let o = s.fine(&["balance"]);
    assert!(o.err.starts_with("ANOTHER ONE WAITS IN PLACE OF: the payment of 5,00 JJ to ") && o.err.contains("both could be paid") && s.kept().len() == 1, "{}", o.err);
    let o = s.run(&["send", &s.to, "5"]);
    assert!(!o.ok && o.err.contains("ERROR: another transaction waits in place of the same payment: ") && o.err.contains("BOTH can be paid") && s.given() == given, "{}", o.err);
    // its block can still be left: said each time, and nobody hears that it is to be sent anew
    s.world().mine(1);
    for _ in 0..2 {
        let o = s.fine(&["history"]);
        assert!(o.err.starts_with(&format!("MAY NOT GO: the payment of 5,00 JJ to {}, signed ", s.to)) && o.err.contains(&format!("Block {} has another", FUNDED + 1)) && o.err.contains("Do not send it anew before that: both could be paid."), "{}", o.err);
        assert_eq!(o.out.lines().filter(|l| l.contains("  sent  -5,00 JJ  ") && l.contains(&s.to) && l.ends_with("  may not go")).count(), 1, "{}", o.out);
    }
    let id = s.fine(&["send-again"]).out.split(' ').next().unwrap().to_string();
    for c in [&["send", &s.to, "5"][..], &["send-again", &id]] {
        let o = s.run(c);
        assert!(!o.ok && (o.err.contains("ERROR: the same payment may not go: ") && o.err.contains("BOTH can be paid") || c[0] == "send-again" && o.err.contains("may not go: block")), "{}", o.err);
        assert!(c[0] == "send" || o.err.lines().count() == 1, "one line: {}", o.err);
    }
    s.world().mine(DEPTH as usize - 1);
    assert!(s.fine(&["balance"]).err.starts_with("MAY NOT GO: "));
    s.world().mine(1);
    let o = s.fine(&["history"]);
    assert!(o.err.starts_with("DID NOT GO: the payment of 5,00 JJ to ") && o.err.contains(&format!("Block {} ", FUNDED + 1)) && o.err.contains("cannot go any more"), "{}", o.err);
    // one line can be missed: it comes with every command for a day, and the history has it for a week
    assert!(s.fine(&["balance"]).err.starts_with("DID NOT GO: "));
    // the advice was to send it anew, so nothing is asked, and it is paid once
    let file = s.kept();
    let world = { let w = s.world(); w.blocks.clone() };
    s.fine(&["send", &s.to, "5"]);
    s.world().mine(1);
    assert_eq!(s.mined().iter().filter(|x| x.1 == 5 * UNIT).count(), 1);
    { let mut w = s.world(); w.blocks = world; let n = w.blocks.len(); w.restart(n); }
    std::fs::write(s.file(), json!({ "payments": file }).to_string()).unwrap();
    let given = s.given();
    // a time that is ahead was written by a clock that has been set back: from now on
    s.change(|e| e["closed"] = json!(now() + DAY));
    s.fine(&["balance"]);
    assert!((now() - 60_000..=now()).contains(&s.kept()[0]["closed"].as_i64().unwrap()));
    let line = |o: &Out| o.out.lines().filter(|l| l.contains("  did-not-go  5,00 JJ  ") && l.contains(&s.to) && l.ends_with("  did not go")).count();
    for (age, said, shown) in [(0, true, 1), (DAY - 60_000, true, 1), (DAY + 60_000, false, 1), (7 * DAY - 60_000, false, 1), (7 * DAY + 60_000, false, 0)] {
        s.change(|e| e["closed"] = json!(now() - age));
        let o = s.fine(&["history"]);
        assert_eq!((o.err.contains("DID NOT GO: "), line(&o), s.kept().len()), (said, shown, shown), "{age}: {}{}", o.out, o.err);
        if shown == 0 { break; }
        assert!(s.fine(&["send-again"]).out.contains(": DID NOT GO, and cannot go any more: block "));
        // closed is closed, also when the chain leaves the other one's block
        let blocks = s.world().blocks.clone();
        for left in [false, true] {
            if left { s.world().restart(FUNDED); }
            let o = s.run(&["send-again", &id]);
            assert!(!o.ok && o.err.contains("has another transaction of this account with its number. Nothing was sent.") && o.err.lines().count() == 1, "one line: {}", o.err);
        }
        { let mut w = s.world(); w.blocks = blocks; let n = w.blocks.len(); w.restart(n); }
    }
    assert_eq!(s.given(), given);
    s.fine(&["send", &s.to, "5"]);
    assert_eq!(s.waiting(), [(1, 5 * UNIT, MIN_FEE)]);
}

#[test]
fn a_block_that_is_left_brings_the_payment_back_until_it_is_deep() {
    let s = Setup::new();
    s.fine(&["send", &s.to, "5"]);
    s.world().mine(1);
    assert!(s.fine(&["balance"]).err.is_empty());
    assert_eq!(s.kept()[0]["block"], FUNDED + 1);
    // whether that block is still there is looked for down to it, and no further
    s.world().asks.clear();
    s.fine(&["balance"]);
    assert_eq!(s.world().asks.iter().filter(|p| p.starts_with("/blocks/")).map(|p| p.split("?most=").nth(1).unwrap().to_string()).collect::<Vec<_>>(), ["1"]);
    // a node that does not have this block yet is behind, and says nothing about it
    s.world().restart(FUNDED);
    let given = s.given();
    let o = s.fine(&["balance"]);
    assert_eq!((o.err.as_str(), s.given()), ("", given));
    { let mut w = s.world(); w.mine(3); assert!(w.mined(&s.me[0]).is_empty()); }
    let o = s.fine(&["balance"]);
    assert!(o.err.starts_with(AGAIN), "{}", o.err);
    assert_eq!(s.waiting(), [FIVE]);
    s.world().mine(DEPTH as usize);
    s.fine(&["balance"]);
    assert_eq!(s.kept()[0]["block"], FUNDED + 4, "four blocks on it: a node still follows another branch");
    s.world().mine(1);
    s.fine(&["balance"]);
    assert!(s.open_().is_empty());
    assert_eq!(s.mined().len(), 1);
}
/// `send-again <id>` is what a user clicks who is not sure. It says DONE for as long as a closed one is known, and what was paid stops nothing
#[test]
fn what_was_paid_is_known_for_a_week() {
    let s = Setup::new();
    s.fine(&["send", &s.to, "5"]);
    let id = s.fine(&["send-again"]).out[..8].to_string();
    s.world().mine(1 + DEPTH as usize);
    s.fine(&["balance"]);
    for _ in 0..2 { let o = s.fine(&["send-again", &id.to_uppercase()]); assert!(o.out.starts_with("DONE: the payment of 5,00 JJ to ") && o.err.is_empty(), "{}{}", o.out, o.err); }
    assert!(s.fine(&["send-again"]).out.starts_with("no payment is kept"));
    let o = s.fine(&["history"]);
    assert_eq!((o.out.matches("  sent  ").count(), o.err.as_str()), (1, ""), "{}", o.out);
    // the chain is begun anew: the same number, recipient and amount are the same id again, and that one is open
    let chain = s.world().blocks.clone();
    s.world().restart(FUNDED);
    let o = s.fine(&["send", &s.to, "5"]);
    assert!(o.err.is_empty() && s.kept().len() == 1 && s.open_().len() == 1, "{}{:?}", o.err, s.kept());
    assert!(s.fine(&["send-again", &id]).out.starts_with("AT THE NODE: "));
    { let mut w = s.world(); w.blocks = chain; let n = w.blocks.len(); w.restart(n); }
    s.fine(&["balance"]);
    // an equal one is a new payment, without a question
    assert!(s.fine(&["send", &s.to, "5"]).err.is_empty());
    s.change(|e| if !e["closed"].is_null() { e["closed"] = json!(now() - 7 * DAY - 60_000); });
    let o = s.run(&["send-again", &id]);
    assert!(!o.ok && o.err.starts_with(&format!("ERROR: NOT KEPT: this wallet knows no payment {id}. ")), "{}", o.err);
}
/// The first words are what a program reads, so each end has its own, on one line
#[test]
fn every_end_of_a_chosen_payment_has_its_first_words() {
    let other = |s: &Setup| { let t = transfer_tx_(&s.me[0], &s.me[1].address, UNIT, MIN_FEE, 0, Some(NET)); s.world().give(&t); };
    type Then<'a> = Box<dyn Fn(&Setup) + 'a>;
    let ends: Vec<(&str, Then)> = vec![
        ("NO CLEAR ANSWER: ", Box::new(|s| { s.world().lose_queue(); s.world().says = Some((502, json!({}))); })),
        ("NOT TAKEN: ", Box::new(|s| { s.world().lose_queue(); s.world().says = Some((200, json!({ "sonuc": "balance" }))); })),
        ("ANOTHER ONE WAITS IN PLACE OF: ", Box::new(|s| { s.world().lose_queue(); other(s); })),
        ("MAY NOT GO: ", Box::new(|s| { s.world().lose_queue(); other(s); s.world().mine(1); })),
        ("DID NOT GO: ", Box::new(|s| { s.world().lose_queue(); other(s); s.world().mine(1 + DEPTH as usize); })),
        ("NOT KNOWN WHAT BECAME OF: ", Box::new(|s| { s.world().mine(1); s.world().hides = true; })),
        // the block is known from the file, and this node does not have it
        ("SEEN EARLIER: ", Box::new(|s| { s.world().mine(1); s.fine(&["balance"]); s.world().restart(FUNDED); s.world().mute = "/seq/"; })),
    ];
    for (first, then) in &ends {
        let s = Setup::new();
        s.fine(&["send", &s.to, "5"]);
        let id = s.fine(&["send-again"]).out[..8].to_string();
        then(&s);
        let o = s.run(&["send-again", &id]);
        assert!(!o.ok && o.out.is_empty() && o.err.starts_with(&format!("ERROR: {first}the payment of 5,00 JJ to ")) && o.err.lines().count() == 1, "{first}: {}{}", o.out, o.err);
        assert_eq!(o.err.contains("It may have been paid."), first.starts_with("NOT KNOWN"), "{}", o.err);
        if first.starts_with("SEEN") { assert!(s.fine(&["send-again"]).out.contains(&format!("was seen in block {} earlier, and this node does not show that block now", FUNDED + 1))); }
    }
    let s = Setup::new();
    let o = s.run(&["send-again", "00000000"]);
    assert!(!o.ok && o.err.starts_with("ERROR: NOT KEPT: ") && o.err.lines().count() == 1, "{}", o.err);
}
/// Two payments with one number: the one that the user asked for last goes, whatever the other one's chances are by now
#[test]
fn of_two_with_one_number_the_newer_one_goes() {
    let s = Setup::new();
    s.world().miner = s.me[0].address.clone();
    let most = (s.world().z.state().balance[&s.me[0].address] / UNIT * 3 / 4).to_string();
    s.fine(&["send", &s.to, &most]);
    let id = s.fine(&["send-again"]).out[..8].to_string();
    // half of the blocks: too little for the first one
    s.world().restart(FUNDED / 2);
    let o = s.fine(&["send", &s.to, "7"]);
    assert!(o.err.contains("REFUSED FOR NOW: ") && s.waiting() == [(0, 7 * UNIT, MIN_FEE)], "{}", o.err);
    // there is enough for either again, and the node has neither
    { let mut w = s.world(); w.lose_queue(); w.mine(FUNDED); }
    let o = s.fine(&["balance"]);
    assert_eq!(s.waiting(), [(0, 7 * UNIT, MIN_FEE)], "{}", o.err);
    assert!(o.err.contains("ANOTHER ONE WAITS IN PLACE OF: the payment of "), "{}", o.err);
    // the node does not take the newer one now: the older one is not tried in its place
    s.world().lose_queue();
    s.world().says = Some((200, json!({ "sonuc": "balance" })));
    let given = s.given();
    let o = s.fine(&["balance"]);
    assert_eq!(s.given(), given + 1);
    assert!(o.err.contains("REFUSED FOR NOW: the payment of 7,00 JJ to ") && o.err.contains("GIVEN UP FOR A NEWER ONE: the payment of ") && o.err.contains(&format!("send-again {id}.")), "{}", o.err);
    s.world().says = None;
    // the user's word turns it round
    s.world().lose_queue();
    assert!(s.fine(&["send-again", &id]).out.starts_with("AT THE NODE: "));
    s.world().lose_queue();
    s.fine(&["balance"]);
    assert_eq!(s.waiting()[0].1.to_string(), format!("{most}{}", &UNIT.to_string()[1..]));
}
/// The first step is in a block and paid for, and the program has ended. The file of kept payments, another run or a node that is behind do not keep the second step from going
#[test]
fn a_name_that_was_begun_is_finished_without_the_file() {
    for (case, says) in [("broken", "WARNING: UNREADABLE FILE: "), ("busy", "note: another run of this wallet"), ("behind", "")] {
        for finish in [true, false] {
            let s = Setup::new();
            let mut p = s.start(&["name-register", "carol"]);
            s.until("the first step", || s.waiting().len() == 1);
            let _ = p.kill();
            end_killed(p);
            s.world().mine(3);
            let lock = std::fs::OpenOptions::new().read(true).write(true).create(true).truncate(false).open(s.dir.join("handed-over.lock")).unwrap();
            match case {
                "broken" => std::fs::write(s.file(), "[]").unwrap(),
                "busy" => { std::fs::write(s.file(), "{\"payments\":[]}").unwrap(); lock.lock().unwrap(); }
                _ => { let e = json!({ "network": NET, "signed": now(), "asked": now(), "block": FUNDED + 50, "hash": "a".repeat(64), "txs": [transfer_tx_(&s.me[0], &s.me[1].address, UNIT, MIN_FEE, 1, Some(NET))] }); std::fs::write(s.file(), json!({ "payments": [e] }).to_string()).unwrap(); }
            }
            let o = s.run(if finish { &["name-register", "carol", "--finish"] } else { &["name-register", "carol"] });
            assert!(o.ok && o.err.contains(says) && s.world().last_tx["tur"] == "isim", "{case} {finish}: {}{}", o.out, o.err);
            // the name is this wallet's now. To extend it is to send, so the broken file stops it, and nobody hears that it goes on
            if case == "broken" {
                s.world().mine(1);
                let given = s.given();
                let o = s.run(&["name-register", "carol"]);
                assert!(!o.ok && o.err.contains("WARNING: UNREADABLE FILE: ") && o.err.contains("ERROR: UNREADABLE FILE: ") && !o.err.contains("goes on without it") && s.given() == given, "{}{}", o.out, o.err);
            }
            if case == "behind" { assert!(o.err.contains(&format!("WARNING: this node is behind: it does not have block {} yet", FUNDED + 50)), "{}", o.err); }
        }
    }
}
/// The node counted something that can no longer be paid: the second step takes the number that is free, once
#[test]
fn the_second_step_reads_its_number_again_once() {
    for over in [1, 2] {
        let s = Setup::new();
        let mut p = s.start(&["name-register", "carol"]);
        s.until("the first step", || s.waiting().len() == 1);
        let _ = p.kill();
        end_killed(p);
        { let mut w = s.world(); w.mine(3); (w.over, w.given) = (over, 0); }
        let o = s.ends(s.start(&["name-register", "carol", "--finish"]), || s.world().given > 2);
        assert_eq!((o.ok, s.given(), s.world().last_tx["sira"].clone()), (over == 1, 2, json!(over)), "{}{}", o.out, o.err);
    }
}
/// Another run holds the file for longer than anybody waits. (This one takes as long as the program does, two and a half minutes)
#[test]
fn a_file_that_stays_busy_stops_what_sends() {
    let s = Setup::new();
    let lock = std::fs::OpenOptions::new().read(true).write(true).create(true).truncate(false).open(s.dir.join("handed-over.lock")).unwrap();
    lock.lock().unwrap();
    std::fs::write(s.file(), "{\"payments\":[]}").unwrap();
    let runs: Vec<Child> = [&["send", &s.to, "5"][..], &["name-register", "carol"]].iter().map(|c| s.start(c)).collect();
    for p in runs {
        let o = end(p);
        assert!(o.err.contains("ERROR: BUSY: another run of this wallet is sending at this moment. Nothing was sent."), "{}", o.err);
        s.no_commitment(&o);
    }
    assert_eq!(s.given(), 0);
}
/// The folder can be read and nothing can be written there
#[test]
fn a_folder_without_a_lock_sends_nothing() {
    let s = Setup::new();
    s.world().rules["bondHeight"] = json!(1);
    let path = s.dir.join("identity.json");
    let me = account_from_seed(jj_core::services::Identity::from_file(&path).unwrap().seed());
    { let mut w = s.world(); w.give(&transfer_tx_(&s.me[0], &me.address, 50 * UNIT, MIN_FEE, 0, Some(NET))); w.mine(1); }
    std::fs::create_dir(s.dir.join("handed-over.lock")).unwrap();
    for c in [&["send", &s.to, "5"][..], &["name-register", "carol"], &["bond", "1", "--identity", path.to_str().unwrap(), "--expect-network", NET]] {
        let o = s.run(c);
        assert!(o.err.contains("ERROR: cannot write ") && o.err.trim_end().ends_with("Nothing was sent."), "{c:?}: {}", o.err);
        s.no_commitment(&o);
    }
    assert_eq!(s.given(), 0);
}
/// The lock of a swap is not kept, so its number is held until the node has it: another run would take the same one
#[test]
fn the_lock_of_a_swap_holds_its_number() {
    let s = Setup::new();
    s.world().rules["swapHeight"] = json!(1);
    s.world().holds = true;
    let request = ask(&s.me[1]).text(&s.me[1]);
    let mut p = s.start_typing(&["swap-lock", &request], &format!("{PASSWORD}\nyes\n"));
    s.until("the lock is handed over", || s.given() == 1 || p.try_wait().unwrap().is_some());
    let kind = s.world().last_tx["tur"].clone();
    let file = std::fs::OpenOptions::new().read(true).write(true).open(s.dir.join("handed-over.lock"));
    let held = file.as_ref().is_ok_and(|f| matches!(f.try_lock(), Err(std::fs::TryLockError::WouldBlock)));
    let _ = p.kill();
    let o = end_killed(p);
    assert!(kind == "takas-kilit" && held, "{kind} {held}: {}{}", o.out, o.err);
}
/// The key that signs names the file that is looked at, so the word is refused where another key signs
#[test]
fn an_identity_belongs_to_five_commands() {
    let s = Setup::new();
    for c in [&["balance"][..], &["history"], &["name-register", "carol"], &["name-transfer", "alice", &s.to], &["swaps"], &["offer-take", &s.to], &["names-unfinished"]] {
        let o = s.run(&[c, &["--identity", "x.json", "--expect-network", NET]].concat());
        assert!(!o.ok && o.err.contains("--identity belongs to send, raise, send-again, bond and unbond. Nothing was sent.") && s.world().asks.is_empty(), "{c:?}: {}{}", o.out, o.err);
    }
}
/// An older node does not say what waits of one account
#[test]
fn what_waits_is_seen_at_an_older_node_too() {
    for mute in ["", "/pending/"] {
        let s = Setup::new();
        s.world().mute = mute;
        s.fine(&["send", &s.to, "5"]);
        let o = s.run(&["send", &s.to, "5"]);
        assert!(!o.ok && o.err.contains("ERROR: the same payment waits already: "), "{mute}: {}", o.err);
        assert_eq!(s.world().asks.iter().any(|p| p == "/pending"), !mute.is_empty());
    }
}
/// Where `--second-payment` is offered it pays once more, and says again what is so
#[test]
fn a_second_payment_is_one_more_in_every_state_that_offers_it() {
    for (state, first, five) in [("waits", "another transaction waits in place of the same payment: ", 1), ("may", "the same payment may not go: ", 1), ("lost", "the same payment may have been paid: ", 2)] {
        let s = Setup::new();
        s.fine(&["send", &s.to, "5"]);
        if state == "lost" { let mut w = s.world(); w.mine(1); w.hides = true; } else { let t = transfer_tx_(&s.me[0], &s.me[1].address, UNIT, MIN_FEE, 0, Some(NET)); let mut w = s.world(); w.lose_queue(); w.give(&t); if state == "may" { w.mine(1); } }
        let o = s.run(&["send", &s.to, "5"]);
        assert!(!o.ok && o.err.contains(&format!("ERROR: {first}")) && o.err.contains("--second-payment"), "{state}: {}", o.err);
        let o = s.fine(&["send", &s.to, "5", "--second-payment"]);
        assert!(o.err.contains(&format!("WARNING: {first}")), "{state}: {}", o.err);
        s.world().hides = false;
        s.world().mine(1);
        assert_eq!(s.mined().iter().filter(|x| x.1 == 5 * UNIT).count(), five, "{state}");
    }
}

#[test]
fn after_a_day_only_the_user_hands_it_over() {
    let s = Setup::new();
    s.fine(&["send", &s.to, "5"]);
    for asked in [now() - DAY - 60_000, now() + DAY] {
        s.world().lose_queue();
        s.change(|e| e["asked"] = json!(asked));
        let given = s.given();
        let o = s.fine(&["history"]);
        let id = o.err.split("send-again ").nth(1).and_then(|x| x.split('.').next()).unwrap_or_else(|| panic!("{}", o.err)).to_string();
        assert!(o.err.starts_with("TOO OLD TO GO BY ITSELF: the payment of 5,00 JJ") && o.err.contains("cannot be called back") && o.err.contains("anybody who has it can still hand it over"), "{}", o.err);
        assert!(s.fine(&["send-again"]).out.starts_with(&format!("{id}  the payment of 5,00 JJ")));
        let o = s.run(&["send", &s.to, "5"]);
        assert!(!o.ok && o.err.contains("only one of the two can be paid") && o.err.contains(&format!("send-again {id}")), "{}", o.err);
        assert!(!s.run(&["send-again", "00000000"]).ok);
        assert_eq!((s.given(), s.waiting().len()), (given, 0));
        let o = s.fine(&["send-again", &id]);
        assert!(o.err.is_empty() && o.out.starts_with("AT THE NODE: the payment of 5,00 JJ to ") && o.out.lines().count() == 1, "one line: {}{}", o.out, o.err);
        assert_eq!(s.waiting(), [FIVE]);
        // the word is fresh again
        s.world().lose_queue();
        assert!(s.fine(&["balance"]).err.starts_with(AGAIN));
    }
    // a time that was ahead is not fresh when it comes
    s.world().lose_queue();
    s.change(|e| e["asked"] = json!(now() + DAY));
    assert!(s.fine(&["balance"]).err.starts_with("TOO OLD TO GO BY ITSELF: ") && s.kept()[0]["asked"] == 0);
    s.change(|e| e["asked"] = json!(now() + 60_000));
    assert!(s.fine(&["balance"]).err.starts_with(AGAIN), "clocks differ by a minute");
    s.world().lose_queue();
    s.change(|e| e["asked"] = json!(now() - DAY + 600_000));
    assert!(s.fine(&["balance"]).err.starts_with(AGAIN), "not a day yet");
}

#[test]
fn a_wallet_that_ends_between_the_file_and_the_node_loses_nothing() {
    let s = Setup::new();
    s.world().holds = true;
    let mut p = s.start(&["send", &s.to, "5"]);
    s.until("the wallet hands it over", || s.given() == 1);
    assert_eq!(s.kept().len(), 1, "it is kept before a node has it");
    p.kill().unwrap();
    assert!(!end_killed(p).out.contains("sent:"));
    s.world().holds = false;
    assert!(s.waiting().is_empty());
    let o = s.fine(&["balance"]);
    assert!(o.err.starts_with(AGAIN), "{}", o.err);
    assert_eq!(s.waiting(), [FIVE]);
}
/// The same for one that the trial itself has killed: how it ended says nothing (a signal on Unix, a code on Windows)
fn end_killed(p: Child) -> Out { let o = p.wait_with_output().unwrap(); Out { ok: false, out: String::from_utf8_lossy(&o.stdout).into(), err: String::from_utf8_lossy(&o.stderr).into() } }

#[test]
fn what_the_user_hears_and_what_is_kept_are_the_same() {
    let s = Setup::new();
    // refused, and no connection: not sent, so not kept
    let o = s.run(&["send", &s.to, "5000"]);
    assert!(!o.ok && o.err.contains("insufficient balance") && s.kept().is_empty(), "{}", o.err);
    // no answer: nobody knows, so it is kept, and the next command brings it to an end
    s.world().silent = true;
    let o = s.run(&["send", &s.to, "5"]);
    assert!(!o.ok && o.err.contains("ERROR: NOT KNOWN: ") && o.err.contains("it is kept") && s.kept().len() == 1, "{}", o.err);
    s.world().silent = false;
    assert!(s.fine(&["balance"]).err.is_empty(), "the node has it");
    assert_eq!(s.waiting(), [FIVE]);
    // what something in between says, or a word of no chain, is no refusal; what the node says before it looks at anything is one
    for (code, v, kept) in [(502, json!({ "error": "x" }), 2), (502, json!({ "hata": "bad gateway" }), 2), (500, json!({ "sonuc": "balance" }), 2), (200, json!({ "sonuc": "later" }), 2), (200, json!({ "hata": "opening" }), 2), (200, json!({}), 2), (503, json!({ "hata": "opening" }), 1), (403, json!({ "hata": "closed" }), 1), (400, json!({ "hata": "too-large" }), 1), (200, json!({ "sonuc": "queue-full" }), 1)] {
        s.world().says = Some((code, v.clone()));
        let before = std::fs::read(s.file()).unwrap();
        let o = s.run(&["send", &s.to, "8"]);
        assert!(!o.ok && o.err.contains("ERROR: NOT KNOWN: ") == (kept == 2) && s.kept().len() == kept, "{code} {v}: {}", o.err);
        // the same when it is handed over again
        if kept == 2 { let o = s.fine(&["balance"]); assert!(o.err.starts_with("tried again, no clear answer: ") && o.err.contains("no answer that says what became of it"), "{code} {v}: {}", o.err); }
        std::fs::write(s.file(), before).unwrap();
    }
    s.world().says = None;
    // the node has lost it and does not take it now: said, and kept
    s.world().restart(0);
    s.world().mine(1);
    let o = s.fine(&["balance"]);
    assert!(o.err.starts_with("REFUSED FOR NOW: ") && o.err.contains("the balance does not cover it now") && s.kept().len() == 1, "{}", o.err);
}

#[test]
fn runs_at_the_same_time_take_different_numbers_and_all_are_kept() {
    let s = Setup::new();
    let runs: Vec<Child> = (1..=6).map(|n| s.start(&["send", &s.to, &n.to_string()])).collect();
    for r in runs { let o = end(r); assert!(o.ok, "{}{}", o.out, o.err); }
    let mut l = s.waiting();
    assert_eq!(l.iter().map(|x| x.0).collect::<Vec<_>>(), [0, 1, 2, 3, 4, 5]);
    l.sort_by_key(|x| x.1);
    assert_eq!((l.iter().map(|x| x.1 / UNIT).collect::<Vec<_>>(), s.kept().len()), (vec![1, 2, 3, 4, 5, 6], 6));
    // the same payment at the same time: one goes, the others say so
    let runs: Vec<Child> = (0..4).map(|_| s.start(&["send", &s.to, "9"])).collect();
    let l: Vec<Out> = runs.into_iter().map(end).collect();
    assert_eq!(l.iter().filter(|o| o.ok).count(), 1);
    assert!(l.iter().filter(|o| !o.ok).all(|o| o.err.contains("has just sent the same") || o.err.contains("waits already")), "{:?}", l.iter().map(|o| &o.err).collect::<Vec<_>>());
}

#[test]
fn a_file_that_cannot_be_read_stops_what_sends_and_is_left_as_it_is() {
    let s = Setup::new();
    s.fine(&["send", &s.to, "5"]);
    let good = std::fs::read_to_string(s.file()).unwrap();
    let changed = |f: &dyn Fn(&mut Value)| { let mut v: Value = serde_json::from_str(&good).unwrap(); f(&mut v["payments"][0]); v.to_string() };
    let bad = [String::new(), "[]".into(), good[..good.len() - 9].into(), good.replace("{\"payments\"", "{\"payments\":[],\"payments\""),
        changed(&|e| e["txs"][0]["miktar"] = json!(6 * UNIT)), changed(&|e| e["txs"] = json!([])), changed(&|e| e["more"] = json!(1)), changed(&|e| e["network"] = json!("other-1")), changed(&|e| e["asked"] = json!("1"))];
    let given = s.given();
    for text in &bad {
        std::fs::write(s.file(), text).unwrap();
        for c in [&["send", &s.to, "7"][..], &["raise"], &["name-register", "alice"], &["send-again"], &["offer-take", &s.to]] {
            let o = s.run(c);
            assert!(!o.ok && o.err.contains("ERROR: UNREADABLE FILE: ") && o.err.contains("handed-over.json cannot be read") && o.err.contains("move it to another folder"), "{c:?} {text}: {}", o.err);
        }
        assert!(!s.page(json!({})).ok);
        let o = s.fine(&["balance"]);
        assert!(o.err.contains("handed-over.json cannot be read") && o.out.contains("account 0"), "{}{}", o.out, o.err);
        assert_eq!((std::fs::read_to_string(s.file()).unwrap(), s.given()), (text.clone(), given));
    }
    // whole again, but of another wallet or another network: not this wallet's, and not lost
    let (stranger, there) = (account_from_seed([5; 32]), account_from_seed([6; 32]).address);
    let foreign = |a: &Account, net: &str| json!({ "network": net, "signed": now(), "asked": now(), "txs": [transfer_tx_(a, &there, UNIT, MIN_FEE, 0, Some(net))] });
    let others = [foreign(&stranger, NET), foreign(&s.me[0], "other-1")];
    std::fs::write(s.file(), json!({ "payments": others }).to_string()).unwrap();
    let o = s.fine(&["send", &s.to, "7"]);
    assert!(o.err.starts_with("note: ") && o.err.contains("also holds 2 payment(s) of another network or another wallet"), "{}", o.err);
    assert!(s.kept().len() == 3 && others.iter().all(|x| s.kept().contains(x)));
    assert_eq!(s.given(), given + 1);
}

/// An open swap has an end by the clock: its commands hand over what is kept too, but no file holds them up
#[test]
fn the_commands_of_a_swap_hand_over_first_and_go_on_without_the_file() {
    let s = Setup::new();
    s.fine(&["send", &s.to, "5"]);
    let good = std::fs::read(s.file()).unwrap();
    let answer = Deal { ask: ask(&s.me[0]), seller: s.me[1].address.clone(), receives_at: NIM.into(), lock: "a".repeat(64), hash: "b".repeat(64) }.text(&s.me[1]);
    for c in [&["swaps"][..], &["swap-pay", &answer]] {
        s.world().lose_queue();
        let o = s.run(c);
        assert!(o.err.contains(AGAIN) && s.waiting() == [FIVE], "{c:?}: {}{}", o.out, o.err);
        std::fs::write(s.file(), "[]").unwrap();
        s.world().asks.clear();
        let o = s.run(c);
        assert!(o.err.contains("WARNING: UNREADABLE FILE: ") && o.err.contains("The swaps go on without it."), "{c:?}: {}{}", o.out, o.err);
        assert!(if c[0] == "swaps" { s.world().asks.iter().any(|p| p == "/offers") } else { o.err.contains("does not belong to a request of this wallet") }, "{c:?} went on: {}{}", o.out, o.err);
        std::fs::write(s.file(), &good).unwrap();
    }
    // a command that stays on says what does not change once
    s.world().lose_queue();
    s.change(|e| e["asked"] = json!(now() - DAY - 60_000));
    let mut p = Command::new(env!("CARGO_BIN_EXE_jjnet")).args(["swaps", "--watch", "1", "--node", &s.node, "--keystore"]).arg(s.dir.join("k.json")).env("JJ_DATA", s.dir.join("elsewhere")).env_remove("JJ_INPUT")
        .stdin(Stdio::piped()).stdout(Stdio::piped()).stderr(Stdio::piped()).spawn().unwrap();
    let mut typed = p.stdin.take().unwrap();
    typed.write_all(format!("{PASSWORD}\n").as_bytes()).unwrap();
    s.world().asks.clear();
    // the board is asked after the hand-over: with the third question for it two rounds have said what they had to say
    let from = Instant::now();
    while s.world().asks.iter().filter(|p| p.starts_with("/offers")).count() < 3 {
        assert!(p.try_wait().unwrap().is_none(), "it has ended");
        assert!(from.elapsed().as_secs() < 180, "two rounds");
        std::thread::sleep(Duration::from_millis(50));
    }
    p.kill().unwrap();
    let o = p.wait_with_output().unwrap();
    assert_eq!(String::from_utf8_lossy(&o.stderr).matches("TOO OLD TO GO BY ITSELF: ").count(), 1);
}

/// All other commands that send: what was lost is there again before they take a number
#[test]
fn every_command_that_sends_hands_over_first() {
    let s = Setup::new();
    s.owns_alice();
    s.fine(&["send", &s.to, "5"]);
    let request = ask(&s.me[1]).text(&s.me[1]);
    for c in [&["swap-lock", &request][..], &["name-register", "carol"], &["name-transfer", "alice", &s.to], &["raise"], &["send", &s.to, "7"], &["offer-take", &s.to]] {
        s.world().lose_queue();
        // this one stays until its first step is in a block
        let o = if c[0] == "name-register" { let mut p = s.start(c); s.until("the first step of the name", || s.waiting().len() == 2); p.kill().unwrap(); end_killed(p) } else { s.run(c) };
        assert!(o.err.contains(AGAIN) && (s.waiting()[0].0, s.waiting()[0].1) == (2, 5 * UNIT), "{c:?}: {}{}", o.out, o.err);
        let first: Vec<i64> = s.waiting().iter().map(|x| x.0).collect();
        assert_eq!(first, (2..2 + first.len() as i64).collect::<Vec<_>>(), "{c:?}");
        // the next one begins with the first payment alone
        s.change(|e| e["asked"] = json!(now()));
        let one = json!({ "payments": s.kept().into_iter().take(1).collect::<Vec<_>>() }).to_string();
        std::fs::write(s.file(), one).unwrap();
    }
}
/// The identity of a node has its file beside its own key, and `bond` and `unbond` look there
#[test]
fn an_identity_keeps_its_payments_beside_its_own_file() {
    let s = Setup::new();
    let dir = s.dir.join("node");
    std::fs::create_dir_all(&dir).unwrap();
    let path = dir.join("identity.json");
    let me = account_from_seed(jj_core::services::Identity::from_file(&path).unwrap().seed());
    { let mut w = s.world(); w.give(&transfer_tx_(&s.me[0], &me.address, 50 * UNIT, MIN_FEE, 0, Some(NET))); w.mine(1); }
    let id = ["--identity", path.to_str().unwrap(), "--expect-network", NET];
    s.fine(&[&["send", &s.to, "5"][..], &id].concat());
    assert!(dir.join("handed-over.json").is_file() && !s.file().exists());
    for c in [&["send-again"][..], &["bond", "1"], &["unbond"], &["raise"]] {
        s.world().lose_queue();
        // the wallet hears of bonds; what this chain makes of one is not looked at
        s.world().rules["bondHeight"] = json!(1);
        let o = s.run(&[c, &id].concat());
        assert!(o.err.contains(AGAIN), "{c:?}: {}{}", o.out, o.err);
        assert_eq!(s.world().waiting(&me)[0].1, 5 * UNIT, "{c:?}");
        if c[0].ends_with("bond") { let w = s.world(); assert_eq!((w.last_tx["gon"].as_str(), &w.last_tx["sira"]), (Some(me.address.as_str()), &json!(1)), "{c:?}: {}", o.err); assert_ne!(w.last_tx["tur"], "para"); }
        s.world().rules.as_object_mut().unwrap().remove("bondHeight");
    }
}

/// A node counts a waiting transaction that can no longer be paid until something is handed in, so the first number can be too high. It is read again once, and no more
#[test]
fn a_number_that_was_too_high_is_read_again_once() {
    let s = Setup::new();
    s.owns_alice();
    s.world().rules["bondHeight"] = json!(1);
    let dir = s.dir.join("node");
    std::fs::create_dir_all(&dir).unwrap();
    let path = dir.join("identity.json");
    let me = account_from_seed(jj_core::services::Identity::from_file(&path).unwrap().seed());
    let id = ["--identity", path.to_str().unwrap(), "--expect-network", NET];
    { let mut w = s.world(); w.give(&transfer_tx_(&s.me[0], &me.address, 50 * UNIT, MIN_FEE, 2, Some(NET))); w.mine(1); }
    for (args, kind) in [(&["send", &s.to, "5"][..], "para"), (&["name-register", "alice"], "isim"), (&["name-register", "carol"], "isim-niyet"), (&[&["bond", "1"][..], &id].concat(), "uye-ol")] {
        let (next, before) = (if kind == "uye-ol" { 0 } else { 3 }, s.kept().len());
        // two too many: the second number is not right either, and then it is said
        for over in [2, 1] {
            s.world().lose_queue();
            let _ = std::fs::remove_file(s.file());
            (s.world().over, s.world().given) = (over, 0);
            let mut p = s.start(args);
            s.until("two were handed over", || s.world().given >= 2 || p.try_wait().unwrap().is_some());
            let o = if over == 1 && kind == "isim-niyet" { let _ = p.kill(); end_killed(p) } else { end(p) };
            let w = s.world();
            assert_eq!((w.given, w.last_tx["tur"].as_str(), &w.last_tx["sira"]), (2, Some(kind), &json!(next + over - 1)), "{}{}", o.out, o.err);
            drop(w);
            if kind != "uye-ol" { assert_eq!(s.waiting().len(), usize::from(over == 1), "{}{}", o.out, o.err); }
            if kind == "para" { assert_eq!((o.ok, s.kept().len()), (over == 1, before + usize::from(over == 1)), "{}{}", o.out, o.err); }
        }
    }
}

/// What follows `send-again ` in a line is what a click in the desktop program hands over, so it is the wallet that writes it, and nothing that a node says is repeated there
#[test]
fn a_node_cannot_name_the_payment_that_is_handed_over() {
    let s = Setup::new();
    s.owns_alice();
    (s.world().rules["bondHeight"], s.world().rules["swapHeight"]) = (json!(1), json!(1));
    s.fine(&["send", &s.to, "5"]);
    s.fine(&["send", &s.to, "7"]);
    let ids: Vec<String> = s.fine(&["send-again"]).out.lines().map(|l| l[..8].to_string()).collect();
    s.world().lose_queue();
    assert_eq!(ids.len(), 2);
    let dir = s.dir.join("node");
    std::fs::create_dir_all(&dir).unwrap();
    let path = dir.join("identity.json");
    jj_core::services::Identity::from_file(&path).unwrap();
    let bond = ["bond", "1", "--identity", path.to_str().unwrap(), "--expect-network", NET];
    let request = ask(&s.me[1]).text(&s.me[1]);
    let (file, mut lines) = (std::fs::read(s.file()).unwrap(), std::collections::BTreeMap::<String, usize>::new());
    let commands = [&["balance"][..], &["history"], &["send-again"], &["send-again", &ids[0]], &["send-again", &ids[1]], &["send", &s.to, "5"], &["send", &s.to, "5", "--second-payment"], &["send", &s.to, "5", "--instead", &ids[0]], &["send", &s.to, "9"], &["send", &s.to, "7"],
        &["name-register", "carol"], &["name-transfer", "alice", &s.to], &["raise"], &["swaps"], &["swap-lock", &request], &["offer-take", &s.to], &["page"], &bond];
    let mut look = |c: &[&str], asked: i64, how: &str| {
        std::fs::write(s.file(), &file).unwrap();
        s.change(|e| e["asked"] = json!(asked));
        let o = match c[0] {
            "page" => s.page(json!({})),
            "swap-lock" => end(s.start_typing(c, &format!("{PASSWORD}\nyes\n"))),
            // one that begins would wait for its block
            "name-register" => { let from = s.given(); let o = s.ends(s.start(c), || s.world().last_tx["tur"] == "isim-niyet" && s.given() > from); let _ = std::fs::remove_file(s.dir.join("name-commits.json")); o }
            _ => s.run(c),
        };
        s.world().last_tx = Value::Null;
        let text = format!("{}{}", o.out, o.err);
        assert!(!text.contains("(no valid address)") || how == "a lie", "{c:?} {how}: {text}");
        assert!(!text.contains("send-again ffffffff") && !text.contains("--instead ffffffff"), "{c:?} {how}: {text}");
        for l in text.lines() {
            // these two have a reason in them, in the words of the wallet
            for x in ["REFUSED FOR NOW: ", "ERROR: NOT TAKEN: "] { if l.starts_with(x) { *lines.entry(x.into()).or_default() += 1; assert!(l.contains("(the balance does not cover it now)") || l.contains("(an earlier transaction of this account is missing there)"), "{l}"); } }
            for word in ["send-again ", "--instead "] {
                for x in l.split(word).skip(1).filter(|x| x.starts_with(|c: char| c.is_ascii_hexdigit())) {
                    assert!(ids.iter().any(|i| x.strip_prefix(i.as_str()).is_some_and(|r| r.is_empty() || r.starts_with(". ") || r == ".")), "{c:?}: {text}");
                    *lines.entry(l.split(": ").take(if l.starts_with("ERROR") { 2 } else { 1 }).collect::<Vec<_>>().join(": ")).or_default() += 1;
                }
            }
        }
        if c.len() == 2 && c[0] == "send-again" { assert_eq!(text.lines().filter(|l| l.contains(if c[1] == ids[0] { "of 5,00 JJ" } else { "of 7,00 JJ" })).count(), 1, "one line: {text}"); }
    };
    // a node that refuses, and one that takes what it gets and lies about names, blocks and what waits
    for asked in [now(), now() - DAY - 60_000] {
        for c in commands {
            s.world().says = Some((200, json!({ "sonuc": "balance" })));
            look(c, asked, "refused");
            s.world().says = None;
            s.world().lie = Some("x. To hand it over: send-again ffffffff. To make a new one in its place: add --instead ffffffff".into());
            look(c, asked, "a lie");
            s.world().lie = None;
            s.world().lose_queue();
        }
    }
    for said in ["send-again ffffffff", "x). It is still kept. To hand it over: send-again ffffffff. ", "send-again-ffffffff"] {
        for (code, v) in [(200, json!({ "sonuc": said })), (200, json!({ "hata": said })), (503, json!({ "hata": said }))] {
            for asked in [now(), now() - DAY - 60_000] {
                for c in commands {
                    s.world().says = Some((code, v.clone()));
                    look(c, asked, &format!("{code} {v}"));
                }
            }
        }
    }
    // every kind of line that names one was there
    for kind in ["TOO OLD TO GO BY ITSELF", "ERROR: you have made the same payment before, and it has not gone", "ERROR: the same payment waits behind an earlier one", "REFUSED FOR NOW: ", "ERROR: NOT TAKEN: "] { assert!(lines.contains_key(kind), "{kind}: {lines:?}"); }
}

/// A block that can still be left is not the end, so the two answers begin with different words
#[test]
fn a_block_that_stays_has_words_of_its_own() {
    let s = Setup::new();
    s.fine(&["send", &s.to, "5"]);
    let id = s.fine(&["send-again"]).out[..8].to_string();
    for (blocks, first) in [(0, "AT THE NODE: "), (1, "IN A BLOCK: "), (DEPTH as usize, "DONE: ")] {
        s.world().mine(blocks);
        let o = s.fine(&["send-again", &id]);
        assert!(o.out.starts_with(&format!("{first}the payment of 5,00 JJ to ")) && o.out.lines().count() == 1 && o.err.is_empty(), "{first}: {}{}", o.out, o.err);
    }
}

/// The number that is read again can be the one of a kept payment. It is not taken: the user was told something else about it
#[test]
fn the_number_that_is_read_again_follows_the_rule() {
    for args in [&["send", "", "7"][..], &["name-register", "carol"]] {
        let s = Setup::new();
        s.fine(&["send", &s.to, "5"]);
        (s.world().clears, s.world().given) = (true, 0);
        let args: Vec<&str> = args.iter().map(|a| if a.is_empty() { s.to.as_str() } else { a }).collect();
        // the first step of a name that is taken waits for its second one
        let o = s.ends(s.start(&args), || s.world().given >= 2);
        assert!(!o.ok && !format!("{}{}", o.out, o.err).contains("commitment is kept"), "{}{}", o.out, o.err);
        let given = { let w = s.world(); (w.given, w.last_tx["sira"].clone()) };
        assert_eq!((given, s.waiting().len()), ((1, json!(1)), 0), "{}{}", o.out, o.err);
        assert_eq!(s.kept().len(), 1, "the first payment is still there: {}", o.err);
    }
}

/// What a new payment does to one that has not gone hangs on the numbers. Counted is what is in blocks
#[test]
fn both_are_paid_only_if_the_user_was_told_so() {
    for kept in [true, false] {
        let s = Setup::new();
        // number 0: a payment that is older than a day, or something that this wallet does not keep
        if kept { s.fine(&["send", &s.to, "4"]); } else { s.world().give(&transfer_tx_(&s.me[0], &s.me[1].address, 4 * UNIT, MIN_FEE, 0, Some(NET))); }
        s.fine(&["send", &s.to, "5"]);
        s.world().lose_queue();
        if kept { s.change(|e| if e["txs"][0]["sira"] == 0 { e["asked"] = json!(now() - DAY - 60_000); }); }
        let given = s.waiting();
        let o = s.run(&["send", &s.to, "5"]);
        assert!(!o.ok && o.err.contains("ERROR: the same payment waits behind an earlier one: the payment of 5,00 JJ to ") && o.err.contains("The node does not have it now.") && o.err.contains("BOTH can be paid") && !o.err.contains("only one"), "{}", o.err);
        assert!(if kept { o.err.contains("missing there: the payment of 4,00 JJ to ") && o.err.contains("To hand over the earlier one: send-again ") } else { o.err.contains("one that this wallet does not keep") }, "{}", o.err);
        assert_eq!((s.waiting(), given), (vec![], vec![]));
        let again = |s: &Setup| { for _ in 0..3 { s.fine(&["balance"]); s.world().mine(1); } s.mined().iter().filter(|x| x.1 == 5 * UNIT).count() };
        if kept {
            let id = o.err.split("the earlier one: send-again ").nth(1).unwrap()[..8].to_string();
            s.fine(&["send-again", &id]);
            assert_eq!((again(&s), s.mined().len()), (1, 2), "each is paid once");
        } else {
            // two are asked for, that is said, and two are paid
            let o = s.fine(&["send", &s.to, "5", "--second-payment"]);
            assert!(o.err.contains("WARNING: the same payment waits behind an earlier one") && o.err.contains("BOTH can be paid"), "{}", o.err);
            assert_eq!((again(&s), s.mined().len()), (2, 2));
        }
    }
    // its number is the next one: the new payment takes it, whatever else happens, and one is paid
    let s = Setup::new();
    s.fine(&["send", &s.to, "5"]);
    s.world().lose_queue();
    s.change(|e| e["asked"] = json!(now() - DAY - 60_000));
    let id = s.fine(&["send-again"]).out[..8].to_string();
    let o = s.fine(&["send", &s.to, "5", "--instead", &id.to_uppercase()]);
    assert!(o.err.contains("WARNING: you have made the same payment before") && o.err.contains("only one of the two can be paid"), "{}", o.err);
    s.world().mine(1);
    s.fine(&["balance"]);
    assert_eq!((s.mined(), s.waiting()), (vec![FIVE], vec![]));
    // the same for a page: the word names the payment that it replaces
    let s = Setup::new();
    s.fine(&["send", &s.to, "5"]);
    s.world().lose_queue();
    s.change(|e| e["asked"] = json!(now() - DAY - 60_000));
    let id = s.fine(&["send-again"]).out[..8].to_string();
    assert!(!s.page(json!({ "instead": "00000000" })).ok && s.waiting().is_empty());
    let o = s.page(json!({ "instead": id }));
    assert!(o.ok && o.err.contains("WARNING: you have made the same payment before"), "{}{}", o.out, o.err);
    s.world().mine(1);
    s.fine(&["balance"]);
    assert_eq!((s.mined(), s.waiting()), (vec![FIVE], vec![]));
}
/// Without a terminal the refusal is one run and the yes is the next. Between the two the kept payment can come to the node, so the word says which of two things is meant, and holds only for that
#[test]
fn a_yes_in_a_second_run_holds_only_for_what_was_said() {
    let count = |s: &Setup| { for _ in 0..3 { s.fine(&["balance"]); s.world().mine(1); } s.mined().iter().filter(|x| x.1 == 5 * UNIT).count() };
    for (word, comes) in [("--instead", false), ("--instead", true), ("--second-payment", false), ("--second-payment", true)] {
        let s = Setup::new();
        s.fine(&["send", &s.to, "5"]);
        let t = s.world().z.pending[0].clone();
        s.world().lose_queue();
        s.change(|e| e["asked"] = json!(now() - DAY - 60_000));
        let o = s.run(&["send", &s.to, "5"]);
        let id = o.err.split("--instead ").nth(1).unwrap_or_else(|| panic!("{}", o.err))[..8].to_string();
        assert!(!o.ok && o.err.contains("only one of the two can be paid") && !o.err.contains("--second-payment"), "{}", o.err);
        if comes { s.world().give(&t); }
        let args = if word == "--instead" { vec!["send", &s.to, "5", word, &id] } else { vec!["send", &s.to, "5", word] };
        let (o, before) = (s.run(&args), usize::from(comes));
        match (word, comes) {
            ("--instead", false) => { assert!(o.ok && o.err.contains("WARNING: you have made"), "{}", o.err); assert_eq!(count(&s), 1); }
            ("--instead", true) => { assert!(!o.ok && o.err.contains("ERROR: the node's answer changed while this command ran: look again. Nothing was sent.") && s.waiting().len() == before, "{}", o.err); assert_eq!(count(&s), 1); }
            (_, false) => {
                assert!(!o.ok && o.err.contains("One more is not possible now. Nothing was sent now.") && o.err.contains(&format!("send-again {id}")) && s.waiting().len() == before, "{}", o.err);
                let o = s.fine(&["send-again", &id]);
                assert!(o.out.starts_with("AT THE NODE: the payment of 5,00 JJ to "), "{}", o.out);
                s.fine(&args);
                assert_eq!(count(&s), 2);
            }
            _ => { assert!(o.ok && o.err.contains("WARNING: the same payment waits already: "), "{}", o.err); assert_eq!(count(&s), 2); }
        }
    }
    // the payment went meanwhile: that is said, and nobody is told to pay again. With another amount, or if it did not go, it is none that could be replaced
    let paid = |s: &Setup, t: &Value, n: usize| { let mut w = s.world(); w.give(t); w.mine(n); };
    type Then<'a> = Box<dyn Fn(&Setup, &Value) + 'a>;
    let ends: Vec<(&str, &str, Then)> = vec![("5", "ALREADY PAID: the payment of 5,00 JJ to ", Box::new(|s, t| paid(s, t, 1))), ("5", "ALREADY PAID: the payment of 5,00 JJ to ", Box::new(|s, t| paid(s, t, 1 + DEPTH as usize))), ("7", "NOTHING TO REPLACE: ", Box::new(|s, t| paid(s, t, 1))),
        ("5", "SEEN EARLIER: the payment of 5,00 JJ to ", Box::new(|s, t| { paid(s, t, 1); s.fine(&["balance"]); let mut w = s.world(); w.restart(FUNDED); w.mute = "/seq/"; })),
        ("5", "NOTHING TO REPLACE: ", Box::new(|s, _| paid(s, &transfer_tx_(&s.me[0], &s.me[1].address, UNIT, MIN_FEE, 0, Some(NET)), 1 + DEPTH as usize)))];
    for (amount, first, then) in &ends {
        let s = Setup::new();
        s.fine(&["send", &s.to, "5"]);
        let t = s.world().z.pending[0].clone();
        let id = s.fine(&["send-again"]).out[..8].to_string();
        s.world().lose_queue();
        then(&s, &t);
        // the second time the file says it too
        for _ in 0..2 {
            let given = s.given();
            let o = s.run(&["send", &s.to, amount, "--instead", &id]);
            let error = o.err.lines().find(|l| l.starts_with("ERROR: ")).unwrap_or("").to_string();
            assert!(!o.ok && error.starts_with(&format!("ERROR: {first}")) && error.contains("Nothing was sent.") && s.given() == given && s.waiting().is_empty(), "{first}: {}{}", o.out, o.err);
            assert_eq!(error.contains("without --instead"), first.starts_with("NOTHING"), "{error}");
            if first.starts_with("ALREADY") { assert!(error.ends_with(&format!(" is in block {}. Nothing was sent.", FUNDED + 1)), "{error}"); }
        }
    }
    // nothing of this kind is kept, a word that is none, both at once, and a command that knows no such word
    let s = Setup::new();
    for (args, says) in [(&["send", &s.to, "5", "--instead", "00000000"][..], "ERROR: NOTHING TO REPLACE: no payment 00000000 with this recipient and this amount is kept that can still go. Nothing was sent. What is kept: send-again. "), (&["send", &s.to, "5", "--instead"], "--instead needs the number"), (&["send", &s.to, "5", "--instead", "x"], "--instead needs the number"),
        (&["send", &s.to, "5", "--instead", "00000000", "--second-payment"], "only one of the two can be meant"), (&["raise", "--instead", "00000000"], "--instead belongs to send")] {
        let o = s.run(args);
        assert!(!o.ok && o.err.contains(says) && s.waiting().is_empty(), "{args:?}: {}", o.err);
    }
}
/// The node gives no word about a second one, so its next number is not known: nothing is said about which of two could be paid
#[test]
fn without_the_number_nothing_is_said_about_two_payments() {
    let s = Setup::new();
    s.fine(&["send", &s.to, "5"]);
    s.fine(&["send", &s.to, "4"]);
    s.world().lose_queue();
    s.change(|e| if e["txs"][0]["sira"] == 0 { e["asked"] = json!(now() - DAY - 60_000); });
    s.world().says = Some((502, json!({})));
    let o = s.run(&["send", &s.to, "5"]);
    assert!(!o.ok && o.err.contains("ERROR: not known what became of the same payment: ") && o.err.contains("This node does not say it now") && !o.err.contains("only one"), "{}", o.err);
    let (o, kept) = (s.run(&["send", &s.to, "5", "--second-payment"]), s.kept().len());
    assert!(!o.ok && o.err.contains("ERROR: this node does not say what became of the payment of 5,00 JJ to ") && o.err.contains("a new transaction could take its number. Nothing was sent.") && kept == 2, "{}", o.err);
    // and the same for everything else that would take a number
    let request = ask(&s.me[1]).text(&s.me[1]);
    for c in [&["send", &s.to, "7"][..], &["name-register", "carol"], &["swap-lock", &request]] {
        let given = s.given();
        let mut p = s.start(c);
        if c[0] == "swap-lock" { let _ = p.kill(); p = s.start_typing(c, &format!("{PASSWORD}\nyes\n")); }
        let o = end(p);
        assert!(!o.ok && o.err.contains("ERROR: this node does not say what became of the payment of 5,00 JJ to "), "{c:?}: {}{}", o.out, o.err);
        s.no_commitment(&o);
        assert!(s.world().last_tx["tur"] == "para" && s.given() > given, "{c:?}");
    }
}
/// What was said before the yes has to hold under the lock too
#[test]
fn nothing_is_signed_if_the_numbers_have_changed_since_the_user_was_told() {
    let changed = "ERROR: the node's answer changed while this command ran: look again. Nothing was sent.";
    let old = |s: &Setup| s.change(|e| e["asked"] = json!(now() - DAY - 60_000));
    // the payment comes to the node from somebody else, or another transaction takes its number
    for other in [false, true] {
        let s = Setup::new();
        s.fine(&["send", &s.to, "5"]);
        let mut t = s.world().z.pending[0].clone();
        if other { t = transfer_tx_(&s.me[0], &s.me[1].address, UNIT, MIN_FEE, 0, Some(NET)); }
        s.world().lose_queue();
        old(&s);
        let (file, id) = (s.kept(), s.fine(&["send-again"]).out[..8].to_string());
        s.world().then = Some((2, Box::new(move |w| w.give(&t))));
        let o = s.run(&["send", &s.to, "5", "--instead", &id]);
        assert!(!o.ok && o.err.contains(changed), "{}", o.err);
        assert_eq!((s.waiting().len(), s.kept()), (1, file));
    }
    // the node loses what it had: another payment, of which nobody was told that it is missing
    for c in ["send", "raise"] {
        let s = Setup::new();
        s.fine(&["send", &s.to, "5"]);
        s.world().then = Some((2, Box::new(|w| w.lose_queue())));
        let o = if c == "send" { s.run(&["send", &s.to, "7"]) } else { s.run(&["raise"]) };
        assert!(!o.ok && o.err.contains(changed) && s.waiting().is_empty(), "{c}: {}", o.err);
        assert_eq!((s.kept().len(), s.kept()[0]["txs"].as_array().unwrap().len()), (1, 1));
    }
}
#[test]
fn a_node_that_is_behind_gives_out_no_number() {
    let s = Setup::new();
    s.fine(&["send", &s.to, "5"]);
    s.world().mine(1);
    s.fine(&["balance"]);
    let blocks = s.world().blocks.clone();
    let line = format!("ERROR: this node is behind: it does not have block {} yet, in which a payment of this wallet was seen. Nothing was sent.", FUNDED + 1);
    let given = s.given();
    for during in [false, true] {
        for c in [&["send", &s.to, "5"][..], &["send", &s.to, "7"], &["name-register", "alice"]] {
            if during { if c[0] != "send" { continue; } let mut w = s.world(); w.blocks = blocks.clone(); w.restart(FUNDED + 1); w.then = Some((2, Box::new(|w| w.restart(FUNDED)))); } else { s.world().restart(FUNDED); }
            // a name that was begun would wait for its block
            let o = s.ends(s.start(c), || s.given() > given);
            s.no_commitment(&o);
            assert!(!o.ok && o.err.contains(&line), "{during} {c:?}: {}{}", o.out, o.err);
            assert_eq!((s.given(), s.kept().len()), (given, 1));
            assert!(o.err.contains("use another node (--node)") && o.err.contains("If that block is gone for good (the network was begun anew): send-again "), "{}", o.err);
        }
    }
    // that way out is one: the same payment goes to the chain that was begun anew, once
    s.world().restart(FUNDED);
    let id = s.fine(&["send-again"]).out[..8].to_string();
    s.world().says = Some((200, json!({ "sonuc": "balance" })));
    let o = s.run(&["send-again", &id]);
    assert!(!o.ok && o.err.starts_with("ERROR: NOT TAKEN: the payment of 5,00 JJ to ") && o.err.trim_end().ends_with(". The node does not take it now (the balance does not cover it now). It is still kept.") && o.err.lines().count() == 1 && s.kept()[0]["block"] == FUNDED + 1, "{}", o.err);
    s.world().says = None;
    assert!(s.fine(&["send-again", &id]).out.starts_with("AT THE NODE: "));
    s.fine(&["send", &s.to, "7"]);
    s.world().mine(1);
    assert_eq!(s.mined().iter().map(|x| x.1 / UNIT).collect::<Vec<_>>(), [5, 7]);
    // the block that was seen had the other transaction
    s.change(|e| if e["txs"][0]["miktar"] == json!(5 * UNIT) { e["block"] = json!(FUNDED + 9); e["hash"] = json!("a".repeat(64)); e["other"] = json!(true); });
    s.world().restart(FUNDED);
    let o = s.run(&["send", &s.to, "8"]);
    assert!(!o.ok && o.err.contains(&format!("it does not have block {} yet, in which a transaction of this wallet was seen", FUNDED + 9)), "{}", o.err);
}
/// The second step of a name comes minutes after the look at the start. What the node has lost meanwhile is handed over before the step takes a number; if it takes the number all the same, that is said
#[test]
fn the_second_step_of_a_name_hands_over_once_more() {
    for old in [false, true] {
        let s = Setup::new();
        let mut p = s.start(&["name-register", "carol"]);
        s.until("the first step", || s.waiting().len() == 1);
        s.fine(&["send", &s.to, "5"]);
        s.world().z.pending.retain(|t| t["tur"] != "para");
        if old { s.change(|e| e["asked"] = json!(now() - DAY - 60_000)); }
        s.world().mine(3);
        s.until("the second step", || s.world().last_tx["tur"] == "isim" || p.try_wait().unwrap().is_some());
        let o = end(p);
        assert!(o.ok, "{}{}", o.out, o.err);
        assert_eq!((o.err.contains(AGAIN), o.err.contains("WARNING: this takes the number of the payment of 5,00 JJ to ")), (!old, old), "{}", o.err);
        assert_eq!(s.world().last_tx["sira"], if old { 1 } else { 2 });
        s.world().mine(1);
        assert_eq!(s.mined().iter().filter(|x| x.1 == 5 * UNIT).count(), usize::from(!old));
    }
}
/// The first step is paid for and the second has an end by the clock: a file that has become unreadable meanwhile does not stop it, and the line says that it is the purchase that goes on
#[test]
fn the_second_step_of_a_name_goes_on_without_the_file() {
    let s = Setup::new();
    let mut p = s.start(&["name-register", "carol"]);
    s.until("the first step", || s.waiting().len() == 1);
    std::fs::write(s.file(), "[]").unwrap();
    s.world().mine(3);
    s.until("the second step", || s.world().last_tx["tur"] == "isim" || p.try_wait().unwrap().is_some());
    let o = end(p);
    assert!(o.ok && o.err.contains("WARNING: UNREADABLE FILE: ") && o.err.contains("The purchase goes on without it.") && !o.err.contains("The swaps go on"), "{}{}", o.out, o.err);
}
/// The block with the other transaction is left again: the payment is what it was before
#[test]
fn what_may_not_go_goes_if_that_block_is_left() {
    let s = Setup::new();
    s.fine(&["send", &s.to, "5"]);
    s.world().mine(1);
    s.fine(&["balance"]);
    // the block with the payment is left for one with another transaction: that is seen at once, and not when it is deep
    { let mut w = s.world(); w.restart(FUNDED); w.give(&transfer_tx_(&s.me[0], &s.me[1].address, 3 * UNIT, MIN_FEE, 0, Some(NET))); w.mine(2); }
    assert!(s.fine(&["balance"]).err.starts_with(&format!("MAY NOT GO: the payment of 5,00 JJ to {}, signed ", s.to)));
    assert_eq!((&s.kept()[0]["block"], &s.kept()[0]["other"]), (&json!(FUNDED + 1), &json!(true)));
    { let mut w = s.world(); w.restart(FUNDED); w.mine(3); }
    assert!(s.fine(&["balance"]).err.starts_with(AGAIN));
    assert_eq!(s.waiting(), [FIVE]);
    s.world().mine(1);
    assert!(s.fine(&["balance"]).err.is_empty() && s.kept()[0]["block"] == FUNDED + 4 && s.kept()[0].get("other").is_none());
    // final is as good as deep
    s.world().last = FUNDED as i64 + 4;
    s.fine(&["balance"]);
    assert!(s.open_().is_empty() && s.mined() == [FIVE]);
}
/// Its number was used, and no block shows by what
#[test]
fn what_nobody_can_find_ends_with_a_line_of_its_own() {
    let s = Setup::new();
    s.fine(&["send", &s.to, "5"]);
    { let mut w = s.world(); w.mine(1); w.hides = true; }
    let given = s.given();
    for age in [0, DAY - 60_000, DAY + 60_000, 7 * DAY + 60_000] {
        if age > 0 { s.change(|e| e["closed"] = json!(now() - age)); }
        let o = s.fine(&["history"]);
        assert_eq!((o.err.starts_with("NOT KNOWN WHAT BECAME OF: the payment of 5,00 JJ to "), s.kept().len()), (age < DAY, usize::from(age < 7 * DAY)), "{age}: {}", o.err);
        assert!(!o.out.contains("not-go") && !o.out.contains("not go"), "{}", o.out);
        if age < 7 * DAY {
            // it may have been paid, so an equal one asks first, for as long as this is known
            let before = s.kept();
            let o = s.run(&["send", &s.to, "5"]);
            assert!(!o.ok && o.err.contains("ERROR: the same payment may have been paid: ") && o.err.contains("Look for it with another node: history --blocks ") && o.err.contains(" --node <address>. This node does not show it. ") && o.err.contains("--second-payment") && s.kept() == before, "{age}: {}", o.err);
        }
        if age == 0 { assert!(o.err.contains("MAY HAVE BEEN PAID") && o.err.contains("look for it with another node: history --blocks ") && o.err.contains(" --node <address>. This node does not show it."), "{}", o.err); assert!(s.kept()[0]["closed"].is_i64(), "it is not looked for again"); assert!(s.fine(&["send-again"]).out.contains(": not known what became of it")); }
    }
    assert_eq!(s.given(), given);
}
#[test]
fn a_file_that_another_run_uses_is_said() {
    let s = Setup::new();
    s.fine(&["send", &s.to, "5"]);
    s.world().lose_queue();
    let lock = std::fs::OpenOptions::new().read(true).write(true).create(true).truncate(false).open(s.dir.join("handed-over.lock")).unwrap();
    lock.lock().unwrap();
    for c in ["balance", "history", "swaps"] {
        let o = s.fine(&[c]);
        assert_eq!(o.err.matches("note: another run of this wallet is using the file of kept payments").count(), 1, "{c}: {}", o.err);
    }
    assert!(s.waiting().is_empty());
    lock.unlock().unwrap();
    assert!(s.fine(&["balance"]).err.starts_with(AGAIN));
}

#[test]
fn a_name_that_is_given_away_is_kept_too() {
    let s = Setup::new();
    s.owns_alice();
    s.fine(&["name-transfer", "alice", &s.to]);
    s.world().lose_queue();
    let o = s.fine(&["balance"]);
    assert!(o.err.starts_with("handed over again: the transfer of alice.jj to ") && s.world().z.pending.len() == 1, "{}", o.err);
    s.world().mine(1);
    assert_eq!(write_address(&s.world().z.state().names["alice"].owner), Some(s.to.clone()));
}
