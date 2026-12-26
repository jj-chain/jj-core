//! Messages between two accounts: what is written, where it is put, and what a reader takes for true. PROTOCOL.md, "Messages". No network in here: it stands
//! behind `Relay`, so that the trials need none.
use crate::chain::{sha, sig_valid};
use crate::services::is_address;
use crate::wallet::*;
use serde_json::{json, Value};
use std::collections::{HashMap, HashSet};
use x25519_dalek::StaticSecret;

/// What a node said when it was given an envelope
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Put { Taken, Refused, NotSent, Unknown }
/// The node that keeps the envelopes
pub trait Relay {
    /// what lies under this tag. None: no answer
    fn envelopes(&self, tag: &str) -> Option<Vec<Value>>;
    fn put(&self, tag: &str, envelope: &Value) -> Put;
}

// ---------------------------------------------------------------- the copies of what was sent
/// The secret from which the tags of the sender's copies are made: one for each mailbox key. Whoever does not have that key cannot tell where they lie
pub fn copies_secret(mailbox: &StaticSecret) -> [u8; 32] { hmac512(b"jj giden etiketi", &[&mailbox.to_bytes()])[..32].try_into().unwrap() }
/// The tag of the copy number `n` of a day. One tag for each: under one tag all copies of a sender would lie together
pub fn copy_tag(secret: &[u8; 32], day: i64, n: u32) -> String { sha(&format!("jj-giden|{}|{}|{}", hex::encode(secret), day, n))[..24].to_string() }
/// A reader asks for the copies of a day one after the other, and stops after so many tags with nothing under them. More than one, because a node may have missed one
pub const EMPTY_TAGS: u32 = 4;
/// No more copies than this are asked for in a day: a node that gives something for every tag would keep a reader for ever
const DAY_AT_MOST: u32 = 2_000;
/// The number of the next copy of this day: behind the last one. Asked for in growing steps, so that the hundredth message of a day does not cost a hundred questions
fn next_copy(relay: &dyn Relay, secret: &[u8; 32], day: i64) -> Option<u32> {
    let empty = |n: u32| relay.envelopes(&copy_tag(secret, day, n)).map(|l| l.is_empty());
    if empty(0)? { return Some(0); }
    let (mut full, mut free) = (0u32, 1u32);
    while !empty(free)? { (full, free) = (free, free * 2); if free > 1 << 20 { return None; } }
    while free - full > 1 { let n = full + (free - full) / 2; if empty(n)? { free = n } else { full = n } }
    Some(free)
}

