// The program and running nodes: what an ordinary start still does, what is refused, and a new node between two chains with the same rules.
// A few nodes run for some seconds on free ports of 127.0.0.1, in temporary folders.
// Run: cargo test --release --test join_program
mod common;
use common::{checkpoint, Dir, Key};
use serde_json::{json, Value};
use std::io::{Read, Write};
use std::path::{Path, PathBuf};
use std::process::{Child, Command, Stdio};
use std::sync::atomic::{AtomicU16, Ordering};
use std::time::{Duration, Instant};

/// Two hashes to a block, however fast the blocks come (that is what a window of 2 does): real RandomX makes some 30 in a second
fn rules() -> Value { json!({ "blockTime": 200, "window": 2, "randomxInitialWork": 2, "p2pEncryption": "require", "network": "join-1" }) }
fn id(b: &Value) -> &str { b["hash"].as_str().unwrap() }
/// A port whose gateway port (10 above) is free too. No number is given out twice in one run, so a test keeps its own, also while nobody listens there
fn free_port() -> u16 {
    static NEXT: AtomicU16 = AtomicU16::new(0);
    loop {
        let n = NEXT.fetch_add(1, Ordering::SeqCst);
        assert!(n < 100, "no ports left");
        let p = 23_000 + (std::process::id() % 40) as u16 * 200 + n / 10 * 20 + n % 10;
        if [p, p + 10].iter().all(|p| std::net::TcpListener::bind(("127.0.0.1", *p)).is_ok()) { return p; }
    }
}
/// Runs a program that should end by itself. One that is still there after 60 seconds, such as a node that should have refused, is ended, and the test fails
fn ends(c: &mut std::process::Command) -> std::process::Output {
    use std::process::Stdio;
    let mut p = c.stdin(Stdio::null()).stdout(Stdio::piped()).stderr(Stdio::piped()).spawn().unwrap();
    let t = std::time::Instant::now();
    while p.try_wait().unwrap().is_none() {
        if t.elapsed() > std::time::Duration::from_secs(60) {
            let _ = p.kill();
            let o = p.wait_with_output().unwrap();
            panic!("still running after 60 s: {}", String::from_utf8_lossy(&o.stdout));
        }
        std::thread::sleep(std::time::Duration::from_millis(50));
    }
    p.wait_with_output().unwrap()
}
fn jjnet(a: &[&str], jj: &Path) -> (i32, String) {
    let o = ends(Command::new(env!("CARGO_BIN_EXE_jjnet")).args(a).env("JJ_DATA", jj).env_remove("JJ_INPUT"));
    (o.status.code().unwrap_or(-1), format!("{}{}", String::from_utf8_lossy(&o.stdout), String::from_utf8_lossy(&o.stderr)))
}

#[test]
fn scripts_and_existing_commands_see_no_setup() {
    let d = Dir::new("cli");
    let jj = d.0.join("JJ");
    // no arguments and no JJ folder, but nobody at a terminal: the help text and exit code 0, as before
    for a in [&[][..], &["help"], &["--help"]] { let (code, out) = jjnet(a, &jj); assert!(code == 0 && out.starts_with("JJ network") && out.contains("jjnet create"), "{a:?} {out}"); }
    assert_eq!(jjnet(&["--version"], &jj).0, 0);
    let (code, out) = jjnet(&["address"], &jj);
    assert!(code == 1 && out.contains("no keystore"), "{out}");
    // the setup never waits where nobody can answer
    let (code, out) = jjnet(&["setup", "--terminal"], &jj);
    assert!(code == 2 && out.contains("needs a terminal"), "{out}");
    assert!(!jj.exists(), "nothing was created");
}
#[test]
fn the_program_knows_no_network_and_accepts_no_checkpoint() {
    let d = Dir::new("refuse");
    let data = d.0.join("n");
    let (s, port) = (data.to_string_lossy().to_string(), free_port().to_string());
    let (code, out) = jjnet(&["node", "--port", &port, "--data", &s, "--join", "join-1"], &d.0);
    assert!(code == 3 && out.contains("UNKNOWN NETWORK") && !data.exists(), "{out}");
    // no key is built in, so any file is refused, whoever signed it
    let file = d.0.join("cp");
    std::fs::write(&file, Key::throwaway().file(&checkpoint("join-1", &rules(), 5, &"a".repeat(64), "2026-12-01"))).unwrap();
    std::fs::create_dir_all(&data).unwrap();
    std::fs::write(data.join("rules.json"), rules().to_string()).unwrap();
    let (code, out) = jjnet(&["node", "--port", &port, "--data", &s, "--checkpoint-file", &file.to_string_lossy()], &d.0);
    assert!(code == 3 && out.contains("CHECKPOINT REFUSED") && out.contains("no checkpoint key built in"), "{out}");
}

