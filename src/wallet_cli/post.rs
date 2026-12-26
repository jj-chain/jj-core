//! Messages on the command line and for a program (`msg-send`, `msg-read`): the node behind `messages::Relay`, and how a reading and a send are printed.
use super::*;
use crate::messages::{longest_text, Message, Put, Reading, Relay, Sent};
use std::cell::{Cell, RefCell};
use std::time::{Duration, Instant};

/// What a node says when it does not take an envelope, and the status that it says it with (node.rs, `/envelope`). It says so before it keeps or passes on anything.
/// Any other answer is none: something in between can have said it, after the node had the envelope
const REFUSED: [(u16, &str); 7] = [(400, "invalid"), (400, "expired"), (400, "stamp"), (400, "full"), (400, "too-large"), (403, "closed"), (503, "opening")];
/// The node, and the reason it gave when it refused an envelope. `until`: when the time for the questions ends (`Relay::within`)
pub(super) struct Web<'a> { node_: &'a str, pub refused: RefCell<String>, until: Cell<Option<Instant>> }
impl Web<'_> {
    pub fn new(node_: &str) -> Web<'_> { Web { node_, refused: Default::default(), until: Default::default() } }
    fn left(&self, usual: u64) -> Option<Duration> { let usual = Duration::from_secs(usual); self.until.get().map_or(Some(usual), |t| t.checked_duration_since(Instant::now()).filter(|d| !d.is_zero()).map(|d| d.min(usual))) }
}
impl Relay for Web<'_> {
    // a full tag has 200 envelopes of 20 KB
    fn envelopes(&self, tag: &str) -> Option<Vec<Value>> { match crate::client::get_within(&format!("{}/envelope/{}", self.node_, tag), self.left(30)?, 8_000_000)? { Value::Array(l) => Some(l), _ => None } }
    fn time(&self) -> Option<i64> { crate::chain::full(crate::client::get_within(&format!("{}/time", self.node_), self.left(5)?, 100_000)?.get("saat")) }
    fn within(&self, time: Duration) { self.until.set(Some(Instant::now() + time)); }
    fn put(&self, tag: &str, envelope: &Value) -> Put {
        let body = json!({ "etiket": tag, "zarf": envelope, "damga": prepare_stamp(&message_stamp_text(tag, envelope), MESSAGE_BITS) });
        let Some(time) = self.left(60) else { return Put::NotSent };
        match crate::client::hand_over_within(&format!("{}/envelope", self.node_), &body, time, 100_000) {
            Ok((200, v)) if v["tamam"] == true => Put::Taken,
            Ok((code, v)) if REFUSED.iter().any(|(c, w)| *c == code && v["hata"] == *w) => { *self.refused.borrow_mut() = v["hata"].to_string(); Put::Refused }
            Err(Lost::NotSent) => Put::NotSent,
            _ => Put::Unknown,
        }
    }
}
/// So many earlier epochs a manifest names at most
const EARLIER: usize = 4;
/// The mailbox that the node has for this address. None: it says that there is none. Err: no answer, or none that its owner has signed
pub(super) struct Published { pub to: RecipientBox, version: i64, before: Vec<i64> }
pub(super) fn published(node_: &str, owner: &str) -> Outcome<Option<Published>> {
    match request("GET", &format!("{}/mailbox-of/{}", node_, owner), None, 5000) {
        Some((200, body)) => serde_json::from_slice::<Value>(&body).ok().and_then(|b| {
            let (to, version) = (RecipientBox::from_manifest(&b, owner)?, crate::services::verify_mailbox_manifest(&b).ok()?.1);
            let g: Value = serde_json::from_str(b["govde"].as_str()?).ok()?;
            Some(Published { to, version, before: g["onceki"].as_array().map(|l| l.iter().filter_map(Value::as_i64).take(EARLIER).collect()).unwrap_or_default() })
        }).map(Some).ok_or_else(|| "the node gave a mailbox that its owner has not signed".into()),
        Some((404, _)) => Ok(None),
        _ => Err(format!("cannot reach node: {}", node_)),
    }
}
/// The own mailbox: the keys to read with, and which one the network has: `yeni` (the one of this epoch), `eski` (an earlier one, answers still arrive), `yok`
/// (none: nobody can write to this account), `bilinmiyor` (the node did not say)
pub(super) struct Own { pub ring: EpochKeyring, pub old: (x25519_dalek::StaticSecret, String), pub state: &'static str }
/// Announces the mailbox key of this epoch, if the network does not have it yet, and looks whether it has it then
pub(super) fn open_mailbox(node_: &str, t: &[u8], h: &Account) -> Own {
    let now = now_();
    let (mut ring, old) = (EpochKeyring::from_seed(t, h.no, now, EPOCH_MS, KEY_RETENTION_MS), derive_mailbox(t, h.no));
    let current = ring.current(now).map(|c| c.2).expect("the current epoch key is always derived");
    // Without an answer nothing is announced: the new manifest would forget the earlier keys that the one there names, and the wallet has no other memory of them
    let look = || published(node_, &h.address).or_else(|_| published(node_, &h.address));
    let Ok(mut there) = look() else { return Own { ring, old, state: "bilinmiyor" } };
    let named = |there: &Option<Published>| match there { Some(p) if p.to.mailbox == current => "yeni", Some(_) => "eski", None => "yok" };
    // The epochs whose keys others wrote to until a short time ago, the last one first. The nodes keep mail for 30 days and messages for less
    let mut before = Vec::new();
    if let Some(p) = &there {
        let epoch = if p.to.mailbox == old.1 { None } else { ring.add_published(t, &p.to.mailbox, now) };
        before.extend(epoch.filter(|_| p.to.mailbox != current));
        // `surum` is the start of the epoch in which it was published, which can have been at the end of it
        if now.saturating_sub(p.version) < EPOCH_MS + KEY_RETENTION_MS { before.extend(&p.before); }
        let mut seen = std::collections::HashSet::from([epoch_of(now, EPOCH_MS)]);
        before.retain(|e| seen.insert(*e));
        before.truncate(EARLIER);
        for e in &before { ring.add_late(t, *e, now); }
    }
    if named(&there) != "yeni" || !there.as_ref().map_or(false, |p| OWN_CAPS.iter().all(|c| p.to.caps.iter().any(|x| x == c))) {
        // Later than the one that is there, also when that one came from a computer whose clock was ahead. Otherwise the start of the epoch: the moment itself would tell
        // everybody when this account was used, and a message often follows at once
        let manifest = mailbox_manifest_after(h, &current, (epoch_of(now, EPOCH_MS) * EPOCH_MS).max(there.as_ref().map_or(0, |p| p.version.saturating_add(1))), &OWN_CAPS, &before);
        let stamp = prepare_stamp(&format!("kutu|{}", sha(&manifest.to_string())), MAILBOX_BITS);
        send_to(&format!("{}/mailbox-of", node_), &json!({ "beyan": manifest, "damga": stamp }));
        match look() { Ok(x) => there = x, Err(_) => return Own { ring, old, state: "bilinmiyor" } }
    }
    let state = named(&there);
    Own { ring, old, state }
}
pub(super) const NOT_OPEN: &str = "the node did not take the announcement of your mailbox";
pub(super) const NOT_SAID: &str = "the node did not say whether it has your mailbox";
/// For people: who can write to this account
pub(super) fn mailbox_note(state: &str) {
    match state { "yeni" => {} "bilinmiyor" => eprintln!("WARNING: {}", NOT_SAID), _ => eprintln!("WARNING: {}. {}", NOT_OPEN, if state == "eski" { "An earlier one is there, so messages still reach you" } else { "Nobody can write to you until it does" }) }
}

// ---------------------------------------------------------------- for a program
/// What a program that asked for data gets when it goes wrong: a code. The error text goes to stderr as always
#[derive(Default)]
pub(super) struct Data { asked: Cell<Option<bool>>, code: Cell<Option<&'static str>> }
impl Data {
    /// `msg-send --as json` (true) or `msg-read --as lines` (false)
    pub fn expect(&self, command: &str, form: Option<&str>) -> bool { self.asked.set(match (command, form) { ("msg-send", Some("json")) => Some(true), ("msg-read", Some("lines")) => Some(false), _ => None }); self.asked.get().is_some() }
    /// The error with this code. The codes and what each of them says about whether something went out: PROTOCOL.md, "Messages"
    pub fn code(&self, code: &'static str, text: String) -> String { self.code.set(Some(code)); text }
    /// What the caller piped in cannot be read, so not even the command is known: it gets an answer all the same
    pub fn unread(&self, text: String) -> String { self.asked.set(Some(true)); self.code("kayit", text) }
    /// Everything that goes wrong before the message is made comes here without a code
    fn of(text: &str) -> &'static str {
        if text.starts_with("cannot reach node") { "dugum" } else if text.starts_with("OTHER NETWORK") || text.starts_with("--expect-network") { "ag" } else if text == "wrong password" { "parola" } else { "kasa" }
    }
    pub fn failed(&self, text: &str) {
        let Some(send) = self.asked.get() else { return };
        let code = self.code.get().unwrap_or_else(|| Self::of(text));
        let mut o = if send { json!({ "tamam": false, "hata": code }) } else { json!({ "hata": code }) };
        if code == "uzun" { o["enCok"] = json!(longest_text()); }
        println!("{}", o);
    }
}
pub(super) fn sent_data(recipient: &str, s: &Sent, state: &str) -> Value { json!({ "tamam": true, "alici": recipient, "zaman": s.time, "kopya": s.copy, "id": s.id, "kutu": state }) }
/// What a person is told when a message did not go out, or may not have
pub(super) fn send_error(code: &str, node_: &str, refused: &str) -> String {
    match code {
        "uzun" => format!("the message is too long: at most {} letters without accents, and fewer with quotation marks, line breaks or other letters. Nothing was sent.", longest_text()),
        "kutu-yok" => "the recipient's mailbox is broken".into(),
        "saat" => "the clock of this computer has jumped, or is not the one of the node. Nothing was sent.".into(),
        "dugum" => format!("cannot reach node: {}", node_),
        "ret" => format!("node rejected the message: {}", refused),
        "dolu" => "NOT KNOWN: the node took the message and does not hold it: the recipient's box is full there for today. Other nodes may have it.".into(),
        _ => "NOT KNOWN: the node did not say whether it holds the message. It may have gone out; if you send it again it may arrive twice.".into(),
    }
}

/// A reading takes about this many bytes of text at most: a program that reads it takes no more than 16 MB
pub(super) const READ_AT_MOST: usize = 12_000_000;
const LINE: usize = 500_000;
/// And whatever a node says about names, no reading is printed that is larger than this
const PRINTED_AT_MOST: usize = 14_000_000;
/// So many envelopes that do not open are named. The nodes keep 200 under a tag
const HIDDEN: usize = 5_000;
/// `yon` says which side wrote it, `kisi` who the other side is. The name of a sender whose signature is wrong is not looked for: he is only claimed
fn item(node_: &str, m: &Message, memory: &mut HashMap<String, Option<String>>) -> Value {
    let name = if m.valid { memory.entry(m.who.clone()).or_insert_with(|| known_name(node_, &m.who)).clone() } else { None };
    json!({ "id": m.id, "gecici": m.one_time_key, "yon": if m.out { "giden" } else { "gelen" }, "kisi": m.who, "kisiJj": write_address(&m.who).unwrap_or_default(), "kisiAd": name.unwrap_or_default(),
        "metin": m.whole_text(), "zaman": m.time, "imzaTamam": m.valid, "imzaTuru": "hesap" })
}
/// A reading as lines of at most 1 MB. The last one says so: a wallet that was stopped half way would look like a short list
pub(super) fn reading_lines(node_: &str, mut r: Reading, address: &str, state: &str) -> Vec<String> {
    let (mut lines, mut part, mut size, mut all, mut memory) = (Vec::new(), Vec::new(), 0, 0, HashMap::new());
    for m in &r.messages {
        let x = item(node_, m, &mut memory);
        let n = x.to_string().len() + 1;
        all += n;
        if all > PRINTED_AT_MOST { r.more = true; break; }
        if size + n > LINE && !part.is_empty() { lines.push(json!({ "mesajlar": std::mem::take(&mut part) }).to_string()); size = 0; }
        size += n;
        part.push(x);
    }
    r.more |= r.hidden.len() > HIDDEN;
    r.hidden.truncate(HIDDEN);
    lines.push(json!({ "mesajlar": part, "son": true, "adres": address, "kutu": state, "enCok": longest_text(), "gosterilmeyen": r.hidden, "gidenEksik": r.copies_missing, "dahaVar": r.more }).to_string());
    lines
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn a_long_reading_comes_in_lines() {
        let one = |i: usize| Message { id: format!("{i:016x}"), one_time_key: "a".repeat(88), out: false, copy: false, who: String::new(), subject: String::new(), text: "\u{1}".repeat(1_500), time: 5, ..Default::default() };
        for (n, hidden) in [(0, 0), (1, 5_001), (1_300, 5_000), (2_000, 0)] {
            let r = Reading { messages: (0..n).map(one).collect(), hidden: vec!["b".repeat(88); hidden], ..Default::default() };
            let lines = reading_lines("", r, "me", "yeni");
            assert!(lines.iter().all(|l| l.len() < 1_000_000 && !l.contains('\n')));
            assert_eq!(lines.len() > 20, n > 1_000);
            let v: Vec<Value> = lines.iter().map(|l| serde_json::from_str(l).unwrap()).collect();
            let ids: Vec<String> = v.iter().flat_map(|l| l["mesajlar"].as_array().unwrap()).map(|m| m["id"].as_str().unwrap().to_string()).collect();
            // 2000 of them would be 18 MB
            assert!(lines.iter().map(|l| l.len()).sum::<usize>() < 15_000_000);
            assert_eq!(ids, (0..if n == 2_000 { ids.len() } else { n }).map(|i| format!("{i:016x}")).collect::<Vec<_>>());
            assert!(n < 2_000 || (1_500..2_000).contains(&ids.len()));
            assert_eq!(v.iter().map(|l| l["son"] == true).collect::<Vec<_>>(), (0..v.len()).map(|i| i + 1 == v.len()).collect::<Vec<_>>());
            assert_eq!(v.last().unwrap()["dahaVar"], hidden > HIDDEN || n == 2_000);
            assert_eq!(v.last().unwrap()["gosterilmeyen"].as_array().unwrap().len(), hidden.min(HIDDEN));
        }
    }
    /// Whatever has no code of its own happened before anything went out
    #[test]
    fn an_error_has_a_code() {
        for (text, code) in [("cannot reach node: http://x", "dugum"), ("OTHER NETWORK: this", "ag"), ("wrong password", "parola"), ("no keystore: x", "kasa"), ("keystore is broken", "kasa")] { assert_eq!(Data::of(text), code); }
    }
}