// ---------------------------------------------------------------- writing
/// `alici` stands in the sender's copy only: the address of the one it went to
fn inner(from: &str, mailbox: &str, recipient: Option<&str>, text: &str, time: i64) -> String {
    let mut g = json!({ "kimden": from, "kime": mailbox, "konu": "", "metin": text, "zaman": time });
    if let Some(a) = recipient { g["alici"] = json!(a); }
    g.to_string()
}
/// The bytes that the longest form of a record with this text needs: a copy, signed with a key that brings a permission. Every form has this size, so the size
/// does not tell them apart, and what can be sent can also be kept
fn longest_form(text: &str) -> usize {
    let (key, number) = ("0".repeat(88), 1_000_000_000_000i64);
    let permission = json!({ "anahtar": "0".repeat(64), "baslar": number, "biter": number, "imza": "0".repeat(128) });
    json!({ "ic": inner(&key, &key, Some(&key), text, number), "imza": "0".repeat(128), "izin": permission }).to_string().len()
}
/// The longest text that can be sent, in bytes of UTF-8, if it has no quotation marks, backslashes, line breaks or control characters: each of those takes the
/// room of several
pub fn longest_text() -> usize { MESSAGE_ENVELOPE_MAX - PAD_HEADER - longest_form("") }
pub fn fits(text: &str) -> bool { PAD_HEADER + longest_form(text) <= MESSAGE_ENVELOPE_MAX }
fn seal(h: &Account, ic: &str, mailbox: &str, text: &str, pads: bool) -> Option<Value> {
    let outer = json!({ "ic": ic, "imza": h.sign_(ic.as_bytes()) }).to_string();
    if pads { seal_to_size(&outer, mailbox, Padding::message().padded_size(longest_form(text))) } else { seal_bytes(outer.as_bytes(), mailbox) }
}
/// Where a message goes: the address, and the mailbox key and padding that its manifest names
pub struct To<'a> { pub address: &'a str, pub mailbox: &'a str, pub pads: bool }
/// `copy`: the id of the copy, if the node holds one
#[derive(Debug, PartialEq, Eq)]
pub struct Sent { pub time: i64, pub copy: Option<String> }
/// Does the node hold this envelope?
fn held(relay: &dyn Relay, tag: &str, envelope: &Value) -> Option<bool> { relay.envelopes(tag).map(|l| l.contains(envelope)) }
/// Sends a message and keeps a copy for the sender (`own`: the mailbox secret of the present epoch). Sent is only what the node holds afterwards. The codes of the
/// errors: `uzun`, `kutu-yok`, `saat`, `dugum`, `ret`: nothing went out. `dolu`, `bilinmiyor`: it may have
pub fn send(relay: &dyn Relay, h: &Account, own: &StaticSecret, to: &To, text: &str, now: &dyn Fn() -> i64) -> Result<Sent, &'static str> {
    if !fits(text) { return Err("uzun"); }
    let time = now();
    let ic = inner(&h.address, &mailbox_key(to.mailbox).ok_or("kutu-yok")?, None, text, time);
    let envelope = seal(h, &ic, to.mailbox, text, to.pads).ok_or("kutu-yok")?;
    let day = now().div_euclid(DAY_MS);
    if !day_fits(time, day) { return Err("saat"); }
    let tag = message_tag(to.mailbox, day);
    let put = relay.put(&tag, &envelope);
    match put { Put::NotSent => return Err("dugum"), Put::Refused => return Err("ret"), Put::Taken | Put::Unknown => {} }
    match (held(relay, &tag, &envelope), put) { (Some(true), _) => {} (Some(false), Put::Taken) => return Err("dolu"), _ => return Err("bilinmiyor") }
    // a message to the own address is there already
    let copy = if to.address == h.address { None } else { keep_copy(relay, h, own, to.address, text, time, now) };
    Ok(Sent { time, copy })
}
fn keep_copy(relay: &dyn Relay, h: &Account, own: &StaticSecret, recipient: &str, text: &str, time: i64, now: &dyn Fn() -> i64) -> Option<String> {
    let mailbox = mailbox_public_of(own);
    let ic = inner(&h.address, &mailbox, Some(recipient), text, time);
    let envelope = seal(h, &ic, &mailbox, text, true)?;
    let (secret, day) = (copies_secret(own), now().div_euclid(DAY_MS));
    if !day_fits(time, day) { return None; }
    let tag = copy_tag(&secret, day, next_copy(relay, &secret, day)?);
    if matches!(relay.put(&tag, &envelope), Put::NotSent | Put::Refused) { return None; }
    (held(relay, &tag, &envelope) == Some(true)).then(|| id_of(&ic))
}

// ---------------------------------------------------------------- reading
/// What names a message: its signed text, not its envelope. One text can be sealed, and an envelope posted, more than once
fn id_of(ic: &str) -> String { sha(ic)[..16].to_string() }
/// A message signed long ago can be posted again under the tag of any day. So its time must fit the tag it lies under: the same day, or the last hour of the day
/// before (the time is taken before the tag is made)
fn day_fits(time: i64, day: i64) -> bool { let d = time.div_euclid(DAY_MS); d == day || d == day - 1 && time.rem_euclid(DAY_MS) >= DAY_MS - 3_600_000 }
/// One message of a reading. `out`: written by this account, and then `who` is the one it went to; otherwise the one it came from, "" if that is no address.
/// `copy`: read from the sender's copies. `valid`: signed by that sender, for this mailbox, on that day
#[derive(Clone, Debug, PartialEq, Eq)]
pub struct Message { pub id: String, pub one_time_key: String, pub out: bool, pub copy: bool, pub who: String, pub subject: String, pub text: String, pub time: i64, pub valid: bool }
/// `hidden`: the one-time keys of envelopes under the reader's tags that are not among the messages. `copies_missing`: the node did not answer for the copies.
/// `more`: there are more than are given
#[derive(Debug, Default)]
pub struct Reading { pub messages: Vec<Message>, pub hidden: Vec<String>, pub copies_missing: bool, pub more: bool }
/// Whose messages are read: the mailbox secrets of the epochs, and other ones that others may still write to
pub struct Reader<'a> { pub address: &'a str, pub epochs: &'a [(i64, StaticSecret)], pub others: &'a [StaticSecret] }

