// Purchases of names that stopped between their two steps: `names-unfinished`, and how `name-register` goes on from them.
// Run: cargo test --release --test names_unfinished
//
// The real program runs against a real chain (jj_core::chain::Chain) behind a small node of our own, so what the wallet says about a name can be compared
// with what the chain then does with it. Every run of the program is also searched for the salts: they may stand in the file next to the keystore only.
use jj_core::chain::{find_work, name_end, name_taken, Chain, Config, MIN_FEE, UNIT};
use jj_core::wallet::{account, account_from_seed, name_commit_tx, name_reveal_tx, seed, write_keystore, Account};
use serde_json::{json, Value};
use std::io::{Read, Write};
use std::net::{TcpListener, TcpStream};
use std::path::PathBuf;
use std::process::{Child, Command, Stdio};
use std::sync::atomic::{AtomicUsize, Ordering};
use std::sync::{Arc, Mutex};
use std::time::{Duration, Instant};

const PASSWORD: &str = "throwaway password";
const NET: &str = "names-test-1";
const OLDEST: i64 = 12;

struct World { z: Chain, rules: Value, miner: String, waiting: Vec<Value>, given: usize, mines: bool, oldest: i64, shift: i64,
    /// `odd`: how /tx answers; `rounds`: how often a run has looked for its commitment (only that asks for single blocks)
    /// `shut`: after the present answer nobody listens at the address any more
    /// the last request was `/tip`; what `then` brings into a block without the queue; so many strangers wait in front of ours; the reveal's salt comes back as the reason; after the n-th request that begins with this, that happens
    /// so many requests that begin with this go wrong: "silent", "opening" (as node.rs while it reads its chain), "busy" (as its public port without room), or "wrong"
    mute: Option<(&'static str, usize, &'static str)>,
    next: Option<fn(&mut World)>,
    tip_asked: bool, later: Vec<Value>, crowd: usize, echo: bool, shut: bool, below: bool, odd: &'static str, asks: Vec<String>, rounds: usize, then: Option<(&'static str, usize, fn(&mut World))> }
// the only part of a chain that is not `Send` is the machine of RandomX, and this chain has none
unsafe impl Send for World {}
impl World {
    fn mine(&mut self, txs: Vec<Value>) -> i64 {
        for t in &txs { assert_eq!(self.z.add_tx(t), None, "{t}"); }
        let (mut b, work) = self.z.candidate(&self.miner, 200, 0);
        assert_eq!(b["txler"].as_array().unwrap().len(), txs.len(), "every transaction is in the block");
        find_work(&mut b, work, self.z.config.difficulty, 0, u64::MAX).expect("pow");
        self.z.add_block(&b, i64::MAX).expect("the block is accepted");
        self.height()
    }
    fn height(&self) -> i64 { self.z.height_at(&self.z.tip) }
    fn balance(&self, a: &Account) -> i64 { self.z.state().balance.get(&a.address).copied().unwrap_or(0) }
    fn next_block(&mut self) -> i64 { let l = std::mem::take(&mut self.waiting); self.mine(l) }
    fn asked(&mut self, path: &str, body: &[u8]) -> Option<Value> {
        if path == format!("/block/{}", self.z.tip) { self.rounds += 1; }
        self.asks.push(path.into());
        if let Some((p, n, how)) = self.mute { if n > 0 && path.starts_with(p) { self.mute = Some((p, n - 1, how)); return match how { "busy" => Some(json!({ "status": 429 })), "silent" => Some(json!({ "status": 0 })), "opening" => Some(json!({ "status": 503 })), _ => None }; } }
        let a = self.answer(path, body);
        self.tip_asked = path == "/tip";
        match self.then.take() { Some((p, 1, f)) if path.starts_with(p) => f(self), Some((p, n, f)) => self.then = Some((p, if path.starts_with(p) { n - 1 } else { n }, f)), None => {} }
        a
    }
    fn answer(&mut self, path: &str, body: &[u8]) -> Option<Value> {
        let last = |p: &str| path.strip_prefix(p).map(String::from);
        if path == "/rules" { return Some(self.rules.clone()); }
        if path == "/tip" { if self.mines && self.tip_asked { self.next_block(); }          // only a wait asks twice in a row: a look sees a chain that stands still
            return Some(json!({ "yukseklik": if self.below { -7 } else { self.height() }, "tepe": self.z.tip })); }
        if path == "/pending" { return Some(json!((0..self.crowd).map(|n| json!({ "tur": "para", "gon": "x", "sira": n })).chain(self.waiting.iter().cloned()).take(500).collect::<Vec<_>>())); }          // as node.rs
        if path == "/tx" {
            let t = serde_json::from_slice::<Value>(body).ok()?["tx"].clone();
            self.given += 1;
            if self.odd == "queue-full" { return Some(json!({ "sonuc": "queue-full" })); }         // chain.rs, admit_tx: a reveal pays nothing and is the first to get it
            if self.odd == "word" { return Some(json!({ "sonuc": "try-another-node" })); }
            if !self.odd.is_empty() { let odd = std::mem::take(&mut self.odd); let r = self.answer(path, body); self.odd = odd; self.given -= 1; assert!(r.unwrap()["sonuc"].is_null()); return Some(json!({ "status": if odd == "504" { 504 } else { 0 } })); }
            if self.echo && t["tuz"].is_string() { return Some(json!({ "sonuc": t["tuz"] })); }
            // `jjnet raise`: the same terms with a higher fee take the place of the old one (chain.rs, replace_tx)
            if let Some(w) = self.waiting.iter_mut().find(|w| w["gon"] == t["gon"] && w["sira"] == t["sira"] && w["ucret"].as_i64() < t["ucret"].as_i64()) { assert_eq!(w["ozet"], t["ozet"]); *w = t; return Some(json!({ "sonuc": null })); }
            let mut try_ = self.z.config.clone();
            try_.difficulty = 1;
            let mut d = self.z.state().clone();
            d.height += 1;
            for w in &self.waiting { jj_core::chain::apply_tx(&mut d, w, &try_); }
            let why = jj_core::chain::apply_tx(&mut d, &t, &try_);
            if why.is_none() { self.waiting.push(t); }
            return Some(json!({ "sonuc": why }));
        }
        if let Some(a) = last("/seq/") { return Some(json!({ "sira": self.z.state().seq.get(a.as_str()).copied().unwrap_or(0) + self.waiting.iter().filter(|t| t["gon"] == a.as_str()).count() as i64 })); }
        if let Some(n) = last("/name/") {
            let h = self.height();
            return Some(match self.z.state().names.get(n.as_str()).filter(|k| name_taken(k, &self.z.config, h)) {
                Some(k) => json!({ "isim": n, "sahip": k.owner, "bitis": k.expiry, "ekSureSonu": name_end(k, &self.z.config, h) }),
                None => json!({ "isim": n, "bos": true }),
            });
        }
        let (mut at, most) = match (last("/blocks/"), last("/block/")) { (Some(h), _) => (h, 5), (_, Some(h)) => (h, 1), _ => return None };
        let mut l = Vec::new();
        while l.len() < most {
            let Some(mut b) = self.z.block(&at).map(|b| serde_json::from_str::<Value>(&b.to_string()).unwrap()).filter(|b| b["yukseklik"].as_i64().unwrap() >= self.oldest) else { break };
            at = b["onceki"].as_str().unwrap_or("").to_string();
            b["yukseklik"] = json!(b["yukseklik"].as_i64().unwrap() + self.shift);
            l.push(b);
        }
        if l.is_empty() { None } else if most == 1 { l.pop() } else { Some(json!(l)) }
    }
}
fn listen(l: TcpListener, w: Arc<Mutex<World>>) {
    std::thread::spawn(move || { let mut l = Some(l); while let Some(Ok((s, _))) = l.as_ref().map(|l| l.accept()) { serve(s, &w, &mut l); } });
}
fn serve(mut s: TcpStream, w: &Mutex<World>, l: &mut Option<TcpListener>) -> Option<()> {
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
    let reply = w.lock().unwrap().asked(head.split_whitespace().nth(1)?, &body);
    if std::mem::take(&mut w.lock().unwrap().shut) { *l = None; }
    if reply.as_ref().map_or(false, |r| r["status"] == 0) { return None; }          // it has taken it, and the answer never comes
    let (code, reply) = match reply { Some(v) if v["status"] == 503 => (503, json!({ "hata": "opening" }).to_string()), Some(v) if v["status"] == 429 => (429, String::new()), Some(v) if v["status"].is_i64() => (504, json!({ "sonuc": "balance" }).to_string()), Some(v) => (200, v.to_string()), None => (404, "{}".into()) };
    s.write_all(format!("HTTP/1.0 {} OK\r\nContent-Length: {}\r\n\r\n{}", code, reply.len(), reply).as_bytes()).ok()
}

