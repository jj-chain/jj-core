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

struct World { z: Chain, rules: Value, miner: String, waiting: Vec<Value>, given: usize, mines: bool, oldest: i64, shift: i64 }
// the only part of a chain that is not `Send` is the machine of RandomX, and this chain has none
unsafe impl Send for World {}
impl World {
    fn mine(&mut self, txs: Vec<Value>) -> i64 {
        for t in &txs { assert_eq!(self.z.add_tx(t), None, "{t}"); }
        let (mut b, _) = self.z.candidate(&self.miner, 200, 0);
        assert_eq!(b["txler"].as_array().unwrap().len(), txs.len(), "every transaction is in the block");
        find_work(&mut b, None, self.z.config.difficulty, 0, u64::MAX).expect("pow");
        self.z.add_block(&b, i64::MAX).expect("the block is accepted");
        self.height()
    }
    fn height(&self) -> i64 { self.z.height_at(&self.z.tip) }
    fn balance(&self, a: &Account) -> i64 { self.z.state().balance.get(&a.address).copied().unwrap_or(0) }
    fn next_block(&mut self) -> i64 { let l = std::mem::take(&mut self.waiting); self.mine(l) }
    fn answer(&mut self, path: &str, body: &[u8]) -> Option<Value> {
        let last = |p: &str| path.strip_prefix(p).map(String::from);
        if path == "/rules" { return Some(self.rules.clone()); }
        if path == "/tip" { if self.mines { self.next_block(); } return Some(json!({ "yukseklik": self.height(), "tepe": self.z.tip })); }
        if path == "/pending" { return Some(json!(self.waiting)); }
        if path == "/tx" {
            let t = serde_json::from_slice::<Value>(body).ok()?["tx"].clone();
            self.given += 1;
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
    let reply = w.lock().unwrap().answer(head.split_whitespace().nth(1)?, &body);
    let (code, reply) = match reply { Some(v) => (200, v.to_string()), None => (404, "{}".into()) };
    s.write_all(format!("HTTP/1.0 {} OK\r\nContent-Length: {}\r\n\r\n{}", code, reply.len(), reply).as_bytes()).ok()
}

struct Setup { dir: PathBuf, node: String, w: Arc<Mutex<World>>, me: Vec<Account>, salts: Mutex<Vec<String>> }
impl Drop for Setup { fn drop(&mut self) { let _ = std::fs::remove_dir_all(&self.dir); } }
struct Out { ok: bool, all: String }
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
        let rules = json!({ "network": NET, "networkSigHeight": 1, "nameCommitHeight": 1, "transferHeight": 1, "feeHeight": 1, "params": [{ "height": 1, "values": { "nameCommitMaxAge": OLDEST } }] });
        let z = Chain::new_(Config::from_rules(&rules, 1));
        let w = Arc::new(Mutex::new(World { z, rules, miner: me[0].address.clone(), waiting: Vec::new(), given: 0, mines: false, oldest: 0, shift: 0 }));
        let l = TcpListener::bind("127.0.0.1:0").unwrap();
        let (node, seen) = (format!("http://{}", l.local_addr().unwrap()), w.clone());
        std::thread::spawn(move || for s in l.incoming().flatten() { serve(s, &seen); });
        Setup { dir, node, w, me, salts: Mutex::new((0..=255).map(salt).collect()) }
    }
    /// blocks that pay this account
    fn fund(&self, a: &Account, blocks: usize) { let mut w = self.w.lock().unwrap(); w.miner = a.address.clone(); for _ in 0..blocks { w.mine(vec![]); } w.miner = account_from_seed([99; 32]).address; }
    fn file(&self) -> PathBuf { self.dir.join("name-commits.json") }
    fn keep(&self, l: &[(&Account, &str, Value)]) {
        let o: serde_json::Map<String, Value> = l.iter().map(|(a, n, v)| (format!("{}|{}", a.address, n), v.clone())).collect();
        std::fs::write(self.file(), Value::Object(o).to_string()).unwrap();
    }
    fn kept(&self) -> Value { std::fs::read(self.file()).map_or(json!({}), |b| serde_json::from_slice(&b).unwrap()) }
    fn start(&self, args: &[&str]) -> Child {
        let mut c = Command::new(env!("CARGO_BIN_EXE_jjnet"));
        c.env("JJ_DATA", &self.dir).env_remove("JJ_INPUT").stdin(Stdio::piped()).stdout(Stdio::piped()).stderr(Stdio::piped());
        let mut p = c.args(args).args(["--expect-network", NET, "--node", &self.node, "--keystore"]).arg(self.dir.join("k.json")).spawn().unwrap();
        let _ = p.stdin.take().unwrap().write_all(format!("{PASSWORD}\n").as_bytes());         // a command that asks for nothing may be done before it is written
        p
    }
    fn end(&self, mut p: Child) -> Out {
        let end = Instant::now() + Duration::from_secs(60);
        while p.try_wait().unwrap().is_none() { if Instant::now() > end { let _ = p.kill(); } std::thread::sleep(Duration::from_millis(10)); }       // what it prints fits into the pipe
        let o = p.wait_with_output().unwrap();
        let all = format!("{}{}", String::from_utf8_lossy(&o.stdout), String::from_utf8_lossy(&o.stderr));
        self.no_salt(&all);
        Out { ok: o.status.success(), all }
    }
    fn run(&self, args: &[&str]) -> Out { self.end(self.start(args)) }
    /// no salt that this test made or the program kept stands in this text, nor in any file but the one it belongs to
    fn no_salt(&self, text: &str) {
        let mut l = self.salts.lock().unwrap();
        if let Some(o) = std::fs::read(self.file()).ok().and_then(|b| serde_json::from_slice::<Value>(&b).ok()).and_then(|v| v.as_object().cloned()) { l.extend(o.values().filter_map(|e| e["tuz"].as_str().map(String::from))); }
        l.extend(self.w.lock().unwrap().waiting.iter().filter_map(|t| t["tuz"].as_str().map(String::from)));
        for s in l.iter() { assert!(!text.contains(s.as_str()), "a salt stands in what the wallet says: {text}"); }
        for f in std::fs::read_dir(&self.dir).unwrap().flatten().filter(|f| f.path() != self.file()) {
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
             (a, "donny", entry("donny", 4, &done)), (a, "ownit", entry("ownit", 6, &own)), (a, "frank", entry("frank", 7, &frank)), (a, "alice", entry("alice", 8, &alice)), (a1, "gerda", entry("gerda", 9, &gerda)),
             (a, "bobby", entry("bobby", 10, &bobby)), (a, "carol", entry("carol", 11, &carol)), (a, "daveb", with(entry("daveb", 12, &lost), json!({ "ag": NET, "yapildi": tip - 3 })))]);
    let l = s.list();
    let is = |n: &str| (l[n]["state"].as_str().unwrap(), l[n]["height"].as_i64(), l[n]["wait"].as_i64(), l[n]["left"].as_i64(), l[n]["depositBack"].as_bool());
    assert_eq!(is("older"), ("burned", Some(start), None, None, None));
    assert_eq!(is("oldest"), ("expired", None, None, None, None));
    assert_eq!(is("evita"), ("taken", Some(start + 1), Some(0), Some(1), Some(true)));
    assert_eq!(is("frank"), ("taken", Some(start + 4), Some(0), Some(4), Some(false)));
    assert_eq!(is("ownit"), ("own", Some(start + 2), Some(0), Some(2), None));
    assert_eq!(is("alice"), ("ready", Some(start + 4), Some(0), Some(4), None));
    assert_eq!(is("bobby"), ("waiting", Some(tip - 1), Some(1), Some(OLDEST - 1), None));
    assert_eq!(is("carol"), ("waiting", None, None, None, None));
    assert_eq!(is("gerda").0, "sent");
    assert_eq!(is("daveb"), ("lost", None, None, None, None));
    assert_eq!((l["gerda"]["account"].as_i64(), l["alice"]["account"].as_i64()), (Some(1), Some(0)));
    assert_eq!(l["alice"]["deposit"], json!({ "coin": "JJ", "units": 2 * UNIT, "places": 8 }));
    assert_eq!(l["alice"]["address"], json!(jj_core::services::write_address(&a.address).unwrap()));
    assert_eq!(l["evita"]["owner"], json!(jj_core::services::write_address(&b.address).unwrap()));
    assert!(!l.contains_key("donny") && l.len() == 10, "the one that is finished is not shown");

