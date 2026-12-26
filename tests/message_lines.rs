// What `msg-send` and `msg-read` give to a program that reads them (src/wallet_cli/post.rs), and what they say when something goes wrong.
// Run: cargo test --release --test message_lines
// The real program runs against a small fake node that keeps mailboxes and envelopes, and can be told to misbehave. PROTOCOL.md, "Messages", is the contract.
mod common;
use common::went_well;
use jj_core::services::write_address;
use jj_core::wallet::*;
use serde_json::{json, Value};
use std::collections::HashMap;
use std::io::{Read, Write};
use std::net::{TcpListener, TcpStream};
use std::path::PathBuf;
use std::process::{Command, Stdio};
use std::sync::{Arc, Mutex};

const PASSWORD: &str = "throwaway password";
fn now() -> i64 { std::time::SystemTime::now().duration_since(std::time::UNIX_EPOCH).unwrap().as_millis() as i64 }

/// `envelope`: what a posted envelope gets for an answer. None: it goes away without a word. `keeps`: whether it is stored
struct Fake { boxes: HashMap<String, Value>, envelopes: HashMap<String, Vec<Value>>, takes_boxes: bool, keeps: bool, answer: Option<Value>, network: Option<&'static str>, posted: usize }
type Shared = Arc<Mutex<Fake>>;
fn serve(mut s: TcpStream, f: &Shared) -> Option<()> {
    let (mut raw, mut part) = (Vec::new(), [0u8; 8192]);
    let (head, body) = loop {
        let n = s.read(&mut part).ok()?;
        if n == 0 { return None; }
        raw.extend_from_slice(&part[..n]);
        let Some(end) = raw.windows(4).position(|w| w == b"\r\n\r\n") else { continue };
        let head = String::from_utf8_lossy(&raw[..end]).to_string();
        let length: usize = head.lines().find_map(|l| l.strip_prefix("Content-Length: "))?.parse().ok()?;
        if raw.len() >= end + 4 + length { break (head, raw[end + 4..].to_vec()); }
    };
    let (post, path) = (head.starts_with("POST"), head.split_whitespace().nth(1)?.to_string());
    let b: Value = serde_json::from_slice(&body).unwrap_or(Value::Null);
    let mut f = f.lock().unwrap();
    let (code, reply) = match path.as_str() {
        "/rules" => (200, match f.network { Some(n) => json!({ "network": n }), None => json!({}) }),
        "/mailbox-of" if post => { if f.takes_boxes { let owner = jj_core::services::verify_mailbox_manifest(&b["beyan"]).unwrap().0; f.boxes.insert(owner, b["beyan"].clone()); } (200, json!({ "tamam": f.takes_boxes })) }
        "/envelope" if post => {
            f.posted += 1;
            if f.keeps { f.envelopes.entry(b["etiket"].as_str()?.into()).or_default().push(b["zarf"].clone()); }
            (200, f.answer.clone()?)
        }
        "/name/friend" => (200, json!({ "sahip": f.boxes.keys().next() })),
        p => match (p.strip_prefix("/mailbox-of/"), p.strip_prefix("/envelope/")) {
            (Some(a), _) => f.boxes.get(a).map_or((404, json!({ "hata": "none" })), |m| (200, m.clone())),
            (_, Some(t)) => (200, json!(f.envelopes.get(t).cloned().unwrap_or_default())),
            _ => (200, json!([])),
        },
    };
    let reply = reply.to_string();
    s.write_all(format!("HTTP/1.0 {} OK\r\nContent-Length: {}\r\n\r\n{}", code, reply.len(), reply).as_bytes()).ok()
}
struct Net { dir: PathBuf, node: String, fake: Shared }
impl Drop for Net { fn drop(&mut self) { let _ = std::fs::remove_dir_all(&self.dir); } }
struct Wallet { file: PathBuf, seed: [u8; 64], address: String }
impl Wallet { fn jj(&self) -> String { write_address(&self.address).unwrap() } }
fn net(name: &str) -> (Net, Wallet, Wallet) {
    let dir = std::env::temp_dir().join(format!("jj-message-lines-{}-{}", name, std::process::id()));
    std::fs::create_dir_all(&dir).unwrap();
    let wallet = |n: &str| {
        let words = new_mnemonic();
        let file = dir.join(n);
        std::fs::write(&file, write_keystore(&words, PASSWORD, 1).unwrap().to_string()).unwrap();
        Wallet { file, seed: seed(&words, ""), address: account(&seed(&words, ""), 0).address }
    };
    let (a, b) = (wallet("a.json"), wallet("b.json"));
    let fake: Shared = Arc::new(Mutex::new(Fake { boxes: Default::default(), envelopes: Default::default(), takes_boxes: true, keeps: true, answer: Some(json!({ "tamam": true })), network: None, posted: 0 }));
    let listener = TcpListener::bind("127.0.0.1:0").unwrap();
    let node = format!("http://{}", listener.local_addr().unwrap());
    let shared = fake.clone();
    std::thread::spawn(move || for s in listener.incoming().flatten() { let _ = serve(s, &shared); });
    (Net { dir, node, fake }, a, b)
}
/// how it ended, the lines on stdout, stderr
type Out = (bool, Vec<String>, String);
impl Net {
    fn with(&self, w: &Wallet, words: &[&str], options: &[(&str, &str)], password: &str) -> Out {
        let mut o = json!({ "node": self.node, "keystore": w.file.to_string_lossy() });
        for (k, v) in options { o[*k] = json!(v); }
        let mut p = Command::new(env!("CARGO_BIN_EXE_jjnet")).env("JJ_DATA", &self.dir).env("JJ_INPUT", "json").stdin(Stdio::piped()).stdout(Stdio::piped()).stderr(Stdio::piped()).spawn().unwrap();
        p.stdin.take().unwrap().write_all(json!({ "parola": password, "kalan": words, "sec": o }).to_string().as_bytes()).unwrap();
        let o = p.wait_with_output().unwrap();
        (went_well(o.status), String::from_utf8(o.stdout).unwrap().lines().map(String::from).collect(), String::from_utf8_lossy(&o.stderr).into())
    }
    /// one object for a program
    fn send(&self, w: &Wallet, to: &str, text: &str) -> Value { self.one(self.with(w, &["msg-send", to, text], &[("as", "json")], PASSWORD)) }
    fn one(&self, o: Out) -> Value {
        assert_eq!(o.1.len(), 1, "{:?} {}", o.1, o.2);
        let v: Value = serde_json::from_str(&o.1[0]).unwrap();
        assert_eq!(o.0, v["hata"].is_null(), "{v} {}", o.2);
        v
    }
    fn read(&self, w: &Wallet) -> Value { self.one(self.with(w, &["msg-read"], &[("as", "lines")], PASSWORD)) }
    fn fake(&self) -> std::sync::MutexGuard<'_, Fake> { self.fake.lock().unwrap() }
}

#[test]
fn a_program_sends_and_reads() {
    let (n, a, b) = net("both");
    let r = n.read(&b);
    assert_eq!((&r["mesajlar"], &r["son"], &r["adres"], &r["kutu"], &r["gosterilmeyen"], &r["gidenEksik"], &r["dahaVar"]), (&json!([]), &json!(true), &json!(b.address), &json!("yeni"), &json!([]), &json!(false), &json!(false)));
    assert!(r["enCok"].as_u64().unwrap() > 8_000);
    let before = now();
    let sent = n.send(&a, &b.jj(), "hello\nb");
    assert!(sent["tamam"] == true && sent["kopya"] == true && sent["alici"] == b.address.as_str() && sent["kutu"] == "yeni" && (before..=now()).contains(&sent["zaman"].as_i64().unwrap()), "{sent}");
    // the own side: the copy, with the id that sending named
    let own = n.read(&a)["mesajlar"].clone();
    let gecici = own[0]["gecici"].as_str().unwrap().to_string();
    assert_eq!(own, json!([{ "id": sent["id"], "gecici": gecici, "yon": "giden", "kisi": b.address, "kisiJj": b.jj(), "kisiAd": "", "metin": "hello\nb", "zaman": sent["zaman"], "imzaTamam": true, "imzaTuru": "hesap" }]));
    let theirs = n.read(&b)["mesajlar"].clone();
    assert_eq!((theirs.as_array().unwrap().len(), &theirs[0]["yon"], &theirs[0]["kisi"], &theirs[0]["metin"], &theirs[0]["zaman"]), (1, &json!("gelen"), &json!(a.address), &json!("hello\nb"), &sent["zaman"]));
    assert_ne!((&theirs[0]["id"], &theirs[0]["gecici"]), (&own[0]["id"], &own[0]["gecici"]));
    // to the own address: one envelope, no copy (the address also in its other form)
    let posted = n.fake().posted;
    let note = n.send(&a, &a.address, "note");
    assert_eq!((&note["tamam"], &note["kopya"], &note["id"], n.fake().posted), (&json!(true), &json!(false), &Value::Null, posted + 1));
    let l = n.read(&a)["mesajlar"].clone();
    assert_eq!((&l[0]["metin"], &l[0]["yon"], &l[0]["kisi"]), (&json!("note"), &json!("giden"), &json!(a.address)));
    // for people, and in the form of the window of today, which knows nothing of copies
    let (ok, out, _) = n.with(&a, &["msg-read"], &[], PASSWORD);
    assert!(ok && out.iter().any(|l| l.contains(&format!("  to {}", &b.jj()[..5])) && l.contains(&b.jj())), "{out:?}");
    let (_, out, _) = n.with(&a, &["msg-read"], &[("as", "json")], PASSWORD);
    let l: Vec<Value> = serde_json::from_str(out.last().unwrap()).unwrap();
    assert_eq!((l.len(), &l[0]["metin"], &l[0]["kimden"], &l[0]["imzaTamam"]), (1, &json!("note"), &json!(a.address), &json!(true)));
}

/// The codes stand in the contract, and each says whether something can have gone out. The program shows it to its user in those words
#[test]
fn a_program_is_told_why_not() {
    let (n, a, b) = net("codes");
    let to = b.jj();
    let code = |v: Value| { assert!(v["tamam"] == false, "{v}"); v["hata"].as_str().unwrap().to_string() };
    assert_eq!(code(n.send(&a, &to, "x")), "kutu-yok", "b has none yet");
    n.read(&b);
    for name in ["friend", "friend.jj", "x.eth", "", &to[..to.len() - 1]] { assert_eq!(code(n.send(&a, name, "x")), "adres", "{name}"); }
    let long = n.send(&a, &to, &"x".repeat(12_000));
    assert!(long["enCok"].as_u64().unwrap() > 8_000);
    assert_eq!(code(long), "uzun");
    let send = |options: &[(&str, &str)], password: &str| code(n.one(n.with(&a, &["msg-send", &to, "x"], &[options, &[("as", "json")]].concat(), password)));
    assert_eq!(send(&[], "another password"), "parola");
    assert_eq!(send(&[("keystore", "none.json")], PASSWORD), "kasa");
    assert_eq!(send(&[("expect-network", "jj-x")], PASSWORD), "ag");
    assert_eq!(send(&[("node", "http://127.0.0.1:1")], PASSWORD), "dugum");
    n.fake().network = Some("jj-other");
    assert_eq!(send(&[], PASSWORD), "ag", "the keystore is for the chain without a name");
    n.fake().network = None;
    assert_eq!(n.fake().posted, 0);
    n.fake().keeps = false;
    assert_eq!(send(&[], PASSWORD), "dolu", "it says yes and does not keep it");
    n.fake().answer = Some(json!({ "hata": "full" }));
    assert_eq!(send(&[], PASSWORD), "ret");
    n.fake().answer = None;
    assert_eq!(send(&[], PASSWORD), "bilinmiyor");
    assert_eq!(n.fake().posted, 3, "and no copy of any of them");
    n.fake().keeps = true;
    assert!(n.send(&a, &to, "the answer was lost, the message was not")["tamam"] == true);
    // for people: the reason of the node, and what is not known is said as today
    n.fake().answer = Some(json!({ "hata": "full" }));
    assert!(n.with(&a, &["msg-send", &to, "x"], &[], PASSWORD).2.contains("node rejected the message: \"full\""));
    n.fake().answer = Some(json!({ "tamam": true }));
    n.fake().keeps = false;
    assert!(n.with(&a, &["msg-send", &to, "x"], &[], PASSWORD).2.contains("ERROR: NOT KNOWN: "));
    // a reading that failed is not an empty one
    for (options, password, c) in [(vec![], "another password", "parola"), (vec![("node", "http://127.0.0.1:1")], PASSWORD, "dugum")] {
        assert_eq!(n.one(n.with(&a, &["msg-read"], &[options, vec![("as", "lines")]].concat(), password)), json!({ "hata": c }));
    }
}

/// Whoever did not open the wallet for two epochs: others go on writing to the key that is still published
#[test]
fn the_published_mailbox_is_read_however_old() {
    let (n, a, b) = net("old");
    let (epoch, day) = (epoch_of(now(), EPOCH_MS), now() / DAY_MS);
    let old = derive_epoch_mailbox(&b.seed, 0, epoch - 5).1;
    let h = account(&b.seed, 0);
    // its version is later than this computer's clock
    let ahead = now() + 40 * DAY_MS;
    let put_back = || n.fake().boxes.insert(b.address.clone(), mailbox_manifest_caps(&h, &old, ahead, &OWN_CAPS));
    put_back();
    assert!(n.send(&a, &b.jj(), "still there?")["tamam"] == true);
    assert_eq!(n.fake().envelopes[&message_tag(&old, day)].len(), 1);
    // the node does not take the new one: messages still arrive, and that is said
    n.fake().takes_boxes = false;
    let r = n.read(&b);
    assert_eq!((&r["kutu"], &r["mesajlar"][0]["metin"], &r["mesajlar"][0]["imzaTamam"]), (&json!("eski"), &json!("still there?"), &json!(true)));
    let o = n.with(&b, &["mailbox-open"], &[], PASSWORD);
    assert!(!o.0 && o.2.contains("it is not open"), "{o:?}");
    n.fake().takes_boxes = true;
    let r = n.read(&b);
    assert_eq!((&r["kutu"], &r["mesajlar"][0]["metin"]), (&json!("yeni"), &json!("still there?")));
    // and it is there at the next reading too, when the old key is no longer published: the new manifest names its epoch
    let r = n.read(&b);
    assert_eq!((&r["kutu"], &r["mesajlar"][0]["metin"]), (&json!("yeni"), &json!("still there?")));
    let m = n.fake().boxes[&b.address].clone();
    let before = |m: &Value| serde_json::from_str::<Value>(m["govde"].as_str().unwrap()).unwrap()["onceki"].clone();
    assert_eq!(before(&m), json!([epoch - 5]));
    assert!(jj_core::services::verify_mailbox_manifest(&m).unwrap().1 > ahead, "a node takes a later one only");
    // a renewal soon after that one names both; the nodes keep nothing for longer than 30 days, so then the old one is left out
    let last = derive_epoch_mailbox(&b.seed, 0, epoch - 1).1;
    for (age, names, count) in [(DAY_MS, json!([epoch - 1, epoch - 5]), 1), (31 * DAY_MS, json!([epoch - 1]), 0)] {
        n.fake().boxes.insert(b.address.clone(), mailbox_manifest_after(&h, &last, now() - age, &OWN_CAPS, &[epoch - 5]));
        assert_eq!(n.read(&b)["mesajlar"].as_array().unwrap().len(), count);
        assert_eq!(before(&n.fake().boxes[&b.address]), names);
    }
    // nobody can write to an account whose first announcement was not taken
    n.fake().takes_boxes = false;
    n.fake().boxes.clear();
    assert_eq!(n.read(&b)["kutu"], "yok");
    assert!(n.with(&b, &["msg-read"], &[], PASSWORD).2.contains("Nobody can write to you"));
}
