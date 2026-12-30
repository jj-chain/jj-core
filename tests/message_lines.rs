// What `msg-send` and `msg-read` give to a program that reads them (src/wallet_cli/post.rs), and what they say when something goes wrong.
// Run: cargo test --release --test message_lines
// The real program runs against a small fake node that keeps mailboxes and envelopes, and can be told to misbehave. PROTOCOL.md, "Messages", is the contract.
mod common;
use common::went_well;
use jj_core::services::{mail_stamp_text, mailbox_replaces, message_stamp_text, stamp_ok, verify_mailbox_manifest, write_address};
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
/// mailbox. `slow`: a POST to this path is answered so many seconds later. `envelope`: what a posted envelope gets for an answer. None: it goes away without a word. `keeps`: whether it is stored.
/// `asks`: the bits that it names for the next mails and messages, one after the other. `stamps`: the bits that each one had that was posted
struct Fake { boxes: HashMap<String, Value>, envelopes: HashMap<String, Vec<Value>>, takes_boxes: bool, keeps: bool, answer: Option<Value>, status: u16, silent: Vec<String>, silent_after_box: Vec<String>, slow: Option<(&'static str, u64)>, clock: Option<i64>, peers: Option<i64>, older: bool, accounts: usize, network: Option<&'static str>, posted: usize, name: Option<&'static str>, asks: Vec<i64>, stamps: Vec<i64> }
type Shared = Arc<Mutex<Fake>>;
fn reply_to(s: &mut TcpStream, code: u16, reply: &Value) -> Option<()> { let r = reply.to_string(); s.write_all(format!("HTTP/1.0 {} OK\r\nContent-Length: {}\r\n\r\n{}", code, r.len(), r).as_bytes()).ok() }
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
        "/envelope" | "/mail" if post => {
            f.posted += 1;
            let text = if path == "/mail" { mail_stamp_text } else { message_stamp_text }(b["etiket"].as_str()?, &b["zarf"]);
            f.stamps.push((0..256).take_while(|n| stamp_ok(&text, b.get("damga"), *n)).last().unwrap());
            if !f.asks.is_empty() { let n = f.asks.remove(0); return reply_to(&mut s, 400, &json!({ "hata": "stamp", "bits": n })); }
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
    let wait = f.slow.filter(|(p, _)| post && *p == path).map_or(0, |x| x.1);
    drop(f);
    let mut answer = move || s.write_all(format!("HTTP/1.0 {} OK\r\nContent-Length: {}\r\n\r\n{}", code, reply.len(), reply).as_bytes()).ok();
    if wait == 0 { return answer(); }
    // only this one waits: a node that is slow with one request answers the others meanwhile
    std::thread::spawn(move || { std::thread::sleep(std::time::Duration::from_secs(wait)); answer() });
    Some(())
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
    let fake: Shared = Arc::new(Mutex::new(Fake { boxes: Default::default(), envelopes: Default::default(), takes_boxes: true, keeps: true, answer: Some(json!({ "tamam": true })), status: 200, silent: vec![], silent_after_box: vec![], slow: None, clock: None, peers: None, older: false, accounts: 0, network: None, posted: 0, name: None, asks: vec![], stamps: vec![] }));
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

/// A node whose store fills asks for more work. The wallet does it, up to a minute; for more it asks its user, and says that nothing went out
#[test]
fn a_node_that_asks_for_more_work() {
    let (n, a, b) = net("work");
    n.read(&b);
    let to = b.jj();
    let ran = |words: &[&str], options: &[(&str, &str)], asks: &[i64]| { { let mut f = n.fake(); (f.asks, f.stamps, f.posted) = (asks.to_vec(), vec![], 0); } n.with(&a, words, options, PASSWORD) };
    let (message, mail) = (["msg-send", &to, "x"], ["mail-send", &to, "subject", "text"]);
    // the copy of a message is one more
    for (words, usual, all) in [(&message[..], 18, 2), (&mail[..], 19, 1)] {
        let o = ran(words, &[], &[]);
        assert!(o.0 && n.fake().stamps.len() == all && n.fake().stamps.iter().all(|s| *s >= usual), "{:?} {}", n.fake().stamps, o.2);
        let o = ran(words, &[], &[20]);
        assert!(o.0 && n.fake().stamps.len() == all + 1 && n.fake().stamps[1] >= 21, "{:?} {}", n.fake().stamps, o.2);
        // more than a minute can do: nothing more is posted
        let begin = std::time::Instant::now();
        let o = ran(words, &[], &[40]);
        assert!(begin.elapsed().as_secs() < 40, "long work was begun");
        assert!(!o.0 && o.2.contains("ERROR: THE NETWORK IS BUSY: ") && o.2.contains("Nothing was sent.") && n.fake().posted == 1, "{}", o.2);
        let o = ran(words, &[("work-minutes", "3")], &[40]);
        assert!(!o.0 && o.2.contains("it was to work for 3 minutes at most") && n.fake().posted == 1, "{}", o.2);
        // each time more: the third refusal ends it
        let o = ran(words, &[("work-minutes", "30")], &[20, 22, 24, 26]);
        assert!(!o.0 && o.2.contains("ERROR: THE NETWORK IS BUSY: ") && o.2.contains("It asked for more again") && n.fake().posted == 3, "{} {}", n.fake().posted, o.2);
        let o = ran(words, &[("work-minutes", "0")], &[]);
        assert!(!o.0 && o.2.contains("--work-minutes is a number of minutes") && n.fake().posted == 0, "{}", o.2);
    }
    assert_eq!(n.one({ n.fake().asks = vec![40]; n.with(&a, &message, &[("as", "json")], PASSWORD) }), json!({ "tamam": false, "hata": "yogun" }));
    // only a refusal, status 400, asks for more
    { let mut f = n.fake(); (f.status, f.answer) = (200, Some(json!({ "hata": "stamp", "bits": 30 }))); }
    { let o = ran(&mail, &[], &[]); assert!(!o.0 && !o.2.contains("BUSY") && n.fake().posted == 1, "{}", o.2); }
    { let mut f = n.fake(); (f.status, f.answer) = (200, Some(json!({ "tamam": true }))); }
    // the size counts: 4,096 characters of envelope are the usual work, and each doubling is one bit more
    let long = "y".repeat(9_000);
    let o = ran(&["msg-send", &to, &long], &[("pad", "0")], &[]);
    assert!(o.0 && n.fake().stamps.len() == 2 && n.fake().stamps.iter().all(|s| *s >= 18 + 3), "{:?} {}", n.fake().stamps, o.2);
    // three times: a stamp with fewer bits has three more by luck once in eight
    let long = "y".repeat(12_000);
    for _ in 0..3 {
        let o = ran(&["mail-send", &to, "subject", &long], &[("pad", "0")], &[]);
        assert!(o.0 && n.fake().stamps[0] >= 19 + 3, "{:?} {}", n.fake().stamps, o.2);
    }
}

/// A session, as a window holds it: one line in, answers out. What does not come within the time that the contract names fails the trial
struct Session { child: std::process::Child, out: std::sync::mpsc::Receiver<String>, first: Value }
impl Drop for Session { fn drop(&mut self) { drop(self.child.stdin.take()); let _ = self.child.kill(); let _ = self.child.wait(); } }
impl Session {
    fn of(mut child: std::process::Child) -> Session {
        let (tx, rx) = std::sync::mpsc::channel();
        let out = std::io::BufReader::new(child.stdout.take().unwrap());
        std::thread::spawn(move || for l in std::io::BufRead::lines(out).map_while(Result::ok) { if tx.send(l).is_err() { return; } });
        let mut s = Session { child, out: rx, first: Value::Null };
        s.first = s.line().unwrap_or_default();
        s
    }
    /// None: the output has ended
    fn line(&mut self) -> Option<Value> {
        use std::sync::mpsc::RecvTimeoutError::*;
        match self.out.recv_timeout(std::time::Duration::from_secs(95)) { Ok(l) => Some(serde_json::from_str(&l).unwrap()), Err(Disconnected) => None, Err(Timeout) => panic!("no answer and no end") }
    }
    fn raw(&mut self, b: &[u8]) { self.child.stdin.as_mut().unwrap().write_all(b).unwrap(); }
    fn give(&mut self, v: Value) { writeln!(self.child.stdin.as_mut().unwrap(), "{v}").unwrap(); }
    fn ask(&mut self, v: Value) -> Value { self.give(v); self.line().unwrap() }
}
/// The one that waits for `ended` gives up after so many seconds
fn ended(child: &mut std::process::Child, seconds: u64) -> std::process::ExitStatus {
    let end = std::time::Instant::now() + std::time::Duration::from_secs(seconds);
    loop { if let Some(s) = child.try_wait().unwrap() { return s; } if std::time::Instant::now() > end { let _ = child.kill(); panic!("it still runs after {seconds} s"); } std::thread::sleep(std::time::Duration::from_millis(50)); }
}
impl Net {
    fn opener(&self, record: &str, errors: Stdio) -> std::process::Child {
        let mut child = Command::new(env!("CARGO_BIN_EXE_jjnet")).env("JJ_DATA", &self.dir).env("JJ_INPUT", "json").stdin(Stdio::piped()).stdout(Stdio::piped()).stderr(errors).spawn().unwrap();
        writeln!(child.stdin.as_mut().unwrap(), "{record}").unwrap();
        child
    }
    fn room_record(&self, w: &Wallet, password: &str) -> String { json!({ "parola": password, "kalan": ["msg-room"], "sec": { "node": self.node, "keystore": w.file.to_string_lossy() } }).to_string() }
    fn session(&self, w: &Wallet, password: &str) -> Session { Session::of(self.opener(&self.room_record(w, password), Stdio::null())) }
    /// The second process alone, with a record made here: a permission that lasts for `left` ms more. So the ends by the clock can be seen without waiting for an hour
    fn room(&self, w: &Wallet, left: i64) -> std::process::Child {
        let (h, key, epoch) = (account(&w.seed, 0), jj_core::services::random32(), epoch_of(now(), EPOCH_MS));
        let permission = jj_core::messages::Permission::give(&h, &account_from_seed(key), "", now() - 3_600_000 + left);
        let mut record = json!({ "dugum": self.node, "ag": "", "adres": h.address, "izin": permission.record(), "donem": epoch, "kutu": "yeni", "eksik": false, "eskiAnahtar": false }).to_string();
        for secret in [key, derive_epoch_mailbox(&w.seed, 0, epoch).0.to_bytes(), derive_epoch_mailbox(&w.seed, 0, epoch - 1).0.to_bytes()] { record += &format!("\n{}", secret.iter().map(|b| format!("{b:02x}")).collect::<String>()); }
        let (read_end, mut write_end) = std::io::pipe().unwrap();
        #[cfg(windows)]
        let number = { #[link(name = "kernel32")] extern "system" { fn SetHandleInformation(handle: *mut std::ffi::c_void, mask: u32, flags: u32) -> i32; } let h = std::os::windows::io::AsRawHandle::as_raw_handle(&read_end); assert!(unsafe { SetHandleInformation(h, 1, 1) } != 0); h as usize };
        #[cfg(unix)]
        let number = { let n = std::os::fd::AsRawFd::as_raw_fd(&read_end); assert_eq!(unsafe { libc::fcntl(n, libc::F_SETFD, 0) }, 0); n };
        let child = Command::new(env!("CARGO_BIN_EXE_jjnet")).args(["msg-room-process", &number.to_string()]).stdin(Stdio::piped()).stdout(Stdio::piped()).stderr(Stdio::null()).spawn().unwrap();
        write_end.write_all(record.as_bytes()).unwrap();
        child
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
    assert_eq!(s.first, json!({ "tamam": true, "biter": until, "bosluk": 900_000, "enCok": 9_215, "kutu": "yeni", "adres": a.address, "eskiAnahtar": false }));
    // the one with the password and the account key is gone, and the session goes on
    ended(&mut s.child, 20);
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
    n.fake().boxes.remove(&b.address);
    assert_eq!(code(gonder(&b.address, "x")), "kutu-yok");
    n.fake().boxes.insert(b.address.clone(), known);
    n.fake().silent = vec![format!("/mailbox-of/{}", b.address)];
    assert_eq!(code(gonder(&b.address, "x")), "dugum");
    for name in ["friend.jj", "", &b.jj()] { assert_eq!(code(gonder(name, "x")), "adres", "{name}"); }
    assert_eq!((code(gonder(&b.address, "")), code(gonder(&b.address, &"x".repeat(9_216))), code(json!({ "nr": 8, "is": "pay" }))), ("adres".into(), "uzun".into(), "kayit".into()));
    // what the node says of a message, as with `msg-send`
    for (status, answer, keeps, word) in [(400, Some(json!({ "hata": "full" })), false, "ret"), (200, Some(json!({ "tamam": true })), false, "dolu"), (200, None, false, "bilinmiyor")] {
        { let mut f = n.fake(); (f.status, f.answer, f.keeps) = (status, answer, keeps); }
        assert_eq!(code(gonder(&b.address, "x")), word);
    }
    n.fake().asks = vec![40];
    assert_eq!(code(gonder(&b.address, "x")), "yogun");
    { let mut f = n.fake(); (f.status, f.answer, f.keeps, f.posted) = (200, Some(json!({ "tamam": true })), true, posted); }
    n.fake().silent = vec!["/rules".into()];
    assert_eq!(code(json!({ "nr": 9, "is": "oku" })), "dugum", "a failure is not an empty list");
    // the clock was set while the session lasts: the days that are asked for are the wrong ones, and nothing goes out
    n.fake().peers = Some(8 * DAY_MS);
    let r = s.ask(json!({ "nr": 9, "is": "oku" }));
    assert_eq!((&r["dahaVar"], &r["gosterilmeyen"], s.ask(json!({ "nr": 9, "is": "gonder", "kime": b.address, "metin": "x" }))["hata"].as_str()), (&json!(true), &json!([]), Some("saat")));
    n.fake().peers = None;
    assert_eq!(s.ask(json!({ "is": "oku" })), json!({ "to": null, "hata": "kayit" }));
    assert_eq!(n.fake().posted, posted);
    // a text that is too long, up to what a caller may send, and a line above that; and one that is no text. The session goes on
    let r = s.ask(gonder(&b.address, &"x".repeat(250_000)));
    assert_eq!(r, json!({ "to": 7, "hata": "uzun", "enCok": 9_215 }));
    assert_eq!(s.ask(gonder(&b.address, &"x".repeat(400_000))), json!({ "to": null, "hata": "uzun", "enCok": 9_215 }));
    s.raw(b"{\"nr\":1,\"is\":\"\xff\"}\n");
    assert_eq!(s.line().unwrap(), json!({ "to": null, "hata": "kayit" }));
    // written at once, answered one after the other
    for v in [gonder(&b.address, "in order"), json!({ "nr": 8, "is": "burada" }), json!({ "nr": 9, "is": "oku" })] { s.give(v); }
    let l: Vec<Value> = (0..4).map(|_| s.line().unwrap()).collect();
    assert!(l[0]["tamam"] == true && l[1]["kopya"] == true && l[2]["tamam"] == true && l[3]["mesajlar"][0]["metin"] == "in order", "{l:?}");
    assert_eq!(l.iter().map(|v| v["to"].as_i64().unwrap()).collect::<Vec<_>>(), [7, 7, 8, 9]);
    // and then it is over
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
    // the clock of this computer is wrong: no permission is signed by it
    n.fake().peers = Some(8 * DAY_MS);
    assert_eq!(n.session(&a, PASSWORD).first, json!({ "tamam": false, "hata": "saat" }));
    // also if the node does not say which mailbox it has
    n.fake().silent = vec![format!("/mailbox-of/{}", a.address); 2];
    assert_eq!(n.session(&a, PASSWORD).first, json!({ "tamam": false, "hata": "saat" }));
    assert!(n.fake().silent.is_empty());
    n.fake().peers = None;
    // something after the record, and a record that cannot be read: an answer, although the pipe stays open
    let record = n.room_record(&a, PASSWORD);
    for bad in [format!("{record}\n{{}}"), record.replacen("{", "{\"sec\":{},", 1), record.replacen("{", "", 1)] {
        let mut s = Session::of(n.opener(&bad, Stdio::null()));
        assert_eq!((s.first.clone(), s.line()), (json!({ "tamam": false, "hata": "kayit" }), None));
        assert!(!went_well(ended(&mut s.child, 20)));
    }
    // no keystore there, and nobody at the address of the node
    for (key, other, word) in [("keystore", n.dir.join("none.json").to_string_lossy().to_string(), "kasa"), ("node", "http://127.0.0.1:1".into(), "dugum")] {
        let mut r: Value = serde_json::from_str(&record).unwrap();
        r["sec"][key] = json!(other);
        assert_eq!(Session::of(n.opener(&r.to_string(), Stdio::null())).first, json!({ "tamam": false, "hata": word }));
    }
    // whoever opened it is gone: so is the process, which held the other end of this output
    let mut s = n.session(&a, PASSWORD);
    let begun = std::time::Instant::now();
    drop(s.child.stdin.take());
    assert!(s.line().is_none() && begun.elapsed().as_secs() < 10);
}
/// The hour is over: by the clock, with a message on its way, and when nobody reads what is said
#[test]
fn a_session_ends_by_the_clock() {
    let (n, a, b) = net("clock");
    n.read(&b);
    let mut s = Session::of(n.room(&a, 10_000));
    assert_eq!(s.first["tamam"], true);
    assert_eq!((s.ask(json!({ "nr": 1, "is": "burada" }))["tamam"].clone(), s.line(), s.line()), (json!(true), Some(json!({ "bitti": "sure" })), None));
    assert!(went_well(ended(&mut s.child, 5)));
    // the node has the message and says so only after the end: that is said before the end is
    n.fake().slow = Some(("/envelope", 20));
    let (begun, mut s) = (std::time::Instant::now(), Session::of(n.room(&a, 15_000)));
    let first = s.ask(json!({ "nr": 1, "is": "gonder", "kime": b.address, "metin": "just in time" }));
    assert!(first["to"] == 1 && first["tamam"] == true && begun.elapsed().as_secs() >= 20, "{first}");
    let rest: Vec<Value> = std::iter::from_fn(|| s.line()).collect();
    assert_eq!(rest.last(), Some(&json!({ "bitti": "sure" })));
    n.fake().slow = None;
    // the pipe is full, and nobody empties it
    let (begun, mut c) = (std::time::Instant::now(), n.room(&a, 10_000));
    let mut input = c.stdin.take().unwrap();
    let wrote = std::thread::spawn(move || { for i in 0..40_000 { if writeln!(input, "{}", json!({ "nr": i, "is": "burada" })).is_err() { break; } } input });
    // not by `bitti`, which nobody could write, but by the end for that
    assert!(!went_well(ended(&mut c, 100)) && begun.elapsed().as_secs() >= 35, "{:?}", begun.elapsed());
    drop(wrote.join());
}
/// Nobody listens any more, and the node keeps the opener waiting: it ends all the same, and the seed with it. And its error output ends with it, not with the session
#[test]
fn the_opener_does_not_stay() {
    let (n, a, _) = net("opener");
    let mut c = n.opener(&n.room_record(&a, PASSWORD), Stdio::piped());
    let (tx, rx) = std::sync::mpsc::channel();
    let mut errors = c.stderr.take().unwrap();
    std::thread::spawn(move || { let mut s = String::new(); let _ = errors.read_to_string(&mut s); let _ = tx.send(s); });
    let mut s = Session::of(c);
    assert_eq!(s.first["tamam"], true);
    assert!(rx.recv_timeout(std::time::Duration::from_secs(20)).is_ok(), "the session holds the error output of the opener");
    assert_eq!(s.ask(json!({ "nr": 1, "is": "burada" }))["to"], 1);
    drop(s);
    n.fake().boxes.clear();
    // nor does it keep what it is given: the second opener could find the mailbox of the first one, and would have nothing to announce
    (n.fake().slow, n.fake().takes_boxes) = (Some(("/mailbox-of", 100)), false);
    let (begun, mut c, mut heard) = (std::time::Instant::now(), n.opener(&n.room_record(&a, PASSWORD), Stdio::null()), Session::of(n.opener(&n.room_record(&a, PASSWORD), Stdio::null())));
    // with somebody who listens: the answer comes in time
    assert_eq!((heard.first.clone(), heard.line()), (json!({ "tamam": false, "hata": "dugum" }), None));
    assert!(begun.elapsed().as_secs() < 75);
    drop(c.stdout.take());
    assert!(!went_well(ended(&mut c, 80)));
}
/// The room was not opened for months. What others wrote to the key of then is not in a session, and the session says that there is more
#[test]
fn a_session_says_that_there_was_an_older_key() {
    let (n, a, b) = net("older");
    let (epoch, h) = (epoch_of(now(), EPOCH_MS), account(&b.seed, 0));
    let put = |mailbox: &str| { n.fake().boxes.insert(b.address.clone(), mailbox_manifest_caps(&h, mailbox, now(), &OWN_CAPS)); };
    let oku = json!({ "nr": 1, "is": "oku" });
    let junk = |day: i64| { let own = derive_epoch_mailbox(&b.seed, 0, epoch).1; n.fake().envelopes.insert(message_tag(&own, day), vec![json!({ "gecici": "c".repeat(88), "iv": "", "etiket": "", "icerik": "" })]); };
    junk(now() / DAY_MS);
    for old in [derive_epoch_mailbox(&b.seed, 0, epoch - 3).1, derive_mailbox(&b.seed, 0).1] {
        put(&old);
        assert!(n.send(&a, &b.jj(), "still there?")["tamam"] == true);
        let mut s = n.session(&b, PASSWORD);
        assert_eq!((&s.first["kutu"], &s.first["eskiAnahtar"]), (&json!("yeni"), &json!(true)));
        for _ in 0..2 { let r = s.ask(oku.clone()); assert_eq!((&r["dahaVar"], &r["eskiAnahtar"], &r["mesajlar"], &r["gosterilmeyen"]), (&json!(true), &json!(true), &json!([]), &json!(["c".repeat(88)]))); }
        // The mailbox names the new key now, and the earlier one beside it: the next session says it too. The constant key has no number to be named by
        assert_eq!(n.session(&b, PASSWORD).first["eskiAnahtar"], old != derive_mailbox(&b.seed, 0).1);
        // with the password it is there
        assert!(n.read(&b)["mesajlar"].as_array().unwrap().iter().any(|m| m["metin"] == "still there?"));
    }
    // the epoch before this one is known to a session
    n.fake().envelopes.clear();
    put(&derive_epoch_mailbox(&b.seed, 0, epoch - 1).1);
    assert!(n.send(&a, &b.jj(), "last month's key")["tamam"] == true);
    let mut s = n.session(&b, PASSWORD);
    let r = s.ask(oku.clone());
    assert_eq!((&s.first["eskiAnahtar"], &r["dahaVar"], &r["mesajlar"][0]["metin"]), (&json!(false), &json!(false), &json!("last month's key")));
    // the node did not say at the opening which mailbox it has: the session looks for itself
    n.fake().silent = vec![format!("/mailbox-of/{}", b.address); 2];
    let mut s = n.session(&b, PASSWORD);
    assert_eq!(s.first["kutu"], "bilinmiyor");
    let r = s.ask(oku);
    assert_eq!((&r["kutu"], &r["dahaVar"], &r["eskiAnahtar"], r["mesajlar"].as_array().unwrap().len()), (&json!("yeni"), &json!(false), &json!(false), 1));
    // and finds an older key
    put(&derive_epoch_mailbox(&b.seed, 0, epoch - 3).1);
    n.fake().silent = vec![format!("/mailbox-of/{}", b.address); 2];
    let mut s = n.session(&b, PASSWORD);
    assert_eq!((&s.first["kutu"], &s.first["eskiAnahtar"]), (&json!("bilinmiyor"), &json!(false)));
    let r = s.ask(json!({ "nr": 2, "is": "oku" }));
    assert_eq!((&r["kutu"], &r["dahaVar"], &r["eskiAnahtar"]), (&json!("eski"), &json!(true), &json!(true)));
}
/// Every session has a key of its own
#[test]
fn two_sessions_have_two_keys() {
    let (n, a, b) = net("keys");
    n.read(&b);
    for i in 0..2 { let mut s = n.session(&a, PASSWORD); assert_eq!(s.ask(json!({ "nr": i, "is": "gonder", "kime": b.address, "metin": "x" }))["tamam"], true); s.line(); }
    let (secret, own) = derive_epoch_mailbox(&b.seed, 0, epoch_of(now(), EPOCH_MS));
    let f = n.fake();
    let keys: std::collections::HashSet<String> = (-1..=0).filter_map(|d| f.envelopes.get(&message_tag(&own, now() / DAY_MS + d))).flatten().map(|z| serde_json::from_str::<Value>(&open_envelope(z, &secret).unwrap()).unwrap()["izin"]["anahtar"].as_str().unwrap().to_string()).collect();
    assert_eq!(keys.len(), 2);
    assert!(!keys.contains(&a.address[24..]));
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
    // left open by whoever calls
    let left = std::fs::File::open("/dev/zero").unwrap();
    assert_eq!(unsafe { libc::fcntl(std::os::fd::AsRawFd::as_raw_fd(&left), libc::F_SETFD, 0) }, 0);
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
    // the three that every program has; the pipe with the keys was closed after it was read, and what this trial left open for the opener is closed too
    let mut held: Vec<String> = std::fs::read_dir(format!("/proc/{}/fd", room[0])).unwrap().flatten().map(|d| d.file_name().to_string_lossy().to_string()).collect();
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