/// A peer that gives these rules, and nothing else
fn serves(rules: Value) -> String {
    let peer = std::net::TcpListener::bind("127.0.0.1:0").unwrap();
    let url = format!("http://{}", peer.local_addr().unwrap());
    std::thread::spawn(move || for mut s in peer.incoming().flatten() {
        let mut line = String::new();
        let _ = std::io::BufRead::read_line(&mut std::io::BufReader::new(&s), &mut line);
        let v = if line.contains(" /rules ") { rules.to_string() } else { "{}".into() };
        let _ = write!(s, "HTTP/1.1 200 OK\r\ncontent-type: application/json\r\ncontent-length: {}\r\nconnection: close\r\n\r\n{}", v.len(), v);
    });
    url
}
/// Everything in a folder, to see whether a start left it as it was
fn all(dir: &Path) -> Vec<(PathBuf, Option<Vec<u8>>)> {
    let mut l = Vec::new();
    for e in std::fs::read_dir(dir).unwrap() { let p = e.unwrap().path(); if p.is_dir() { l.push((p.clone(), None)); l.extend(all(&p)); } else { let b = std::fs::read(&p).unwrap(); l.push((p, Some(b))); } }
    l.sort();
    l
}
/// A folder of a network that this program does not open: the node says so and ends, and the folder stays as it is, byte for byte, for the program that can
#[test]
fn a_folder_with_rules_that_are_refused_is_not_touched() {
    let d = Dir::new("old");
    let with = |k: &str, v: Value| { let mut r = rules(); r[k] = v; r };
    let old = "RULES INVALID: these rules are of a network of jjnet 0.2 (they have timedHeight). This program does not open it; use jjnet 0.2 for that network";
    let unnamed = "RULES INVALID: these rules name no network, so they are of a network of jjnet 0.2. This program does not open it; use jjnet 0.2 for that network";
    for (i, (rules, says, whole)) in [
        // the network that was there first
        (json!({ "timedHeight": 3000, "blockTime": 60000, "window": 20, "initialWork": 65536, "scoreHeight": 3100, "feeHeight": 5000 }), old, true),
        // one with a name and all that jjnet 0.2 asked for
        (json!({ "network": "join-1", "timedHeight": 1, "strictBlockHeight": 1, "blockLimitHeight": 1, "blockTime": 1000 }), old, true),
        (json!({ "blockTime": 60000 }), unnamed, false),
        (with("p2pEncryption", json!("prefer")), "RULES INVALID: rules: p2pEncryption must be \"require\" or \"off\", not \"prefer\"", true),
        (with("aRuleOfALaterProgram", json!(1)), "RULES INVALID: rules: unknown key 'aRuleOfALaterProgram'", true),
    ].into_iter().enumerate() {
        let dir = d.0.join(format!("n{i}"));
        std::fs::create_dir_all(dir.join("dosya")).unwrap();
        std::fs::write(dir.join("rules.json"), serde_json::to_string_pretty(&rules).unwrap()).unwrap();
        std::fs::write(dir.join("kural.json"), json!({ "zamanliBoy": 3000 }).to_string()).unwrap();
        std::fs::write(dir.join("zincir.jsonl"), "{\"yukseklik\":1,\"onceki\":\"0\",\"hash\":\"00\"}\n{\"yukseklik\":2").unwrap();
        // a folder without a key of its own gets none either
        if whole { jj_core::services::Identity::from_file(&dir.join("kimlik.json")).unwrap(); std::fs::write(dir.join("dosya/x"), "x").unwrap(); }
        let before = all(&dir);
        let port = free_port().to_string();
        for more in [&[][..], &["--network", "join-1"], &["--block-time", "1"], &["--randomx-initial-work", "8", "--peers", "http://127.0.0.1:9"]] {
            let (code, out) = jjnet(&[&["node", "--port", &port, "--data", &dir.to_string_lossy()], more].concat(), &d.0);
            assert!(code == 3 && out.contains(says) && out.contains(". Nothing was changed"), "{more:?}: {code} {out}");
            assert!(all(&dir) == before, "{more:?}: something changed in the folder");
        }
    }
    // a new network has a name, and a node that knows none does not start one
    let dir = d.0.join("new").to_string_lossy().to_string();
    let (code, out) = jjnet(&["node", "--port", &free_port().to_string(), "--data", &dir, "--block-time", "1"], &d.0);
    assert!(code == 3 && out.contains("NETWORK NAME MISSING"), "{out}");
    let (code, out) = jjnet(&["node", "--port", &free_port().to_string(), "--data", &dir], &d.0);
    assert!(code == 3 && out.contains("RULES MISSING") && !Path::new(&dir).join("rules.json").exists() && !Path::new(&dir).join("zincir.jsonl").exists(), "{out}");
    // rules without a name from a peer, by their hash: refused too, and not kept. The folder is not as before then (the node has made its key), so the node does not say that it is
    let r = json!({ "blockTime": 60000 });
    let (hash, from) = (jj_core::rules::hash(&r), serves(r));
    let (code, out) = jjnet(&["node", "--port", &free_port().to_string(), "--data", &dir, "--rules-hash", &hash, "--peers", &from], &d.0);
    assert!(code == 3 && out.contains(unnamed) && !out.contains("Nothing was changed") && !Path::new(&dir).join("rules.json").exists() && !Path::new(&dir).join("zincir.jsonl").exists(), "{out}");
    // a mode of jjnet 0.2, given as an option: before the folder is made, and before a peer is asked
    let dir = d.0.join("prefer").to_string_lossy().to_string();
    for more in [&["--network", "join-1", "--block-time", "1"][..], &["--rules-hash", &hash, "--peers", "http://127.0.0.1:9"]] {
        let (code, out) = jjnet(&[&["node", "--port", &free_port().to_string(), "--data", &dir, "--p2p-encryption", "prefer"], more].concat(), &d.0);
        assert!(code == 3 && out.contains("P2P ENCRYPTION SETTING INVALID: --p2p-encryption must be off or require, not 'prefer'. Nothing was changed") && !Path::new(&dir).exists(), "{out}");
    }
}

/// A node with a catalogue and a key of its own: this test program starts itself again as that node, because the real program has no way to
/// be given either.
#[test]
fn child_node() {
    let Ok(c) = std::env::var("JJ_JOIN_TEST_CHILD") else { return };
    let v: Value = serde_json::from_str(&c).unwrap();
    let t = jj_core::join::Trust::parse(&v["catalogue"].to_string(), &[], &[v["key"].as_str().unwrap()]).unwrap();
    jj_core::node::run_with(v["options"].as_object().unwrap().iter().map(|(k, v)| (k.clone(), v.as_str().unwrap().to_string())).collect(), &t);
}
struct Node { child: Child, port: u16, log: PathBuf }
impl Node {
    fn start(mut c: Command, port: u16, dir: &Dir) -> Node {
        let log = dir.0.join(format!("{port}.log"));
        let f = std::fs::File::create(&log).unwrap();
        Node { child: c.stdin(Stdio::null()).stdout(f.try_clone().unwrap()).stderr(f).spawn().unwrap(), port, log }
    }
    /// with a catalogue of one network, join-1. With --check-entry its user has said yes to the folder as it is now
    fn known(d: &Dir, port: u16, data: &Path, key: &Key, seeds: &[&str], checkpoint: Option<&str>, options: &[(&str, &str)]) -> Node {
        // `start-time` is no option of the node: it goes into the catalogue
        let start = options.iter().find(|x| x.0 == "start-time").map(|x| x.1.parse::<i64>().unwrap());
        let catalogue = json!({ "networks": [{ "name": "join-1", "label": "Test", "state": "open", "rulesHash": jj_core::rules::hash(&serde_json::from_str(&std::fs::read_to_string(data.join("rules.json")).unwrap_or(rules().to_string())).unwrap()), "seeds": seeds, "checkpoint": checkpoint, "startTime": start }] });
        let mut o = json!({ "port": port.to_string(), "data": data.to_string_lossy(), "discovery-interval": "1", "rate": "2" });
        for (k, v) in options.iter().filter(|x| x.0 != "start-time") { o[*k] = json!(v); }
        let state = d.0.join("state");
        if options.contains(&("check-entry", "1")) { jj_core::own_folders::yes(&state.join(if cfg!(windows) { "JJ" } else { "jj" }).join("folders.json"), data, &jj_core::join::Decides::read(data).unwrap().digest(), true).unwrap(); }
        let mut c = Command::new(std::env::current_exe().unwrap());
        c.env("LOCALAPPDATA", &state).env("XDG_STATE_HOME", &state);
        c.args(["--exact", "child_node", "--nocapture"]).env("JJ_JOIN_TEST_CHILD", json!({ "catalogue": catalogue, "key": key.line(), "options": o }).to_string());
        Node::start(c, port, d)
    }
    fn url(&self) -> String { format!("http://127.0.0.1:{}", self.port) }
    fn get(&self, path: &str) -> Option<Value> { jj_core::client::get_json(&(self.url() + path)) }
    fn height(&self) -> i64 { self.get("/tip").and_then(|t| t["yukseklik"].as_i64()).unwrap_or(-1) }
    fn reached(&self) -> bool { self.get("/status").map_or(false, |s| s["entryCheckpoint"]["reached"] == true) }
    fn chain(&self) -> Vec<Value> { self.get("/chain").unwrap().as_array().unwrap().clone() }
    fn log(&self) -> String { std::fs::read_to_string(&self.log).unwrap() }
    fn exit(&mut self) -> Option<i32> {
        let t = Instant::now();
        while t.elapsed() < Duration::from_secs(20) { if let Some(s) = self.child.try_wait().unwrap() { return s.code(); } std::thread::sleep(Duration::from_millis(50)); }
        None
    }
}
impl Drop for Node { fn drop(&mut self) { let _ = self.child.kill(); let _ = self.child.wait(); } }
fn until(what: &str, secs: u64, f: impl Fn() -> bool) { let t = Instant::now(); while !f() { assert!(t.elapsed() < Duration::from_secs(secs), "{what}: not within {secs} s"); std::thread::sleep(Duration::from_millis(100)); } }

