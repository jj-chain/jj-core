// What `msg-send` and `msg-read` give to a program that reads them (src/wallet_cli/post.rs), and what they say when something goes wrong.
// Run: cargo test --release --test message_lines
// The real program runs against a small fake node that keeps mailboxes and envelopes, and can be told to misbehave. PROTOCOL.md, "Messages", is the contract.
mod common;
use common::went_well;
use jj_core::services::{mailbox_replaces, verify_mailbox_manifest, write_address};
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

/// `clock`: what its own clock says. `peers`: how far those of its peers are from it, if that is much. `older`: it says that in /status only. `accounts`: so many balances /status has. `silent`: paths that go unanswered once each; `silent_after_box`: these are added when it is given a
/// mailbox. `envelope`: what a posted envelope gets for an answer. None: it goes away without a word. `keeps`: whether it is stored
struct Fake { boxes: HashMap<String, Value>, envelopes: HashMap<String, Vec<Value>>, takes_boxes: bool, keeps: bool, answer: Option<Value>, status: u16, silent: Vec<String>, silent_after_box: Vec<String>, clock: Option<i64>, peers: Option<i64>, older: bool, accounts: usize, network: Option<&'static str>, posted: usize, name: Option<&'static str> }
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
    // each path in the list goes unanswered once
    if let Some(i) = f.silent.iter().position(|p| *p == path) { f.silent.remove(i); return None; }
    let (code, reply) = match path.as_str() {
        "/time" => (200, { let mut o = json!({ "saat": f.clock.unwrap_or_else(now) }); if !f.older { o["needed"] = json!(f.peers); } o }),
        "/status" => (200, { let mut o = json!({ "bakiye": vec!["a".repeat(100); f.accounts] }); if let Some(n) = f.peers { o["clockWarning"] = json!({ "needed": n }); } o }),
        "/rules" => (200, match f.network { Some(n) => json!({ "network": n }), None => json!({}) }),
        "/mailbox-of" if post => { let more = f.silent_after_box.clone(); f.silent.extend(more); if f.takes_boxes { let (owner, version) = verify_mailbox_manifest(&b["beyan"]).unwrap(); if mailbox_replaces(f.boxes.get(&owner).map(|m| verify_mailbox_manifest(m).unwrap().1), version) { f.boxes.insert(owner, b["beyan"].clone()); } } (200, json!({ "tamam": f.takes_boxes })) }
        "/envelope" if post => {
            f.posted += 1;
            if f.keeps { f.envelopes.entry(b["etiket"].as_str()?.into()).or_default().push(b["zarf"].clone()); }
            (f.status, f.answer.clone()?)
        }
        "/name/friend" => (200, json!({ "sahip": f.boxes.keys().next() })),
        p if p.starts_with("/names/") && f.name.is_some() => (200, json!([f.name])),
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
    let fake: Shared = Arc::new(Mutex::new(Fake { boxes: Default::default(), envelopes: Default::default(), takes_boxes: true, keeps: true, answer: Some(json!({ "tamam": true })), status: 200, silent: vec![], silent_after_box: vec![], clock: None, peers: None, older: false, accounts: 0, network: None, posted: 0, name: None }));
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
    assert_eq!(r["enCok"], 9_215);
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
    assert_eq!(theirs[0]["id"].as_str().map(|i| i.len()), Some(32));
    // to the own address: one envelope, no copy (the address also in its other form)
    let posted = n.fake().posted;
    let note = n.send(&a, &a.address, "note");
    assert_eq!((&note["tamam"], &note["kopya"], n.fake().posted), (&json!(true), &json!(false), posted + 1));
    let l = n.read(&a)["mesajlar"].clone();
    assert_eq!((&l[0]["metin"], &l[0]["yon"], &l[0]["kisi"], &l[0]["id"]), (&json!("note"), &json!("giden"), &json!(a.address), &note["id"]));
    // for people, and in the form of the window of today, which knows nothing of copies
    let (ok, out, _) = n.with(&a, &["msg-read"], &[], PASSWORD);
    assert!(ok && out.iter().any(|l| l.contains(&format!("  to {}", &b.jj()[..5])) && l.contains(&b.jj())), "{out:?}");
    let (_, out, _) = n.with(&a, &["msg-read"], &[("as", "json")], PASSWORD);
    let l: Vec<Value> = serde_json::from_str(out.last().unwrap()).unwrap();
    assert_eq!((l.len(), &l[0]["metin"], &l[0]["kimden"], &l[0]["imzaTamam"]), (1, &json!("note"), &json!(a.address), &json!(true)));
}