struct Setup { dir: PathBuf, node: String, w: Arc<Mutex<World>>, me: Vec<Account>, salts: Mutex<Vec<String>>, kept: Mutex<Vec<(String, Value)>> }
impl Drop for Setup { fn drop(&mut self) { let _ = std::fs::remove_dir_all(&self.dir); } }
struct Out { ok: bool, all: String }
/// a started wallet: whatever ends the test ends it too
struct Run(Option<Child>, bool);
impl Run { fn kill(&mut self) { self.0.as_mut().unwrap().kill().unwrap(); self.1 = true; } }
impl Drop for Run { fn drop(&mut self) { if let Some(p) = &mut self.0 { let _ = p.kill(); let _ = p.wait(); } } }
fn salt(n: u8) -> String { hex::encode([n; 16]) }
fn commit(a: &Account, name: &str, n: u8, seq: i64) -> Value { name_commit_tx(a, name, &salt(n), 2 * UNIT, MIN_FEE, seq, Some(NET)) }
fn reveal(a: &Account, name: &str, n: u8, seq: i64) -> Value { name_reveal_tx(a, name, &salt(n), seq, Some(NET)) }
/// as an earlier version wrote it
fn entry(name: &str, n: u8, tx: &Value) -> Value { json!({ "isim": name, "tuz": salt(n), "depozito": tx["depozito"], "imza": tx["imza"] }) }
impl Setup {
    fn new() -> Setup {
        static NO: AtomicUsize = AtomicUsize::new(0);
        let dir = std::env::temp_dir().join(format!("jj-names-unfinished-{}-{}", std::process::id(), NO.fetch_add(1, Ordering::SeqCst)));
        std::fs::create_dir_all(&dir).unwrap();
        let words = jj_core::wallet::new_mnemonic();
        let mut k = write_keystore(&words, PASSWORD, 2).unwrap();
        k["network"] = json!(NET);
        std::fs::write(dir.join("k.json"), k.to_string()).unwrap();
        let me: Vec<Account> = (0..2).map(|n| account(&seed(&words, ""), n)).collect();
        // (with a window of 2 the required work never changes, however fast the blocks come)
        let rules = json!({ "network": NET, "networkSigHeight": 1, "window": 2, "nameCommitHeight": 1, "transferHeight": 1, "feeHeight": 1, "params": [{ "height": 1, "values": { "nameCommitMaxAge": OLDEST } }] });
        let z = Chain::new_(Config::from_rules(&rules, 1));
        let w = Arc::new(Mutex::new(World { z, rules, miner: me[0].address.clone(), waiting: Vec::new(), given: 0, mines: false, oldest: 0, shift: 0, mute: None, next: None, tip_asked: false, later: Vec::new(), crowd: 0, echo: false, shut: false, below: false, odd: "", asks: Vec::new(), rounds: 0, then: None }));
        let l = TcpListener::bind("127.0.0.1:0").unwrap();
        let (node, seen) = (format!("http://{}", l.local_addr().unwrap()), w.clone());
        listen(l, seen);
        Setup { dir, node, w, me, salts: Mutex::new((0..=255).map(salt).collect()), kept: Mutex::new(Vec::new()) }
    }
    /// blocks that pay this account
    fn fund(&self, a: &Account, blocks: usize) { let mut w = self.w.lock().unwrap(); w.miner = a.address.clone(); for _ in 0..blocks { w.mine(vec![]); } w.miner = account_from_seed([99; 32]).address; }
    fn file(&self) -> PathBuf { self.dir.join("name-commits.json") }
    fn keep(&self, l: &[(&Account, &str, Value)]) {
        let o: serde_json::Map<String, Value> = l.iter().map(|(a, n, v)| (format!("{}|{}", a.address, n), v.clone())).collect();
        std::fs::write(self.file(), Value::Object(o).to_string()).unwrap();
    }
    /// one more word in the entry of alice
    fn note(&self, k: &str, v: Value) { let mut l = self.kept(); l[format!("{}|alice", self.me[0].address)][k] = v; std::fs::write(self.file(), l.to_string()).unwrap(); }
    fn kept(&self) -> Value { std::fs::read(self.file()).map_or(json!({}), |b| serde_json::from_slice(&b).unwrap()) }
    /// the node is there again, at the same address
    fn open(&self) { let a = self.node.strip_prefix("http://").unwrap(); let l = (0..100).find_map(|_| TcpListener::bind(a).map_err(|_| std::thread::sleep(Duration::from_millis(100))).ok()); listen(l.unwrap(), self.w.clone()); }
    fn start(&self, args: &[&str]) -> Run { self.start_as_typed(&[args, &["--expect-network", NET, "--node", &self.node, "--keystore", self.dir.join("k.json").to_str().unwrap()]].concat()) }
    fn start_as_typed(&self, args: &[&str]) -> Run {
        let salts = std::fs::read(self.file()).ok().and_then(|b| serde_json::from_slice::<Value>(&b).ok()).and_then(|v| v.as_object().cloned()).unwrap_or_default();
        *self.kept.lock().unwrap() = salts.into_iter().map(|(k, v)| (k, v["tuz"].clone())).collect();
        let mut c = Command::new(env!("CARGO_BIN_EXE_jjnet"));
        c.env("JJ_DATA", self.dir.join("elsewhere")).env_remove("JJ_INPUT").stdin(Stdio::piped()).stdout(Stdio::piped()).stderr(Stdio::piped());
        let mut p = c.args(args).spawn().unwrap();
        let _ = p.stdin.take().unwrap().write_all(format!("{PASSWORD}\n").as_bytes());         // a command that asks for nothing may be done before it is written
        Run(Some(p), false)
    }
    /// as the desktop program calls it: one record through the pipe
    fn record(&self, words: &[&str], more: Value) -> Out {
        let mut sec = json!({ "expect-network": NET, "node": self.node, "keystore": self.dir.join("k.json").to_str().unwrap() });
        for (k, v) in more.as_object().unwrap() { sec[k] = v.clone(); }
        let mut p = Command::new(env!("CARGO_BIN_EXE_jjnet")).env("JJ_DATA", self.dir.join("elsewhere")).env("JJ_INPUT", "json").stdin(Stdio::piped()).stdout(Stdio::piped()).stderr(Stdio::piped()).spawn().unwrap();
        p.stdin.take().unwrap().write_all(format!("{}\n", json!({ "kalan": words, "sec": sec, "parola": PASSWORD })).as_bytes()).unwrap();
        self.end(Run(Some(p), false))
    }
    fn end(&self, p: Run) -> Out { self.end_within(p, 60) }
    fn end_within(&self, mut p: Run, secs: u64) -> Out {
        let end = Instant::now() + Duration::from_secs(secs);
        while p.0.as_mut().unwrap().try_wait().unwrap().is_none() { assert!(Instant::now() < end, "the wallet does not come to an end"); std::thread::sleep(Duration::from_millis(10)); }       // what it prints fits into the pipe
        let o = p.0.take().unwrap().wait_with_output().unwrap();
        let all = format!("{}{}", String::from_utf8_lossy(&o.stdout), String::from_utf8_lossy(&o.stderr));
        self.no_salt(&all, p.1);
        // whatever the node said and however the run ended: the file has every salt that it had before, in its place
        for (key, salt) in self.kept.lock().unwrap().iter() { assert!(std::fs::read(self.file()).ok().and_then(|b| serde_json::from_slice::<Value>(&b).ok()).map_or(false, |v| v[key]["tuz"] == *salt), "a salt is gone: {all}"); }
        Out { ok: o.status.success(), all }
    }
    /// reads what the run says beside its answer until it has said this
    fn hears(&self, p: &mut Run, what: &str) -> std::process::ChildStderr {
        let mut e = p.0.as_mut().unwrap().stderr.take().unwrap();
        let (done, end) = std::sync::mpsc::channel();
        let (said, line) = (std::sync::Arc::new(Mutex::new(String::new())), what.to_string());
        let all = said.clone();
        std::thread::spawn(move || {
            let (mut raw, mut one) = (Vec::new(), [0u8]);
            let there = loop { if String::from_utf8_lossy(&raw).contains(&line) { break true; } if e.read(&mut one).map_or(true, |n| n == 0) { break false; } raw.push(one[0]); *all.lock().unwrap() = String::from_utf8_lossy(&raw).into(); };
            let _ = done.send((there, e));
        });
        let end = end.recv_timeout(Duration::from_secs(60));
        let said = said.lock().unwrap().clone();
        self.no_salt(&said, false);
        let (there, e) = end.unwrap_or_else(|_| panic!("the run goes on and does not say it: {said}"));
        assert!(there, "the run ended without it: {said}");
        e
    }
    /// ends a run that waits for its commitment, not while it writes
    fn stop_waiting(&self, mut p: Run) -> Out {
        let from = self.w.lock().unwrap().rounds;
        self.until("it waits", || self.w.lock().unwrap().rounds >= from + 2);
        p.kill();
        self.end(p)
    }
    fn run(&self, args: &[&str]) -> Out { self.end(self.start(args)) }
    /// no salt that this test made or the program kept stands in this text, nor in any file but the one it belongs to
    /// killed: this run was cut off just now, so the new version that it was writing may lie beside the file until the next run
    fn no_salt(&self, text: &str, killed: bool) {
        let mut l = self.salts.lock().unwrap();
        if let Some(o) = std::fs::read(self.file()).ok().and_then(|b| serde_json::from_slice::<Value>(&b).ok()).and_then(|v| v.as_object().cloned()) { l.extend(o.values().filter_map(|e| e["tuz"].as_str().map(String::from))); }
        l.extend(self.w.lock().unwrap().waiting.iter().filter_map(|t| t["tuz"].as_str().map(String::from)));
        for s in l.iter() { assert!(!text.contains(s.as_str()), "a salt stands in what the wallet says: {text}"); }
        for f in std::fs::read_dir(&self.dir).unwrap().flatten().filter(|f| f.path() != self.file() && !(killed && f.file_name() == "name-commits.json.new")) {
            let Ok(b) = std::fs::read(f.path()) else { continue };
            for s in l.iter() { assert!(!String::from_utf8_lossy(&b).contains(s.as_str()), "a salt stands in {}", f.path().display()); }
        }
    }
    /// what `names-unfinished --as json` says, by name
    fn list(&self) -> serde_json::Map<String, Value> {
        let given = self.w.lock().unwrap().given;
        let o = self.run(&["names-unfinished", "--as", "json"]);
        assert!(o.ok && o.all.lines().count() == 1, "{}", o.all);
        assert_eq!(self.w.lock().unwrap().given, given, "looking sends nothing");
        let v: Value = serde_json::from_str(&o.all).unwrap();
        assert_eq!((v["type"].as_str(), v["network"].as_str()), (Some("names-unfinished"), Some(NET)));
        v["names"].as_array().unwrap().iter().map(|n| (n["name"].as_str().unwrap().to_string(), n.clone())).collect()
    }
    fn until(&self, what: &str, f: impl Fn() -> bool) { let end = Instant::now() + Duration::from_secs(60); while !f() { assert!(Instant::now() < end, "{what}"); std::thread::sleep(Duration::from_millis(50)); } }
}

#[test]
fn every_state_is_said_as_the_chain_has_it() {
    let s = Setup::new();
    let (a, a1, b) = (&s.me[0], &s.me[1], account_from_seed([2; 32]));
    s.fund(a, 12); s.fund(a1, 2); s.fund(&b, 3);
    let mine = |l: Vec<Value>| s.w.lock().unwrap().mine(l);
    // each transaction of `a` in its order
    let old = commit(a, "older", 1, 0);
    let oldest = commit(a, "oldest", 2, 1);
    let start = mine(vec![old.clone(), oldest.clone(), commit(&b, "evita", 20, 0), commit(&b, "frank", 21, 1)]);
    let evita = commit(a, "evita", 3, 2);
    let done = commit(a, "donny", 4, 3);
    mine(vec![evita.clone(), done.clone(), commit(a, "ownit", 5, 4)]);
    let own = commit(a, "ownit", 6, 5);
    mine(vec![own.clone()]);
    mine(vec![reveal(&b, "evita", 20, 2), reveal(&b, "frank", 21, 3)]);                      // after our commitment for evita, before the one for frank
    let (frank, alice) = (commit(a, "frank", 7, 6), commit(a, "alice", 8, 7));
    mine(vec![frank.clone(), alice.clone(), reveal(a, "donny", 4, 8), reveal(a, "ownit", 5, 9)]);
    let gerda = commit(a1, "gerda", 9, 0);
    mine(vec![gerda.clone()]);
    let bobby = commit(a, "bobby", 10, 10);
    while s.w.lock().unwrap().height() < start + OLDEST - 2 { mine(vec![]); }
    mine(vec![bobby.clone()]);
    let tip = mine(vec![]);
    assert_eq!(tip, start + OLDEST);
    let (carol, lost) = (commit(a, "carol", 11, 11), commit(a, "daveb", 12, 99));
    s.w.lock().unwrap().waiting = vec![carol.clone(), reveal(a1, "gerda", 9, 1)];
    let with = |mut e: Value, more: Value| { for (k, v) in more.as_object().unwrap() { e[k] = v.clone(); } e };
    s.keep(&[(a, "older", with(entry("older", 1, &old), json!({ "ag": NET, "yapildi": start - 1, "blok": start }))), (a, "oldest", entry("oldest", 2, &oldest)), (a, "evita", entry("evita", 3, &evita)),
             (a, "donny", entry("donny", 4, &done)), (a, "ownit", entry("ownit", 6, &own)), (a, "frank", with(entry("frank", 7, &frank), json!({ "ag": NET, "yapildi": start + 3, "blok": start + 4 }))), (a, "alice", entry("alice", 8, &alice)), (a1, "gerda", entry("gerda", 9, &gerda)),
             (a, "bobby", entry("bobby", 10, &bobby)), (a, "carol", entry("carol", 11, &carol)), (a, "daveb", with(entry("daveb", 12, &lost), json!({ "ag": NET, "yapildi": tip - 3 })))]);
    let l = s.list();
    let is = |n: &str| (l[n]["state"].as_str().unwrap(), l[n]["height"].as_i64(), l[n]["wait"].as_i64(), l[n]["left"].as_i64(), l[n]["depositBack"].as_bool());
    assert_eq!(is("older"), ("burned", Some(start), None, None, None));
    assert_eq!(is("oldest"), ("burned", Some(start), None, None, None), "the file has no height of it, and the blocks have");
    assert_eq!(is("evita"), ("taken", Some(start + 1), Some(0), Some(1), Some(true)));
    assert_eq!(is("frank"), ("taken", Some(start + 4), Some(0), Some(4), Some(false)));
    assert_eq!(is("ownit"), ("own", Some(start + 2), Some(0), Some(2), None));
    assert_eq!(is("alice"), ("ready", Some(start + 4), Some(0), Some(4), None));
    assert_eq!(is("bobby"), ("waiting", Some(tip - 1), Some(1), Some(OLDEST - 1), None));
    assert_eq!(is("carol"), ("waiting", None, None, None, None));
    assert_eq!(is("gerda").0, "sent");
    assert_eq!((is("daveb"), l["daveb"]["why"].as_str(), l["alice"]["why"].as_str()), (("unknown", None, None, None, None), Some("nowhere"), None));
    assert_eq!((l["gerda"]["account"].as_i64(), l["alice"]["account"].as_i64()), (Some(1), Some(0)));
    assert_eq!(l["alice"]["deposit"], json!({ "coin": "JJ", "units": 2 * UNIT, "places": 8 }));
    assert_eq!(l["alice"]["address"], json!(jj_core::services::write_address(&a.address).unwrap()));
    assert_eq!(l["evita"]["owner"], json!(jj_core::services::write_address(&b.address).unwrap()));
    assert!(!l.contains_key("donny") && l.len() == 10, "the one that is finished is not shown");

    // for a person, one line each
    let o = s.run(&["names-unfinished"]);
    for (name, says) in [("alice", "can be finished: name-register alice --account 0 --keystore "), ("bobby", "waiting for 1 more blocks"), ("carol", "waits for a block"), ("gerda", "waits for the next block"), ("older", "Buying the name again costs a new deposit"),
                         ("oldest", "too late: the deposit of 2,00 JJ is burned"), ("evita", "comes back with: name-register evita"), ("frank", "does not come back"), ("ownit", "yours already"), ("daveb", "not known: this node has the commitment neither waiting nor in a block")] {
        assert_eq!(o.all.lines().filter(|l| l.starts_with(&format!("{name}.jj  ")) && l.contains(says) && (name != "alice" || l.ends_with(" --finish (4 blocks left)"))).count(), 1, "{name}: {}", o.all);
    }

    // and the chain does what was said. The name that somebody else has: our deposit comes back for the one, and nothing is sent for the other
    s.w.lock().unwrap().waiting.clear();
    let (before, given) = { let w = s.w.lock().unwrap(); (w.balance(a), w.given) };
    let o = s.run(&["name-register", "frank"]);
    assert!(!o.ok && o.all.contains("belongs to"), "{}", o.all);
    let has = |n: &str| s.kept().get(format!("{}|{n}", a.address)).is_some();
    assert!(["donny", "older", "oldest", "daveb", "frank"].into_iter().all(has), "nothing leaves the file");
    // --finish begins nothing: not for one that is burned, nor one that was never begun, nor one that is ours
    for (name, says) in [("older", "the deposit of 2,00 JJ of the earlier purchase of older.jj is burned"), ("oldest", "the deposit of 2,00 JJ of the earlier purchase of oldest.jj is burned"), ("wendy", "no unfinished purchase of wendy.jj"), ("ownit", "is yours already"), ("donny", "is yours already")] {
        let before = s.kept();
        let o = s.run(&["name-register", "--finish", name]);
        assert!(!o.ok && o.all.contains(says) && (o.all.contains("Nothing was sent") || o.all.contains("No new deposit was locked. A new purchase: name-register old")) && s.kept() == before, "{}", o.all);
    }
    { let w = s.w.lock().unwrap(); assert_eq!((w.given, w.waiting.len()), (given + 2, 0), "for the two that are burned the chain was asked by the second step, and took nothing"); }
    let o = s.run(&["name-register", "evita", "--finish"]);
    assert!(!o.ok && o.all.contains("your deposit is refunded"), "{}", o.all);
    { let mut w = s.w.lock().unwrap(); w.next_block(); assert_eq!(w.balance(a), before + 2 * UNIT); }
    let o = s.run(&["name-register", "alice"]);
    assert!(o.ok && o.all.contains("resuming the earlier commitment") && o.all.contains("step 2/2"), "{}", o.all);
    { let mut w = s.w.lock().unwrap(); w.next_block(); assert_eq!(w.z.state().names.get("alice").unwrap().owner, a.address); assert_eq!(w.balance(a), before + 3 * UNIT); }
    let l = s.list();
    assert!(l["alice"]["state"] == "sent" && l["evita"]["state"] == "sent" && l["frank"]["state"] == "taken");
    // the one that is burned is bought again: that the old deposit is gone is said before the new one is locked
    s.w.lock().unwrap().mines = true;
    // and only if whoever runs it has said so: here nobody can be asked
    let o = s.run(&["name-register", "older"]);
    assert!(!o.ok && o.all.contains("ERROR: the deposit of 2,00 JJ of the earlier purchase of older.jj is burned: its commitment in block ") && o.all.contains("is too old. No new deposit was locked. To lock a new one and buy the name: name-register older --account 0 --keystore ") && o.all.trim_end().ends_with(" --new-deposit"), "{}", o.all);
    assert!(s.w.lock().unwrap().waiting.is_empty());
    let o = s.run(&["name-register", "older", "--new-deposit"]);
    assert!(o.ok && o.all.find("is burned").unwrap() < o.all.find("step 1/2").unwrap(), "{}", o.all);
    // one that may have been burned in an older block: who buys sends the same one, so nothing that is still on its way can lock another deposit beside it
    s.w.lock().unwrap().mines = false;
    let mut p = s.start(&["name-register", "oldest", "--new-deposit"]);
    s.until("the same commitment is sent", || s.w.lock().unwrap().waiting.iter().any(|t| t["ozet"] == oldest["ozet"]));
    let from = s.w.lock().unwrap().rounds;
    s.until("it has looked", || s.w.lock().unwrap().rounds >= from + 3);
    assert!(s.w.lock().unwrap().waiting.iter().all(|t| t["isim"] != "oldest") && p.0.as_mut().unwrap().try_wait().unwrap().is_none(), "it waits for the new one: the one of long ago, still among the last blocks, is not taken for it");
    s.w.lock().unwrap().mines = true;
    let o = s.end(p);
    assert!(o.ok && o.all.contains("the same one is sent again") && o.all.contains("step 2/2"), "{}", o.all);
    let mut w = s.w.lock().unwrap();
    w.next_block();
    assert_eq!((&w.z.state().names["older"].owner, &w.z.state().names["oldest"].owner), (&a.address, &a.address));
    w.mines = false;
    // the one that somebody else was faster with is over now, and the name is still theirs
    while w.height() < start + 4 + OLDEST { w.mine(vec![]); }
    drop(w);
    assert_eq!(s.list()["frank"]["state"], "burned");
    assert!(s.run(&["names-unfinished"]).all.contains("is burned. The name belongs to"));
    let o = s.run(&["name-register", "frank"]);
    assert!(!o.ok && o.all.contains("frank.jj belongs to") && o.all.contains("the deposit of 2,00 JJ of the earlier purchase of frank.jj is burned") && ends_with_block(&o) && s.w.lock().unwrap().waiting.is_empty(), "{}", o.all);
}

