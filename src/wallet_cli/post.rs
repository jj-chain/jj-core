//! Messages on the command line and for a program (`msg-send`, `msg-read`): the node behind `messages::Relay`, and how a reading and a send are printed.
use super::*;
use crate::client::{get_within, hand_over_within, request_within, Cut};
use super::stamp::{named, with_stamp};
use crate::messages::{clock_is_off, longest_text, DAYS_BACK, Message, Missing, Put, Reading, Relay, Sent};
use std::cell::{Cell, RefCell};
use std::time::{Duration, Instant};

/// What a node says when it does not take an envelope, and the status that it says it with (node.rs, `/envelope`). It says so before it keeps or passes on anything.
/// Any other answer is none: something in between can have said it, after the node had the envelope
const REFUSED: [(u16, &str); 7] = [(400, "invalid"), (400, "expired"), (400, "stamp"), (400, "full"), (400, "too-large"), (403, "closed"), (503, "opening")];
/// The node, and the reason it gave when it refused an envelope. `until`: when the time for the questions ends (`Relay::within`). `work`: so long a stamp may take
pub(super) struct Web<'a> { node_: &'a str, pub refused: RefCell<String>, until: Cell<Option<Instant>>, work: Duration }
impl Web<'_> {
    pub fn new(node_: &str) -> Web<'_> { Web { node_, refused: Default::default(), until: Default::default(), work: super::stamp::ALONE } }
    /// `work`: so long it may take for one message, with no key in the memory
    pub fn working(node_: &str, work: Duration, _: super::stamp::KeysGone) -> Web<'_> { Web { work, ..Web::new(node_) } }
    fn left(&self, usual: u64) -> Option<Duration> { let usual = Duration::from_secs(usual); self.until.get().map_or(Some(usual), |t| t.checked_duration_since(Instant::now()).filter(|d| !d.is_zero()).map(|d| d.min(usual))) }
}
impl Relay for Web<'_> {
    // a full tag has 200 envelopes of 20 KB
    fn envelopes(&self, tag: &str) -> Result<Vec<Value>, Missing> {
        let time = self.left(1_000).ok_or(Missing::NoAnswer)?;
        match get_within(&format!("{}/envelope/{}", self.node_, tag), time, QUIET, 8_000_000) { Ok(Value::Array(l)) => Ok(l), Err(Cut::Large) => Err(Missing::Large), _ => Err(Missing::NoAnswer) }
    }
    fn clocks(&self) -> Vec<i64> {
        let ask = |path: &str| get_within(&format!("{}/{}", self.node_, path), self.left(5)?, QUIET, 2_000_000).ok();
        let Some(time) = ask("time") else { return Vec::new() };
        let Some(own) = crate::chain::full(time.get("saat")) else { return Vec::new() };
        // A node on this computer has the same clock. Its peers have others: it says how far theirs are from it, if at least two answered and that is more than it corrects
        // An older node says it in /status only, and that one has every balance of the chain: on a large chain its answer is too long to be read here
        let needed = match time.get("needed") { Some(n) => crate::chain::full(Some(n)), None => ask("status").and_then(|v| crate::chain::full(v["clockWarning"].get("needed"))) };
        let peers = needed.map(|d| own.saturating_add(d));
        std::iter::once(own).chain(peers).collect()
    }
    fn within(&self, time: Duration) { self.until.set(Some(Instant::now() + time)); }
    fn put(&self, tag: &str, envelope: &Value) -> Put {
        // what is left has to do for the node's answer too. That no time is left is not the fault of the work
        let work = self.until.get().map_or(self.work, |t| self.work.min(to_work(t.saturating_duration_since(Instant::now()))));
        if work.is_zero() { return Put::NotSent; }
        let hand = |stamp: u64| {
            let Some(time) = self.left(60) else { return (Err(Lost::NotSent), None) };
            let r = hand_over_within(&format!("{}/envelope", self.node_), &json!({ "etiket": tag, "zarf": envelope, "damga": stamp }), time, 100_000);
            let asks = match &r { Ok((400, v)) => named(v), _ => None };
            (r, asks)
        };
        let answer = match with_stamp(&message_stamp_text(tag, envelope), MESSAGE_BITS + size_bits(envelope), work, hand) {
            Ok(r) => r,
            Err(busy) => { *self.refused.borrow_mut() = busy.to_string(); return Put::Busy }
        };
        match answer {
            Ok((200, v)) if v["tamam"] == true => Put::Taken,
            Ok((code, v)) if REFUSED.iter().any(|(c, w)| *c == code && v["hata"] == *w) => { *self.refused.borrow_mut() = v["hata"].to_string(); Put::Refused }
            Err(Lost::NotSent) => Put::NotSent,
            _ => Put::Unknown,
        }
    }
}
/// So much of the time for a message is kept for the node, and not worked away. Of a short time it is half
const ANSWER: Duration = Duration::from_secs(5);
fn to_work(left: Duration) -> Duration { left - ANSWER.min(left / 2) }
#[test]
fn a_short_time_is_shared_with_the_node() {
    let s = Duration::from_secs;
    assert_eq!([s(25), s(10), s(4), s(0)].map(to_work), [s(20), s(5), s(2), s(0)]);
    // no time is left: nothing is worked, and the node is not said to ask for more
    // for a record whose stamp is not found before the search looks at the time
    let z = (0..).map(|n| json!({ "icerik": format!("{n:04x}") })).find(|z| crate::wallet::stamp_within(&message_stamp_text("ab", z), MESSAGE_BITS + size_bits(z), 65_535, None).is_none()).unwrap();
    let web = Web::new("http://127.0.0.1:9");
    web.within(s(0));
    assert!(matches!(web.put("ab", &z), Put::NotSent) && web.refused.borrow().is_empty());
}
/// An answer begins within this time
const QUIET: Duration = Duration::from_secs(10);
/// So many earlier epochs a manifest names at most
const EARLIER: usize = 4;
/// The mailbox that the node has for this address. None: it says that there is none. Err: no answer, or none that its owner has signed
pub(super) struct Published { pub to: RecipientBox, version: i64, before: Vec<i64> }
pub(super) fn published(node_: &str, owner: &str) -> Outcome<Option<Published>> {
    match request_within(&format!("{}/mailbox-of/{}", node_, owner), QUIET, QUIET, 100_000) {
        Ok((200, body)) => serde_json::from_slice::<Value>(&body).ok().and_then(|b| {
            let (to, version) = (RecipientBox::from_manifest(&b, owner)?, crate::services::verify_mailbox_manifest(&b).ok()?.1);
            let g: Value = serde_json::from_str(b["govde"].as_str()?).ok()?;
            Some(Published { to, version, before: g["onceki"].as_array().map(|l| l.iter().filter_map(Value::as_i64).take(EARLIER).collect()).unwrap_or_default() })
        }).map(Some).ok_or_else(|| "the node gave a mailbox that its owner has not signed".into()),
        Ok((404, _)) => Ok(None),
        _ => Err(format!("cannot reach node: {}", node_)),
    }
}
/// The own mailbox: the keys to read with, and which one the network has: `yeni` (the one of this epoch), `eski` (an earlier one, answers still arrive), `yok`
/// (none: nobody can write to this account), `bilinmiyor` (the node did not say). `incomplete`: `ring` has not the keys that the published manifest names. `clock_off`: the clock of
/// this computer is wrong, so nothing was announced, and what is asked for by it lies under other days; it is not compared when the node did not say at the beginning. `older`: messages that
/// the nodes still have may lie under another key than the one of this epoch and the one of the epoch before (`out_of_reach`)
pub(super) struct Own { pub ring: EpochKeyring, pub old: (x25519_dalek::StaticSecret, String), pub state: &'static str, pub incomplete: bool, pub clock_off: bool, pub older: bool }
/// The epochs whose keys others wrote to until a short time ago, the last one first: the published one (`epoch`, if it is not the one of now), and those that its manifest names.
/// The nodes keep mail for 30 days and messages for less, so each one stays for as long after the end of the epoch that replaced it
fn earlier(epoch: Option<i64>, p: &Published, this: i64, now: i64) -> Vec<i64> {
    let mut l: Vec<i64> = Vec::new();
    // without a known key: the epoch in which it was published
    let mut next = if epoch.is_some() || p.version.div_euclid(EPOCH_MS) == this { this } else { p.version.div_euclid(EPOCH_MS) };
    for e in epoch.into_iter().chain(p.before.iter().copied()) {
        if next.saturating_add(1).saturating_mul(EPOCH_MS).saturating_add(KEY_RETENTION_MS) <= now { break; }
        next = e;
        if e != this && !l.contains(&e) { l.push(e); }
    }
    l.truncate(EARLIER);
    l
}
/// May messages that the nodes still have have been written to a key that is neither the one of this epoch nor the one before? Yes, if such a key is published, or was
/// replaced so late. When in its epoch a key was announced nobody says, so the end of that epoch counts
pub(super) fn out_of_reach(epoch: Option<i64>, p: &Published, this: i64, now: i64) -> bool {
    let far = |e: i64| !(0..=1).contains(&(this - e));
    let Some(epoch) = epoch else { return true };
    let mut next = epoch;
    if far(epoch) { return true; }
    for e in &p.before {
        if next.saturating_add(1).saturating_mul(EPOCH_MS).saturating_add((DAYS_BACK + 1) * DAY_MS) <= now { break; }
        if far(*e) { return true; }
        next = *e;
    }
    false
}
/// `surum` of a new manifest: later than the one that is there, also when that one came from a computer whose clock was ahead. Otherwise the start of the epoch, since the moment
/// itself would tell everybody when this account was used, and a message often follows at once; and one more for each earlier epoch that it names. So of two that were made
/// in one epoch the one that knows more wins, wherever the nodes saw it first
fn version(now: i64, there: Option<i64>, earlier: usize) -> i64 { (epoch_of(now, EPOCH_MS) * EPOCH_MS + earlier as i64).max(there.map_or(0, |v| v.saturating_add(1))) }
/// Announces the mailbox key of this epoch, if the network does not have it yet, and looks whether it has it then
pub(super) fn open_mailbox(node_: &str, t: &[u8], h: &Account) -> Own {
    let now = now_();
    let (mut ring, old) = (EpochKeyring::from_seed(t, h.no, now, EPOCH_MS, KEY_RETENTION_MS), derive_mailbox(t, h.no));
    let current = ring.current(now).map(|c| c.2).expect("the current epoch key is always derived");
    // Without an answer nothing is announced: the new manifest would forget the earlier keys that the one there names, and the wallet has no other memory of them
    let look = || published(node_, &h.address).or_else(|_| published(node_, &h.address));
    let Ok(mut there) = look() else { return Own { ring, old, state: "bilinmiyor", incomplete: true, clock_off: false, older: false } };
    let named = |there: &Option<Published>| match there { Some(p) if p.to.mailbox == current => "yeni", Some(_) => "eski", None => "yok" };
    let (mut before, mut older) = (Vec::new(), false);
    if let Some(p) = &there {
        let epoch = if p.to.mailbox == old.1 { None } else { ring.add_published(t, &p.to.mailbox, now) };
        older = out_of_reach(epoch, p, epoch_of(now, EPOCH_MS), now);
        before = earlier(epoch.filter(|_| p.to.mailbox != current), p, epoch_of(now, EPOCH_MS), now);
        for e in &before { ring.add_late(t, *e, now); }
    }
    let complete = named(&there) == "yeni" && there.as_ref().map_or(false, |p| OWN_CAPS.iter().all(|c| p.to.caps.iter().any(|x| x == c)));
    // by a wrong clock it would be the key of another epoch, and the right one would be gone
    let clock_off = clock_is_off(&Web::new(node_), now);
    if !complete && !clock_off {
        let manifest = mailbox_manifest_after(h, &current, version(now, there.as_ref().map(|p| p.version), before.len()), &OWN_CAPS, &before);
        let stamp = prepare_stamp(&format!("kutu|{}", sha(&manifest.to_string())), MAILBOX_BITS);
        let _ = hand_over_within(&format!("{}/mailbox-of", node_), &json!({ "beyan": manifest, "damga": stamp }), Duration::from_secs(60), 100_000);
        match look() { Ok(x) => there = x, Err(_) => return Own { ring, old, state: "bilinmiyor", incomplete: false, clock_off: false, older } }
    }
    let state = named(&there);
    Own { ring, old, state, incomplete: false, clock_off, older }
}
pub(super) const NOT_OPEN: &str = "the node did not take the announcement of your mailbox";
pub(super) const NOT_SAID: &str = "the node did not say whether it has your mailbox";
/// A note for people on stderr. Whoever started this program may be gone: `eprintln!` would end it as a failure, though the name is bought or the message is sent
pub(super) fn note(text: &str) { use std::io::Write; let _ = writeln!(std::io::stderr(), "{}", text); }
pub(super) const CLOCK: &str = "the clock of this computer is not the one of the node or of its peers";
/// For people: who can write to this account
pub(super) fn mailbox_note(state: &str, clock_off: bool) {
    if clock_off { return note(&format!("WARNING: {}. By such a clock no mailbox is announced, and what came in may not be found", CLOCK)); }
    match state { "yeni" => {} "bilinmiyor" => note(&format!("WARNING: {}", NOT_SAID)), _ => note(&format!("WARNING: {}. {}", NOT_OPEN, if state == "eski" { "An earlier one is there, so messages still reach you" } else { "Nobody can write to you until it does" })) }
}

// ---------------------------------------------------------------- for a program
/// What a program that asked for data gets when it goes wrong: a code. The error text goes to stderr as always
#[derive(Default)]
pub(super) struct Data { asked: Cell<Option<bool>>, code: Cell<Option<&'static str>> }
impl Data {
    /// `msg-send --as json`, `msg-room` (true) or `msg-read --as lines` (false)
    pub fn expect(&self, command: &str, form: Option<&str>) -> bool { self.asked.set(match (command, form) { ("msg-send", Some("json")) | ("msg-room", _) => Some(true), ("msg-read", Some("lines")) => Some(false), _ => None }); self.asked.get().is_some() }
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
        "saat" => "the clock of this computer has jumped, or is not the one of the node or of its peers. Nothing was sent.".into(),
        "dugum" => format!("cannot reach node: {}", node_),
        "ret" => format!("node rejected the message: {}", refused),
        "yogun" => refused.into(),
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
/// The names of the people in one answer. The node is asked for them for this `time` in all; after that, and if it knows none, people have their address only
pub(super) struct Names<'a> { node_: &'a str, until: Instant, known: HashMap<String, Option<String>> }
impl<'a> Names<'a> {
    pub fn new(node_: &'a str, time: Duration) -> Self { Names { node_, until: Instant::now() + time, known: HashMap::new() } }
    pub fn of(&mut self, address: &str) -> Option<String> {
        if let Some(n) = self.known.get(address) { return n.clone(); }
        let name = known_name(self.node_, address, self.until);
        self.known.insert(address.to_string(), name.clone());
        name
    }
}
/// The form of the window of today: one list with what came in, the oldest first, and no larger than the lines. True: something was left out
pub(super) fn one_list(r: &Reading, names: &mut Names) -> (Value, bool) {
    let (mut l, mut all) = (Vec::new(), 0);
    for m in &r.messages {
        let x = letter_data(&MailItem { sender: m.named.clone(), subject: m.subject.clone(), text: m.text.clone(), time_: m.time, sig_ok: m.valid, to_me: m.valid }, names);
        all += x.to_string().len() + 1;
        if all > PRINTED_AT_MOST { break; }
        l.push(x);
    }
    let cut = l.len() < r.messages.len();
    l.reverse();
    (Value::Array(l), cut)
}
/// `yon` says which side wrote it, `kisi` who the other side is. The name of a sender whose signature is wrong is not looked for: he is only claimed
fn item(m: &Message, names: &mut Names) -> Value {
    let name = if m.valid { names.of(&m.who) } else { None };
    json!({ "id": m.id, "gecici": m.one_time_key, "yon": if m.out { "giden" } else { "gelen" }, "kisi": m.who, "kisiJj": write_address(&m.who).unwrap_or_default(), "kisiAd": name.unwrap_or_default(),
        "metin": m.whole_text(), "zaman": m.time, "imzaTamam": m.valid, "imzaTuru": if m.permitted { "izin" } else { "hesap" } })
}
/// A reading as lines of at most 1 MB. The last one says so: a wallet that was stopped half way would look like a short list. `to`: the line that is answered, in a session, and its `eskiAnahtar`
pub(super) fn reading_lines(mut r: Reading, address: &str, state: &str, to: Option<(&Value, bool)>, mut names: Names) -> Vec<String> {
    let line = |v: Value| { let Value::Object(v) = v else { unreachable!() }; Value::Object(to.map(|n| ("to".to_string(), n.0.clone())).into_iter().chain(v).collect()).to_string() };
    let (mut lines, mut part, mut size, mut all) = (Vec::new(), Vec::new(), 0, 0);
    for m in &r.messages {
        let x = item(m, &mut names);
        let n = x.to_string().len() + 1;
        all += n;
        if all > PRINTED_AT_MOST { r.more = true; break; }
        if size + n > LINE && !part.is_empty() { lines.push(line(json!({ "mesajlar": std::mem::take(&mut part) }))); size = 0; }
        size += n;
        part.push(x);
    }
    r.more |= r.hidden.len() > HIDDEN;
    r.hidden.truncate(HIDDEN);
    let mut last = json!({ "mesajlar": part, "son": true, "adres": address, "kutu": state, "enCok": longest_text(), "gosterilmeyen": r.hidden, "gidenEksik": r.copies_missing, "dahaVar": r.more });
    if let Some((_, older)) = to { last["eskiAnahtar"] = json!(older); }
    lines.push(line(last));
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
            // in a session each line names the question
            let (r, asked) = (r, json!(41));
            let to = (n == 1_300).then_some((&asked, true));
            let lines = reading_lines(r, "me", "yeni", to, Names::new("", Duration::ZERO));
            assert!(lines.iter().all(|l| l.starts_with("{\"to\":41,") == to.is_some()));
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
            if n == 0 { continue; }
            // the other form: what a record names as its sender can be long too, and is not counted by anybody else
            let named = |i| Message { named: "\u{1}".repeat(1_400), text: String::new(), ..one(i) };
            let (l, cut) = one_list(&Reading { messages: (0..n).map(named).collect(), ..Default::default() }, &mut Names::new("", Duration::ZERO));
            let (size, l) = (l.to_string().len(), l.as_array().unwrap().clone());
            assert!(size < 15_000_000 && cut == (n > 1_640) && cut == (l.len() < n), "{size} {}", l.len());
            assert_eq!(v.last().unwrap()["gosterilmeyen"].as_array().unwrap().len(), hidden.min(HIDDEN));
        }
    }
    /// A node that takes the question and says nothing: the time for the names is over all the same, and the next one is not asked for
    #[test]
    fn the_names_have_an_end() {
        let l = std::net::TcpListener::bind("127.0.0.1:0").unwrap();
        let node = format!("http://{}", l.local_addr().unwrap());
        let begun = Instant::now();
        let mut names = Names::new(&node, Duration::from_secs(1));
        assert!(names.of(&"a".repeat(88)).is_none() && names.of(&"b".repeat(88)).is_none());
        assert!(begun.elapsed() < Duration::from_secs(4), "{:?}", begun.elapsed());
    }
    #[test]
    fn a_key_that_no_session_has() {
        let p = |before: &[i64]| Published { to: RecipientBox { mailbox: String::new(), caps: vec![] }, version: 0, before: before.to_vec() };
        let at = |day: i64| 100 * EPOCH_MS + day * DAY_MS;
        for (published, before, day, yes) in [
            (Some(100), &[][..], 1, false), (Some(99), &[], 1, false), (Some(97), &[], 29, true), (None, &[], 1, true), (Some(101), &[100], 29, true),
            // replaced in this epoch, nobody says when; a session that ended before it began, or another command, may have done it
            (Some(100), &[97], 29, true), (Some(100), &[99], 29, false), (Some(100), &[99, 101], 1, true),
            // replaced in the epoch before: its last messages are gone eight days after the end of that one
            (Some(100), &[99, 98], 7, true), (Some(100), &[99, 98], 8, false), (Some(99), &[98], 7, true), (Some(99), &[98], 8, false),
        ] { assert_eq!(out_of_reach(published, &p(before), 100, at(day)), yes, "{published:?} {before:?} {day}"); }
    }
    /// An earlier epoch is named for 30 days after the end of the one that replaced it. A month later one does not know it any more, however regularly the wallet is used
    #[test]
    fn earlier_epochs_are_forgotten() {
        let p = |version: i64, before: &[i64]| Published { to: RecipientBox { mailbox: String::new(), caps: vec![] }, version, before: before.to_vec() };
        let at = |epoch: i64, day: i64| epoch * EPOCH_MS + day * DAY_MS;
        // every month: the last one, and the one before it until the 30 days are over
        assert_eq!(earlier(Some(99), &p(at(99, 0), &[98, 97]), 100, at(100, 1)), [99, 98]);
        assert_eq!(earlier(Some(99), &p(at(99, 0), &[98, 97]), 100, at(100, 30) - 1), [99, 98]);
        let mut named = vec![];
        for e in 90..100 { named = earlier(Some(e - 1), &p(at(e - 1, 0), &named), e, at(e, 3)); }
        assert_eq!(named, [98, 97]);
        // a long pause: the one that was published then is written to until today
        assert_eq!(earlier(Some(90), &p(at(90, 0), &[89, 88]), 100, at(100, 0)), [90]);
        // announced again in the same epoch, two computers that do not agree on the epoch, and a key that is none of ours
        assert_eq!(earlier(None, &p(at(100, 0), &[95, 94]), 100, at(100, 9)), [95]);
        assert_eq!(earlier(Some(101), &p(at(101, 0), &[100, 101, 100, 95]), 100, at(100, 9)), [101, 95]);
        assert_eq!((earlier(None, &p(at(99, 0), &[95]), 100, at(100, 9)), earlier(None, &p(at(97, 0), &[95]), 100, at(100, 9))), (vec![95], vec![]));
        assert_eq!(earlier(Some(i64::MAX), &p(i64::MAX, &[i64::MIN, 5]), 100, at(100, 9)), [i64::MAX, i64::MIN]);
    }
    /// The rule of the node decides which of two manifests stays, in whatever order they come
    #[test]
    fn the_manifest_that_knows_more_stays() {
        use crate::services::mailbox_replaces;
        let now = 100 * EPOCH_MS + 9;
        let (poor, rich) = (version(now, None, 0), version(now, None, 2));
        assert_eq!((poor, rich), (100 * EPOCH_MS, 100 * EPOCH_MS + 2));
        assert!(mailbox_replaces(Some(poor), rich) && !mailbox_replaces(Some(rich), poor) && !mailbox_replaces(Some(rich), rich));
        // one that follows on a published one always replaces it, also in the same epoch or after a clock that was ahead
        for there in [0, 99 * EPOCH_MS + 4, poor, rich, now + EPOCH_MS] { assert!(mailbox_replaces(Some(there), version(now, Some(there), 0)), "{there}"); }
        assert!(version(now + EPOCH_MS, Some(rich), 0) == 101 * EPOCH_MS);
    }
    /// Whatever has no code of its own happened before anything went out
    #[test]
    fn an_error_has_a_code() {
        for (text, code) in [("cannot reach node: http://x", "dugum"), ("OTHER NETWORK: this", "ag"), ("wrong password", "parola"), ("no keystore: x", "kasa"), ("keystore is broken", "kasa")] { assert_eq!(Data::of(text), code); }
    }
}