/// What others can lay under a tag: the lines say of each what is proved. And whole objects of the form of the window of today
#[test]
fn a_program_is_told_what_is_proved() {
    let (n, a, b) = net("proved");
    n.read(&b);
    let (h, t) = (account(&a.seed, 0), now());
    let key = derive_epoch_mailbox(&b.seed, 0, epoch_of(t, EPOCH_MS)).1;
    let lay = |kimden: &str, konu: &str, metin: &str, zaman: i64, forged: bool| {
        let ic = json!({ "kimden": kimden, "kime": key, "konu": konu, "metin": metin, "zaman": zaman }).to_string();
        let imza = if forged { "00".repeat(64) } else { h.sign_(ic.as_bytes()) };
        let z = seal_bytes(json!({ "ic": ic, "imza": imza }).to_string().as_bytes(), &key).unwrap();
        n.fake().envelopes.entry(message_tag(&key, t / DAY_MS)).or_default().push(z.clone());
        let id = { use sha2::Digest; hex::encode(sha2::Sha256::digest(ic.as_bytes()))[..32].to_string() };
        (id, z["gecici"].clone())
    };
    let (i1, g1) = lay(&a.address, "a subject", "signed", t - 1, false);
    let (i2, g2) = lay(&a.address, "", "forged", t - 2, true);
    let (i3, g3) = lay("nobody", "", "from nobody", t - 3, false);
    // two of one time: the order goes by the id
    let mut same = [lay("nobody", "", "x", t - 4, false), lay("nobody", "", "y", t - 4, false)];
    same.sort_by(|x, y| x.0.cmp(&y.0));
    n.fake().name = Some("friend");
    let l = n.read(&b)["mesajlar"].clone();
    fn last(l: &Value, i: usize) -> String { l[4 - i]["metin"].as_str().unwrap().into() }
    let item = |id: &str, g: &Value, who: &str, jj: &str, name: &str, text: &str, time: i64, ok: bool| json!({ "id": id, "gecici": g, "yon": "gelen", "kisi": who, "kisiJj": jj, "kisiAd": name, "metin": text, "zaman": time, "imzaTamam": ok, "imzaTuru": "hesap" });
    assert_eq!(l, json!([item(&i1, &g1, &a.address, &a.jj(), "friend.jj", "a subject\nsigned", t - 1, true), item(&i2, &g2, &a.address, &a.jj(), "", "forged", t - 2, false), item(&i3, &g3, "", "", "", "from nobody", t - 3, false),
        item(&same[1].0, &same[1].1, "", "", "", &last(&l, 1), t - 4, false), item(&same[0].0, &same[0].1, "", "", "", &last(&l, 0), t - 4, false)]));
    let old = |v: Value| -> Vec<Value> { v.as_array().unwrap().clone() };
    let o = old(serde_json::from_str(n.with(&b, &["msg-read"], &[("as", "json")], PASSWORD).1.last().unwrap()).unwrap());
    let friend = format!("friend.jj ({}…{})", &a.jj()[..10], &a.jj()[a.jj().len() - 6..]);
    let old_item = |kimden: &str, jj: Value, name: &str, konu: &str, metin: &str, zaman: i64, ok: bool| json!({ "kimden": kimden, "kimdenJj": jj, "kimdenAd": name, "konu": konu, "metin": metin, "zaman": zaman, "imzaTamam": ok });
    let nobody = |text: &str, time: i64| old_item("nobody", Value::Null, "(invalid sender)", "", text, time, false);
    assert_eq!(json!(o), json!([nobody(&last(&l, 0), t - 4), nobody(&last(&l, 1), t - 4), nobody("from nobody", t - 3),
        old_item(&a.address, json!(a.jj()), &friend, "", "forged", t - 2, false), old_item(&a.address, json!(a.jj()), &friend, "a subject", "signed", t - 1, true)]));
    // the copies of the own messages are missing: that is said, and the rest is there. The old form does not ask for them
    let copy = { let k = jj_core::messages::copies_secret(&derive_epoch_mailbox(&b.seed, 0, epoch_of(now(), EPOCH_MS)).0); format!("/envelope/{}", jj_core::messages::copy_tag(&k, now() / DAY_MS, 0)) };
    n.fake().silent = vec![copy.clone()];
    assert!(n.with(&b, &["msg-read"], &[("as", "json")], PASSWORD).0);
    assert_eq!(n.fake().silent, [copy]);
    let r = n.read(&b);
    assert_eq!((&r["gidenEksik"], r["mesajlar"].as_array().unwrap().len()), (&json!(true), 5));
}