#[test]
fn only_one_run_finishes_a_purchase() {
    let s = Setup::new();
    let a = &s.me[0];
    s.fund(a, 3);
    let first = s.start(&["name-register", "alice"]);
    s.until("the commitment is sent", || s.w.lock().unwrap().waiting.len() == 1);
    let commitment = s.w.lock().unwrap().waiting[0].clone();
    assert_eq!((s.list()["alice"]["state"].as_str(), s.kept().as_object().unwrap().len()), (Some("busy"), 1));
    assert!(s.run(&["names-unfinished"]).all.contains("another run of this wallet is finishing it"));
    let second = s.run(&["name-register", "alice"]);
    assert!(!second.ok && second.all.contains("BUSY: another run"), "{}", second.all);
    { let w = s.w.lock().unwrap(); assert_eq!((w.given, &w.waiting), (1, &vec![commitment.clone()]), "the second run sends nothing"); }
    // the first run is ended from outside: nothing is held any more, and the next one goes on with the same commitment
    let mut first = first;
    first.kill();
    s.end(first);
    assert_eq!(s.list()["alice"]["state"], "waiting");
    s.w.lock().unwrap().mines = true;
    let third = s.run(&["name-register", "alice"]);
    assert!(third.ok && third.all.contains("resuming the earlier commitment"), "{}", third.all);
    let mut w = s.w.lock().unwrap();
    w.mines = false;
    w.next_block();
    assert_eq!((w.z.state().names.get("alice").unwrap().owner.as_str(), w.given), (a.address.as_str(), 2), "one commitment and one reveal");
    drop(w);
    // it is shown until the block of the name is some blocks deep, and the file stays as it is
    let kept = s.kept();
    assert!(kept[format!("{}|alice", a.address)]["gonderildi"].is_i64());
    for _ in 0..5 { assert_eq!(s.list()["alice"]["state"], "sent"); s.w.lock().unwrap().next_block(); }
    assert!(s.list().is_empty() && s.kept() == kept);
}
#[test]
fn two_names_at_once_keep_both_their_salts() {
    let s = Setup::new();
    s.fund(&s.me[0], 3); s.fund(&s.me[1], 3);
    let runs = [s.start(&["name-register", "alice"]), s.start(&["name-register", "bobby", "--account", "1"])];
    s.until("both commitments are sent", || s.w.lock().unwrap().waiting.len() == 2);
    assert_eq!(s.kept().as_object().unwrap().len(), 2);
    for mut p in runs { p.kill(); s.end(p); }
    let l = s.list();
    assert_eq!((l["alice"]["state"].as_str(), l["bobby"]["state"].as_str()), (Some("waiting"), Some("waiting")));
}
#[test]
fn a_registration_that_waits_is_not_begun_again() {
    let s = Setup::new();
    let a = &s.me[0];
    s.fund(a, 5);
    let tx = commit(a, "alice", 1, 0);
    { let mut w = s.w.lock().unwrap(); w.mine(vec![tx]); for _ in 0..3 { w.mine(vec![]); } w.waiting = vec![reveal(a, "alice", 1, 1)]; }
    let o = s.run(&["name-register", "alice"]);          // the entry is gone already: the run before had finished
    assert!(!o.ok && o.all.contains("is sent already"), "{}", o.all);
    assert_eq!(s.w.lock().unwrap().given, 0);
}

#[test]
fn an_entry_of_another_network_or_another_wallet_is_not_shown_and_not_lost() {
    let s = Setup::new();
    let (a, b) = (&s.me[0], account_from_seed([2; 32]));
    s.fund(a, 3);
    let there = |name: &str, n: u8, network: &str| { let mut e = entry(name, n, &name_commit_tx(a, name, &salt(n), UNIT, MIN_FEE, 0, Some("other-test-1"))); e["ag"] = json!(network); e };
    let foreign = entry("carol", 3, &commit(&b, "carol", 3, 0));
    s.keep(&[(a, "alice", there("alice", 1, "other-test-1")), (a, "bobby", there("bobby", 2, "")), (&b, "carol", foreign.clone())]);
    let before = s.kept();
    assert!(s.list().is_empty());
    let o = s.run(&["names-unfinished"]);
    assert!(o.ok && o.all.trim() == "no unfinished purchase of a name", "{}", o.all);
    // the same name is bought here, too: from the beginning, and what belongs to the other network stays
    s.w.lock().unwrap().mines = true;
    let o = s.run(&["name-register", "alice"]);
    assert!(o.ok && !o.all.contains("resuming"), "{}", o.all);
    let after = s.kept();
    assert!(before.as_object().unwrap().iter().all(|(k, v)| after[k] == *v) && after.as_object().unwrap().len() == 4, "the new one stands beside them");
}

#[test]
fn a_file_that_is_no_list_is_not_used_not_printed_and_not_written_over() {
    let s = Setup::new();
    let a = &s.me[0];
    s.fund(a, 5);
    let tx = commit(a, "alice", 1, 0);
    { let mut w = s.w.lock().unwrap(); w.mine(vec![tx.clone()]); for _ in 0..3 { w.mine(vec![]); } }
    let good = format!("\"{}|alice\":{}", a.address, entry("alice", 1, &tx));
    let odd = |k: &str, v: Value| { let mut e = entry("bobby", 2, &tx); e[k] = v; format!("{{{good},\"{}|bobby\":{e}}}", a.address) };
    const MARK: &str = "MARK\n  step 2/2: yours";
    for text in ["".to_string(), "[]".into(), format!("{{{good}"), format!("{{{good},{good}}}"), format!("{{{good}}} x"), format!("{{{good},{}:5}}", json!(MARK)), "[".repeat(100_000), "x".repeat(5 << 20),
                 odd("isim", json!(MARK)), odd("tuz", json!(MARK)), odd("imza", json!(MARK)), odd("depozito", json!(-1)), odd("ag", json!(MARK)), odd("blok", json!(MARK)), odd("more", json!(MARK))] {
        std::fs::write(s.file(), &text).unwrap();
        for command in [vec!["names-unfinished"], vec!["names-unfinished", "--as", "json"], vec!["name-register", "alice"], vec!["name-register", "carol"]] {
            let o = s.run(&command);
            assert!(!o.ok && o.all.contains("name-commits.json cannot be read") && !o.all.contains("MARK") && o.all.lines().count() < 4, "{command:?} {}: {}", &text[..text.len().min(300)], &o.all[..o.all.len().min(600)]);
        }
        assert!(std::fs::read(s.file()).unwrap() == text.as_bytes(), "it stays as it is");
    }
    assert_eq!(s.w.lock().unwrap().given, 0, "nothing was sent");
    std::fs::write(s.file(), format!("{{{good}}}")).unwrap();
    assert_eq!(s.list()["alice"]["state"], "ready");
}

#[test]
fn a_node_that_cannot_tell_or_tells_nonsense() {
    let s = Setup::new();
    let a = &s.me[0];
    s.fund(a, 5);
    let tx = commit(a, "alice", 1, 0);
    { let mut w = s.w.lock().unwrap(); w.mine(vec![tx.clone()]); for _ in 0..8 { w.mine(vec![]); } let h = w.height(); w.oldest = h - 3; }
    s.keep(&[(a, "alice", entry("alice", 1, &tx))]);
    assert_eq!(s.list()["alice"]["state"], "unknown", "the block is older than what the node has");
    // it goes on: the chain itself knows the commitment, refuses a second one and takes the reveal
    let o = s.run(&["name-register", "alice", "--finish"]);
    assert!(o.ok && o.all.contains("asking the chain for the earlier commitment") && o.all.contains("step 2/2") && s.w.lock().unwrap().given == 1, "{}", o.all);
    assert_eq!(s.w.lock().unwrap().z.state().commits.len(), 1);
    s.keep(&[(a, "alice", entry("alice", 1, &tx))]);
    let kept = s.kept();
    for (what, says, f) in [("no blocks at all", "cannot reach node", (|w: &mut World| w.oldest = i64::MAX) as fn(&mut World)), ("heights that do not follow", "do not follow each other", |w| { w.oldest = 0; w.shift = -1; }), ("rules that cannot be", "rules for names cannot be", |w| { w.shift = 0; w.rules["params"] = json!([{ "height": 1, "values": { "nameCommitMaxAge": -5 } }]); })] {
        { let mut w = s.w.lock().unwrap(); w.waiting.clear(); w.given = 0; f(&mut w); }
        for command in ["names-unfinished", "name-register"] { let o = s.run(&[command, "alice"]); assert!(!o.ok && o.all.contains(says), "{what}, {command}: {}", o.all); }
        assert_eq!((s.w.lock().unwrap().given, s.kept()), (0, kept.clone()), "{what}");
    }
}

