// A block whose height is written `4.0`, between running nodes: whoever is offered it, in a heavier chain or alone, refuses it, stays up and goes on
// with the chain it has. The peer that offers it is a stand-in, because no node takes such a block. Two real nodes on free ports of 127.0.0.1, for some
// seconds. The rules themselves: tests/number_forms.rs.
// Run: cargo test --release --test number_forms_nodes
#[path = "common/net.rs"]
mod net;
use jj_core::chain::{block_hash, rx_blob, rx_enough, Chain, Config};
use jj_core::client::{get_json, request};
use serde_json::{json, Value};
use std::collections::HashMap;
use std::io::{BufRead, BufReader, Write};
use std::net::TcpListener;
use std::process::{Child, Command, Stdio};
use std::sync::atomic::{AtomicUsize, Ordering};
use std::sync::Arc;
use std::time::{Duration, Instant};

fn numbers() -> Value { json!({ "blockTime": 60_000, "randomxInitialWork": 2 }) }
/// a chain with the real proof of work, as the nodes have it
fn chain() -> Chain { Chain::new_(Config::from_rules(&net::rules(numbers()))) }
/// the proof of work of a block, also of one that no chain would take
fn find(z: &Chain, b: &mut Value) {
    b.as_object_mut().unwrap().remove("hash");
    let (key, work) = (z.rx_key("", 1).expect("the first key"), b["is"].as_i64().unwrap());
    b["nonce"] = json!((0u32..).find(|n| rx_enough(&z.rx_value(&key, &rx_blob(b, false, *n), false), work)).unwrap());
    b["hash"] = json!(block_hash(b));
}
/// `n` blocks, a minute apart; the height of the fourth is written `4.0` if `spelled`, and the ones after it stand on that one
fn blocks(n: i64, spelled: bool) -> Vec<Value> {
    let (mut z, mut below) = (chain(), net::root());
    (1..=n).map(|h| {
        let (mut b, _) = z.candidate("m", 0, 0);
        b["zaman"] = json!(1_700_000_000_000i64 + h * 60_000);
        find(&z, &mut b);
        z.add_block(&b, i64::MAX).unwrap();
        // no chain takes such a block, so its branch is made of copies of the good one's blocks
        if spelled && h >= 4 {
            b["onceki"] = json!(below);
            if h == 4 { b["yukseklik"] = json!(4.0); }
            find(&z, &mut b);
        }
        below = id(&b).to_string();
        b
    }).collect()
}
fn id(b: &Value) -> &str { b["hash"].as_str().unwrap() }

/// A peer that names the last of `chain` as its tip and gives its blocks one by one; how often it gave the one with the hash `counted`
fn stand_in(chain: &[Value], counted: &str) -> (String, Arc<AtomicUsize>) {
    let l = TcpListener::bind("127.0.0.1:0").unwrap();
    let (url, given) = (format!("http://{}", l.local_addr().unwrap()), Arc::new(AtomicUsize::new(0)));
    let mut answers: HashMap<String, String> = chain.iter().map(|b| (format!("/block/{}", id(b)), b.to_string())).collect();
    answers.insert("/tip".into(), json!({ "tepe": id(chain.last().unwrap()), "yukseklik": chain.len() }).to_string());
    answers.insert("/rules".into(), net::rules(numbers()).to_string());
    let (answers, counted, count) = (Arc::new(answers), format!("/block/{counted}"), given.clone());
    std::thread::spawn(move || for mut s in l.incoming().flatten() {
        let (answers, counted, count) = (answers.clone(), counted.clone(), count.clone());
        std::thread::spawn(move || {
            let mut line = String::new();
            let _ = BufReader::new(s.try_clone().unwrap()).read_line(&mut line);
            let path = line.split(' ').nth(1).unwrap_or("");
            let _ = match answers.get(path) {
                Some(a) => write!(s, "HTTP/1.1 200 OK\r\ncontent-type: application/json\r\ncontent-length: {}\r\nconnection: close\r\n\r\n{a}", a.len()),
                None => write!(s, "HTTP/1.1 404 Not Found\r\ncontent-length: 0\r\nconnection: close\r\n\r\n"),
            };
            if path == counted { count.fetch_add(1, Ordering::SeqCst); }
        });
    });
    (url, given)
}
struct Node(Child);
impl Drop for Node { fn drop(&mut self) { let _ = self.0.kill(); let _ = self.0.wait(); } }
fn until(what: &str, f: impl Fn() -> bool) { let t = Instant::now(); while !f() { assert!(t.elapsed().as_secs() < 90, "waited 90 s for: {what}"); std::thread::sleep(Duration::from_millis(100)); } }