/// No answer about the own mailbox is no reason to publish a new one: only the published one knows the earlier keys
#[test]
fn a_silent_node_does_not_cost_the_earlier_keys() {
    let (n, _, b) = net("silent");
    let epoch = epoch_of(now(), EPOCH_MS);
    let (h, path) = (account(&b.seed, 0), format!("/mailbox-of/{}", b.address));
    let last = mailbox_manifest_after(&h, &derive_epoch_mailbox(&b.seed, 0, epoch - 1).1, now() - DAY_MS, &OWN_CAPS, &[epoch - 5]);
    n.fake().boxes.insert(b.address.clone(), last.clone());
    n.fake().silent = vec![path.clone(); 2];
    let r = n.read(&b);
    assert_eq!((&r["kutu"], &r["dahaVar"], &n.fake().boxes[&b.address]), (&json!("bilinmiyor"), &json!(true), &last), "the earlier keys were not asked for");
    // the window of today would take the list for all there is
    let old_form = || { let o = n.with(&b, &["msg-read"], &[("as", "json")], PASSWORD); (o.0, o.1.iter().any(|l| l.starts_with('[')), o.2.contains("cannot reach node"), o.2.contains("there may be more")) };
    n.fake().silent = vec![path.clone(); 2];
    assert_eq!(old_form(), (false, false, true, false));
    // once is asked again
    n.fake().silent = vec![path.clone()];
    assert_eq!(n.read(&b)["kutu"], "yeni");
    let before = |n: &Net| serde_json::from_str::<Value>(n.fake().boxes[&b.address]["govde"].as_str().unwrap()).unwrap();
    assert_eq!(before(&n)["onceki"], json!([epoch - 1, epoch - 5]));
    // two computers that do not agree on the epoch: no name stands there twice, and none is pushed out by that
    n.fake().boxes.insert(b.address.clone(), mailbox_manifest_after(&h, &derive_epoch_mailbox(&b.seed, 0, epoch + 1).1, now() - DAY_MS, &OWN_CAPS, &[epoch, epoch + 1, epoch, epoch - 5]));
    n.read(&b);
    assert_eq!(before(&n)["onceki"], json!([epoch + 1, epoch - 5]));
    // the first one does not say when this account was used, only in which epoch
    n.fake().boxes.clear();
    n.read(&b);
    assert_eq!(before(&n)["surum"], epoch * EPOCH_MS);
    // it has taken the new one and then says nothing: all keys were asked for
    n.fake().boxes.clear();
    n.fake().silent_after_box = vec![path.clone(); 2];
    let r = n.read(&b);
    assert_eq!((&r["kutu"], &r["dahaVar"], n.fake().boxes.len()), (&json!("bilinmiyor"), &json!(false), 1));
    n.fake().silent_after_box.clear();
    // the first day is answered, a later one is not
    let tag = |d: i64| message_tag(&derive_epoch_mailbox(&b.seed, 0, epoch).1, now() / DAY_MS - d);
    assert_eq!(old_form(), (true, true, false, false));
    n.fake().silent = vec![format!("/envelope/{}", tag(3))];
    assert_eq!(old_form(), (false, false, true, false));
    // a limit in the number is a note
    n.fake().envelopes.insert(tag(3), vec![json!({ "gecici": "" }); 200]);
    assert_eq!(old_form(), (true, true, false, true));
    // and for people
    n.fake().silent = vec![path; 2];
    let o = n.with(&b, &["mailbox-open"], &[], PASSWORD);
    assert!(!o.0 && o.2.contains("the node did not say whether it has your mailbox"), "{o:?}");
}