    // for a person, one line each
    let o = s.run(&["names-unfinished"]);
    for (name, says) in [("alice", "can be finished: name-register alice --account 0 (4 blocks left)"), ("bobby", "waiting for 1 more blocks"), ("carol", "waits for a block"), ("gerda", "waits for the next block"), ("older", "Buying the name again costs a new deposit"),
                         ("oldest", "Buying the name again costs a new deposit"), ("evita", "comes back with: name-register evita"), ("frank", "does not come back"), ("ownit", "yours already"), ("daveb", "no deposit is locked")] {
        assert_eq!(o.all.lines().filter(|l| l.starts_with(&format!("{name}.jj  ")) && l.contains(says)).count(), 1, "{name}: {}", o.all);
    }

    // and the chain does what was said. The name that somebody else has: our deposit comes back for the one, and nothing is sent for the other
    s.w.lock().unwrap().waiting.clear();
    let (before, given) = { let w = s.w.lock().unwrap(); (w.balance(a), w.given) };
    let o = s.run(&["name-register", "frank"]);
    assert!(!o.ok && o.all.contains("belongs to"), "{}", o.all);
    assert_eq!(s.w.lock().unwrap().given, given);
    let o = s.run(&["name-register", "evita"]);
    assert!(!o.ok && o.all.contains("your deposit is refunded"), "{}", o.all);
    { let mut w = s.w.lock().unwrap(); w.next_block(); assert_eq!(w.balance(a), before + 2 * UNIT); }
    let o = s.run(&["name-register", "alice"]);
    assert!(o.ok && o.all.contains("resuming the earlier commitment") && o.all.contains("step 2/2"), "{}", o.all);
    { let mut w = s.w.lock().unwrap(); w.next_block(); assert_eq!(w.z.state().names.get("alice").unwrap().owner, a.address); assert_eq!(w.balance(a), before + 3 * UNIT); }
    let l = s.list();
    assert!(!l.contains_key("alice") && !l.contains_key("evita") && l["frank"]["state"] == "taken");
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
    first.kill().unwrap();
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
    assert_eq!(s.kept(), json!({}));
}
#[test]
fn two_names_at_once_keep_both_their_salts() {
    let s = Setup::new();
    s.fund(&s.me[0], 3); s.fund(&s.me[1], 3);
    let runs = [s.start(&["name-register", "alice"]), s.start(&["name-register", "bobby", "--account", "1"])];
    s.until("both commitments are sent", || s.w.lock().unwrap().waiting.len() == 2);
    assert_eq!(s.kept().as_object().unwrap().len(), 2);
    for mut p in runs { p.kill().unwrap(); s.end(p); }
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
    assert_eq!(s.kept(), before);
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
    // it is still tried: the chain itself knows the commitment
    let o = s.run(&["name-register", "alice"]);
    assert!(o.ok && o.all.contains("earlier commitment revealed"), "{}", o.all);
    s.keep(&[(a, "alice", entry("alice", 1, &tx))]);
    let kept = s.kept();
    for (what, f) in [("no blocks at all", (|w: &mut World| w.oldest = i64::MAX) as fn(&mut World)), ("heights that do not follow", |w| { w.oldest = 0; w.shift = -1; }), ("rules that cannot be", |w| { w.shift = 0; w.rules["params"] = json!([{ "height": 1, "values": { "nameCommitMaxAge": -5 } }]); })] {
        { let mut w = s.w.lock().unwrap(); w.waiting.clear(); w.given = 0; f(&mut w); }
        for command in ["names-unfinished", "name-register"] { let o = s.run(&[command, "alice"]); assert!(!o.ok, "{what}, {command}: {}", o.all); }
        assert_eq!((s.w.lock().unwrap().given, s.kept()), (0, kept.clone()), "{what}");
    }
}