/// None: it does not open, or it does not belong where it lies
fn message(z: &Value, secret: &StaticSecret, mailbox: &str, own: &str, day: i64, copy: bool) -> Option<Message> {
    let p = crate::strict::json(open_envelope(z, secret)?.as_bytes())?;
    let ic = p["ic"].as_str()?;
    let g = crate::strict::json(ic.as_bytes())?;
    if g.get("alici").is_some() != copy { return None; }
    let (text, from, time) = (|k: &str| g[k].as_str().unwrap_or("").to_string(), g["kimden"].as_str().unwrap_or(""), crate::chain::full(g.get("zaman")).unwrap_or(0));
    // a permission is not known to this wallet: what is signed with another key than the account's counts as not signed
    let valid = p.get("izin").is_none() && is_address(from) && g["kime"] == *mailbox && day_fits(time, day) && sig_valid(from, p["imza"].as_str().unwrap_or(""), ic.as_bytes());
    // anybody can seal something to this mailbox and post it beside a copy: only what this account signed is a copy
    if copy && !(valid && from == own && is_address(&text("alici"))) { return None; }
    let out = valid && from == own;
    let who = if copy { text("alici") } else if is_address(from) { from.to_string() } else { String::new() };
    Some(Message { id: id_of(ic), one_time_key: z["gecici"].as_str()?.to_string(), out, copy, who, subject: text("konu"), text: text("metin"), time, valid })
}
/// So many days before today are read. The nodes keep messages for a week
pub const DAYS_BACK: i64 = 7;
/// Everything the node holds for this reader, the newest day first, and at most about `most` bytes of text. None: the node did not answer
pub fn read(relay: &dyn Relay, reader: &Reader, now: i64, most: usize) -> Option<Reading> {
    let (mut r, mut at, mut hidden, mut bytes) = (Reading::default(), HashMap::<String, usize>::new(), Vec::new(), 0usize);
    // nobody can have written to the key of an epoch before it began
    let first = |e: i64| (e * EPOCH_MS).div_euclid(DAY_MS) - 1;
    let mailboxes: Vec<(StaticSecret, String, i64)> = reader.epochs.iter().map(|(e, s)| (first(*e), s)).chain(reader.others.iter().map(|s| (i64::MIN, s))).map(|(d, s)| (s.clone(), mailbox_public_of(s), d)).collect();
    let mut take = |l: Vec<Value>, (secret, mailbox, _): &(StaticSecret, String, i64), day: i64, copy: bool, r: &mut Reading| {
        for z in l {
            let key = z["gecici"].as_str().filter(|g| g.len() == 88 && g.bytes().all(|c| c.is_ascii_digit() || (b'a'..=b'f').contains(&c))).unwrap_or("").to_string();
            bytes += 100;
            let Some(m) = message(&z, secret, mailbox, reader.address, day, copy) else { hidden.push(key); continue };
            match at.get(&m.id) {
                // the same text again. The one whose signature and day are right is the message
                Some(&i) if r.messages[i].valid || !m.valid => hidden.push(key),
                Some(&i) => { hidden.push(std::mem::replace(&mut r.messages[i], m).one_time_key); }
                None => { bytes += json!(m.text).to_string().len() + m.subject.len() + 600; at.insert(m.id.clone(), r.messages.len()); r.messages.push(m); }
            }
        }
        bytes < most
    };
    let today = now.div_euclid(DAY_MS);
    'days: for day in (today - DAYS_BACK..=today).rev() {
        for m in mailboxes.iter().filter(|m| day >= m.2) { if !take(relay.envelopes(&message_tag(&m.1, day))?, m, day, false, &mut r) { r.more = true; break 'days; } }
        for (i, (epoch, secret)) in reader.epochs.iter().enumerate() {
            // a copy is sealed to the key of the epoch in which it was written; a session may outlast that by an hour
            if r.copies_missing || day < (epoch * EPOCH_MS).div_euclid(DAY_MS) || day > ((epoch + 1) * EPOCH_MS + 3_600_000).div_euclid(DAY_MS) { continue; }
            let (k, mut n, mut empty) = (copies_secret(secret), 0u32, 0u32);
            while empty < EMPTY_TAGS {
                let Some(l) = relay.envelopes(&copy_tag(&k, day, n)) else { r.copies_missing = true; break };
                if l.is_empty() { empty += 1 } else { empty = 0 }
                n += 1;
                if n >= DAY_AT_MOST { r.more = true; break; }
                if !take(l, &mailboxes[i], day, true, &mut r) { r.more = true; break 'days; }
            }
        }
    }
    let shown: HashSet<&str> = r.messages.iter().map(|m| m.one_time_key.as_str()).collect();
    let mut seen = HashSet::new();
    hidden.retain(|k| !k.is_empty() && !shown.contains(k.as_str()) && seen.insert(k.clone()));
    r.hidden = hidden;
    r.messages.sort_by(|a, b| (b.time, &b.id).cmp(&(a.time, &a.id)));
    Some(r)
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::cell::{Cell, RefCell};
    const NOON: i64 = 20_800 * DAY_MS + DAY_MS / 2;
    const T: i64 = 20_800;
    /// A node: the envelopes by tag, how many it keeps under one, and what goes wrong. `loses`: tags of which it says that it took something, and has nothing. `asked`: the questions so far
    #[derive(Default)]
    struct Node { all: RefCell<HashMap<String, Vec<Value>>>, room: Option<usize>, says: Option<Put>, silent_for: RefCell<HashSet<String>>, silent: Cell<bool>, silent_after_put: bool, loses: RefCell<HashSet<String>>, asked: Cell<usize>, put: RefCell<Vec<String>> }
    impl Relay for Node {
        fn envelopes(&self, tag: &str) -> Option<Vec<Value>> {
            self.asked.set(self.asked.get() + 1);
            if self.silent.get() || self.silent_for.borrow().contains(tag) { return None; }
            Some(self.all.borrow().get(tag).cloned().unwrap_or_default())
        }
        fn put(&self, tag: &str, z: &Value) -> Put {
            if self.silent_after_put { self.silent.set(true); }
            if matches!(self.says, Some(Put::Refused | Put::NotSent)) { return self.says.unwrap(); }
            self.put.borrow_mut().push(tag.into());
            let mut all = self.all.borrow_mut();
            let l = all.entry(tag.into()).or_default();
            if l.len() < self.room.unwrap_or(200) && !self.loses.borrow().contains(tag) { l.push(z.clone()); }
            self.says.unwrap_or(Put::Taken)
        }
    }
    impl Node {
        fn lay(&self, tag: &str, z: Value) { self.all.borrow_mut().entry(tag.into()).or_default().push(z); }
        fn everything(&self) -> Vec<Value> { self.all.borrow().values().flatten().cloned().collect() }
    }
    struct Person { h: Account, epoch: i64, secret: StaticSecret, mailbox: String }
    fn person(n: u8, time: i64) -> Person {
        let seed = [n; 64];
        let epoch = epoch_of(time, EPOCH_MS);
        let (secret, mailbox) = derive_epoch_mailbox(&seed, 0, epoch);
        Person { h: account(&seed, 0), epoch, secret, mailbox }
    }
    impl Person {
        fn send(&self, node: &Node, to: &Person, text: &str, time: i64) -> Result<Sent, &'static str> { send(node, &self.h, &self.secret, &To { address: &to.h.address, mailbox: &to.mailbox, pads: true }, text, &|| time) }
        fn read(&self, node: &Node, now: i64) -> Reading { read(node, &Reader { address: &self.h.address, epochs: &[(self.epoch, self.secret.clone())], others: &[] }, now, usize::MAX).unwrap() }
        fn seal_ic(&self, ic: &str, mailbox: &str) -> Value { seal(&self.h, ic, mailbox, "", true).unwrap() }
    }
    fn texts(r: &Reading) -> Vec<(&str, bool, bool)> { r.messages.iter().map(|m| (m.text.as_str(), m.out, m.valid)).collect() }

    #[test]
    fn both_sides_read_what_was_sent() {
        let (node, a, b, c) = (Node::default(), person(1, NOON), person(2, NOON), person(3, NOON));
        let sent = a.send(&node, &b, "hello \"b\"\n", NOON).unwrap();
        b.send(&node, &a, "hello a", NOON + 1).unwrap();
        a.send(&node, &c, "for c", NOON + 2).unwrap();
        let r = a.read(&node, NOON + 3);
        assert_eq!(texts(&r), [("for c", true, true), ("hello a", false, true), ("hello \"b\"\n", true, true)]);
        assert_eq!(r.messages.iter().map(|m| m.who.as_str()).collect::<Vec<_>>(), [&c.h.address, &b.h.address, &b.h.address]);
        assert_eq!((sent.time, sent.copy.as_ref()), (NOON, Some(&r.messages[2].id)));
        assert_eq!(texts(&b.read(&node, NOON + 3)), [("hello a", true, true), ("hello \"b\"\n", false, true)]);
        assert_eq!(texts(&c.read(&node, NOON + 3)), [("for c", false, true)]);
        assert!(!r.copies_missing && !r.more && r.hidden.is_empty());
        // a week later it is still read, a day after that it is not asked for
        assert_eq!((a.read(&node, NOON + 7 * DAY_MS).messages.len(), a.read(&node, NOON + 8 * DAY_MS).messages.len()), (3, 0));
    }
    /// Nobody but the sender can open a copy, find its tag, or see that two copies belong together
    #[test]
    fn a_copy_is_the_senders_alone() {
        let (node, a, b) = (Node::default(), person(1, NOON), person(2, NOON));
        for i in 0..5 { a.send(&node, &b, "x", NOON + i).unwrap(); }
        let public = [message_tag(&a.mailbox, T), message_tag(&b.mailbox, T)];
        let copies: Vec<String> = node.all.borrow().keys().filter(|t| !public.contains(t)).cloned().collect();
        assert_eq!(copies.len(), 5, "each under a tag of its own");
        assert!(node.all.borrow().iter().filter(|x| copies.contains(x.0)).all(|(_, l)| l.len() == 1 && open_envelope(&l[0], &b.secret).is_none()));
        // the tags are fixed: a wallet on another computer finds them (PROTOCOL.md)
        assert_eq!(copy_tag(&[7; 32], 20_800, 3), sha(&format!("jj-giden|{}|20800|3", "07".repeat(32)))[..24]);
    }
    #[test]
    fn the_size_does_not_tell_a_message_from_a_copy() {
        let (a, b) = (person(1, NOON), person(2, NOON));
        // of many lengths: a size that went by the form itself would differ only just below the next step
        let lengths: Vec<String> = (0..60).map(|i| "x".repeat(i * 50)).collect();
        for text in ["", "short", &"\u{1}\"\n".repeat(90), &"ş".repeat(longest_text() / 2)].into_iter().chain(lengths.iter().map(String::as_str)) {
            let node = Node::default();
            a.send(&node, &b, text, NOON).unwrap();
            let sizes: HashSet<usize> = node.everything().iter().map(|z| z["icerik"].as_str().unwrap().len()).collect();
            assert_eq!((node.everything().len(), sizes.len()), (2, 1), "{sizes:?}");
            assert!(sizes.iter().all(|n| *n <= 2 * MESSAGE_ENVELOPE_MAX));
        }
    }
    #[test]
    fn what_is_too_long_is_refused_before_anything_goes_out() {
        let (node, a, b) = (Node::default(), person(1, NOON), person(2, NOON));
        assert!(longest_text() > 8_000, "{}", longest_text());
        assert_eq!(a.send(&node, &b, &"x".repeat(longest_text() + 1), NOON), Err("uzun"));
        assert_eq!(a.send(&node, &b, &"\"".repeat(longest_text() / 2), NOON), Err("uzun"), "a quotation mark takes more room");
        assert_eq!(node.asked.get() + node.put.borrow().len(), 0);
        a.send(&node, &b, &"x".repeat(longest_text()), NOON).unwrap();
    }
    /// Sent is what the node holds, whatever it said
    #[test]
    fn sent_means_held() {
        let (a, b) = (person(1, NOON), person(2, NOON));
        let send = |node: &Node| (a.send(node, &b, "x", NOON).map(|s| s.copy.is_some()), node.put.borrow().len());
        assert_eq!(send(&Node::default()), (Ok(true), 2));
        assert_eq!(send(&Node { room: Some(0), ..Default::default() }), (Err("dolu"), 1), "and no copy of what is not known to have gone");
        assert_eq!(send(&Node { says: Some(Put::Refused), ..Default::default() }), (Err("ret"), 0));
        assert_eq!(send(&Node { says: Some(Put::NotSent), ..Default::default() }), (Err("dugum"), 0));
        assert_eq!(send(&Node { says: Some(Put::Unknown), ..Default::default() }), (Ok(true), 2), "the answer was lost, the message was not");
        assert_eq!(send(&Node { says: Some(Put::Unknown), room: Some(0), ..Default::default() }), (Err("bilinmiyor"), 1));
        assert_eq!(send(&Node { silent_after_put: true, ..Default::default() }), (Err("bilinmiyor"), 1));
        let node = Node::default();
        node.silent_for.borrow_mut().insert(copy_tag(&copies_secret(&a.secret), T, 0));
        assert_eq!(send(&node), (Ok(false), 1), "the message is there, the copy is not");
        let forgets = Node::default();
        forgets.loses.borrow_mut().insert(copy_tag(&copies_secret(&a.secret), T, 0));
        assert_eq!(send(&forgets), (Ok(false), 2), "it says that it took the copy, and does not hold it");
        // a broken mailbox key, one of small order, and a clock that jumps
        for bad in ["", &b.mailbox[1..], &format!("{}{}", &b.mailbox[..24], "0".repeat(64))] {
            assert_eq!(super::send(&node, &a.h, &a.secret, &To { address: &b.h.address, mailbox: bad, pads: true }, "x", &|| NOON).err(), Some("kutu-yok"));
        }
        let clock = Cell::new(NOON);
        assert_eq!(super::send(&node, &a.h, &a.secret, &To { address: &b.h.address, mailbox: &b.mailbox, pads: true }, "x", &|| { clock.set(clock.get() + DAY_MS); clock.get() }), Err("saat"));
        assert_eq!(node.put.borrow().len(), 1);
    }
    /// It is one envelope, not two, and it is an own message
    #[test]
    fn a_message_to_oneself() {
        let (node, a) = (Node::default(), person(1, NOON));
        assert_eq!(a.send(&node, &a, "note", NOON).unwrap().copy, None);
        let r = a.read(&node, NOON);
        assert_eq!((node.everything().len(), texts(&r), r.messages[0].who == a.h.address), (1, vec![("note", true, true)], true));
    }
    /// Anybody can take an envelope from a node and post it again under the tag of a later day
    #[test]
    fn a_message_posted_again_later_is_not_new() {
        let (a, b) = (person(1, NOON), person(2, NOON));
        for (time, later, valid) in [(NOON, 1, false), (NOON, 3, false), (NOON, -1, false), (NOON + DAY_MS / 2 - 3_600_001, 1, false), (NOON + DAY_MS / 2 - 3_600_000, 1, true), (NOON + DAY_MS / 2 - 1, 1, true), (NOON + DAY_MS / 2 - 1, 2, false)] {
            let node = Node::default();
            a.send(&node, &b, "yes", time).unwrap();
            let z = node.all.borrow()[&message_tag(&b.mailbox, T)][0].clone();
            // the first one is no longer there
            let other = Node::default();
            other.lay(&message_tag(&b.mailbox, T + later), z.clone());
            assert_eq!(texts(&b.read(&other, NOON + 3 * DAY_MS)), [("yes", false, valid)], "{time} {later}");
            // both are there: one message, and it is the right one
            node.lay(&message_tag(&b.mailbox, T + later), z);
            let r = b.read(&node, NOON + 3 * DAY_MS);
            assert_eq!((texts(&r), r.hidden.len()), (vec![("yes", false, true)], 0), "the same envelope is not among the hidden ones: its key is shown");
        }
    }
    /// The recipient can seal the signed text anew; the sender's own node can hold it twice
    #[test]
    fn one_text_is_one_message() {
        let (node, a, b) = (Node::default(), person(1, NOON), person(2, NOON));
        let ic = inner(&a.h.address, &b.mailbox, None, "once", NOON);
        let (first, second) = (a.seal_ic(&ic, &b.mailbox), a.seal_ic(&ic, &b.mailbox));
        let forged = person(9, NOON).seal_ic(&ic, &b.mailbox);
        for (l, kept) in [([&first, &second], &first), ([&forged, &first], &first), ([&first, &forged], &first)] {
            node.all.borrow_mut().clear();
            for z in l { node.lay(&message_tag(&b.mailbox, T), z.clone()); }
            let r = b.read(&node, NOON);
            let other = l.into_iter().find(|z| *z != kept).unwrap();
            assert_eq!((texts(&r), json!(r.messages[0].one_time_key) == kept["gecici"], json!(r.hidden)), (vec![("once", false, true)], true, json!([other["gecici"]])));
        }
        // the first bit of a one-time key counts for nothing in X25519: the same envelope would have a second spelling
        let mut z = first.clone();
        let g = z["gecici"].as_str().unwrap().to_string();
        z["gecici"] = json!(format!("{}{:02x}", &g[..86], u8::from_str_radix(&g[86..], 16).unwrap() | 0x80));
        assert!(open_envelope(&first, &b.secret).is_some() && open_envelope(&z, &b.secret).is_none());
    }
    #[test]
    fn what_does_not_belong_there_is_not_shown() {
        let (node, a, b) = (Node::default(), person(1, NOON), person(2, NOON));
        let (public, k) = (message_tag(&a.mailbox, T), copies_secret(&a.secret));
        let ic = |from: &Person, to: &str, alici: Option<&str>, text: &str| inner(&from.h.address, to, alici, text, NOON);
        // under a public tag: a copy, somebody else's envelope, and no message at all
        node.lay(&public, a.seal_ic(&ic(&a, &a.mailbox, Some(&b.h.address), "copy"), &a.mailbox));
        node.lay(&public, b.seal_ic(&ic(&b, &b.mailbox, None, "not for a"), &b.mailbox));
        node.lay(&public, seal_envelope("no record", &a.mailbox).unwrap());
        // among the copies: a message, one that somebody else signed in a's name or in the own name, and one for nobody
        for (i, z) in [a.seal_ic(&ic(&a, &a.mailbox, None, "message"), &a.mailbox), b.seal_ic(&ic(&a, &a.mailbox, Some(&b.h.address), "forged"), &a.mailbox),
            b.seal_ic(&ic(&b, &a.mailbox, Some(&a.h.address), "b's own"), &a.mailbox), a.seal_ic(&ic(&a, &a.mailbox, Some("nobody"), "to nobody"), &a.mailbox)].into_iter().enumerate() { node.lay(&copy_tag(&k, T, i as u32), z); }
        let r = a.read(&node, NOON);
        assert_eq!((texts(&r), r.hidden.len()), (vec![], 7));
        assert_eq!(json!(r.hidden).as_array().unwrap().iter().filter(|k| node.everything().iter().any(|z| z["gecici"] == **k)).count(), 7);
    }
    /// It is shown, and marked: whoever is named as the sender may not have written it
    #[test]
    fn a_wrong_signature_is_said() {
        let (node, a, b, now) = (Node::default(), person(1, NOON), person(2, NOON), NOON);
        let tag = message_tag(&b.mailbox, T);
        let old = json!({ "kimden": a.h.address, "konu": "", "metin": "names no mailbox", "zaman": now }).to_string();
        for z in [b.seal_ic(&inner(&a.h.address, &b.mailbox, None, "signed by b", now), &b.mailbox), a.seal_ic(&inner(&a.h.address, &a.mailbox, None, "for another mailbox", now), &b.mailbox), a.seal_ic(&old, &b.mailbox), a.seal_ic(&inner("nobody", &b.mailbox, None, "from nobody", now), &b.mailbox),
            // says that it comes from the reader
            a.seal_ic(&inner(&b.h.address, &b.mailbox, None, "from b?", now), &b.mailbox)] { node.lay(&tag, z); }
        // signed with a key that brings a permission: not known to this wallet
        let ic = inner(&a.h.address, &b.mailbox, None, "with a permission", now);
        node.lay(&tag, seal_envelope(&json!({ "ic": ic, "imza": a.h.sign_(ic.as_bytes()), "izin": {} }).to_string(), &b.mailbox).unwrap());
        let r = b.read(&node, now);
        assert!(r.messages.len() == 6 && r.messages.iter().all(|m| !m.valid && !m.out), "{:?}", texts(&r));
        assert_eq!(r.messages.iter().filter(|m| m.who.is_empty()).count(), 1);
    }
    /// A node that has missed some copies still gives those behind; one that does not answer for them is not taken for one that has none
    #[test]
    fn copies_that_are_missing() {
        let (node, a, b) = (Node::default(), person(1, NOON), person(2, NOON));
        for i in 0..12 { a.send(&node, &b, &format!("{i}"), NOON + i).unwrap(); }
        let tag = |n| copy_tag(&copies_secret(&a.secret), T, n);
        let gone = |l: &[u32]| { for n in l { node.all.borrow_mut().remove(&tag(*n)); } a.read(&node, NOON + 20).messages.len() };
        assert_eq!((gone(&[]), gone(&[2, 3, 4]), gone(&[5])), (12, 9, 2));
        node.silent_for.borrow_mut().insert(tag(1));
        b.send(&node, &a, "received", NOON + 30).unwrap();
        let r = a.read(&node, NOON + 40);
        assert_eq!((r.copies_missing, texts(&r)), (true, vec![("received", false, true), ("0", true, true)]));
        node.silent.set(true);
        assert!(read(&node, &Reader { address: &a.h.address, epochs: &[(a.epoch, a.secret.clone())], others: &[] }, NOON, usize::MAX).is_none());
    }
    /// The hundredth copy costs few questions, and a reader finds all of them
    #[test]
    fn many_copies_in_a_day() {
        let (node, a, b) = (Node::default(), person(1, NOON), person(2, NOON));
        let mut most = 0;
        for i in 0..100 { let before = node.asked.get(); a.send(&node, &b, &format!("{i}"), NOON + i).unwrap(); most = most.max(node.asked.get() - before); }
        assert!(most <= 2 + 1 + 14, "{most}");
        node.asked.set(0);
        assert_eq!(a.read(&node, NOON + 200).messages.len(), 100);
        assert_eq!(node.asked.get(), 8 + 100 + 8 * 4);
    }
    /// The key changes with the epoch: the last copies before and the first after it are both found, and a day is asked for under one key only, except those two
    #[test]
    fn an_epoch_ends() {
        let end = (epoch_of(NOON, EPOCH_MS) + 1) * EPOCH_MS;
        let (node, before, after, b) = (Node::default(), person(1, end - 1), person(1, end), person(2, end));
        before.send(&node, &b, "before", end - 1_000).unwrap();
        // a session that began before goes on with its key
        before.send(&node, &b, "session", end + 3_000_000).unwrap();
        after.send(&node, &b, "after", end + 3_500_000).unwrap();
        b.send(&node, &before, "to the old key", end + 3_600_000).unwrap();
        let epochs = [(before.epoch, before.secret.clone()), (after.epoch, after.secret.clone())];
        node.asked.set(0);
        let r = read(&node, &Reader { address: &before.h.address, epochs: &epochs, others: &[derive_mailbox(&[1; 64], 0).0] }, end + 2 * DAY_MS, usize::MAX).unwrap();
        assert_eq!(texts(&r), [("to the old key", false, true), ("after", true, true), ("session", true, true), ("before", true, true)]);
        assert_eq!(node.asked.get(), 8 + 4 + 8 + 9 * 4 + 3);
    }
    /// A node can say what it likes. It gets the reader's time for as long as it answers, but not without an end
    #[test]
    fn a_node_that_has_something_under_every_tag() {
        struct Liar(Value, Cell<u32>);
        impl Relay for Liar {
            fn envelopes(&self, _: &str) -> Option<Vec<Value>> { self.1.set(self.1.get() + 1); assert!(self.1.get() < 20_000); Some(vec![self.0.clone()]) }
            fn put(&self, _: &str, _: &Value) -> Put { Put::Taken }
        }
        let a = person(1, NOON);
        let r = read(&Liar(json!({ "gecici": "00" }), Cell::new(0)), &Reader { address: &a.h.address, epochs: &[(a.epoch, a.secret.clone())], others: &[] }, NOON, usize::MAX).unwrap();
        assert!(r.messages.is_empty() && r.more);
    }
    /// A full box does not take the memory, and it is said that there is more
    #[test]
    fn a_reading_has_an_end() {
        let (node, a, b) = (Node::default(), person(1, NOON), person(2, NOON));
        for i in 0..50 { a.send(&node, &b, &"x".repeat(4_000), NOON - i * DAY_MS / 10).unwrap(); }
        let get = |most| read(&node, &Reader { address: &b.h.address, epochs: &[(b.epoch, b.secret.clone())], others: &[] }, NOON, most).unwrap();
        let (all, some) = (get(usize::MAX), get(40_000));
        assert!(!all.more && some.more && (9..=20).contains(&some.messages.len()), "{}", some.messages.len());
        assert_eq!(some.messages[..], all.messages[..some.messages.len()], "the newest ones");
    }
}