#[test]
fn a_block_in_another_spelling_is_refused_and_the_node_goes_on() {
    let (good, bad) = (blocks(8, false), blocks(12, true));
    assert_eq!(good[..3], bad[..3], "the two chains part at block 4");
    assert!(bad[3].to_string().contains("\"yukseklik\":4.0,"));
    // the spelling is all that is wrong with it: the same blocks with a plain 4 are good
    let mut z = chain();
    for b in &good { assert_eq!(z.add_block(b, i64::MAX), Ok(())); }
    assert_eq!((z.add_block(&bad[3], i64::MAX), z.add_block(&bad[4], i64::MAX)), (Err("height"), Err("unknown-parent")));

    let dir = std::env::temp_dir().join(format!("jj-number-forms-{}", std::process::id()));
    let _ = std::fs::remove_dir_all(&dir);
    let free = || (0..).map(|i| 22_000 + (std::process::id() % 400) as u16 * 2 + i * 23 % 900).find(|p| [*p, p + 10].iter().all(|p| TcpListener::bind(("127.0.0.1", *p)).is_ok())).unwrap();
    // both begin with seven blocks of the good chain
    let start = |name: &str, peers: &str| {
        let (d, port) = (dir.join(name), free());
        std::fs::create_dir_all(&d).unwrap();
        std::fs::write(d.join("rules.json"), net::rules(numbers()).to_string()).unwrap();
        std::fs::write(d.join("zincir.jsonl"), good[..7].iter().map(|b| format!("{b}\n")).collect::<String>()).unwrap();
        let log = std::fs::File::create(dir.join(format!("{name}.log"))).unwrap();
        let mut c = Command::new(env!("CARGO_BIN_EXE_jjnet"));
        c.args(["node", "--mine", "0", "--discovery", "0", "--p2p-encryption", "off", "--peer-interval", "1", "--peers", peers, "--port", &port.to_string(), "--data"]).arg(&d);
        let node = Node(c.env("LOCALAPPDATA", &dir).env("XDG_STATE_HOME", &dir).stdin(Stdio::null()).stdout(log.try_clone().unwrap()).stderr(log).spawn().unwrap());
        let url = format!("http://127.0.0.1:{port}");
        until("the node opens", || get_json(&format!("{url}/tip")).is_some());
        (node, url)
    };
    let tip = |url: &str| get_json(&format!("{url}/tip")).and_then(|t| Some((t["yukseklik"].as_i64()?, t["tepe"].as_str()?.to_string())));
    let push = |url: &str, b: &Value| -> Value { serde_json::from_slice(&request("POST", &format!("{url}/block"), Some(&json!({ "blok": b }).to_string()), 10_000).expect("the node answers").1).unwrap() };
    let (liar, given) = stand_in(&bad, id(&bad[3]));
    let (_honest, honest) = start("honest", "");
    let (mut offered, node) = start("offered", &format!("{liar},{honest}"));
    assert_eq!(tip(&node), Some((7, id(&good[6]).to_string())));
    // in a longer, heavier chain that a peer names
    until("the peer has given the block", || given.load(Ordering::SeqCst) > 0);
    // and by itself, on a block that the node has
    assert_eq!(push(&node, &bad[3]), json!({ "sonuc": "height" }));
    assert_eq!(tip(&node), Some((7, id(&good[6]).to_string())), "it keeps the chain it has");
    // the honest chain grows, and the node follows
    assert_eq!(push(&honest, &good[7]), json!({ "sonuc": null }));
    until("the node has the next block", || tip(&node) == Some((8, id(&good[7]).to_string())));
    for b in &bad[3..] { assert!(get_json(&format!("{node}/block/{}", id(b))).map_or(true, |x| x.get("yukseklik").is_none()), "nothing of that chain is kept"); }
    assert!(offered.0.try_wait().unwrap().is_none(), "it never ended:\n{}", std::fs::read_to_string(dir.join("offered.log")).unwrap_or_default());
    drop((_honest, offered));
    let _ = std::fs::remove_dir_all(&dir);
}