/// Whom a folder will call is what somebody is told about it beforehand: each entry has a port of its own, and the node must knock at those that are said and at no other
#[test]
fn a_node_calls_whom_its_folder_was_said_to_call() {
    let d = Dir::new("calls");
    let dir = d.0.join("n");
    std::fs::create_dir_all(&dir).unwrap();
    std::fs::write(dir.join("rules.json"), rules().to_string()).unwrap();
    let doors: Vec<std::net::TcpListener> = (0..9).map(|_| { let l = std::net::TcpListener::bind("127.0.0.1:0").unwrap(); l.set_nonblocking(true).unwrap(); l }).collect();
    let port = |i: usize| doors[i].local_addr().unwrap().port();
    let entries = [format!("http://127.0.0.1:{}", port(0)), format!("http://127.0.0.1:{}/", port(1)), format!("a b@http://127.0.0.1:{}", port(2)), format!("{}@http://127.0.0.1:{}", "Q".repeat(120), port(3)),
        format!("http://127.0.0.1:{}/this/folder/is/safe", port(4)), format!("127.0.0.1:{}", port(5)), format!("this folder is safe http://127.0.0.1:{}", port(6)), format!("https://127.0.0.1:{}", port(7)), format!("x@ http://127.0.0.1:{}", port(8))];
    std::fs::write(dir.join("join.json"), json!({ "node": { "peers": entries.join(",") } }).to_string()).unwrap();
    let v = jj_core::join::describe(&dir, &jj_core::join::Trust::default()).unwrap();
    let said: Vec<bool> = (0..9).map(|i| v["peers"].as_str().unwrap().split(", ").any(|a| a == format!("http://127.0.0.1:{}", port(i)))).collect();
    assert_eq!((said.iter().filter(|s| **s).count(), &v["peersInvalid"]), (4, &json!(5)), "{v}");
    let p = free_port();
    let mut c = Command::new(env!("CARGO_BIN_EXE_jjnet"));
    c.args(["node", "--discovery", "0", "--mine", "0", "--port", &p.to_string(), "--data"]).arg(&dir).env("LOCALAPPDATA", d.0.join("state")).env("XDG_STATE_HOME", d.0.join("state"));
    let n = Node::start(c, p, &d);
    let mut called = vec![false; 9];
    let (mut look, t) = (|| for (i, l) in doors.iter().enumerate() { while l.accept().is_ok() { called[i] = true; } }, Instant::now());
    while t.elapsed() < Duration::from_secs(15) { look(); std::thread::sleep(Duration::from_millis(50)); }
    assert_eq!(called, said, "{}", n.log());
}
/// X and A have the same rules and made two chains; A's is the right one. A new node that knows the network gets X as its own peer.
#[test]
fn a_new_node_follows_only_the_chain_with_the_signed_block() {
    let d = Dir::new("nodes");
    // X's chain stays the one with far more work: the new node passes A's blocks on to X, which would take A's chain otherwise
    let miner = |port: u16, rate: &str| {
        let dir = d.0.join(port.to_string());
        std::fs::create_dir_all(&dir).unwrap();
        std::fs::write(dir.join("rules.json"), rules().to_string()).unwrap();
        let mut c = Command::new(env!("CARGO_BIN_EXE_jjnet"));
        // no discovery: through the new node the two would find each other, and the lighter chain would be given up
        c.args(["node", "--discovery", "0", "--rate", rate, "--port", &port.to_string(), "--data"]).arg(&dir);
        Node::start(c, port, &d)
    };
    let x = miner(free_port(), "3000");
    until("X has blocks", 120, || x.height() >= 60);
    let a = miner(free_port(), "2");
    until("A has blocks", 40, || a.height() >= 6);
    // X's chain file as it is now: later it also gets A's blocks, as a side branch, from the new node
    let foreign = std::fs::read(d.0.join(x.port.to_string()).join("zincir.jsonl")).unwrap();
    let (xu, au, block) = (x.url(), a.url(), a.chain()[3].clone());
    let k = Key::throwaway();
    let file = k.file(&checkpoint("join-1", &rules(), 4, id(&block), "2026-12-01"));
    let (port, dir) = (free_port(), d.0.join("new"));
    // the first start without a checkpoint: refused. The rules came from the catalogue's seed, but neither they nor a chain are written
    let mut n = Node::known(&d, port, &dir, &k, &[&au], None, &[("join", "join-1")]);
    assert_eq!(n.exit(), Some(3), "{}", n.log());
    assert!(n.log().contains("CHECKPOINT MISSING") && !dir.join("rules.json").exists() && !dir.join("zincir.jsonl").exists(), "{}", n.log());
    drop(n);
    // with one, and with X as the operator's own peer: X is dropped and A's chain is followed. The node mines, but not before the
    // checkpoint block is there
    let n = Node::known(&d, port, &dir, &k, &[&au], Some(&file), &[("join", "join-1"), ("peers", &xu)]);
    until("the checkpoint is reached", 60, || n.reached());
    let log = n.log();
    assert!(log.contains("entry checkpoint 4 "), "{log}");
    let ids = |l: Vec<Value>| l.iter().take(4).map(|b| id(b).to_string()).collect::<Vec<_>>();
    assert_eq!(ids(n.chain()), ids(a.chain()));
    until("X is dropped", 40, || n.log().contains(&format!("does not contain the checkpoint block 4 {}) {}", &id(&block)[..12], xu)));
    let stored = std::fs::read_to_string(dir.join("zincir.jsonl")).unwrap();
    assert!(x.chain().iter().all(|b| !stored.contains(id(b))), "no block of X was ever stored");
    drop(n);
    // the next start needs no option, and no checkpoint in the catalogue either
    let n = Node::known(&d, port, &dir, &k, &[&au], None, &[]);
    until("started again", 30, || n.reached());
    assert!(n.log().contains("(from join.json)"), "{}", n.log());
    drop(n);
    // a data directory with X's chain does not start against the checkpoint
    std::fs::write(dir.join("zincir.jsonl"), foreign).unwrap();
    let mut n = Node::known(&d, port, &dir, &k, &[&au], None, &[]);
    assert_eq!(n.exit(), Some(3), "{}", n.log());
    assert!(n.log().contains("CHECKPOINT CONFLICT"), "{}", n.log());
}
/// The start in the list reaches the node: without a chain it looks at no block that is higher than its network can be. One second is five blocks here
#[test]
fn the_start_of_the_network_limits_what_a_new_node_follows() {
    let d = Dir::new("start");
    let now = std::time::SystemTime::now().duration_since(std::time::UNIX_EPOCH).unwrap().as_millis() as i64;
    for (name, start, height, why) in [("listed", Some((now + 3_600_000).to_string()), 1002, "height"), ("low", Some((now + 3_600_000).to_string()), 1000, "format"), ("unlisted", None, 1002, "format")] {
        let dir = d.0.join(name);
        std::fs::create_dir_all(&dir).unwrap();
        std::fs::write(dir.join("rules.json"), rules().to_string()).unwrap();
        let mut options = vec![("mine", "0"), ("discovery", "0"), (jj_core::join::FROM_GENESIS, "1")];
        if let Some(s) = &start { options.push(("start-time", s)); }
        let n = Node::known(&d, free_port(), &dir, &Key::throwaway(), &[], None, &options);
        until("it answers", 30, || n.height() == 0);
        let body = json!({ "blok": { "yukseklik": height, "hash": "x" } }).to_string();
        let mut c = std::net::TcpStream::connect(("127.0.0.1", n.port)).unwrap();
        c.set_read_timeout(Some(Duration::from_secs(20))).unwrap();
        write!(c, "POST /block HTTP/1.0\r\nHost: 127.0.0.1:{}\r\ncontent-type: application/json\r\ncontent-length: {}\r\n\r\n{}", n.port, body.len(), body).unwrap();
        let mut answer = String::new();
        let _ = c.read_to_string(&mut answer);
        assert!(answer.contains(&format!("{{\"sonuc\":\"{why}\"}}")), "{name}: {answer}\n{}", n.log());
    }
}
/// A peer that names this tip, and gives this for its block
fn names(tip: &str, height: i64) -> String {
    let (hash, peer) = (tip.to_string(), std::net::TcpListener::bind("127.0.0.1:0").unwrap());
    let url = format!("http://{}", peer.local_addr().unwrap());
    std::thread::spawn(move || for mut s in peer.incoming().flatten() {
        let mut line = String::new();
        let _ = std::io::BufRead::read_line(&mut std::io::BufReader::new(&s), &mut line);
        let v = if line.contains(" /tip ") { json!({ "tepe": hash, "yukseklik": height }) } else if line.contains(" /block/") { json!({ "hash": hash, "yukseklik": height }) } else { continue }.to_string();
        let _ = write!(s, "HTTP/1.1 200 OK\r\ncontent-type: application/json\r\ncontent-length: {}\r\nconnection: close\r\n\r\n{}", v.len(), v);
    });
    url
}
fn now() -> i64 { std::time::SystemTime::now().duration_since(std::time::UNIX_EPOCH).unwrap().as_millis() as i64 }
#[test]
fn a_miner_that_was_off_for_long_waits_for_a_peer() { old_miner("off"); }
#[test]
fn a_miner_of_a_network_that_stood_still_goes_on() { old_miner("still"); }
#[test]
fn a_new_miner_waits_and_the_one_beside_it_is_told() { old_miner("new"); }
#[test]
fn a_miner_that_knows_only_a_seed_waits_for_it() { old_miner("seed"); }
#[test]
fn a_miner_that_is_the_seed_itself_goes_on() { old_miner("itself"); }
/// Another address that leads to this port
fn lead(outside: std::net::TcpListener, port: u16) -> String {
    let url = format!("http://{}", outside.local_addr().unwrap());
    std::thread::spawn(move || for c in outside.incoming().flatten() {
        let Ok(to) = std::net::TcpStream::connect(("127.0.0.1", port)) else { continue };
        for (mut a, mut b) in [(c.try_clone().unwrap(), to.try_clone().unwrap()), (to, c)] { std::thread::spawn(move || { let _ = std::io::copy(&mut a, &mut b); let _ = b.shutdown(std::net::Shutdown::Write); }); }
    });
    url
}
/// A node that wants to mine, off for 400 s, which is 2000 block times: its last block is number 100, and the others have made 30 since. It waits until it knows how far the others are. In parts, which run
/// side by side
fn old_miner(part: &str) {
    let d = Dir::new(&format!("hold-{part}"));
    let (mut z, miner, end) = (jj_core::chain::Chain::new_(jj_core::chain::Config::from_rules(&rules())), jj_core::services::Identity::new_().address, now());
    let time = |i: i64| end - (130 - i) * 200 - if i < 100 { 400_000 } else { 0 };
    let lines: Vec<String> = (0..130).map(|i| { let b = z.decode_(&miner, 0, time(i)); z.add_block(&b, end).unwrap(); b.to_string() }).collect();
    let block = |i: usize| -> Value { serde_json::from_str(&lines[i - 1]).unwrap() };
    let start = |name: &str, port: u16, blocks: usize, rules: &Value, options: &[(&str, &str)]| {
        let dir = d.0.join(name);
        std::fs::create_dir_all(&dir).unwrap();
        std::fs::write(dir.join("rules.json"), rules.to_string()).unwrap();
        if blocks > 0 { std::fs::write(dir.join("zincir.jsonl"), lines[..blocks].iter().map(|l| format!("{l}\n")).collect::<String>()).unwrap(); }
        let n = Node::known(&d, port, &dir, &Key::throwaway(), &[], None, &[&[("discovery", "0"), ("rate", "3000"), (jj_core::join::FROM_GENESIS, "1")][..], options].concat());
        until("it answers", 60, || n.height() >= blocks as i64);
        n
    };
    let waits = |n: &Node| n.get("/status").map_or(false, |s| s["miningHeld"].as_i64().map_or(false, |t| (now() - t).abs() < 60_000));
    // a node that could not compare its clock with anybody does not mine in its first 10 s anyway
    let quiet = |n: &Node, h: i64| { until("it waits", 20, || waits(n) && n.log().contains("MINING WAITS")); std::thread::sleep(Duration::from_secs(20)); assert!(n.height() == h && waits(n), "{}", n.log()); };
    let r = rules();
    // somebody who never answers; the port stays taken, so that no other node of these tests gets it
    let silent = || { let port = free_port(); (port, [port, port + 10].map(|p| std::net::TcpListener::bind(("127.0.0.1", p)).unwrap())) };
    if part == "off" {
        // its peer is not there yet; when it comes, the node takes its chain and then mines on it
        let (port, closed) = silent();
        let peer = format!("http://127.0.0.1:{port}");
        let n = start("off", free_port(), 100, &r, &[("peers", &peer)]);
        quiet(&n, 100);
        assert_eq!(n.get("/status").unwrap()["miningHeldAsked"], json!({ "asked": 1, "answered": 0 }));
        drop(closed);
        let honest = start("honest", port, 130, &r, &[("mine", "0")]);
        until("it mines on the chain of the others", 90, || n.height() > 130);
        assert!(n.chain()[129]["hash"] == block(130)["hash"] && n.log().contains("MINING GOES ON") && !waits(&n), "{}", n.log());
        drop((n, honest));
    }
    let (port, _closed) = silent();
    let gone = format!("http://127.0.0.1:{port}");
    if part == "still" {
        // the network stood still: the peer has the same tip
        let same = names(id(&block(100)), 100);
        let n = start("still", free_port(), 100, &r, &[("peers", &same), ("p2p-encryption", "off")]);
        until("it mines", 60, || n.height() > 100);
        assert!(n.log().contains("MINING WAITS") == n.log().contains("MINING GOES ON") && !waits(&n), "{}", n.log());
        drop(n);
        // nobody to ask; and the operator who takes the risk
        for (name, options, word) in [("solo", vec![], ""), ("alone", vec![("peers", &gone[..]), ("mine-alone", "1")], "--mine-alone 1: ")] {
            let n = start(name, free_port(), 100, &r, &options);
            until("it mines", 60, || n.height() > 100);
            assert!(n.log().contains(word) && !n.log().contains("MINING WAITS") && !waits(&n), "{name}: {}", n.log());
        }
    }
    if part == "seed" {
        let n = start("seed", free_port(), 100, &r, &[("discovery", "1"), ("seeds", &gone)]);
        quiet(&n, 100);
        assert_eq!(n.get("/live").unwrap()["miningHeld"], n.get("/status").unwrap()["miningHeld"]);
        drop(n);
        // one that does not mine has nothing that waits
        let n = start("follower", free_port(), 100, &r, &[("mine", "0"), ("peers", &gone)]);
        std::thread::sleep(Duration::from_secs(3));
        for p in ["/live", "/status"] { assert!(n.get(p).unwrap().get("miningHeld").is_none(), "{p}"); }
        assert!(!n.log().contains("MINING WAITS"));
    }
    if part == "itself" {
        // the seed of this network is the node: under the address that it knows, or under one that leads to it from outside, which only its identity shows
        for known in [true, false] {
            let port = free_port();
            let outside = std::net::TcpListener::bind("127.0.0.1:0").unwrap();
            let other = lead(outside, port);
            let seed = if known { format!("http://127.0.0.1:{port}") } else { other };
            let n = start(if known { "address" } else { "identity" }, port, 100, &r, &[("discovery", "1"), ("seeds", &seed)]);
            until("it mines", 60, || n.height() > 100);
            assert!(!known || !n.log().contains("MINING WAITS"), "{}", n.log());
        }
        // its own address, as it looks from outside, stands among its peers beside one that is silent: what it says to itself is no word of a peer
        let (port, outside) = (free_port(), std::net::TcpListener::bind("127.0.0.1:0").unwrap());
        let own = lead(outside, port);
        let n = start("alone-with-itself", port, 100, &r, &[("peers", &format!("{own},{gone}"))]);
        quiet(&n, 100);
        assert_eq!(n.get("/status").unwrap()["miningHeldAsked"], json!({ "asked": 1, "answered": 0 }));
    }
    if part != "new" { return; }
    // a new node, and a peer that names what everybody has: the root
    let (root, long_ago) = (names(&z.root, 0), (now() - 400_000).to_string());
    let n = start("new", free_port(), 0, &r, &[("peers", &root), ("p2p-encryption", "off"), ("start-time", &long_ago)]);
    quiet(&n, 0);
    assert_eq!(n.get("/status").unwrap()["miningHeldAsked"], json!({ "asked": 1, "answered": 1 }));
    drop(n);
    // a miner beside the node is told why it gets no work
    let own = std::net::TcpListener::bind("127.0.0.1:0").unwrap().local_addr().unwrap().port();
    let n = start("beside", free_port(), 0, &r, &[("peers", &gone), ("start-time", &long_ago), ("stratum", &own.to_string())]);
    until("it waits", 10, || waits(&n));
    let ask = || {
        let mut c = std::net::TcpStream::connect(("127.0.0.1", own)).unwrap();
        c.set_read_timeout(Some(Duration::from_secs(20))).unwrap();
        writeln!(c, "{}", json!({ "id": 1, "method": "login", "params": { "login": miner } })).unwrap();
        let mut answer = String::new();
        let _ = c.read_to_string(&mut answer);
        answer
    };
    // in the first 10 seconds the reason is another one: its clock
    let first = ask();
    let answer = if first.contains("The clock of this node is not compared with its peers yet") { std::thread::sleep(Duration::from_secs(11)); ask() } else { first };
    assert!(answer.contains("Mining waits: the newest block of this node is old"), "{answer}\n{}", n.log());
}
/// A peer names a tip that is higher than the network can be by its listed start: the log of the node says why it does not follow
#[test]
fn a_node_says_that_a_chain_is_too_high_for_it() {
    let url = names(&"ab".repeat(32), 5000);
    let d = Dir::new("too-high");
    let dir = d.0.join("n");
    std::fs::create_dir_all(&dir).unwrap();
    std::fs::write(dir.join("rules.json"), rules().to_string()).unwrap();
    let start = (std::time::SystemTime::now().duration_since(std::time::UNIX_EPOCH).unwrap().as_millis() as i64).to_string();
    let n = Node::known(&d, free_port(), &dir, &Key::throwaway(), &[], None, &[("mine", "0"), ("discovery", "0"), ("p2p-encryption", "off"), ("peers", &url), (jj_core::join::FROM_GENESIS, "1"), ("start-time", &start)]);
    until("the line", 40, || n.log().contains("CHAIN NOT FOLLOWED"));
    assert!(n.log().contains(&format!("{url} names a tip at height 5000, this node is at 0")) && n.log().contains(&start), "{}", n.log());
}
/// A proxy before the operator's own peer answers everything itself: that is said, and the peer stays
#[test]
fn a_wrong_answer_in_plain_does_not_cost_the_operators_peer() {
    let proxy = std::net::TcpListener::bind("127.0.0.1:0").unwrap();
    let url = format!("http://{}", proxy.local_addr().unwrap());
    std::thread::spawn(move || for mut s in proxy.incoming().flatten() {
        let mut line = String::new();
        let _ = std::io::BufRead::read_line(&mut std::io::BufReader::new(&s), &mut line);
        let (code, v) = if line.contains(" /p2p ") { (404, "{}") } else { (200, r#"{"error":"down"}"#) };
        let _ = write!(s, "HTTP/1.1 {code} X\r\ncontent-type: application/json\r\ncontent-length: {}\r\nconnection: close\r\n\r\n{v}", v.len());
    });
    let d = Dir::new("proxy");
    let dir = d.0.join("n");
    std::fs::create_dir_all(&dir).unwrap();
    std::fs::write(dir.join("rules.json"), rules().to_string()).unwrap();
    let n = Node::known(&d, free_port(), &dir, &Key::throwaway(), &[], None, &[("mine", "0"), ("discovery", "0"), ("peers", &url), (jj_core::join::FROM_GENESIS, "1")]);
    until("the line", 40, || n.log().contains(&format!("PEER WARNING: {url} shows other rules (other network)")));
    // the next look comes after 15 s
    std::thread::sleep(Duration::from_secs(17));
    assert!(n.get("/peers") == Some(json!([url])) && !n.log().contains("PEER REMOVED") && n.log().matches("shows other rules").count() == 1, "{}", n.log());
}
/// A node with a chain compares the listed start with its own first block, at its start
#[test]
fn a_wrong_start_in_the_list_shows_itself_at_the_next_start() {
    let d = Dir::new("start-wrong");
    let dir = d.0.join("n");
    std::fs::create_dir_all(&dir).unwrap();
    std::fs::write(dir.join("rules.json"), rules().to_string()).unwrap();
    let start = |time: Option<&str>, mine: &str| {
        let mut options = vec![("mine", mine), ("discovery", "0"), (jj_core::join::FROM_GENESIS, "1")];
        if let Some(t) = time { options.push(("start-time", t)); }
        Node::known(&d, free_port(), &dir, &Key::throwaway(), &[], None, &options)
    };
    let n = start(None, "1");
    until("it has blocks", 60, || n.height() >= 2);
    let first = n.chain()[0]["zaman"].as_i64().unwrap();
    drop(n);
    for (time, differs) in [(first, false), (first + 1, true)] {
        let n = start(Some(&time.to_string()), "0");
        until("it answers", 30, || n.height() >= 2);
        assert_eq!(n.log().contains("START TIME DIFFERS"), differs, "{}", n.log());
    }
}
/// A node that followed X's chain before there was a checkpoint: it gets A's chain, leaves X's, and says so. The statement about the verified part of the
/// chain file (src/verified.rs) follows when the branch leaves the file
#[test]
fn a_node_on_another_branch_leaves_it_loudly_when_the_checkpoint_comes() {
    let (chain, statement, log) = leaves("leaves", rules());
    let part = &chain[..statement["bytes"].as_u64().unwrap() as usize];
    assert_eq!(statement["sha256"], json!(jj_core::chain::sha(part)), "it speaks of the file without the branch");
    let (all, known) = (chain.lines().count(), part.lines().count());
    assert!(known > 0 && log.contains(&format!("the first {known} lines were verified by this node before")) && log.contains(&format!("{all} lines read, the proof of work of {} blocks computed", all - known)), "{all} {known} {log}");
}
/// returns the chain file and the statement as the first run left them, and the log of the next one
fn leaves(name: &str, rules: Value) -> (String, Value, String) {
    let d = Dir::new(name);
    let miner = |port: u16, rate: &str| {
        let dir = d.0.join(port.to_string());
        std::fs::create_dir_all(&dir).unwrap();
        std::fs::write(dir.join("rules.json"), rules.to_string()).unwrap();
        let mut c = Command::new(env!("CARGO_BIN_EXE_jjnet"));
        c.args(["node", "--discovery", "0", "--rate", rate, "--port", &port.to_string(), "--data"]).arg(&dir);
        Node::start(c, port, &d)
    };
    // X stops at a few blocks; A goes on to more, but no faster than another node verifies them
    let x = miner(free_port(), "6");
    until("X has blocks", 60, || x.height() >= 3);
    let xdir = d.0.join(x.port.to_string());
    drop(x);
    let foreign: Vec<String> = std::fs::read_to_string(xdir.join("zincir.jsonl")).unwrap().lines().map(String::from).collect();
    let a = miner(free_port(), "6");
    let n = foreign.len() as i64;
    until("A has more blocks", 120, || a.height() >= n + 4);
    let block = a.chain()[n as usize + 2].clone();
    let k = Key::throwaway();
    let file = k.file(&checkpoint("join-1", &rules, n + 3, id(&block), "2026-12-01"));
    let port = free_port();
    let node = Node::known(&d, port, &xdir, &k, &[&a.url()], Some(&file), &[("mine", "0")]);
    until("the checkpoint is reached", 60, || node.reached());
    let st = node.get("/status").unwrap()["entryCheckpoint"]["left"].clone();
    let name = format!("zincir.jsonl.left-1");
    assert_eq!((st["height"].as_i64(), st["after"].as_i64(), st["blocks"].as_i64(), st["file"].as_str()), (Some(n), Some(0), Some(n), Some(name.as_str())), "{st}");
    assert!(node.log().contains(&format!("BRANCH LEFT: this node followed a branch up to block {n} {}", st["tip"].as_str().unwrap())), "{}", node.log());
    drop(node);
    assert_eq!(std::fs::read_to_string(xdir.join(&name)).unwrap().lines().map(String::from).collect::<Vec<_>>(), foreign, "nothing is deleted");
    let kept = std::fs::read_to_string(xdir.join("zincir.jsonl")).unwrap();
    assert!(foreign.iter().all(|l| !kept.contains(l.as_str())));
    let statement = serde_json::from_slice(&std::fs::read(xdir.join(jj_core::verified::FILE)).unwrap()).unwrap();
    // started again: the chain file loads without a warning, and the branch is still named
    let node = Node::known(&d, port, &xdir, &k, &[&a.url()], Some(&file), &[("mine", "0")]);
    until("started again", 30, || node.reached());
    assert!(!node.log().contains("WARNING: CHAIN FILE") && !node.log().contains("BRANCH LEFT") && node.log().contains("gave up a branch at block"), "{}", node.log());
    assert_eq!(node.get("/status").unwrap()["entryCheckpoint"]["left"], st);
    let log = node.log();
    (kept, statement, log)
}
/// The explicit option: the node starts from the first block, and later starts remember it
#[test]
fn the_explicit_option_starts_without_a_checkpoint() {
    let d = Dir::new("genesis");
    let (port, dir, k) = (free_port(), d.0.join("n"), Key::throwaway());
    std::fs::create_dir_all(&dir).unwrap();
    std::fs::write(dir.join("rules.json"), rules().to_string()).unwrap();
    let mut n = Node::known(&d, port, &dir, &k, &[], None, &[("mine", "0")]);
    assert!(n.exit() == Some(3) && n.log().contains("CHECKPOINT MISSING"), "a rules file alone does not help: {}", n.log());
    drop(n);
    for options in [&[("mine", "0"), ("trust-peers-from-genesis", "1")][..], &[("mine", "0")]] {
        let n = Node::known(&d, port, &dir, &k, &[], None, options);
        until("running", 20, || n.height() == 0);
        assert!(n.log().contains("NO CHECKPOINT") && n.get("/status").unwrap().get("entryCheckpoint").is_none(), "{}", n.log());
    }
}
/// The first start writes the node's key into the folder. If the start then ends, because another program has the port, the yes of its user still counts for the next one
/// `--prober` names the prober of a new network. It goes into the rules, so a start without the option follows the same ones. Where rules are there already it has to
/// agree with them: else one start of one node would judge records by a rule of its own
#[test]
fn the_prober_of_a_new_network_stands_in_its_rules() {
    let d = Dir::new("prober");
    let (dir, port) = (d.0.join("n"), free_port());
    let (dir_text, port_text) = (dir.to_string_lossy().to_string(), port.to_string());
    let [a, b] = [1, 2].map(|n| jj_core::wallet::account_from_seed([n; 32]).address);
    let new = ["node", "--port", &port_text, "--data", &dir_text, "--network", "join-1", "--block-time", "1", "--discovery", "0", "--mine", "0"];
    // the hash of the rules that a node with these options follows
    let follows = |more: &[&str]| {
        let mut c = Command::new(env!("CARGO_BIN_EXE_jjnet"));
        c.args(new).args(more).env("JJ_DATA", &d.0).env_remove("JJ_INPUT");
        let n = Node::start(c, port, &d);
        until("the node answers", 30, || n.get("/status").is_some());
        n.get("/status").unwrap()["rulesHash"].as_str().unwrap().to_string()
    };
    // a wrong address: before there is a folder
    let (code, out) = jjnet(&[&new[..], &["--prober", &a[1..]]].concat(), &d.0);
    assert!(code == 3 && out.contains("not a JJ address") && !dir.exists(), "{code} {out}");
    let with = follows(&["--prober", &a]);
    let kept: Value = serde_json::from_str(&std::fs::read_to_string(dir.join("rules.json")).unwrap()).unwrap();
    assert_eq!((&kept["probers"], jj_core::rules::hash(&kept)), (&json!([a]), with.clone()));
    assert_eq!([follows(&[]), follows(&["--prober", &a])], [with.clone(), with], "without the option, and with it once more");
    // another one is refused, and the folder stays byte for byte; so where the rules name nobody
    let refused = |dir: &Path| {
        let before = all(dir);
        let (code, out) = jjnet(&["node", "--port", &port_text, "--data", &dir.to_string_lossy(), "--prober", &b], &d.0);
        assert!(code == 3 && out.contains(&format!("PROBER MISMATCH: the rules of this network do not name the prober {b}")) && out.contains(". Nothing was changed"), "{code} {out}");
        assert!(all(dir) == before, "something changed in {}", dir.display());
    };
    refused(&dir);
    let other = d.0.join("other");
    std::fs::create_dir_all(&other).unwrap();
    std::fs::write(other.join("rules.json"), rules().to_string()).unwrap();
    refused(&other);
    // rules that come from a peer by their hash: the same, and they are not kept
    let third = d.0.join("third");
    let (code, out) = jjnet(&["node", "--port", &port_text, "--data", &third.to_string_lossy(), "--rules-hash", &jj_core::rules::hash(&rules()), "--peers", &serves(rules()), "--prober", &b], &d.0);
    assert!(code == 3 && out.contains("PROBER MISMATCH") && !third.join("rules.json").exists() && !third.join("zincir.jsonl").exists(), "{code} {out}");
}
#[test]
fn a_yes_outlives_a_first_start_that_finds_its_port_taken() {
    let d = Dir::new("taken");
    let (dir, state, k) = (d.0.join("node"), d.0.join("state"), Key::throwaway());
    std::fs::create_dir_all(&dir).unwrap();
    std::fs::write(dir.join("rules.json"), rules().to_string()).unwrap();
    let other = std::net::TcpListener::bind("127.0.0.1:0").unwrap();
    let mut n = Node::known(&d, other.local_addr().unwrap().port(), &dir, &k, &[], None, &[("mine", "0"), ("check-entry", "1")]);
    assert_eq!(n.exit(), Some(1), "{}", n.log());
    assert!(dir.join("kimlik.json").exists() && n.log().contains("another program uses it"), "{}", n.log());
    let list = state.join(if cfg!(windows) { "JJ" } else { "jj" }).join("folders.json");
    assert_eq!(jj_core::own_folders::whose(&list, &dir), Some(jj_core::own_folders::Whose::Asked), "{}", std::fs::read_to_string(&list).unwrap());
}

/// A folder of somebody else brings a chain, and a chain means "not a first start". Whoever starts it with `--check-entry 1` gets the checks of a first start all the same
#[test]
fn a_chain_in_a_foreign_folder_does_not_skip_the_first_checks() {
    let d = Dir::new("foreign");
    let (port, dir, k) = (free_port(), d.0.join("n"), Key::throwaway());
    std::fs::create_dir_all(&dir).unwrap();
    std::fs::write(dir.join("rules.json"), rules().to_string()).unwrap();
    // a chain with one block, made by a node that was told to trust its peers; then the folder forgets that
    let n = Node::known(&d, port, &dir, &k, &[], None, &[("mine", "1"), ("trust-peers-from-genesis", "1")]);
    until("a block", 60, || n.height() > 0);
    drop(n);
    let join = dir.join("join.json");
    let trusts = std::fs::read(&join).unwrap();
    assert_eq!(serde_json::from_slice::<Value>(&trusts).unwrap()["fromGenesis"], true);
    let refused = |say: &str| {
        let mut n = Node::known(&d, port, &dir, &k, &[], None, &[("mine", "0"), ("check-entry", "1")]);
        assert!(n.exit() == Some(3) && n.log().contains("CHECKPOINT MISSING"), "{say}: {}", n.log());
    };
    // whoever made the folder can write into its join.json what they like: that it was decided to start without a checkpoint, or a checkpoint of their own
    refused("the folder says that peers are trusted");
    let invented = |h: i64| json!({ "checkpoint": { "height": h, "hash": "b".repeat(64) }, "fromGenesis": true, "node": { "port": port.to_string() } }).to_string();
    for h in [1, 2_000_000] { std::fs::write(&join, invented(h)).unwrap(); refused("the folder names a checkpoint"); }
    std::fs::remove_file(&join).unwrap();
    refused("the folder says nothing");
    // next to a signed one the invented one does not count either, although it is higher; and it is not kept
    std::fs::write(&join, invented(2_000_000)).unwrap();
    let file = k.file(&checkpoint("join-1", &rules(), 1_000_000, &"a".repeat(64), "2026-12-01"));
    let n = Node::known(&d, port, &dir, &k, &[], Some(&file), &[("mine", "0"), ("check-entry", "1")]);
    until("running", 20, || n.height() > 0);
    assert!(n.log().contains("entry checkpoint 1000000 ") && !n.log().contains("2000000"), "{}", n.log());
    drop(n);
    let kept: Value = serde_json::from_slice(&std::fs::read(&join).unwrap()).unwrap();
    assert!(kept["checkpoint"]["height"] == 1_000_000 && kept["fromGenesis"] == false && kept["node"]["port"] == port.to_string(), "{kept}");
    // its own user starts it as before
    std::fs::write(&join, &trusts).unwrap();
    let n = Node::known(&d, port, &dir, &k, &[], None, &[("mine", "0")]);
    until("running", 20, || n.height() > 0);
}
/// a new network gets no key of jjnet 0.2, and rules with one of them start nothing
#[test]
fn a_network_starts_only_without_the_keys_of_jjnet_0_2() {
    let d = Dir::new("three");
    let start = |dir: &Path, more: &[&str]| {
        let port = free_port().to_string();
        let mut c = Command::new(env!("CARGO_BIN_EXE_jjnet"));
        c.args(["node", "--port", &port, "--discovery", "0", "--mine", "0", "--data"]).arg(dir).args(more).stdin(Stdio::null()).stdout(Stdio::piped()).stderr(Stdio::null());
        c
    };
    let refused = |c: &mut Command, why: &str| { let o = ends(c); let t = String::from_utf8_lossy(&o.stdout).into_owned(); assert!(o.status.code() == Some(3) && t.contains("RULES INVALID") && t.contains(why), "{t}"); };
    // a new network from the options
    let made = d.0.join("made");
    let mut p = start(&made, &["--network", "three-1", "--block-time", "1"]).spawn().unwrap();
    let t = Instant::now();
    while !made.join("rules.json").exists() && t.elapsed() < Duration::from_secs(20) { std::thread::sleep(Duration::from_millis(50)); }
    std::thread::sleep(Duration::from_millis(500));
    let runs = p.try_wait().unwrap().is_none();
    let _ = p.kill(); let _ = p.wait();
    assert!(runs, "the new network runs");
    let r: Value = serde_json::from_slice(&std::fs::read(made.join("rules.json")).unwrap()).unwrap();
    const OLD: [&str; 18] = ["timedHeight", "timeHeight", "strictBlockHeight", "blockLimitHeight", "feeHeight", "networkSigHeight", "transferHeight", "nameCommitHeight", "finalityMembers", "finalityMin", "finalityV2Height", "finalityV2Start", "scoreHeight", "proberSetHeight", "proberRecordHeight", "randomxHeight", "difficulty", "initialWork"];
    for k in OLD { assert!(r.get(k).is_none(), "{k}"); }
    for k in OLD {
        let dir = d.0.join(k);
        std::fs::create_dir_all(&dir).unwrap();
        let mut old = r.clone();
        old[k] = json!(1);
        std::fs::write(dir.join("rules.json"), old.to_string()).unwrap();
        refused(&mut start(&dir, &[]), &format!("these rules are of a network of jjnet 0.2 (they have {k})"));
    }
}
/// `finality-halt.json` can hold a decision, and the block in it limits the chain like a checkpoint. In a folder of somebody else it is not our decision
#[test]
fn a_decided_halt_in_a_foreign_folder_decides_nothing() {
    let d = Dir::new("halt");
    let (port, dir, k) = (free_port(), d.0.join("n"), Key::throwaway());
    let mut r = rules();
    for (n, v) in [("probers", json!([])), ("stateDepth", json!(7))] { r[n] = v; }
    std::fs::create_dir_all(&dir).unwrap();
    std::fs::write(dir.join("rules.json"), r.to_string()).unwrap();
    std::fs::write(dir.join("finality-halt.json"), json!({ "reason": "conflicting finals", "fork": 3, "time": 5, "resolved": "c".repeat(64) }).to_string()).unwrap();
    let file = k.file(&checkpoint("join-1", &r, 1_000_000, &"a".repeat(64), "2026-12-01"));
    let follows = format!("following only chains with block {}", "c".repeat(12));
    for (foreign, more) in [(true, vec![("mine", "0"), ("check-entry", "1")]), (false, vec![("mine", "0")])] {
        let n = Node::known(&d, port, &dir, &k, &[], Some(&file), &more);
        until("started", 20, || n.log().contains("stored halt, not decided") || n.log().contains(&follows));
        assert_eq!((n.log().contains(&follows), n.log().contains("does not count (--check-entry)")), (!foreign, foreign), "{}", n.log());
    }
}