/// The codes stand in the contract, and each says whether something can have gone out. The program shows it to its user in those words
#[test]
fn a_program_is_told_why_not() {
    let (n, a, b) = net("codes");
    let to = b.jj();
    let code = |v: Value| { assert!(v["tamam"] == false, "{v}"); v["hata"].as_str().unwrap().to_string() };
    assert_eq!(code(n.send(&a, &to, "x")), "kutu-yok", "b has none yet");
    // the own mailbox is opened by the sending itself
    n.fake().boxes.clear();
    assert!(n.send(&a, &a.address, "a note before anything else")["tamam"] == true);
    n.fake().posted = 0;
    n.read(&b);
    for name in ["friend", "friend.jj", "x.eth", "", &to[..to.len() - 1]] { assert_eq!(code(n.send(&a, name, "x")), "adres", "{name}"); }
    let long = n.send(&a, &to, &"x".repeat(12_000));
    assert_eq!(long["enCok"], 9_215);
    assert_eq!(code(long), "uzun");
    let send = |options: &[(&str, &str)], password: &str| code(n.one(n.with(&a, &["msg-send", &to, "x"], &[options, &[("as", "json")]].concat(), password)));
    assert_eq!(send(&[], "another password"), "parola");
    assert_eq!(send(&[("keystore", "none.json")], PASSWORD), "kasa");
    assert_eq!(send(&[("expect-network", "jj-x")], PASSWORD), "ag");
    assert_eq!(send(&[("node", "http://127.0.0.1:1")], PASSWORD), "dugum");
    n.fake().network = Some("jj-other");
    assert_eq!(send(&[], PASSWORD), "ag", "the keystore is for the chain without a name");
    n.fake().network = None;
    n.fake().clock = Some(now() - 2 * 3_600_000);
    // and by such a clock no mailbox is announced: it would have the key of another time
    let own = n.fake().boxes.remove(&a.address).unwrap();
    assert_eq!(send(&[], PASSWORD), "saat");
    n.fake().clock = None;
    // the node on this computer has the same clock, and its peers another one
    n.fake().peers = Some(8 * DAY_MS);
    // however large the chain is; an older node says it in /status only
    n.fake().accounts = 25_000;
    assert_eq!(send(&[], PASSWORD), "saat");
    (n.fake().accounts, n.fake().older) = (0, true);
    assert_eq!(send(&[], PASSWORD), "saat");
    assert!(!n.fake().boxes.contains_key(&a.address));
    // it is the clock, not the node. And the days that are asked for by it are the wrong ones, so a reading is not all there is
    let o = n.with(&a, &["mailbox-open"], &[], PASSWORD);
    assert!(!o.0 && o.2.contains("the clock of this computer is not the one of the node") && !o.2.contains("did not take"), "{o:?}");
    let r = n.read(&a);
    assert_eq!((&r["kutu"], &r["dahaVar"], &r["gosterilmeyen"]), (&json!("yok"), &json!(true), &json!([])));
    let o = n.with(&a, &["msg-read"], &[("as", "json")], PASSWORD);
    assert!(!o.0 && !o.1.iter().any(|l| l.starts_with('[')) && o.2.contains("the clock of this computer"), "{o:?}");
    // a node of an older version with nothing to say about the clock: everything goes on
    n.fake().peers = None;
    assert!(n.send(&a, &a.address, "beside an older node")["tamam"] == true);
    n.fake().older = false;
    n.fake().boxes.remove(&a.address);
    n.fake().posted = 0;
    n.fake().boxes.insert(a.address.clone(), own);
    assert_eq!(n.fake().posted, 0);
    // a record that cannot be read gets a code too
    for bad in ["{\"parola\":\"x\",\"parola\":\"y\"}", "[]", "5", "{\"parola\":\"x\"}"] {
        let mut p = Command::new(env!("CARGO_BIN_EXE_jjnet")).env("JJ_DATA", &n.dir).env("JJ_INPUT", "json").stdin(Stdio::piped()).stdout(Stdio::piped()).stderr(Stdio::piped()).spawn().unwrap();
        p.stdin.take().unwrap().write_all(bad.as_bytes()).unwrap();
        let o = p.wait_with_output().unwrap();
        assert_eq!((went_well(o.status), serde_json::from_slice::<Value>(&o.stdout).unwrap()), (false, json!({ "tamam": false, "hata": "kayit" })), "{bad}");
    }
    n.fake().keeps = false;
    assert_eq!(send(&[], PASSWORD), "dolu", "it says yes and does not keep it");
    n.fake().answer = Some(json!({ "hata": "full" }));
    n.fake().status = 400;
    assert_eq!(send(&[], PASSWORD), "ret");
    // words that are not the node's, or not with its status: something on the way said them, and the node may have the message
    for (status, word) in [(400, "gateway"), (200, "full"), (502, "full"), (503, "closed")] {
        (n.fake().status, n.fake().answer) = (status, Some(json!({ "hata": word })));
        assert_ne!(send(&[], PASSWORD), "ret", "{status} {word}");
    }
    n.fake().status = 200;
    n.fake().answer = None;
    assert_eq!(send(&[], PASSWORD), "bilinmiyor");
    assert_eq!(n.fake().posted, 7, "and no copy of any of them");
    n.fake().keeps = true;
    assert!(n.send(&a, &to, "the answer was lost, the message was not")["tamam"] == true);
    // for people: the reason of the node, and what is not known is said as today
    n.fake().answer = Some(json!({ "hata": "full" }));
    n.fake().status = 400;
    assert!(n.with(&a, &["msg-send", &to, "x"], &[], PASSWORD).2.contains("node rejected the message: \"full\""));
    n.fake().answer = Some(json!({ "tamam": true }));
    n.fake().status = 200;
    n.fake().keeps = false;
    assert!(n.with(&a, &["msg-send", &to, "x"], &[], PASSWORD).2.contains("ERROR: NOT KNOWN: "));
    // a reading that failed is not an empty one
    for (options, password, c) in [(vec![], "another password", "parola"), (vec![("node", "http://127.0.0.1:1")], PASSWORD, "dugum")] {
        assert_eq!(n.one(n.with(&a, &["msg-read"], &[options, vec![("as", "lines")]].concat(), password)), json!({ "hata": c }));
    }
}