/// one commitment of ours that was sent at this height, in the queue or in a block
fn begun(s: &Setup, mined: bool) -> Value {
    let a = &s.me[0];
    s.fund(a, 8);
    let tx = commit(a, "alice", 1, 0);
    let mut e = entry("alice", 1, &tx);
    { let mut w = s.w.lock().unwrap(); e["ag"] = json!(NET); e["yapildi"] = json!(w.height()); if mined { e["blok"] = json!(w.mine(vec![tx.clone()])); for _ in 0..3 { w.mine(vec![]); } } else { w.waiting = vec![tx.clone()]; } }
    s.keep(&[(a, "alice", e)]);
    tx
}
fn own(s: &Setup, name: &str) -> bool { s.w.lock().unwrap().z.state().names.get(name).map_or(false, |n| n.owner == s.me[0].address) }

#[test]
fn a_commitment_whose_fee_was_raised_is_still_ours() {
    let s = Setup::new();
    let a = &s.me[0];
    s.fund(a, 5);
    let start = s.w.lock().unwrap().height();
    let first = s.start(&["name-register", "alice"]);
    s.until("the commitment is sent", || s.w.lock().unwrap().waiting.len() == 1);
    let before = s.w.lock().unwrap().waiting[0].clone();
    let o = s.run(&["raise", "--fee", "0.01"]);
    assert!(o.ok && o.all.contains("raised"), "{}", o.all);
    assert_ne!(s.w.lock().unwrap().waiting[0]["imza"], before["imza"]);
    let height = s.w.lock().unwrap().next_block();
    // the run that waits finds it. What it noted is the height at which it sent it
    let o = s.stop_waiting(first);
    assert!(o.all.contains(&format!("commitment mined in block {height}")) && s.kept()[format!("{}|alice", a.address)]["yapildi"] == json!(start), "{}", o.all);
    assert_eq!((s.list()["alice"]["state"].as_str(), s.list()["alice"]["height"].as_i64()), (Some("waiting"), Some(height)));
    for _ in 0..2 { s.w.lock().unwrap().mine(vec![]); }
    let o = s.run(&["name-register", "alice", "--finish"]);
    assert!(o.ok && o.all.contains("step 2/2"), "{}", o.all);
    s.w.lock().unwrap().next_block();
    assert!(own(&s, "alice"));
}
#[test]
fn a_block_between_two_answers_of_the_node() {
    for (path, n) in [("/pending", 1), ("/tip", 1), ("/blocks/", 1), ("/name/", 1), ("/tip", 2)] {
        let s = Setup::new();
        begun(&s, false);
        s.w.lock().unwrap().then = Some((path, n, |w| { w.next_block(); }));
        let l = s.list();
        assert!(l["alice"]["state"] == "waiting" && s.w.lock().unwrap().waiting.len() < 2, "{path} {n}: {l:?}");
    }
}
#[test]
fn a_name_that_comes_during_the_look_is_not_a_burned_deposit() {
    let s = Setup::new();
    begun(&s, true);
    { let mut w = s.w.lock().unwrap(); w.later = vec![reveal(&s.me[0], "alice", 1, 1)]; w.then = Some(("/blocks/", 1, |w| { let l = std::mem::take(&mut w.later); w.mine(l); })); }
    let l = s.list();
    assert!(own(&s, "alice") && l["alice"]["state"] == "sent" && l["alice"]["height"] == json!(13), "{l:?}");
}
#[test]
fn a_purchase_goes_on_when_a_block_comes_between_two_answers() {
    for (path, n) in [("/pending", 1), ("/pending", 2), ("/tip", 1), ("/tip", 2)] {
        let s = Setup::new();
        begun(&s, false);
        { let mut w = s.w.lock().unwrap(); w.then = Some((path, n, |w| { w.next_block(); })); w.mines = true; }
        let o = s.run(&["name-register", "alice"]);
        assert!(o.ok && o.all.contains("resuming") && s.w.lock().unwrap().given == 1, "{path} {n}: {}", o.all);
        s.w.lock().unwrap().next_block();
        assert!(own(&s, "alice"));
    }
}
#[test]
fn a_reveal_that_leaves_the_queue_is_sent_again() {
    let s = Setup::new();
    begun(&s, true);
    let o = s.run(&["name-register", "alice", "--finish"]);
    assert!(o.ok, "{}", o.all);
    assert_eq!(s.list()["alice"]["state"], "sent");
    let o = s.run(&["name-register", "alice", "--finish"]);
    assert!(!o.ok && o.all.contains("is sent already") && s.w.lock().unwrap().given == 1, "{}", o.all);
    s.w.lock().unwrap().waiting.clear();
    assert_eq!(s.list()["alice"]["state"], "ready");
    let o = s.run(&["name-register", "alice", "--finish"]);
    assert!(o.ok && o.all.contains("step 2/2"), "{}", o.all);
    // it is dropped again, and nobody comes back in time: that it was sent is known, and what became of it is not
    { let mut w = s.w.lock().unwrap(); w.waiting.clear(); for _ in 0..OLDEST { w.mine(vec![]); } }
    assert_eq!(s.list()["alice"]["state"], "burned", "every block since then is seen, and the reveal is in none");
    { let mut w = s.w.lock().unwrap(); for _ in 0..OLDEST { w.mine(vec![]); } }
    assert_eq!(s.list()["alice"]["state"], "past");
    assert!(s.run(&["names-unfinished"]).all.contains("the second step was sent; what became of it"));
    // the next purchase takes the same commitment: if the first one were alive after all, no second deposit could stand beside it
    let old = s.kept();
    let o = s.run(&["name-register", "alice", "--finish"]);
    assert!(!o.ok && o.all.contains("if it never got into a block, its deposit of 2,00 JJ is burned. No new deposit was locked. A new purchase: name-register alice --account 0"), "{}", o.all);
    s.w.lock().unwrap().mines = true;
    let o = s.run(&["name-register", "alice"]);
    assert!(!o.ok && o.all.contains("To lock a new one and buy the name: ") && s.kept() == old && s.w.lock().unwrap().waiting.is_empty(), "{}", o.all);
    let p = s.start(&["name-register", "alice", "--new-deposit"]);
    s.until("it waits", || s.w.lock().unwrap().z.state().commits.len() == 1);
    s.w.lock().unwrap().mines = false;
    let o = s.stop_waiting(p);
    assert!(o.all.contains("the same one is sent again"), "{}", o.all);
    let l = s.kept();
    let key = format!("{}|alice", s.me[0].address);
    assert!(l.as_object().unwrap().len() == 1 && l[&key]["tuz"] == old[&key]["tuz"] && l[&key]["gonderildi"] == old[&key]["gonderildi"]);
    // nobody comes back for this one either. The second step that was sent belongs to the first time: this deposit is burned, and that is said
    { let mut w = s.w.lock().unwrap(); for _ in 0..=OLDEST { w.mine(vec![]); } }
    assert_eq!(s.list()["alice"]["state"], "burned");
    { let mut w = s.w.lock().unwrap(); for _ in 0..OLDEST { w.mine(vec![]); } }
    assert_eq!((s.list()["alice"]["state"].as_str(), s.list()["alice"]["why"].as_str()), (Some("unknown"), Some("old")));
}
#[test]
fn a_node_that_says_the_salt_back_is_not_repeated() {
    let s = Setup::new();
    begun(&s, true);
    s.w.lock().unwrap().echo = true;
    let kept = s.kept();
    let o = s.run(&["name-register", "alice", "--finish"]);          // `end` looks for the salt
    assert!(!o.ok && o.all.contains("NOT KNOWN"), "{}", o.all);
    assert!(s.kept() != kept, "the node has it: from now on it counts as sent");
    // and where the node does not have the blocks
    { let mut w = s.w.lock().unwrap(); w.oldest = w.height(); }
    let o = s.run(&["name-register", "alice", "--finish"]);
    assert!(!o.ok && o.all.contains("NOT KNOWN"), "{}", o.all);
}
#[test]
fn a_name_that_became_ours_meanwhile_is_not_paid_again() {
    let s = Setup::new();
    let a = &s.me[0];
    begun(&s, true);
    { let mut w = s.w.lock().unwrap(); w.waiting = vec![reveal(a, "alice", 1, 1)]; w.then = Some(("/name/", 1, |w| { w.next_block(); })); }
    let o = s.run(&["name-register", "alice"]);
    assert!(!o.ok && o.all.contains("has become yours just now. Nothing was sent") && own(&s, "alice"), "{}", o.all);
    // a renewal that waits is not sent a second time
    let o = s.run(&["name-register", "alice"]);
    assert!(o.ok && o.all.contains("extended by one year"), "{}", o.all);
    let o = s.run(&["name-register", "alice"]);
    assert!(!o.ok && o.all.contains("is sent already") && s.w.lock().unwrap().given == 1, "{}", o.all);
}
#[test]
fn a_commitment_that_was_dropped_is_sent_again_and_only_once() {
    let s = Setup::new();
    let tx = begun(&s, false);
    s.w.lock().unwrap().waiting.clear();
    let kept = s.kept();
    // a commitment locks a deposit: --finish does not send it
    let o = s.run(&["name-register", "alice", "--finish"]);
    assert!(!o.ok && o.all.contains("neither waiting nor in a block since it was sent. Nothing was sent. To send the same commitment again, with its deposit: name-register alice") && s.w.lock().unwrap().given == 0, "{}", o.all);
    let again = |says: &str, given: usize| {
        let p = s.start(&["name-register", "alice", "--fee", "0.001"]);
        let o = s.stop_waiting(p);
        assert!(o.all.contains(says), "{says}: {}", o.all);
        assert_eq!(s.w.lock().unwrap().given, given, "{}", o.all);
    };
    again("the same one is sent again", 1);
    { let w = s.w.lock().unwrap(); assert_eq!((w.waiting.len(), &w.waiting[0]["ozet"], &w.waiting[0]["depozito"]), (1, &tx["ozet"], &tx["depozito"])); }
    assert_eq!(s.kept(), kept, "the entry stays as it is");
    again("resuming the earlier commitment", 1);                   // it waits: nothing goes out
    // the first one comes into a block after the look: the chain has it, and says so
    { let mut w = s.w.lock().unwrap(); w.waiting.clear(); w.later = vec![tx.clone()]; w.then = Some(("/tip", 2, |w| { let l = std::mem::take(&mut w.later); w.mine(l); })); }
    again("the chain has it", 2);
    { let mut w = s.w.lock().unwrap(); assert!(w.waiting.is_empty()); for _ in 0..3 { w.mine(vec![]); } }
    let o = s.run(&["name-register", "alice", "--finish"]);
    assert!(o.ok && o.all.contains("step 2/2"), "{}", o.all);
    let mut w = s.w.lock().unwrap();
    w.next_block();
    assert_eq!((w.given, w.z.state().commits.len()), (3, 1));
    drop(w);
    assert!(own(&s, "alice"));
}
#[test]
fn a_renewal_that_may_wait_already_is_not_sent() {
    let s = Setup::new();
    begun(&s, true);
    { let mut w = s.w.lock().unwrap(); let t = reveal(&s.me[0], "alice", 1, 1); w.mine(vec![t]); w.crowd = 500; }
    let o = s.run(&["name-register", "alice"]);
    assert!(!o.ok && o.all.contains("not known whether a registration of alice.jj waits already") && s.w.lock().unwrap().given == 0, "{}", o.all);
    s.w.lock().unwrap().crowd = 499;
    let o = s.run(&["name-register", "alice"]);
    assert!(o.ok && o.all.contains("extended by one year"), "{}", o.all);
}
#[test]
fn a_node_that_is_behind_or_shows_a_part_of_its_queue_stops_nothing() {
    // it begins again from an empty folder
    let s = Setup::new();
    begun(&s, true);
    let rules = s.w.lock().unwrap().rules.clone();
    let old = { let mut w = s.w.lock().unwrap(); let old = std::mem::replace(&mut w.z, Chain::new_(Config::from_rules(&rules, 1))); for _ in 0..4 { w.mine(vec![]); } old };
    let is = |s: &Setup, why: &str, says: &str| {
        let l = s.list();
        assert_eq!((l["alice"]["state"].as_str(), l["alice"]["why"].as_str(), l["alice"]["height"].as_i64()), (Some("unknown"), Some(why), None));
        assert!(s.run(&["names-unfinished"]).all.contains(says));
    };
    is(&s, "behind", "not known: this node is at block 4, behind block 8 of this purchase. Look again later, or with another node");
    let o = s.run(&["name-register", "alice"]);
    assert!(!o.ok && o.all.contains("No new deposit was locked"), "{}", o.all);
    let o = s.run(&["name-register", "alice", "--new-deposit"]);
    assert!(!o.ok && o.all.contains("node rejected the commitment: insufficient balance (2,00 JJ deposit"), "the account has nothing there yet: {}", o.all);
    is(&s, "behind", "not known");
    s.w.lock().unwrap().z = old;
    let o = s.run(&["name-register", "alice", "--finish"]);
    assert!(o.ok && o.all.contains("step 2/2"), "{}", o.all);

    // the commitment waits behind 500 others: the same one is offered again, and the chain says that it is there
    let s = Setup::new();
    let tx = begun(&s, false);
    s.w.lock().unwrap().crowd = 500;
    is(&s, "queue", "not known: more transactions wait than this node shows");
    let o = s.run(&["name-register", "alice"]);
    assert!(!o.ok && o.all.contains("the chain has it") && o.all.contains("ERROR: the commitment is neither pending nor in a recent block") && o.all.contains("(the commitment is kept in ") && o.all.contains("; run name-register alice --account 0 --keystore "), "{}", o.all);
    { let mut w = s.w.lock().unwrap(); assert_eq!((w.given, &w.waiting), (1, &vec![tx])); w.crowd = 0; w.mines = true; }
    let o = s.run(&["name-register", "alice"]);
    assert!(o.ok && o.all.contains("step 2/2"), "{}", o.all);
}
#[test]
fn what_is_too_old_and_what_only_looks_so() {
    // sent and nowhere: up to the last block in which the chain would still have it, and one block later
    let s = Setup::new();
    begun(&s, false);
    { let mut w = s.w.lock().unwrap(); w.waiting.clear(); while w.height() < 8 + OLDEST { w.mine(vec![]); } }
    assert_eq!(s.list()["alice"]["why"], "nowhere");
    s.w.lock().unwrap().mine(vec![]);
    assert_eq!(s.list()["alice"]["why"], "old");
    let o = s.run(&["name-register", "alice", "--finish"]);
    assert!(!o.ok && o.all.contains("the chain has no commitment for alice.jj that can be finished now; if an older block had it, its deposit of 2,00 JJ is burned. No new deposit was locked. A new purchase: name-register alice --account 0 --keystore") && s.w.lock().unwrap().waiting.is_empty(), "{}", o.all);
    assert!(s.run(&["names-unfinished"]).all.contains("If an older block had it, its deposit is burned. Buying the name again costs a new deposit"));

    // in a block that is too far back: where the node does not have that block the chain itself is asked, and no deposit is locked without a yes.
    // An entry of an earlier version has no height, and it is the same
    for (made, crowd) in [(true, 0), (true, 500), (false, 0), (false, 500)] {
        let s = Setup::new();
        begun(&s, true);
        if !made { let mut e = s.kept()[format!("{}|alice", s.me[0].address)].clone(); for k in ["yapildi", "blok", "ag"] { e.as_object_mut().unwrap().remove(k); } s.keep(&[(&s.me[0], "alice", e)]); }
        { let mut w = s.w.lock().unwrap(); while w.height() < 9 + OLDEST + 9 { w.mine(vec![]); } w.crowd = crowd; }
        assert_eq!((s.list()["alice"]["state"].as_str(), s.list()["alice"]["height"].as_i64()), (Some("burned"), Some(9)));
        { let mut w = s.w.lock().unwrap(); w.oldest = w.height() - 3; }
        assert_eq!(s.list()["alice"]["why"], "blocks");
        assert!(s.run(&["names-unfinished"]).all.contains("it may be too old. This asks the chain itself, and locks no deposit: name-register alice"));
        let before = s.w.lock().unwrap().balance(&s.me[0]);
        for finish in [true, false] {
            let o = s.run(&["name-register", "alice", "--finish"][..if finish { 3 } else { 2 }]);
            assert!(!o.ok && o.all.contains("the chain has no commitment for alice.jj that can be finished now") && o.all.contains("No new deposit was locked"), "{}", o.all);
        }
        let w = s.w.lock().unwrap();
        assert_eq!((w.waiting.len(), w.z.state().commits.len(), w.balance(&s.me[0])), (0, 0, before));
    }

    // a node whose rules are not true: the chain is asked before anything is paid, and has it. Also if the second step was sent before
    for sent in [false, true] {
        let s = Setup::new();
        begun(&s, true);
        if sent { s.note("gonderildi", json!(11)); }
        s.w.lock().unwrap().rules["params"][0]["values"]["nameCommitMaxAge"] = json!(1);
        assert_eq!(s.list()["alice"]["state"], if sent { "past" } else { "unknown" });
        let o = s.run(&["name-register", "alice"]);
        assert!(o.ok && o.all.contains("step 2/2"), "{}", o.all);
        let mut w = s.w.lock().unwrap();
        w.next_block();
        assert_eq!((w.given, w.z.state().commits.len()), (1, 1));
        drop(w);
        assert!(own(&s, "alice"));
    }

    // its time has just ended: the next block has no use for it, and the chain still holds it
    let s = Setup::new();
    begun(&s, true);
    { let mut w = s.w.lock().unwrap(); while w.height() < 9 + OLDEST { w.mine(vec![]); } }
    let o = s.run(&["name-register", "alice", "--new-deposit"]);
    assert!(!o.ok && o.all.contains("its time has just ended. No new deposit was locked. Try again after the next blocks: name-register alice") && s.w.lock().unwrap().waiting.is_empty(), "{}", o.all);
    s.w.lock().unwrap().mine(vec![]);
    s.w.lock().unwrap().mines = true;
    let o = s.run(&["name-register", "alice", "--new-deposit"]);
    assert!(o.ok && o.all.contains("step 2/2"), "{}", o.all);
}
/// One amount or height that the program could write and not read again would lock every salt out
#[test]
fn nothing_is_written_that_cannot_be_read_again() {
    let s = Setup::new();
    begun(&s, true);
    let kept = s.kept();
    let o = s.run(&["name-register", "bobby", "--deposit", "200000000"]);
    assert!(!o.ok && o.all.contains("is more than an amount on this chain can be. Nothing was sent") && s.kept() == kept && s.w.lock().unwrap().given == 0, "{}", o.all);
    // a node that states heights below zero
    s.w.lock().unwrap().then = Some(("/seq/", 1, |w| w.below = true));
    let p = s.start(&["name-register", "bobby"]);
    let o = s.end(p);
    assert!(!o.ok && !o.all.contains("asked again"), "a wrong answer is no silence: {}", o.all);
    s.w.lock().unwrap().below = false;
    s.w.lock().unwrap().waiting.clear();
    assert_eq!(s.list()["alice"]["state"], "ready");
    let o = s.run(&["name-register", "alice", "--finish"]);
    assert!(o.ok && o.all.contains("step 2/2"), "{}", o.all);
}
/// What one node said is not kept as the truth: a mark in the file hides nothing
#[test]
fn a_purchase_that_the_file_calls_finished_is_looked_at_all_the_same() {
    let s = Setup::new();
    begun(&s, true);
    s.note("bitti", json!(11)); s.note("ret", json!(8)); s.note("gonderildi", json!(11));
    assert_eq!(s.list()["alice"]["state"], "ready");
    let o = s.run(&["name-register", "alice", "--finish"]);
    assert!(o.ok && o.all.contains("step 2/2"), "{}", o.all);
    // its block is some blocks deep on one branch, and on the one that counts it is in none
    let begin = |s: &Setup| { let mut w = s.w.lock().unwrap(); let z = Chain::new_(Config::from_rules(&w.rules, 1)); std::mem::replace(&mut w.z, z) };
    let s = Setup::new();
    let tx = begun(&s, true);
    { let mut w = s.w.lock().unwrap(); let t = reveal(&s.me[0], "alice", 1, 1); w.mine(vec![t]); for _ in 0..6 { w.mine(vec![]); } }
    assert!(s.list().is_empty());
    let o = s.run(&["name-register", "alice"]);
    assert!(o.ok && o.all.contains("extended"), "{}", o.all);
    begin(&s);
    s.w.lock().unwrap().waiting.clear();
    s.fund(&s.me[0], 8);
    { let mut w = s.w.lock().unwrap(); w.mine(vec![tx]); for _ in 0..3 { w.mine(vec![]); } }
    assert_eq!(s.list()["alice"]["state"], "ready");
    let o = s.run(&["name-register", "alice"]);
    assert!(o.ok && o.all.contains("resuming") && s.kept().as_object().unwrap().len() == 1, "{}", o.all);
}
#[test]
fn a_second_step_that_was_sent_does_not_begin_a_second_purchase() {
    let s = Setup::new();
    let tx = begun(&s, false);
    s.w.lock().unwrap().waiting.clear();
    s.note("gonderildi", json!(9));
    s.w.lock().unwrap().mine(vec![]);
    assert_eq!(s.list()["alice"]["why"], "nowhere");
    let p = s.start(&["name-register", "alice"]);
    s.stop_waiting(p);
    let w = s.w.lock().unwrap();
    assert_eq!((w.waiting.len(), &w.waiting[0]["ozet"]), (1, &tx["ozet"]));
    drop(w);
    assert_eq!(s.kept().as_object().unwrap().len(), 1);
}
#[test]
fn a_node_that_cannot_be_reached_at_the_moment_of_sending() {
    let s = Setup::new();
    s.fund(&s.me[0], 8);
    let key = format!("{}|alice", s.me[0].address);
    s.w.lock().unwrap().then = Some(("/seq/", 1, |w| w.shut = true));
    let o = s.run(&["name-register", "alice"]);
    assert!(!o.ok && o.all.contains("cannot reach node") && !o.all.contains("NOT KNOWN"), "{}", o.all);
    assert!(s.kept()[&key]["ayrilmadi"].is_i64() && s.kept()[&key].get("ret").is_none() && s.kept()[&key]["tuz"].is_string());
    s.open();
    // long afterwards, and also where the node lacks the blocks: no deposit can be locked, so the salt is not shown and nobody is asked
    { let mut w = s.w.lock().unwrap(); while w.height() < 3 * OLDEST { w.mine(vec![]); } w.oldest = w.height(); }
    assert_eq!(s.list()["alice"]["state"], "unsent");
    assert!(s.run(&["names-unfinished"]).all.contains("the commitment never left this computer, so no deposit is locked. Buy it with: name-register alice"));
    let o = s.run(&["name-register", "alice", "--finish"]);
    assert!(!o.ok && o.all.contains("never left this computer") && !o.all.contains("a node said") && s.w.lock().unwrap().given == 0, "{}", o.all);
    // not sent once more: the mark stays
    s.w.lock().unwrap().then = Some(("/seq/", 1, |w| w.shut = true));
    assert!(!s.run(&["name-register", "alice"]).ok);
    s.open();
    assert!(s.kept()[&key]["ayrilmadi"].is_i64());
    let p = s.start(&["name-register", "alice"]);
    let o = s.stop_waiting(p);
    assert!(o.all.contains("step 1/2: commitment for alice.jj sent") && !o.all.contains("asking the chain"), "{}", o.all);
    assert!(s.kept()[&key].get("ayrilmadi").is_none() && s.kept()[&key]["yapildi"].as_i64() == Some(s.w.lock().unwrap().height()), "its age counts from now");
    { let mut w = s.w.lock().unwrap(); w.next_block(); for _ in 0..3 { w.mine(vec![]); } w.then = Some(("/seq/", 1, |w| w.shut = true)); }
    // the one run that waits as long as the program does
    let o = s.end_within(s.start(&["name-register", "alice", "--finish"]), 180);
    assert!(!o.ok && o.all.contains("cannot reach node") && o.all.contains("(the commitment is kept in "), "{}", o.all);
    assert!(o.all.contains("the node does not answer; it is asked again for 30 seconds"), "{}", o.all);
    assert!(s.kept()[&key].get("gonderildi").is_none(), "it never left");
    s.open();
    // silent for some seconds only: the same run goes on
    s.w.lock().unwrap().then = Some(("/seq/", 1, |w| w.shut = true));
    let mut p = s.start(&["name-register", "alice", "--finish"]);
    let _open = s.hears(&mut p, "the node does not answer");
    s.open();
    // the chain does not move: it takes the whole time that a node gets which was away
    let o = s.end_within(p, 180);
    assert!(o.ok && o.all.contains("step 2/2") && s.kept()[&key]["gonderildi"].is_i64() && s.w.lock().unwrap().waiting.len() == 1, "{}", o.all);
}
/// A node that starts anew has lost its queue, and gets it back from the others after a while
#[test]
fn a_node_that_starts_anew_between_the_two_steps() {
    let s = Setup::new();
    let tx = begun(&s, false);
    let p = s.start(&["name-register", "alice"]);
    s.until("it waits", || s.w.lock().unwrap().rounds > 0);
    let from = { let mut w = s.w.lock().unwrap(); w.waiting.clear(); w.mute = Some(("/", 2, "opening")); w.rounds };
    s.until("it looks on", || s.w.lock().unwrap().rounds >= from + 4);
    { let mut w = s.w.lock().unwrap(); w.mine(vec![tx]); for _ in 0..3 { w.mine(vec![]); } w.mines = true; }
    let o = s.end(p);
    assert!(o.ok && o.all.contains("the node is opening; it is asked again for 5 minutes") && o.all.contains("step 2/2"), "{}", o.all);
}
/// While the node says nothing somebody else gets the name. The second step brings the deposit back; that the name is ours is not said
#[test]
fn a_name_that_somebody_got_while_the_node_said_nothing() {
    let b = account_from_seed([2; 32]);
    // --finish asks for the name before the password, after it, with the look, and before the second step; after the look it asks twice for the height, and a block that came earlier would be seen
    let gone: fn(&mut World) = |w| { let l = std::mem::take(&mut w.later); w.mine(l); };
    for (what, then) in [
        ("before the second step", (|w| { let l = std::mem::take(&mut w.later); w.mine(l); w.mute = Some(("/name/", 2, "silent")); }) as fn(&mut World)),
        ("before the second step, opening", |w| { let l = std::mem::take(&mut w.later); w.mine(l); w.mute = Some(("/", 2, "opening")); }),
        ("the look only", |w| { let l = std::mem::take(&mut w.later); w.mine(l); w.mute = Some(("/blocks/", 1, "silent")); }),
        ("with the second step", |w| w.then = Some(("/name/", 1, |w| { let l = std::mem::take(&mut w.later); w.mine(l); w.mines = true; w.mute = Some(("/seq/", 1, "silent")); }))),
        // the node is back with the chain of before, and has the block of the other one only a while later
        ("with the second step, seen late", |w| w.then = Some(("/name/", 1, |w| { w.mute = Some(("/seq/", 1, "busy")); w.then = Some(("/tip", 3, |w| { let l = std::mem::take(&mut w.later); w.mine(l); })); }))),
        ("before the second step, silent with it", |w| { let l = std::mem::take(&mut w.later); w.mine(l); w.mute = Some(("/seq/", 1, "silent")); }),
        ("the look, and all after it", |w| { let l = std::mem::take(&mut w.later); w.mine(l); w.then = Some(("/pending", 1, |w| w.mute = Some(("/", 3, "silent")))); }),
        ("no look", |w| { let l = std::mem::take(&mut w.later); w.mine(l); w.mute = Some(("/blocks/", 99, "wrong")); }),
        ("and does not say it before", |w| { let l = std::mem::take(&mut w.later); w.mine(l); w.mute = Some(("/name/", 1, "wrong")); }),
        ("and does not say it at all", |w| { let l = std::mem::take(&mut w.later); w.mine(l); w.mute = Some(("/name/", 9, "wrong")); }),
    ] {
        let s = Setup::new();
        s.fund(&b, 3);
        begun(&s, true);
        { let mut w = s.w.lock().unwrap(); w.mine(vec![commit(&b, "alice", 20, 0)]); for _ in 0..3 { w.mine(vec![]); } w.later = vec![reveal(&b, "alice", 20, 1)]; w.then = Some(("/name/", 3, |w| w.then = w.next.take().map(|f| ("/tip", 2, f)))); w.next = Some(then); }
        let before = s.w.lock().unwrap().balance(&s.me[0]);
        let o = s.run(&["name-register", "alice", "--finish"]);
        assert!(!o.ok && !o.all.contains("step 2/2"), "{what}: {}", o.all);
        // once the second step waits in the queue, the look says that and not what becomes of the deposit
        let said = if what.ends_with("at all") { "is sent, and it is not known who has the name now" } else if what.starts_with("before") || what.starts_with("the look") { "alice.jj was registered first by" } else { "ERROR: alice.jj belongs to" };
        assert!(o.all.contains(said), "{what}: {}", o.all);
        if what.starts_with("the look,") { assert!(o.all.contains("asked again"), "{what}: {}", o.all); }
        let mut w = s.w.lock().unwrap();
        assert!(w.later.is_empty() && w.given == 1, "{what}: one second step");
        w.next_block();
        assert_eq!(w.balance(&s.me[0]), before + 2 * UNIT, "{what}: the deposit is back");
        if !what.ends_with("at all") { continue; }
        // the command that the run named says it, also when the second step is some blocks deep
        w.mute = None;
        drop(w);
        let owner = jj_core::services::write_address(&b.address).unwrap();
        for says in ["alice.jj  (account 0)  commitment in block ", "the second step is done, and the name belongs to "] {
            let o = s.run(&["names-unfinished"]);
            assert!(o.ok && o.all.contains(says) && o.all.contains(&format!("and the name belongs to {}", &owner[..10])), "{}", o.all);
            assert_eq!(s.list().contains_key("alice"), says.starts_with("alice"));
            let mut w = s.w.lock().unwrap();
            for _ in 0..6 { w.mine(vec![]); }
        }
    }
    // a wrong answer to the second step ends the run at once, and nothing is sent
    let s = Setup::new();
    begun(&s, true);
    s.w.lock().unwrap().mute = Some(("/seq/", 1, "wrong"));
    let o = s.run(&["name-register", "alice", "--finish"]);
    assert!(!o.ok && o.all.contains("ERROR: cannot reach node") && o.all.contains("(the commitment is kept in ") && !o.all.contains("asked again") && s.w.lock().unwrap().given == 0, "{}", o.all);
    // silent for good when it is asked for the owner, before the second step and after it: two runs that wait as long as the program does
    std::thread::scope(|t| for sent in [false, true] { t.spawn(move || {
        let s = Setup::new();
        begun(&s, true);
        let mute: fn(&mut World) = |w| w.mute = Some(("/", 9999, "silent"));
        { let mut w = s.w.lock().unwrap();
            // as above: after the look, before the owner is asked for
            if sent { w.then = Some(("/tx", 1, mute)); } else { w.then = Some(("/name/", 3, |w| w.then = w.next.take().map(|f| ("/tip", 2, f)))); w.next = Some(|w| w.mute = Some(("/name/", 9999, "silent"))); } }
        if sent { s.w.lock().unwrap().mute = Some(("/seq/", 1, "silent")); }
        let o = s.end_within(s.start(&["name-register", "alice", "--finish"]), 180);
        assert!(!o.ok && !o.all.contains("step 2/2") && s.w.lock().unwrap().given == usize::from(sent), "{}", o.all);
        assert!(if sent { o.all.contains("is sent, and it is not known who has the name now") } else { o.all.contains("ERROR: cannot reach node") && o.all.contains("(the commitment is kept in ") }, "{}", o.all);
    }); });
    // the same without a word of the node in between
    let s = Setup::new();
    s.fund(&b, 3);
    begun(&s, true);
    { let mut w = s.w.lock().unwrap(); w.mine(vec![commit(&b, "alice", 20, 0)]); for _ in 0..3 { w.mine(vec![]); } w.later = vec![reveal(&b, "alice", 20, 1)]; w.then = Some(("/name/", 3, |w| w.then = w.next.take().map(|f| ("/tip", 2, f)))); w.next = Some(gone); }
    let o = s.run(&["name-register", "alice", "--finish"]);
    assert!(!o.ok && o.all.contains("alice.jj was registered first by") && !o.all.contains("asked again"), "{}", o.all);
}
/// It had not left, then it was handed over and the answer was lost: from then on it may be on the chain
#[test]
fn what_never_left_and_then_perhaps_did_is_asked_about() {
    let s = Setup::new();
    s.fund(&s.me[0], 8);
    let key = format!("{}|alice", s.me[0].address);
    s.w.lock().unwrap().then = Some(("/seq/", 1, |w| w.shut = true));
    assert!(!s.run(&["name-register", "alice"]).ok && s.kept()[&key]["ayrilmadi"].is_i64());
    s.open();
    s.w.lock().unwrap().odd = "silent";
    let o = s.run(&["name-register", "alice"]);
    assert!(o.all.contains("NOT KNOWN") && s.kept()[&key].get("ayrilmadi").is_none(), "{}", o.all);
    { let mut w = s.w.lock().unwrap(); w.odd = ""; w.next_block(); let h = w.height(); while w.height() < h + OLDEST + 1 { w.mine(vec![]); } }
    let o = s.run(&["name-register", "alice"]);
    assert!(!o.ok && o.all.contains("is burned") && o.all.contains("No new deposit was locked") && s.w.lock().unwrap().waiting.is_empty(), "{}", o.all);
}
/// A height that is too high by more than the time of a commitment. The look does not get down to its block any more
#[test]
fn a_height_far_too_high_does_not_stay() {
    let high = 9 + 2 * OLDEST + 2;          // two below it the look ends just above block 9
    let stops = |s: &Setup| { let o = s.run(&["name-register", "alice"]); assert!(!o.ok && o.all.contains("No new deposit was locked") && s.w.lock().unwrap().waiting.is_empty(), "{}", o.all); };
    // below that height the node only seems to be behind, and the chain is asked
    let s = Setup::new();
    begun(&s, true);
    s.note("yapildi", json!(high));
    { let mut w = s.w.lock().unwrap(); while w.height() < high - 2 { w.mine(vec![]); } }
    assert_eq!(s.list()["alice"]["why"], "behind");
    stops(&s);
    let o = s.run(&["name-register", "alice", "--finish"]);
    assert!(!o.ok && o.all.contains("behind block") && o.all.contains("Try again later, or with another node") && !o.all.contains("A new purchase"), "{}", o.all);
    // a run that saw it in its block, while it waited for that or at its first look, has put the height right
    for waits in [true, false] {
        let s = Setup::new();
        let tx = begun(&s, false);
        s.note("yapildi", json!(high));
        let height = || s.kept()[format!("{}|alice", s.me[0].address)]["yapildi"].as_i64();
        let mut p = if waits { let p = s.start(&["name-register", "alice"]); s.until("it waits", || s.w.lock().unwrap().rounds >= 2); Some(p) } else { None };
        { let mut w = s.w.lock().unwrap(); w.waiting.clear(); assert_eq!(w.mine(vec![tx]), 9); }
        let mut p = p.take().unwrap_or_else(|| s.start(&["name-register", "alice"]));
        s.until("the block is noted", || height() == Some(9));
        // once: not again at every look while it waits
        let written = || std::fs::metadata(s.file()).unwrap().modified().unwrap();
        let (first, from) = (written(), s.w.lock().unwrap().rounds);
        s.until("it goes on waiting", || s.w.lock().unwrap().rounds >= from + 3);
        assert_eq!(written(), first);
        p.kill();
        { let mut w = s.w.lock().unwrap(); while w.height() < high + 1 { w.mine(vec![]); } }
        stops(&s);
    }
    // it is deep enough at the first look, so nothing waits, and the second step is refused
    let s = Setup::new();
    begun(&s, true);
    s.note("yapildi", json!(high));
    s.w.lock().unwrap().odd = "queue-full";
    assert!(!s.run(&["name-register", "alice"]).ok);
    s.w.lock().unwrap().odd = "";
    { let mut w = s.w.lock().unwrap(); while w.height() < high + 1 { w.mine(vec![]); } }
    stops(&s);
}
/// A run that is cut off while it writes leaves the new version beside the file. The next one removes it and does not read it
#[test]
fn what_a_run_that_was_cut_off_left_is_removed_and_not_read() {
    for command in [&["names-unfinished"][..], &["name-register", "alice", "--finish"], &["name-register", "bobby", "--finish"]] {
        let s = Setup::new();
        begun(&s, true);
        let (real, left) = (std::fs::read(s.file()).unwrap(), s.dir.join("name-commits.json.new"));
        let mut other: Value = serde_json::from_slice(&real).unwrap();
        other[format!("{}|bobby", s.me[0].address)] = entry("bobby", 2, &commit(&s.me[0], "bobby", 2, 1));
        for text in [real[..real.len() / 2].to_vec(), other.to_string().into_bytes()] {
            std::fs::write(s.file(), &real).unwrap();
            std::fs::write(&left, text).unwrap();
            s.w.lock().unwrap().waiting.clear();          // a registration that waits ends the run before it opens the file
            let o = s.run(command);          // also looks through the folder for salts
            assert!(!left.exists() && s.kept().as_object().unwrap().len() == 1 && !o.all.contains("bobby.jj  (account"), "{}", o.all);
        }
    }
    // not while another run is writing it
    let s = Setup::new();
    begun(&s, true);
    let left = s.dir.join("name-commits.json.new");
    let lock = std::fs::OpenOptions::new().write(true).create(true).truncate(false).open(s.dir.join("name-commits.lock")).unwrap();
    lock.lock().unwrap();
    std::fs::write(&left, "{").unwrap();
    let p = s.start(&["names-unfinished"]);
    std::thread::sleep(Duration::from_secs(2));
    assert!(left.exists());
    drop(lock);
    assert!(s.end(p).ok && !left.exists());
}
/// The block of the first commitment is seen and too old; the same one was sent again, and waits where the node does not show it
#[test]
fn one_that_was_sent_again_may_wait_behind_a_full_queue() {
    let s = Setup::new();
    begun(&s, true);
    { let mut w = s.w.lock().unwrap(); while w.height() < 9 + OLDEST + 1 { w.mine(vec![]); } }
    s.note("yapildi", json!(9 + OLDEST));
    // one that is nowhere: the look goes on to its end and sees every block, so only the hidden part of the queue is left to ask about
    let mut l = s.kept();
    let mut e = entry("bobby", 2, &commit(&s.me[0], "bobby", 2, 1));
    (e["ag"], e["yapildi"]) = (json!(NET), json!(9 + OLDEST));
    l[format!("{}|bobby", s.me[0].address)] = e;
    std::fs::write(s.file(), l.to_string()).unwrap();
    assert_eq!(s.list()["alice"]["state"], "burned");
    s.w.lock().unwrap().crowd = 500;
    let l = s.list();
    assert_eq!((l["alice"]["state"].as_str(), l["alice"]["why"].as_str(), l["alice"]["height"].is_null()), (Some("unknown"), Some("queue"), true));
    let o = s.run(&["name-register", "alice"]);
    assert!(!o.ok && o.all.contains("No new deposit was locked") && s.w.lock().unwrap().waiting.is_empty(), "{}", o.all);
    // sent before that block: it is the one that is seen
    s.note("yapildi", json!(8));
    assert_eq!(s.list()["alice"]["state"], "burned");
}
#[test]
fn a_full_queue_does_not_hide_that_the_node_lacks_blocks() {
    let b = account_from_seed([2; 32]);
    for taken in [false, true] {
        let s = Setup::new();
        s.fund(&b, 3);
        begun(&s, true);
        { let mut w = s.w.lock().unwrap(); if taken { w.mine(vec![commit(&b, "alice", 20, 0)]); for _ in 0..2 { w.mine(vec![]); } w.mine(vec![reveal(&b, "alice", 20, 1)]); } w.crowd = 500; w.oldest = w.height(); }
        assert_eq!(s.list()["alice"]["why"], "blocks");
        let before = s.w.lock().unwrap().balance(&s.me[0]);
        let o = s.run(&["name-register", "alice", "--finish"]);
        assert!(o.ok != taken && o.all.contains(if taken { "the second step of your purchase of alice.jj is sent" } else { "step 2/2" }), "{}", o.all);
        s.w.lock().unwrap().next_block();
        assert!(if taken { s.w.lock().unwrap().balance(&s.me[0]) == before + 2 * UNIT } else { own(&s, "alice") });
    }
}
#[test]
fn a_node_that_is_behind_does_not_make_a_purchase_older() {
    let s = Setup::new();
    let tx = begun(&s, true);
    let made = s.kept()[format!("{}|alice", s.me[0].address)]["yapildi"].clone();
    let old = { let mut w = s.w.lock().unwrap(); let z = Chain::new_(Config::from_rules(&w.rules, 1)); std::mem::replace(&mut w.z, z) };
    s.fund(&s.me[0], 4);
    let o = s.run(&["name-register", "alice"]);
    assert!(!o.ok && o.all.contains("No new deposit was locked") && s.w.lock().unwrap().waiting.is_empty(), "{}", o.all);
    let p = s.start(&["name-register", "alice", "--new-deposit"]);
    let o = s.stop_waiting(p);
    assert!(o.all.contains("the same one is sent again") && s.w.lock().unwrap().waiting[0]["ozet"] == tx["ozet"], "{}", o.all);
    assert_eq!(s.kept()[format!("{}|alice", s.me[0].address)]["yapildi"], made);
    { let mut w = s.w.lock().unwrap(); w.z = old; w.waiting.clear(); while w.height() < 9 + OLDEST - 1 { w.mine(vec![]); } w.oldest = w.height() - 1; }
    let o = s.run(&["name-register", "alice", "--finish"]);
    assert!(o.ok && o.all.contains("step 2/2"), "{}", o.all);
}
#[test]
fn a_height_that_cannot_be_and_blocks_that_are_enough() {
    // a node once stated a height far above the chain: the age is not known then, and nothing new is paid without a yes
    let s = Setup::new();
    begun(&s, true);
    s.note("yapildi", json!(1_000_000));
    { let mut w = s.w.lock().unwrap(); while w.height() < 9 + OLDEST + 2 { w.mine(vec![]); } }
    assert_eq!(s.list()["alice"]["state"], "burned");
    let o = s.run(&["name-register", "alice"]);
    assert!(!o.ok && o.all.contains("To lock a new one and buy the name: ") && s.w.lock().unwrap().waiting.is_empty(), "{}", o.all);

    // a height a little too high, as from a node on another branch or one that lies: the look itself sees the block, and it is too old
    let s = Setup::new();
    begun(&s, true);
    s.note("yapildi", json!(9 + OLDEST - 2));
    { let mut w = s.w.lock().unwrap(); while w.height() < 9 + OLDEST + 1 { w.mine(vec![]); } }
    let gone = |says: &str| { let o = s.run(&["name-register", "alice"]); assert!(!o.ok && o.all.contains(says) && o.all.contains("No new deposit was locked") && s.w.lock().unwrap().waiting.is_empty(), "{}", o.all); };
    assert_eq!((s.list()["alice"]["state"].as_str(), s.list()["alice"]["height"].as_i64()), (Some("burned"), Some(9)));
    gone("the deposit of 2,00 JJ of the earlier purchase of alice.jj is burned: its commitment in block 9 is too old");
    // where the node lacks that block, or only the ones before those that count, the height is no proof that there was none
    for (oldest, why) in [(9 + OLDEST - 6, "blocks"), (10, "old")] {
        s.w.lock().unwrap().oldest = oldest;
        assert_eq!(s.list()["alice"]["why"], why);
        gone("the chain has no commitment for alice.jj that can be finished now");
    }

    // and in its time it is finished on such a node
    let s = Setup::new();
    begun(&s, true);
    s.note("yapildi", json!(9 + 9));
    { let mut w = s.w.lock().unwrap(); while w.height() < 9 + OLDEST - 1 { w.mine(vec![]); } w.oldest = 11; }
    assert_eq!(s.list()["alice"]["why"], "blocks");
    let o = s.run(&["name-register", "alice", "--finish"]);
    assert!(o.ok && o.all.contains("step 2/2"), "{}", o.all);
}
/// A node can say no and pass the commitment on all the same: what it said chooses the words, and nothing is decided by it
#[test]
fn a_no_of_a_node_is_no_proof() {
    let s = Setup::new();
    begun(&s, true);
    s.note("ret", json!(8));
    s.w.lock().unwrap().oldest = 10;
    assert_eq!(s.list()["alice"]["why"], "blocks");
    assert!(s.run(&["names-unfinished"]).all.contains("This asks the chain itself"));
    let o = s.run(&["name-register", "alice", "--finish"]);
    assert!(o.ok && o.all.contains("step 2/2"), "{}", o.all);
    // nobody came back in time, and the block is too far back for every look
    let s = Setup::new();
    begun(&s, true);
    s.note("ret", json!(8));
    { let mut w = s.w.lock().unwrap(); while w.height() < 9 + 2 * OLDEST + 1 { w.mine(vec![]); } }
    assert_eq!(s.list()["alice"]["why"], "old");
    let o = s.run(&["name-register", "alice"]);
    assert!(!o.ok && o.all.contains("No new deposit was locked. To lock a new one and buy the name: ") && s.w.lock().unwrap().waiting.is_empty(), "{}", o.all);
    // in no block and not waiting, and every block was looked through: only then it is said, and as the word of a node
    let s = Setup::new();
    begun(&s, false);
    s.note("ret", json!(8));
    s.w.lock().unwrap().waiting.clear();
    assert_eq!(s.list()["alice"]["state"], "refused");
    assert!(s.run(&["names-unfinished"]).all.contains("a node said that it did not take the commitment, and this one has it neither waiting nor in a block. Buy it with: name-register alice"));
    let o = s.run(&["name-register", "alice", "--finish"]);
    assert!(!o.ok && o.all.contains("a node said that it did not take the commitment of the earlier purchase of alice.jj") && !o.all.contains("no deposit is locked") && s.w.lock().unwrap().given == 0, "{}", o.all);
}
/// Two entries of one name. The first can still be finished, whatever the second one is
#[test]
fn an_older_purchase_of_the_same_name_is_not_forgotten() {
    let add = |s: &Setup, tx: &Value, n: u8, more: Value| {
        let mut l = s.kept();
        let mut e = entry("alice", n, tx);
        e["ag"] = json!(NET);
        for (k, v) in more.as_object().unwrap() { e[k] = v.clone(); }
        l[format!("{}|alice|{NET}", s.me[0].address)] = e;
        std::fs::write(s.file(), l.to_string()).unwrap();
    };
    // both live: the older one ends first
    let s = Setup::new();
    begun(&s, true);
    let second = commit(&s.me[0], "alice", 2, 1);
    { let mut w = s.w.lock().unwrap(); w.mine(vec![second.clone()]); for _ in 0..3 { w.mine(vec![]); } }
    add(&s, &second, 2, json!({ "yapildi": 12 }));
    let o = s.run(&["name-register", "alice", "--finish"]);
    assert!(o.ok && s.w.lock().unwrap().waiting[0]["tuz"] == salt(1), "{}", o.all);
    // the second one was refused, or is known to be nowhere; the node lacks the block of the first one
    for more in [json!({ "yapildi": 12, "ret": 12 }), json!({ "yapildi": 12 })] {
        let s = Setup::new();
        begun(&s, true);
        add(&s, &second, 2, more);
        s.w.lock().unwrap().oldest = 10;
        let o = s.run(&["name-register", "alice", "--finish"]);
        assert!(o.ok && s.w.lock().unwrap().waiting[0]["tuz"] == salt(1), "{}", o.all);
    }
    // the first one is burned and the second one, sent just now, is nowhere: what is lost is said first, and nothing is sent without a yes
    for more in [json!({}), json!({ "ret": 1 })] {
        let s = Setup::new();
        begun(&s, true);
        let tip = { let mut w = s.w.lock().unwrap(); while w.height() < 9 + OLDEST + 1 { w.mine(vec![]); } w.height() };
        add(&s, &second, 2, more);
        let mut l = s.kept();
        l[format!("{}|alice|{NET}", s.me[0].address)]["yapildi"] = json!(tip - 1);
        std::fs::write(s.file(), l.to_string()).unwrap();
        for options in [&["name-register", "alice", "--finish"][..], &["name-register", "alice"]] {
            let o = s.run(options);
            assert!(!o.ok && o.all.contains("is burned") && o.all.contains("No new deposit was locked") && s.w.lock().unwrap().waiting.is_empty(), "{}", o.all);
        }
    }
}
/// The released version could leave an amount in the file that no chain takes
#[test]
fn an_amount_of_the_released_version_locks_nobody_out() {
    let s = Setup::new();
    begun(&s, true);
    let mut l = s.kept();
    let mut e = entry("bobby", 2, &commit(&s.me[0], "bobby", 2, 1));
    e["depozito"] = json!(200_000_000 * UNIT);
    l[format!("{}|bobby", s.me[0].address)] = e;
    std::fs::write(s.file(), l.to_string()).unwrap();
    let l = s.list();
    assert!(l["alice"]["state"] == "ready" && l["bobby"]["deposit"].is_null(), "{l:?}");
    let o = s.run(&["name-register", "bobby", "--new-deposit"]);
    assert!(!o.ok && o.all.contains("is more than an amount on this chain can be. Nothing was sent") && s.w.lock().unwrap().waiting.is_empty(), "{}", o.all);
    let o = s.run(&["name-register", "alice", "--finish"]);
    assert!(o.ok && o.all.contains("step 2/2"), "{}", o.all);
    assert_eq!(s.kept()[format!("{}|bobby", s.me[0].address)]["depozito"], json!(200_000_000 * UNIT), "it stays as it is");
    // with another amount it can be bought
    { let mut w = s.w.lock().unwrap(); w.next_block(); w.mines = true; }
    let o = s.run(&["name-register", "bobby", "--new-deposit", "--deposit", "2"]);
    assert!(o.ok && o.all.contains("step 2/2") && s.kept()[format!("{}|bobby", s.me[0].address)]["depozito"] == json!(2 * UNIT), "{}", o.all);
}
/// Through the pipe, as the picture does it: only a true value is a yes
#[test]
fn a_record_with_a_yes_that_is_none() {
    let s = Setup::new();
    begun(&s, true);
    { let mut w = s.w.lock().unwrap(); while w.height() < 9 + OLDEST + 1 { w.mine(vec![]); } }
    for more in [json!({}), json!({ "new-deposit": false }), json!({ "new-deposit": "0" }), json!({ "new-deposit": "false" })] {
        let o = s.record(&["name-register", "alice"], more);
        assert!(!o.ok && o.all.contains("is burned") && o.all.contains("No new deposit was locked") && s.w.lock().unwrap().waiting.is_empty(), "{}", o.all);
    }
    for more in [json!({ "new-deposit": null }), json!({ "new-deposit": "" }), json!({ "new-deposit": "no" }), json!({ "finish": 5 })] {
        let o = s.record(&["name-register", "alice"], more);
        assert!(!o.ok && o.all.contains("is said or not said, and has no other value. Nothing was sent") && s.w.lock().unwrap().waiting.is_empty(), "{}", o.all);
    }
    s.w.lock().unwrap().mines = true;
    for (yes, name) in [(json!(true), "alice"), (json!("1"), "bobby")] {
        let o = s.record(&["name-register", name], json!({ "new-deposit": yes }));
        assert!(o.ok && o.all.contains("step 2/2"), "{}", o.all);
    }
}
#[test]
fn a_second_step_of_an_earlier_time_does_not_end_the_present_one() {
    let (s, b) = (Setup::new(), account_from_seed([2; 32]));
    let a = &s.me[0];
    s.fund(&b, 3);
    begun(&s, true);
    let began = s.kept()[format!("{}|alice", a.address)]["blok"].as_i64().unwrap();
    let mut w = s.w.lock().unwrap();
    w.mine(vec![commit(&b, "alice", 20, 0)]);
    for _ in 0..2 { w.mine(vec![]); }
    w.mine(vec![reveal(&b, "alice", 20, 1)]);
    let first = w.mine(vec![reveal(a, "alice", 1, 1)]);
    while w.height() < began + OLDEST + 1 { w.mine(vec![]); }
    let second = w.mine(vec![commit(a, "alice", 1, 2)]);
    drop(w);
    s.note("yapildi", json!(second - 1));
    // one that is found nowhere makes the look go back as far as the first time
    let (lost, mut l) = (commit(a, "bobby", 2, 9), s.kept());
    l[format!("{}|bobby", a.address)] = entry("bobby", 2, &lost);
    std::fs::write(s.file(), l.to_string()).unwrap();
    s.w.lock().unwrap().asks.clear();
    let l = s.list();
    assert!(second - first < OLDEST && l["bobby"]["state"] == "unknown", "{l:?}");
    assert_eq!((l["alice"]["state"].as_str(), l["alice"]["height"].as_i64()), (Some("taken"), Some(second)));
}
#[test]
fn only_a_reason_of_the_chain_is_a_refusal() {
    for odd in ["queue-full", "word", "504", "silent"] {
        let s = Setup::new();
        let a = &s.me[0];
        s.fund(a, 8);
        let (refused, taken) = (odd == "queue-full", odd == "504" || odd == "silent");
        let key = format!("{}|alice", a.address);
        let run = |command: &[&str], odd: &'static str| { s.w.lock().unwrap().odd = odd; let o = s.run(command); s.w.lock().unwrap().odd = ""; o };
        let says = |o: &Out, step: &str| assert!(!o.ok && o.all.contains(if refused { step } else { "ERROR: NOT KNOWN: " }), "{odd}: {}", o.all);
        // the first commitment
        let o = run(&["name-register", "alice"], odd);
        says(&o, "node rejected the commitment: \"queue-full\"");
        let first = s.kept()[&key].clone();
        assert!(first["ret"].is_i64() == refused && first["tuz"].is_string());
        assert_eq!((s.list()["alice"]["state"].as_str(), s.w.lock().unwrap().waiting.len()), (Some(if refused { "refused" } else if taken { "waiting" } else { "unknown" }), taken as usize));
        // the same one again
        s.w.lock().unwrap().waiting.clear();
        let o = run(&["name-register", "alice"], odd);
        says(&o, "node rejected the commitment: \"queue-full\"");
        s.w.lock().unwrap().waiting.clear();
        let p = s.start(&["name-register", "alice"]);
        s.stop_waiting(p);
        { let mut w = s.w.lock().unwrap(); assert_eq!(w.waiting.len(), 1); w.next_block(); for _ in 0..3 { w.mine(vec![]); } }
        assert!(s.kept()[&key].get("ret").is_none() && s.kept()[&key]["tuz"] == first["tuz"]);
        // the reveal: noted as sent unless the node said that it did not take it
        let o = run(&["name-register", "alice", "--finish"], odd);
        says(&o, "node rejected it: \"queue-full\" (the commitment is kept in ");
        assert_eq!((s.kept()[&key]["gonderildi"].is_i64(), s.w.lock().unwrap().waiting.len()), (!refused, taken as usize));
        s.w.lock().unwrap().waiting.clear();
        let o = s.run(&["name-register", "alice", "--finish"]);
        assert!(o.ok && o.all.contains("step 2/2"), "{odd}: {}", o.all);
        let mut w = s.w.lock().unwrap();
        w.next_block();
        assert_eq!(w.z.state().commits.len(), 1, "one commitment, whatever the node said");
        drop(w);
        assert!(own(&s, "alice"));
    }
}
#[test]
fn what_a_node_refused_and_then_perhaps_took_is_not_called_refused() {
    let s = Setup::new();
    s.fund(&s.me[0], 8);
    for (odd, state) in [("queue-full", "refused"), ("silent", "unknown")] {
        s.w.lock().unwrap().odd = odd;
        assert!(!s.run(&["name-register", "alice"]).ok);
        { let mut w = s.w.lock().unwrap(); w.odd = ""; w.waiting.clear(); for _ in 0..3 { w.mine(vec![]); } }
        assert_eq!(s.list()["alice"]["state"], state);
    }
    let l = s.kept();
    let e = &l[format!("{}|alice", s.me[0].address)];
    assert!(e.get("ret").is_none() && e["yapildi"].as_i64() == Some(s.w.lock().unwrap().height() - 3), "its age counts from the last time: {}", e["yapildi"]);
}
#[test]
fn somebody_else_is_faster() {
    let b = account_from_seed([2; 32]);
    // while ours waits: theirs comes into a block first, and then our deposit does not come back
    let s = Setup::new();
    s.fund(&b, 3);
    let tx = begun(&s, false);
    { let mut w = s.w.lock().unwrap(); w.mine(vec![commit(&b, "alice", 20, 0)]); for _ in 0..3 { w.mine(vec![]); } }
    let p = s.start(&["name-register", "alice"]);
    s.until("it waits", || s.w.lock().unwrap().rounds > 0);
    { let mut w = s.w.lock().unwrap(); w.waiting.clear(); w.mine(vec![reveal(&b, "alice", 20, 1)]); w.mine(vec![tx]); for _ in 0..3 { w.mine(vec![]); } }
    let o = s.end(p);
    assert!(!o.ok && o.all.contains("alice.jj belongs to") && ends_with_block(&o) && o.all.contains("before your commitment, so your deposit does not come back"), "{}", o.all);

    // after ours, and the node does not have the blocks that would tell: the reveal goes out, and brings the deposit back
    let s = Setup::new();
    s.fund(&b, 3);
    begun(&s, true);
    { let mut w = s.w.lock().unwrap(); w.mine(vec![commit(&b, "alice", 20, 0)]); for _ in 0..3 { w.mine(vec![]); } w.mine(vec![reveal(&b, "alice", 20, 1)]); w.oldest = w.height(); }
    let before = s.w.lock().unwrap().balance(&s.me[0]);
    assert!(s.run(&["names-unfinished"]).all.contains("This asks the chain itself, and locks no deposit: name-register alice"));
    let o = s.run(&["name-register", "alice", "--finish"]);
    assert!(!o.ok && o.all.contains("alice.jj belongs to") && ends_with_block(&o) && o.all.contains("the second step of your purchase of alice.jj is sent"), "{}", o.all);
    let mut w = s.w.lock().unwrap();
    w.next_block();
    assert_eq!((w.given, w.balance(&s.me[0])), (1, before + 2 * UNIT));
    w.mine(vec![]);
    w.oldest = w.height();
    drop(w);
    // the same again: ours is used now, and this node does not have that block. The chain says so, and who has the name is said
    let o = s.run(&["name-register", "alice"]);
    assert!(!o.ok && ends_with_block(&o) && o.all.contains("the chain has no commitment for alice.jj that can be finished now") && !o.all.contains("rejected"), "{}", o.all);

    // right after ours: the second step has to wait for its block, and does
    let s = Setup::new();
    s.fund(&b, 3);
    let tx = begun(&s, false);
    { let mut w = s.w.lock().unwrap(); w.waiting.clear(); w.mine(vec![commit(&b, "alice", 20, 0)]); w.mine(vec![]); w.mine(vec![tx]); w.mine(vec![reveal(&b, "alice", 20, 1)]); w.rules["params"][0]["values"]["nameCommitMinAge"] = json!(4); let c = Config::from_rules(&w.rules, 1); w.z.config = c; }
    assert_eq!((s.list()["alice"]["depositBack"].as_bool(), s.list()["alice"]["wait"].as_i64()), (Some(true), Some(2)));
    assert!(s.run(&["names-unfinished"]).all.contains("comes back after 2 more blocks with: name-register alice"));
    let (before, p) = (s.w.lock().unwrap().balance(&s.me[0]), s.start(&["name-register", "alice", "--finish"]));
    s.until("it waits", || s.w.lock().unwrap().rounds > 1);
    { let mut w = s.w.lock().unwrap(); assert_eq!(w.given, 0); w.mines = true; }
    let o = s.end(p);
    assert!(!o.ok && o.all.contains("your deposit is refunded in the next block"), "{}", o.all);
    let mut w = s.w.lock().unwrap();
    w.next_block();
    assert_eq!((w.given, w.balance(&s.me[0])), (1, before + 2 * UNIT));
}
/// The picture takes the last number of this sentence for the block (wallet.h, HATA_CUMLE), so nothing may stand behind it
fn ends_with_block(o: &Out) -> bool {
    o.all.lines().any(|l| l.contains(".jj belongs to ") && l.rsplit_once(" free from block ").map_or(false, |x| !x.1.trim().is_empty() && x.1.trim().bytes().all(|c| c.is_ascii_digit())))
}
#[test]
fn the_command_line() {
    let s = Setup::new();
    s.fund(&s.me[1], 5);
    let tx = commit(&s.me[1], "alice", 1, 0);
    s.keep(&[(&s.me[1], "alice", entry("alice", 1, &tx))]);
    // an option that is not known does not make a run that pays out of one that must not
    for x in [vec!["--finish=1"], vec!["--finnish", "1"], vec!["--deposits", "5"], vec!["--newdeposit", "1"]] {
        let o = s.run(&[vec!["name-register", "alice", "--account", "1"], x].concat());
        assert!(!o.ok && o.all.contains("name-register has no option --") && !o.all.contains("password") && s.w.lock().unwrap().given == 0, "{}", o.all);
    }
    // a value that was lost takes the next word with it: what must not pay would pay, and from another account
    for (x, says) in [(vec!["--account", "--finish"], "--account needs a value"), (vec!["--finish", "--account"], "--account needs a value"), (vec!["--account", "one"], "--account must be a number"), (vec!["--deposit", "--finish"], "--deposit needs a value")] {
        let o = s.run(&[vec!["name-register", "alice"], x].concat());
        assert!(!o.ok && o.all.contains(says) && s.w.lock().unwrap().given == 0 && s.kept().as_object().unwrap().len() == 1, "{}", o.all);
    }
    // an amount behind the word that says yes, and two words that do not go together
    for (x, says) in [(vec!["--new-deposit", "5"], "takes one name"), (vec!["--new-deposit", "1"], "takes one name"), (vec!["--finish", "--new-deposit"], "--finish locks no deposit"), (vec!["--finish", "--deposit", "5"], "--finish locks no deposit")] {
        let o = s.run(&[vec!["name-register", "alice", "--account", "1"], x].concat());
        assert!(!o.ok && o.all.contains(says) && s.w.lock().unwrap().given == 0, "{}", o.all);
    }
    // the command that is printed is typed as it stands: the same account, keystore, node and network, and it goes on with the same entry
    let typed = |o: &Out, after: &str| -> Vec<String> {
        let line = o.all.lines().find_map(|l| l.split_once(after)).unwrap_or_else(|| panic!("{}", o.all)).1.to_string();
        line.split('"').enumerate().flat_map(|(n, x)| if n % 2 == 1 { vec![x.to_string()] } else { x.split_whitespace().map(String::from).collect() }).collect()
    };
    let as_typed = |l: Vec<String>, more: &[&str]| s.end(s.start_as_typed(&l.iter().map(|x| x.as_str()).chain(more.iter().copied()).collect::<Vec<_>>()));
    let o = s.run(&["name-register", "alice", "--account", "1", "--finish"]);
    let line = typed(&o, "A new purchase: ");
    for x in [["--node", &s.node], ["--expect-network", NET], ["--account", "1"], ["--keystore", s.dir.join("k.json").to_str().unwrap()]] { assert!(line.windows(2).any(|w| w == x), "{line:?}"); }
    let line = typed(&as_typed(line, &[]), "buy the name: ");
    s.w.lock().unwrap().mines = true;
    let o = as_typed(line, &["--deposit", "7"]);
    assert!(o.ok && o.all.contains("deposit 7,00 JJ") && s.kept().as_object().unwrap().len() == 1, "{}", o.all);
    let mut w = s.w.lock().unwrap();
    w.next_block();
    assert_eq!(w.z.state().names["alice"].owner, s.me[1].address);
}
#[test]
fn the_queue_is_asked_for_before_the_tip() {
    let s = Setup::new();
    begun(&s, true);
    s.w.lock().unwrap().asks.clear();
    s.list();
    let l = s.w.lock().unwrap().asks.clone();
    let at = |p: &str| l.iter().position(|a| a.starts_with(p)).unwrap();
    assert!(at("/pending") < at("/tip") && at("/tip") < at("/blocks/"), "{l:?}");
}