/// A session, as a window holds it: one line in, answers out
struct Session { child: std::process::Child, out: std::io::BufReader<std::process::ChildStdout>, first: Value }
impl Session {
    fn line(&mut self) -> Option<Value> {
        let mut s = String::new();
        (std::io::BufRead::read_line(&mut self.out, &mut s).unwrap() > 0).then(|| serde_json::from_str(&s).unwrap())
    }
    fn give(&mut self, v: Value) { writeln!(self.child.stdin.as_mut().unwrap(), "{v}").unwrap(); }
    fn ask(&mut self, v: Value) -> Value { self.give(v); self.line().unwrap() }
}
impl Net {
    fn session(&self, w: &Wallet, password: &str) -> Session {
        let record = json!({ "parola": password, "kalan": ["msg-room"], "sec": { "node": self.node, "keystore": w.file.to_string_lossy() } });
        let mut child = Command::new(env!("CARGO_BIN_EXE_jjnet")).env("JJ_DATA", &self.dir).env("JJ_INPUT", "json").stdin(Stdio::piped()).stdout(Stdio::piped()).stderr(Stdio::null()).spawn().unwrap();
        writeln!(child.stdin.as_mut().unwrap(), "{record}").unwrap();
        let out = std::io::BufReader::new(child.stdout.take().unwrap());
        let mut s = Session { child, out, first: Value::Null };
        s.first = s.line().unwrap();
        s
    }
}
/// Messages go both ways without the password being asked again, and the other side sees that a permitted key signed them
#[test]
fn a_session() {
    let (n, a, b) = net("session");
    n.read(&b);
    let before = now();
    let mut s = n.session(&a, PASSWORD);
    let until = s.first["biter"].as_i64().unwrap();
    assert!((before + 3_600_000..=now() + 3_600_000).contains(&until));
    assert_eq!(s.first, json!({ "tamam": true, "biter": until, "bosluk": 900_000, "enCok": 9_215, "kutu": "yeni", "adres": a.address }));
    // the one with the password and the account key is gone, and the session goes on
    let end = std::time::Instant::now() + std::time::Duration::from_secs(20);
    while s.child.try_wait().unwrap().is_none() { assert!(std::time::Instant::now() < end); std::thread::sleep(std::time::Duration::from_millis(50)); }
    let r = s.ask(json!({ "nr": 1, "is": "oku" }));
    assert_eq!((&r["to"], &r["son"], &r["mesajlar"], &r["adres"], &r["gidenEksik"], &r["dahaVar"], &r["kutu"]), (&json!(1), &json!(true), &json!([]), &json!(a.address), &json!(false), &json!(false), &json!("yeni")));
    let sent = s.ask(json!({ "nr": 2, "is": "gonder", "kime": b.address, "metin": "hello \"b\"" }));
    assert_eq!(sent, json!({ "to": 2, "tamam": true, "alici": b.address, "zaman": sent["zaman"] }));
    let kept = s.line().unwrap();
    assert_eq!((&kept["to"], &kept["kopya"], kept["id"].as_str().map(|i| i.len())), (&json!(2), &json!(true), Some(32)));
    assert_eq!(s.ask(json!({ "nr": 3, "is": "burada" })), json!({ "to": 3, "tamam": true }));
    let own = s.ask(json!({ "nr": 4, "is": "oku" }))["mesajlar"].clone();
    assert_eq!((own.as_array().unwrap().len(), &own[0]["id"], &own[0]["yon"], &own[0]["kisi"], &own[0]["imzaTamam"], &own[0]["imzaTuru"]), (1, &kept["id"], &json!("giden"), &json!(b.address), &json!(true), &json!("izin")));
    // the other side answers with the password, and sees who wrote
    let theirs = n.read(&b)["mesajlar"][0].clone();
    assert_eq!((&theirs["metin"], &theirs["kisi"], &theirs["zaman"], &theirs["imzaTamam"], &theirs["imzaTuru"]), (&json!("hello \"b\""), &json!(a.address), &sent["zaman"], &json!(true), &json!("izin")));
    n.send(&b, &a.address, "back");
    let l = s.ask(json!({ "nr": 5, "is": "oku" }))["mesajlar"].clone();
    assert_eq!((l.as_array().unwrap().len(), &l[0]["metin"], &l[0]["imzaTuru"]), (2, &json!("back"), &json!("hesap")));
    // a note to the own address has no copy
    s.give(json!({ "nr": 6, "is": "gonder", "kime": a.address, "metin": "note" }));
    assert!(s.line().unwrap()["tamam"] == true && s.line().unwrap()["kopya"] == false);
    // what is refused, and nothing goes out
    let posted = n.fake().posted;
    let caps = mailbox_manifest_caps(&account(&b.seed, 0), &derive_epoch_mailbox(&b.seed, 0, epoch_of(now(), EPOCH_MS)).1, now() + 1, &OWN_CAPS[..2]);
    let known = n.fake().boxes.insert(b.address.clone(), caps).unwrap();
    let mut code = |v: Value| { let r = s.ask(v.clone()); assert_eq!(r["to"], v["nr"]); r["hata"].as_str().unwrap().to_string() };
    let gonder = |kime: &str, metin: &str| json!({ "nr": 7, "is": "gonder", "kime": kime, "metin": metin });
    assert_eq!(code(gonder(&b.address, "x")), "eski-cuzdan");
    n.fake().boxes.insert(b.address.clone(), known);
    for name in ["friend.jj", "", &b.jj()] { assert_eq!(code(gonder(name, "x")), "adres", "{name}"); }
    assert_eq!((code(gonder(&b.address, "")), code(gonder(&b.address, &"x".repeat(9_216))), code(json!({ "nr": 8, "is": "pay" }))), ("adres".into(), "uzun".into(), "kayit".into()));
    n.fake().silent = vec!["/rules".into()];
    assert_eq!(code(json!({ "nr": 9, "is": "oku" })), "dugum", "a failure is not an empty list");
    // the clock was set while the session lasts: the days that are asked for are the wrong ones, and nothing goes out
    n.fake().peers = Some(8 * DAY_MS);
    let r = s.ask(json!({ "nr": 9, "is": "oku" }));
    assert_eq!((&r["dahaVar"], &r["gosterilmeyen"], s.ask(json!({ "nr": 9, "is": "gonder", "kime": b.address, "metin": "x" }))["hata"].as_str()), (&json!(true), &json!([]), Some("saat")));
    n.fake().peers = None;
    assert_eq!(s.ask(json!({ "is": "oku" })), json!({ "to": null, "hata": "kayit" }));
    assert_eq!(n.fake().posted, posted);
    // one after the other, and then it is over
    s.give(json!({ "nr": 10, "is": "burada" }));
    s.give(json!({ "nr": 11, "is": "bitir" }));
    assert_eq!((s.line().unwrap()["to"].clone(), s.line(), s.line()), (json!(10), Some(json!({ "bitti": "istek" })), None));
}
#[test]
fn a_session_that_does_not_begin_or_ends() {
    let (n, a, _) = net("ends");
    assert_eq!(n.session(&a, "another password").first, json!({ "tamam": false, "hata": "parola" }));
    // another network behind the same address
    let mut s = n.session(&a, PASSWORD);
    n.fake().network = Some("jj-other");
    assert_eq!(s.ask(json!({ "nr": 1, "is": "oku" })), json!({ "bitti": "ag" }));
    assert_eq!(s.line(), None);
    assert_eq!(n.session(&a, PASSWORD).first, json!({ "tamam": false, "hata": "ag" }));
    n.fake().network = None;
    // whoever opened it is gone: so is the process, which held the other end of this output
    let mut s = n.session(&a, PASSWORD);
    let begun = std::time::Instant::now();
    drop(s.child.stdin.take());
    assert!(s.line().is_none() && begun.elapsed().as_secs() < 10);
}
/// The permission names the network: it holds there, and what was written there is nothing on another one
#[test]
fn a_session_on_a_network_with_a_name() {
    let (n, a, b) = net("named");
    let named = |w: &Wallet, name: &str| { let mut k: Value = serde_json::from_slice(&std::fs::read(&w.file).unwrap()).unwrap(); k["network"] = json!(name); std::fs::write(&w.file, k.to_string()).unwrap(); };
    for w in [&a, &b] { named(w, "jj-x"); }
    n.fake().network = Some("jj-x");
    n.read(&b);
    let mut s = n.session(&a, PASSWORD);
    assert!(s.ask(json!({ "nr": 1, "is": "gonder", "kime": b.address, "metin": "x" }))["tamam"] == true && s.line().unwrap()["kopya"] == true);
    let proved = || { let m = n.read(&b)["mesajlar"][0].clone(); (m["imzaTamam"] == true, m["imzaTuru"] == "izin") };
    assert_eq!(proved(), (true, true));
    named(&b, "jj-y");
    n.fake().network = Some("jj-y");
    assert_eq!(proved(), (false, true));
}
/// What the process that stays was given: a number, no environment, its two pipes and the one it read
#[cfg(target_os = "linux")]
#[test]
fn a_session_holds_no_more_than_it_needs() {
    let (n, a, _) = net("holds");
    let s = n.session(&a, PASSWORD);
    let opener = s.child.id();
    let of = |p: &str, f: &str| std::fs::read(format!("/proc/{p}/{f}")).map(|b| String::from_utf8_lossy(&b).to_string()).unwrap_or_default();
    // by its input, which is the pipe that this trial writes to
    let own = std::fs::read_link(format!("/proc/self/fd/{}", std::os::fd::AsRawFd::as_raw_fd(s.child.stdin.as_ref().unwrap()))).unwrap();
    let room: Vec<String> = std::fs::read_dir("/proc").unwrap().flatten().map(|d| d.file_name().to_string_lossy().to_string()).filter(|p| p.parse::<u32>().map_or(false, |i| i != opener && i != std::process::id()) && std::fs::read_link(format!("/proc/{p}/fd/0")).map_or(false, |l| l == own)).collect();
    assert_eq!(room.len(), 1, "{room:?}");
    let command: Vec<String> = of(&room[0], "cmdline").split('\0').skip(1).filter(|x| !x.is_empty()).map(String::from).collect();
    assert!(command.len() == 2 && command[0] == "msg-room-process" && command[1].parse::<u32>().is_ok(), "{command:?}");
    assert!(of(&room[0], "environ").is_empty(), "it has an environment");
    // the three that every program has; the pipe with the keys was closed after it was read. What this trial itself was started with is handed on too (the terminal of a WSL shell)
    let at = |p: &str, n: &str| std::fs::read_link(format!("/proc/{p}/fd/{n}")).ok();
    let mut held: Vec<String> = std::fs::read_dir(format!("/proc/{}/fd", room[0])).unwrap().flatten().map(|d| d.file_name().to_string_lossy().to_string()).filter(|n| ["0", "1", "2"].contains(&n.as_str()) || at(&room[0], n) != at("self", n)).collect();
    held.sort();
    assert_eq!(held, ["0", "1", "2"]);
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
    // midnight may have come in between
    assert_eq!([day, day + 1].iter().filter_map(|d| n.fake().envelopes.get(&message_tag(&old, *d)).map(|l| l.len())).sum::<usize>(), 1);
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
    // a renewal in the epoch after that one names both; the nodes keep nothing for longer than 30 days, so an epoch later the old one is left out
    for (last, names, count) in [(epoch - 1, json!([epoch - 1, epoch - 5]), 1), (epoch - 2, json!([epoch - 2]), 0)] {
        n.fake().boxes.insert(b.address.clone(), mailbox_manifest_after(&h, &derive_epoch_mailbox(&b.seed, 0, last).1, last * EPOCH_MS, &OWN_CAPS, &[epoch - 5]));
        assert_eq!(n.read(&b)["mesajlar"].as_array().unwrap().len(), count);
        assert_eq!(before(&n.fake().boxes[&b.address]), names);
    }
    // nobody can write to an account whose first announcement was not taken
    n.fake().takes_boxes = false;
    n.fake().boxes.clear();
    assert_eq!(n.read(&b)["kutu"], "yok");
    assert!(n.with(&b, &["msg-read"], &[], PASSWORD).2.contains("Nobody can write to you"));
}
