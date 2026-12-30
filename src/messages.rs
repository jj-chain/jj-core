//! Messages between two accounts: what is written, where it is put, and what a reader takes for true. PROTOCOL.md, "Messages". No network in here: it stands
//! behind `Relay`, so that the trials need none.
use crate::chain::{sha, sig_valid};
use crate::services::is_address;
use crate::wallet::*;
use serde_json::{json, Value};
use std::collections::{HashMap, HashSet};
use std::time::{Duration, Instant};
use x25519_dalek::StaticSecret;

/// What a node said when it was given an envelope. `Busy`: it wants more work with it than was to be done; it has nothing of it
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Put { Taken, Refused, Busy, NotSent, Unknown }
/// Why nothing is known of a tag. `Large`: the node did answer, with more than is taken
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Missing { NoAnswer, Large }
/// The node that keeps the envelopes
pub trait Relay {
    /// what lies under this tag
    fn envelopes(&self, tag: &str) -> Result<Vec<Value>, Missing>;
    fn put(&self, tag: &str, envelope: &Value) -> Put;
    /// The times that the node knows, if it says any: the one of its own clock, and, if its peers agree that this one is wrong, theirs
    fn clocks(&self) -> Vec<i64> { Vec::new() }
    fn pause(&self, time: Duration) { std::thread::sleep(time); }
    /// Everything that is asked from now on has this much time together. After that there are no answers
    fn within(&self, _time: Duration) {}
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
/// The number of the next copy of this day: one that a reader comes to, which stops after `EMPTY_TAGS` empty ones. So every fourth number is looked at, from 0 on, until
/// one is empty: below it there are never four empty ones in a row. Then the first empty one behind the last full one. None: no answer, or the day is full
fn next_copy(relay: &dyn Relay, secret: &[u8; 32], day: i64) -> Option<u32> {
    let empty = |n: u32| relay.envelopes(&copy_tag(secret, day, n)).ok().map(|l| l.is_empty());
    let mut n = 0;
    while !empty(n)? { n += EMPTY_TAGS; if n >= DAY_AT_MOST + EMPTY_TAGS { return None; } }
    for x in (n + 1).saturating_sub(EMPTY_TAGS)..n { if empty(x)? { n = x; break; } }
    Some(n).filter(|n| *n < DAY_AT_MOST)
}

// ---------------------------------------------------------------- who signs
/// The account lets another key sign its messages for a while, an hour at most. `until`, `from`: UNIX ms. `key`: 64 hex digits. It is signed by the account over a text of
/// its own (`text`), which nothing else that an account signs begins like
#[derive(Clone, Debug, PartialEq, Eq)]
pub struct Permission { pub key: String, pub from: i64, pub until: i64, pub sig: String }
impl Permission {
    pub const LONGEST: i64 = 3_600_000;
    /// What the account signs. A message does not carry it: whoever reads one makes it from the message, and the name of the network from the own node
    pub fn text(network: &str, key: &str, from: i64, until: i64, owner: &str) -> String {
        format!("JJ mesaj izni\n{}", json!({ "ag": network, "anahtar": key, "baslar": from, "biter": until, "sahip": owner }))
    }
    /// From now on for as long as is allowed. `key`: made for this, never the key of an account
    pub fn give(owner: &Account, key: &Account, network: &str, now: i64) -> Permission {
        let (key, until) = (key.address[24..].to_string(), now + Self::LONGEST);
        let sig = owner.sign_(Self::text(network, &key, now, until, &owner.address).as_bytes());
        Permission { key, from: now, until, sig }
    }
    pub fn record(&self) -> Value { json!({ "anahtar": self.key, "baslar": self.from, "biter": self.until, "imza": self.sig }) }
    /// None: it has not this form
    pub fn read(v: &Value) -> Option<Permission> {
        if v.as_object()?.len() != 4 { return None; }
        // whether they are a key and a signature, in small letters, is looked at with the signatures (`sig_valid`)
        let text = |k: &str| v[k].as_str().map(String::from);
        Some(Permission { key: text("anahtar")?, from: crate::chain::full(v.get("baslar"))?, until: crate::chain::full(v.get("biter"))?, sig: text("imza")? })
    }
    /// The key that may sign for `owner` at this time, in the form of an address. None: it may not
    fn allows(&self, network: &str, owner: &str, time: i64) -> Option<String> {
        let long = self.until.checked_sub(self.from)?;
        let fits = (1..=Self::LONGEST).contains(&long) && (self.from..=self.until).contains(&time);
        (fits && sig_valid(owner, &self.sig, Self::text(network, &self.key, self.from, self.until, owner).as_bytes())).then(|| format!("{}{}", &owner[..24], self.key))
    }
}
/// Is this record signed by the one it names, for this mailbox: with the key of the account, or with one that the account permits at that time?
fn signed(p: &Value, ic: &str, g: &Value, mailbox: &str, network: &str) -> bool {
    let from = g["kimden"].as_str().unwrap_or("");
    if !is_address(from) || g["kime"] != *mailbox { return false; }
    let key = match p.get("izin") { None => Some(from.to_string()), Some(v) => crate::chain::full(g.get("zaman")).and_then(|t| Permission::read(v)?.allows(network, from, t)) };
    key.map_or(false, |k| sig_valid(&k, p["imza"].as_str().unwrap_or(""), ic.as_bytes()))
}
/// Who writes: the account `address`, signing with its own `key` (no `permission`) or with one that it permits
pub struct Signer<'a> { pub address: &'a str, pub key: &'a Account, pub permission: Option<&'a Permission>, pub network: &'a str }
impl<'a> Signer<'a> { pub fn account(h: &'a Account) -> Signer<'a> { Signer { address: &h.address, key: h, permission: None, network: "" } } }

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
/// The mailbox does not matter to an error here, only to `seal_bytes`. `bitti`: a reader would not take it, because the permission has run out
fn seal(by: &Signer, ic: &str, mailbox: &str, text: &str, pads: bool) -> Result<Value, &'static str> {
    let mut outer = json!({ "ic": ic, "imza": by.key.sign_(ic.as_bytes()) });
    if let Some(p) = by.permission { outer["izin"] = p.record(); }
    // with the eyes of the reader, before anything goes out
    let good = crate::strict::json(ic.as_bytes()).zip(mailbox_key(mailbox)).map_or(false, |(g, m)| signed(&outer, ic, &g, &m, by.network));
    if by.permission.is_some() && !good { return Err("bitti"); }
    let outer = outer.to_string();
    if pads { seal_to_size(&outer, mailbox, Padding::message().padded_size(longest_form(text))) } else { seal_bytes(outer.as_bytes(), mailbox) }.ok_or("kutu-yok")
}
/// Where a message goes: the address, and what its manifest names: the mailbox key, padding, and whether its wallet knows permissions
pub struct To<'a> { pub address: &'a str, pub mailbox: &'a str, pub pads: bool, pub permits: bool }
/// `copy`: the node holds one. `id`: what a later reading calls the own message: the copy, also one of which the node did not say whether it holds it, or the message
/// itself if it went to the own address
#[derive(Debug, PartialEq, Eq)]
pub struct Sent { pub time: i64, pub copy: bool, pub id: Option<String> }
/// Does the node hold this envelope? Looked at up to three times: without an answer, and if the node did not say what became of the envelope (it may still be at it)
fn held(relay: &dyn Relay, tag: &str, envelope: &Value, put: Put) -> Option<bool> {
    let mut said = None;
    for i in 0..3 {
        if i > 0 { relay.pause(Duration::from_millis(500)); }
        match relay.envelopes(tag).ok().map(|l| l.contains(envelope)) {
            Some(true) => return Some(true),
            Some(false) if put == Put::Taken => return Some(false),
            x => said = x.or(said),
        }
    }
    said
}
/// So long the looks for a message may take together: a full tag has 4 MB. And so long all the work for the copy: a message that is held is not kept waiting for its copy
const LOOKS: Duration = Duration::from_secs(60);
const COPY: Duration = Duration::from_secs(20);
/// So far the clock of this computer may be from the one of the node, and that one from its peers'
const CLOCK_OFF: u64 = 3_600_000;
/// Is the clock of this computer wrong, as far as the node can tell? What is dated or announced by it would be for a time that nobody asks for
pub fn clock_is_off(relay: &dyn Relay, now: i64) -> bool { relay.clocks().iter().any(|t| t.abs_diff(now) > CLOCK_OFF) }
/// Sends a message and keeps a copy for the sender (`own`: the mailbox secret of the present epoch). Sent is only what the node holds afterwards. The codes of the
/// errors: `uzun`, `eski-cuzdan`, `bitti`, `kutu-yok`, `saat`, `dugum`, `ret`, `yogun`: nothing went out. `dolu`, `bilinmiyor`: it may have
pub fn send(relay: &dyn Relay, by: &Signer, own: &StaticSecret, to: &To, text: &str, now: &dyn Fn() -> i64) -> Result<Sent, &'static str> {
    prepare(relay, by, own, to, text, now)?.send(relay, now)
}
/// A message and the sender's copy, both signed and sealed. To send it neither the account's key nor the one of the mailbox is needed: the work for the stamps can take
/// long, and nobody has to hold them for that time. `copies`: what the tags of the copies are made from
pub struct Prepared { ready: Ready, copy: Option<Sealed>, own_address: bool, copies: zeroize::Zeroizing<[u8; 32]> }
pub fn prepare(relay: &dyn Relay, by: &Signer, own: &StaticSecret, to: &To, text: &str, now: &dyn Fn() -> i64) -> Result<Prepared, &'static str> {
    let ready = ready(relay, by, to, text, now)?;
    let own_address = to.address == by.address;
    let copy = if own_address { None } else { seal_copy(by, own, to.address, text, ready.time) };
    Ok(Prepared { ready, copy, own_address, copies: zeroize::Zeroizing::new(copies_secret(own)) })
}
impl Prepared {
    pub fn send(self, relay: &dyn Relay, now: &dyn Fn() -> i64) -> Result<Sent, &'static str> {
        let d = self.ready.deliver(relay)?;
        // a message to the own address is there already
        if self.own_address { return Ok(Sent { time: d.time, copy: false, id: Some(d.id) }); }
        relay.within(COPY);
        let copy = self.copy.and_then(|c| c.keep(relay, &self.copies, d.time, now));
        Ok(Sent { time: d.time, copy: copy.as_ref().map_or(false, |c| c.1), id: copy.map(|c| c.0) })
    }
}
/// A message that the node holds: its time, and its own id
pub struct Delivered { pub time: i64, id: String }
/// The first half of `send`: the message
pub fn deliver(relay: &dyn Relay, by: &Signer, to: &To, text: &str, now: &dyn Fn() -> i64) -> Result<Delivered, &'static str> { ready(relay, by, to, text, now)?.deliver(relay) }
/// The message, signed, sealed and with its tag
struct Ready { time: i64, id: String, tag: String, envelope: Value }
fn ready(relay: &dyn Relay, by: &Signer, to: &To, text: &str, now: &dyn Fn() -> i64) -> Result<Ready, &'static str> {
    if !fits(text) { return Err("uzun"); }
    // it would be shown there as "signature invalid"
    if by.permission.is_some() && !to.permits { return Err("eski-cuzdan"); }
    let time = now();
    // the message would lie under a day that nobody asks for; or the clock was set back behind the beginning of the permission
    if clock_is_off(relay, time) || by.permission.map_or(false, |p| time < p.from) { return Err("saat"); }
    let ic = inner(by.address, &mailbox_key(to.mailbox).ok_or("kutu-yok")?, None, text, time);
    let envelope = seal(by, &ic, to.mailbox, text, to.pads)?;
    let day = now().div_euclid(DAY_MS);
    if !day_fits(time, day) { return Err("saat"); }
    Ok(Ready { time, id: id_of(&ic), tag: message_tag(to.mailbox, day), envelope })
}
impl Ready {
    fn deliver(self, relay: &dyn Relay) -> Result<Delivered, &'static str> {
        let put = relay.put(&self.tag, &self.envelope);
        match put { Put::NotSent => return Err("dugum"), Put::Refused => return Err("ret"), Put::Busy => return Err("yogun"), Put::Taken | Put::Unknown => {} }
        relay.within(LOOKS);
        match (held(relay, &self.tag, &self.envelope, put), put) { (Some(true), _) => {} (Some(false), Put::Taken) => return Err("dolu"), _ => return Err("bilinmiyor") }
        Ok(Delivered { time: self.time, id: self.id })
    }
}
/// The second half: the sender's copy
pub fn copy(relay: &dyn Relay, by: &Signer, own: &StaticSecret, to: &To, text: &str, d: Delivered, now: &dyn Fn() -> i64) -> Sent {
    // a message to the own address is there already
    if to.address == by.address { return Sent { time: d.time, copy: false, id: Some(d.id) }; }
    relay.within(COPY);
    let copy = seal_copy(by, own, to.address, text, d.time).and_then(|c| c.keep(relay, &copies_secret(own), d.time, now));
    Sent { time: d.time, copy: copy.as_ref().map_or(false, |c| c.1), id: copy.map(|c| c.0) }
}
/// The copy, signed and sealed
struct Sealed { id: String, envelope: Value }
fn seal_copy(by: &Signer, own: &StaticSecret, recipient: &str, text: &str, time: i64) -> Option<Sealed> {
    let mailbox = mailbox_public_of(own);
    let ic = inner(by.address, &mailbox, Some(recipient), text, time);
    Some(Sealed { envelope: seal(by, &ic, &mailbox, text, true).ok()?, id: id_of(&ic) })
}
impl Sealed {
    /// Its id, and whether the node says that it holds it. None: there is no copy
    fn keep(self, relay: &dyn Relay, secret: &[u8; 32], time: i64, now: &dyn Fn() -> i64) -> Option<(String, bool)> {
        let day = now().div_euclid(DAY_MS);
        if !day_fits(time, day) { return None; }
        let tag = copy_tag(secret, day, next_copy(relay, secret, day)?);
        let put = relay.put(&tag, &self.envelope);
        if matches!(put, Put::NotSent | Put::Refused | Put::Busy) { return None; }
        let held = held(relay, &tag, &self.envelope, put);
        (held != Some(false)).then(|| (self.id, held == Some(true)))
    }
}

// ---------------------------------------------------------------- reading
/// What names a message: its signed text, not its envelope. One text can be sealed, and an envelope posted, more than once. 128 bits: with fewer one sender could sign two
/// texts with the same id, and exchange one for the other later
fn id_of(ic: &str) -> String { sha(ic)[..32].to_string() }
/// A message signed long ago can be posted again under the tag of any day. So its time must fit the tag it lies under: the same day, or the last hour of the day
/// before (the time is taken before the tag is made)
fn day_fits(time: i64, day: i64) -> bool { let d = time.div_euclid(DAY_MS); d == day || d == day - 1 && time.rem_euclid(DAY_MS) >= DAY_MS - 3_600_000 }
/// One message of a reading. `out`: written by this account, and then `who` is the one it went to; otherwise the one it came from, "" if that is no address.
/// `copy`: read from the sender's copies. `valid`: signed by that sender, for this mailbox, on that day. `other_day`: only the day is wrong. `permitted`: not the key of the account signed it, but one
/// with a permission (whether that holds is part of `valid`). `named`: what the record says as its
/// sender, whatever that is
#[derive(Clone, Debug, Default, PartialEq, Eq)]
pub struct Message { pub id: String, pub one_time_key: String, pub out: bool, pub copy: bool, pub who: String, pub named: String, pub other_day: bool, pub permitted: bool, pub subject: String, pub text: String, pub time: i64, pub valid: bool }
impl Message {
    /// A message has no subject, but whoever signs one can put it in: nothing that is signed is left out
    pub fn whole_text(&self) -> String { if self.subject.is_empty() { self.text.clone() } else { format!("{}\n{}", self.subject, self.text) } }
}
/// `hidden`: the one-time keys of envelopes under the reader's tags that are not among the messages. `copies_missing`: not all copies of what was sent
/// were reached. `more`: there are, or may be, more than are given. `unanswered`: a tag under which others write got no answer, or one that no node gives
#[derive(Debug, Default)]
pub struct Reading { pub messages: Vec<Message>, pub hidden: Vec<String>, pub copies_missing: bool, pub more: bool, pub unanswered: bool }
impl Reading {
    /// Not every tag under which others write was asked for. So nothing is said of an envelope that is not shown: anybody can post something with the one-time key of a message that
    /// was not reached, and a program would take that one for read. Nor of a record whose only fault is the day: the right one may lie under a day that is missing
    pub fn cut_short(&mut self) { self.more = true; self.hidden.clear(); self.messages.retain(|m| !m.other_day); }
}
/// Whose messages are read: the mailbox secrets of the epochs, and other ones that others may still write to. `copies`: also what this account sent.
/// `network`: the name of the own network, "" for the one without a name
pub struct Reader<'a> { pub address: &'a str, pub epochs: &'a [(i64, StaticSecret)], pub others: &'a [StaticSecret], pub copies: bool, pub network: &'a str }

/// None: it does not open, or it does not belong where it lies
fn message(z: &Value, secret: &StaticSecret, mailbox: &str, own: &str, network: &str, day: i64, copy: bool) -> Option<Message> {
    let p = crate::strict::json(open_envelope(z, secret)?.as_bytes())?;
    let ic = p["ic"].as_str()?;
    let g = crate::strict::json(ic.as_bytes())?;
    if g.get("alici").is_some() != copy { return None; }
    let (text, from, time) = (|k: &str| g[k].as_str().unwrap_or("").to_string(), g["kimden"].as_str().unwrap_or(""), crate::chain::full(g.get("zaman")).unwrap_or(0));
    let signed = signed(&p, ic, &g, mailbox, network);
    let valid = signed && day_fits(time, day);
    // anybody can seal something to this mailbox and post it beside a copy: only what this account signed is a copy
    if copy && !(valid && from == own && is_address(&text("alici"))) { return None; }
    let out = valid && from == own;
    let who = if copy { text("alici") } else if is_address(from) { from.to_string() } else { String::new() };
    Some(Message { id: id_of(ic), one_time_key: z["gecici"].as_str()?.to_string(), out, copy, who, named: from.to_string(), other_day: signed && !valid, permitted: p.get("izin").is_some(), subject: text("konu"), text: text("metin"), time, valid })
}
/// So many days before today are read. The nodes keep messages for a week
pub const DAYS_BACK: i64 = 7;
/// A node keeps so many envelopes under a tag
const PER_TAG: usize = 200;
/// After so many tags in a row without an answer no more are asked for
const SILENT: u32 = 3;
/// So long a reading may take: a node could answer each question at the last moment
pub const TIME: Duration = Duration::from_secs(300);
/// Everything the node holds for this reader, the newest first, at most about `most` bytes of text as JSON, and in this `time`. What came in is asked for before the copies, on all
/// days: they must not take its time. And it leaves them a part of both: anybody can fill the tags under which others write. Whatever ends the reading, what is there is given.
/// None: the node answered nothing
pub fn read(relay: &dyn Relay, reader: &Reader, now: i64, most: usize, time: Duration) -> Option<Reading> {
    let begin = Instant::now();
    let (first, first_time) = if reader.copies { (most / 6 * 5, time / 5 * 4) } else { (most, time) };
    relay.within(first_time);
    let (mut r, mut at, mut hidden, mut bytes) = (Reading::default(), HashMap::<String, usize>::new(), Vec::new(), 0usize);
    // each on every day: a computer whose clock was ahead can have published the key of an epoch before it began
    let mailboxes: Vec<(StaticSecret, String)> = reader.epochs.iter().map(|(_, s)| s).chain(reader.others).map(|s| (s.clone(), mailbox_public_of(s))).collect();
    let mut take = |l: Vec<Value>, (secret, mailbox): &(StaticSecret, String), day: i64, copy: bool, most: usize, r: &mut Reading| {
        // of a full tag nobody knows what was dropped
        r.more |= l.len() >= PER_TAG;
        for z in l.into_iter().take(PER_TAG).rev() {
            if bytes >= most { return false; }
            let key = z["gecici"].as_str().filter(|g| g.len() == 88 && g.bytes().all(|c| c.is_ascii_digit() || (b'a'..=b'f').contains(&c))).unwrap_or("").to_string();
            bytes += 100;
            // no node takes one that is larger, and one alone could be larger than all that a reading may be
            let fits = z["icerik"].as_str().map_or(false, |c| c.len() <= 2 * MESSAGE_ENVELOPE_MAX);
            let Some(m) = fits.then(|| message(&z, secret, mailbox, reader.address, reader.network, day, copy)).flatten() else { hidden.push(key); continue };
            match at.get(&m.id) {
                // the same text again. The one whose signature and day are right is the message, and of two such ones the one that lay there first
                Some(&i) if r.messages[i].valid && !m.valid => hidden.push(key),
                Some(&i) => { hidden.push(std::mem::replace(&mut r.messages[i], m).one_time_key); }
                None => { bytes += json!(m.whole_text()).to_string().len() + json!(m.named).to_string().len() + 600; at.insert(m.id.clone(), r.messages.len()); r.messages.push(m); }
            }
        }
        bytes < most
    };
    let today = now.div_euclid(DAY_MS);
    let (mut answered, mut silent, mut full) = (false, 0, false);
    'days: for day in (today - DAYS_BACK..=today).rev() {
        for m in &mailboxes {
            let l = relay.envelopes(&message_tag(&m.1, day));
            (answered, silent) = if l == Err(Missing::NoAnswer) { (answered, silent + 1) } else { (true, 0) };
            r.unanswered |= l.is_err();
            full = l.map_or(false, |l| !take(l, m, day, false, first, &mut r));
            if full || silent == SILENT { break 'days; }
        }
    }
    if !answered { return None; }
    let cut = full || r.unanswered;
    // the time of the first part may be over: then the node is not silent, and the copies have theirs
    let spent = begin.elapsed();
    if silent == SILENT && spent + Duration::from_secs(1) < first_time { r.copies_missing = reader.copies; }
    relay.within(time.saturating_sub(spent));
    'copies: for day in (today - DAYS_BACK..=today).rev() {
        for (i, (epoch, secret)) in reader.epochs.iter().enumerate() {
            // a copy is sealed to the key of the epoch in which it was written; a session may outlast that by an hour
            if !reader.copies || r.copies_missing || day < (epoch * EPOCH_MS).div_euclid(DAY_MS) || day > ((epoch + 1) * EPOCH_MS + 3_600_000).div_euclid(DAY_MS) { continue; }
            let (k, mut n, mut empty) = (copies_secret(secret), 0u32, 0u32);
            while empty < EMPTY_TAGS {
                if n >= DAY_AT_MOST { r.more = true; break; }
                let Ok(l) = relay.envelopes(&copy_tag(&k, day, n)) else { r.copies_missing = true; break };
                if l.is_empty() { empty += 1 } else { empty = 0 }
                n += 1;
                if !take(l, &mailboxes[i], day, true, most, &mut r) { (r.more, r.copies_missing) = (true, true); break 'copies; }
            }
        }
    }
    // one that somebody posted again under a later day: the right one may lie under a day that was not reached any more. It is the same envelope, so it is not named among the hidden
    // ones either: a program would take it for read
    if r.more { r.messages.retain(|m| if m.other_day { hidden.retain(|k| *k != m.one_time_key); false } else { true }); }
    let shown: HashSet<&str> = r.messages.iter().map(|m| m.one_time_key.as_str()).collect();
    let mut seen = HashSet::new();
    hidden.retain(|k| !k.is_empty() && !shown.contains(k.as_str()) && seen.insert(k.clone()));
    r.hidden = hidden;
    if cut { r.cut_short(); }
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
    struct Node { all: RefCell<HashMap<String, Vec<Value>>>, room: Option<usize>, says: Option<Put>, silent_for: RefCell<HashSet<String>>, silent: Cell<bool>, silent_after_put: bool, loses: RefCell<HashSet<String>>, clocks: Vec<i64>, answers: Option<usize>, large: RefCell<HashSet<String>>, paused: Cell<u32>, slow: RefCell<HashSet<String>>, until: Cell<Option<Instant>>, asked: Cell<usize>, put: RefCell<Vec<String>> }
    impl Relay for Node {
        fn envelopes(&self, tag: &str) -> Result<Vec<Value>, Missing> {
            self.asked.set(self.asked.get() + 1);
            if self.until.get().map_or(false, |t| Instant::now() >= t) { return Err(Missing::NoAnswer); }
            if self.slow.borrow().contains(tag) { std::thread::sleep(Duration::from_secs(1)); }
            if self.large.borrow().contains(tag) { return Err(Missing::Large); }
            if self.silent.get() || self.silent_for.borrow().contains(tag) || self.answers.map_or(false, |n| self.asked.get() > n) { return Err(Missing::NoAnswer); }
            Ok(self.all.borrow().get(tag).cloned().unwrap_or_default())
        }
        fn put(&self, tag: &str, z: &Value) -> Put {
            if self.silent_after_put { self.silent.set(true); }
            if matches!(self.says, Some(Put::Refused | Put::Busy | Put::NotSent)) { return self.says.unwrap(); }
            self.put.borrow_mut().push(tag.into());
            let mut all = self.all.borrow_mut();
            let l = all.entry(tag.into()).or_default();
            if l.len() < self.room.unwrap_or(200) && !self.loses.borrow().contains(tag) { l.push(z.clone()); }
            self.says.unwrap_or(Put::Taken)
        }
        fn clocks(&self) -> Vec<i64> { self.clocks.clone() }
        fn pause(&self, _: Duration) { self.paused.set(self.paused.get() + 1); }
        fn within(&self, time: Duration) { self.until.set(Some(Instant::now() + time)); }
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
        fn send(&self, node: &Node, to: &Person, text: &str, time: i64) -> Result<Sent, &'static str> { send(node, &Signer::account(&self.h), &self.secret, &To { address: &to.h.address, mailbox: &to.mailbox, pads: true, permits: true }, text, &|| time) }
        fn read(&self, node: &Node, now: i64) -> Reading { read(node, &Reader { address: &self.h.address, epochs: &[(self.epoch, self.secret.clone())], others: &[], copies: true, network: "" }, now, usize::MAX, TIME).unwrap() }
        fn seal_ic(&self, ic: &str, mailbox: &str) -> Value { seal(&Signer::account(&self.h), ic, mailbox, "", true).unwrap() }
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
        assert_eq!((sent.time, sent.copy, sent.id.as_ref()), (NOON, true, Some(&r.messages[2].id)));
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
        let k = copies_secret(&StaticSecret::from([7; 32]));
        assert_eq!(hex::encode(k), "357007c83d0bac23e453e282444e720415592a84e480868e3cb3796d8d2351cc");
        assert_eq!((copy_tag(&k, 20_800, 3).as_str(), id_of("{\"kimden\":\"a\"}").as_str()), ("8ab0e2252a20f1eda73ea87a", "7ce277b53303e56e6488b7b419538be9"));
        // posted under the mail tag of the sender it is no mail
        let (own, z) = (&node.all.borrow()[&copy_tag(&copies_secret(&a.secret), T, 0)][0], &node.all.borrow()[&public[1]][0]);
        assert!(open_mail(own, &a.secret).is_none() && open_mail(z, &b.secret).is_some());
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
        assert_eq!(longest_text(), 9_215, "PROTOCOL.md says it");
        assert_eq!(a.send(&node, &b, &"x".repeat(longest_text() + 1), NOON), Err("uzun"));
        assert_eq!(a.send(&node, &b, &"\"".repeat(longest_text() / 2), NOON), Err("uzun"), "a quotation mark takes more room");
        assert_eq!(node.asked.get() + node.put.borrow().len(), 0);
        a.send(&node, &b, &"x".repeat(longest_text()), NOON).unwrap();
    }
    /// Sent is what the node holds, whatever it said
    #[test]
    fn sent_means_held() {
        let (a, b) = (person(1, NOON), person(2, NOON));
        let send = |node: &Node| (a.send(node, &b, "x", NOON).map(|s| s.copy), node.put.borrow().len());
        assert_eq!(send(&Node::default()), (Ok(true), 2));
        assert_eq!(send(&Node { room: Some(0), ..Default::default() }), (Err("dolu"), 1), "and no copy of what is not known to have gone");
        assert_eq!(send(&Node { says: Some(Put::Refused), ..Default::default() }), (Err("ret"), 0));
        assert_eq!(send(&Node { says: Some(Put::Busy), ..Default::default() }), (Err("yogun"), 0));
        assert_eq!(send(&Node { says: Some(Put::NotSent), ..Default::default() }), (Err("dugum"), 0));
        assert_eq!(send(&Node { says: Some(Put::Unknown), ..Default::default() }), (Ok(true), 2), "the answer was lost, the message was not");
        assert_eq!(send(&Node { says: Some(Put::Unknown), room: Some(0), ..Default::default() }), (Err("bilinmiyor"), 1));
        assert_eq!(send(&Node { silent_after_put: true, ..Default::default() }), (Err("bilinmiyor"), 1));
        // the answers end behind the copy: it may be there, and then a reading shows it under this id
        let node = Node::default();
        let first = copy_tag(&copies_secret(&a.secret), T, 0);
        struct Then<'a>(&'a Node, &'a str);
        impl Relay for Then<'_> {
            fn envelopes(&self, tag: &str) -> Result<Vec<Value>, Missing> { self.0.envelopes(tag) }
            fn put(&self, tag: &str, z: &Value) -> Put { let p = self.0.put(tag, z); if tag == self.1 { self.0.silent.set(true); } p }
            fn pause(&self, _: Duration) {}
        }
        let sent = super::send(&Then(&node, &first), &Signer::account(&a.h), &a.secret, &To { address: &b.h.address, mailbox: &b.mailbox, pads: true, permits: true }, "x", &|| NOON).unwrap();
        node.silent.set(false);
        assert!(!sent.copy && sent.id.as_deref() == Some(a.read(&node, NOON).messages[0].id.as_str()));
        let node = Node::default();
        node.silent_for.borrow_mut().insert(copy_tag(&copies_secret(&a.secret), T, 0));
        assert_eq!(send(&node), (Ok(false), 1), "the message is there, the copy is not");
        let forgets = Node::default();
        forgets.loses.borrow_mut().insert(copy_tag(&copies_secret(&a.secret), T, 0));
        assert_eq!(send(&forgets), (Ok(false), 2), "it says that it took the copy, and does not hold it");
        assert_eq!(a.send(&forgets, &b, "x", NOON).unwrap().id, None);
        // the look is repeated: a node that is silent once is no reason to say that nobody knows
        let node = Node { says: Some(Put::Unknown), room: Some(0), ..Default::default() };
        assert_eq!((send(&node).0, node.asked.get(), node.paused.get()), (Err("bilinmiyor"), 3, 2));
        let node = Node { room: Some(0), ..Default::default() };
        assert_eq!((send(&node).0, node.asked.get()), (Err("dolu"), 1));
        // a clock that is simply wrong
        for (off, sent) in [(0, true), (3_600_000, true), (-3_600_000, true), (3_600_001, false), (-3_600_001, false), (i64::MIN, false)] {
            // the own node on the same computer has the same wrong clock: then its peers tell
            for clocks in [vec![NOON.saturating_add(off)], vec![NOON, NOON.saturating_add(off)]] {
                let node = Node { clocks, ..Default::default() };
                assert_eq!(send(&node), if sent { (Ok(true), 2) } else { (Err("saat"), 0) }, "{off}");
            }
        }
        let node = Node::default();
        // a broken mailbox key, one of small order, and a clock that jumps
        for bad in ["", &b.mailbox[1..], &format!("{}{}", &b.mailbox[..24], "0".repeat(64))] {
            assert_eq!(super::send(&node, &Signer::account(&a.h), &a.secret, &To { address: &b.h.address, mailbox: bad, pads: true, permits: true }, "x", &|| NOON).err(), Some("kutu-yok"));
        }
        let clock = Cell::new(NOON);
        assert_eq!(super::send(&node, &Signer::account(&a.h), &a.secret, &To { address: &b.h.address, mailbox: &b.mailbox, pads: true, permits: true }, "x", &|| { clock.set(clock.get() + DAY_MS); clock.get() }), Err("saat"));
        assert_eq!(node.put.borrow().len(), 0);
    }
    /// It is one envelope, not two, and it is an own message
    #[test]
    fn a_message_to_oneself() {
        let (node, a) = (Node::default(), person(1, NOON));
        let sent = a.send(&node, &a, "note", NOON).unwrap();
        let r = a.read(&node, NOON);
        assert_eq!((sent.copy, sent.id.as_ref()), (false, Some(&r.messages[0].id)));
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
        // a key that stands there twice, or is written with an escape
        for ic in [ic(&b, &a.mailbox, None, "twice").replacen('{', "{\"zaman\":1,", 1), ic(&b, &a.mailbox, None, "escape").replacen("metin", "\\u006detin", 1)] { assert!(serde_json::from_str::<Value>(&ic).unwrap()["metin"].is_string()); node.lay(&public, b.seal_ic(&ic, &a.mailbox)); }
        // among the copies: a message, one that somebody else signed in a's name or in the own name, and one for nobody
        for (i, z) in [a.seal_ic(&ic(&a, &a.mailbox, None, "message"), &a.mailbox), b.seal_ic(&ic(&a, &a.mailbox, Some(&b.h.address), "forged"), &a.mailbox),
            b.seal_ic(&ic(&b, &a.mailbox, Some(&a.h.address), "b's own"), &a.mailbox), a.seal_ic(&ic(&a, &a.mailbox, Some("nobody"), "to nobody"), &a.mailbox)].into_iter().enumerate() { node.lay(&copy_tag(&k, T, i as u32), z); }
        let r = a.read(&node, NOON);
        assert_eq!((texts(&r), r.hidden.len()), (vec![], 9));
        assert_eq!(json!(r.hidden).as_array().unwrap().iter().filter(|k| node.everything().iter().any(|z| z["gecici"] == **k)).count(), 9);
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
        assert_eq!(r.messages.iter().filter(|m| m.who.is_empty()).map(|m| m.named.as_str()).collect::<Vec<_>>(), ["nobody"]);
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
        assert!(read(&node, &Reader { address: &a.h.address, epochs: &[(a.epoch, a.secret.clone())], others: &[], copies: true, network: "" }, NOON, usize::MAX, TIME).is_none());
    }
    /// A key that the account permits for an hour, and everything that makes a permission none
    #[test]
    fn a_permission_and_its_limits() {
        let (a, b, c, key) = (person(1, NOON), person(2, NOON), person(3, NOON), account_from_seed([9; 32]));
        let key_hex = &key.address[24..];
        assert_eq!(Permission::text("jj-x", key_hex, 1, 2, "me"), format!("JJ mesaj izni\n{{\"ag\":\"jj-x\",\"anahtar\":\"{key_hex}\",\"baslar\":1,\"biter\":2,\"sahip\":\"me\"}}"));
        let p = Permission::give(&a.h, &key, "jj-x", NOON);
        assert_eq!(Permission::read(&p.record()), Some(p.clone()));
        let by = |p| Signer { address: &a.h.address, key: &key, permission: Some(p), network: "jj-x" };
        let to = |permits| To { address: &b.h.address, mailbox: &b.mailbox, pads: true, permits };
        let get = |node: &Node, who: &Person, network: &str, now: i64| read(node, &Reader { address: &who.h.address, epochs: &[(who.epoch, who.secret.clone())], others: &[], copies: true, network }, now, usize::MAX, TIME).unwrap();
        // both sides read it, and see what signed it. It has the size of the others
        let node = Node::default();
        let sent = send(&node, &by(&p), &a.secret, &to(true), "x", &|| NOON + 5).unwrap();
        let (own, theirs) = (get(&node, &a, "jj-x", NOON + 9), get(&node, &b, "jj-x", NOON + 9));
        assert_eq!((texts(&own), texts(&theirs)), (vec![("x", true, true)], vec![("x", false, true)]));
        assert!(own.messages[0].permitted && theirs.messages[0].permitted && sent.id.as_deref() == Some(own.messages[0].id.as_str()));
        a.send(&node, &b, "y", NOON).unwrap();
        let sizes: HashSet<usize> = node.everything().iter().map(|z| z["icerik"].as_str().unwrap().len()).collect();
        assert_eq!(sizes.len(), 1);
        // it names no network; on another one it holds for nobody, and it is no mail
        assert!(!get(&node, &b, "", NOON).messages.iter().any(|m| m.permitted && m.valid));
        assert!(node.everything().iter().filter_map(|z| open_mail(z, &b.secret)).all(|m| m.sig_ok == (m.text == "y")));
        // also if the account itself signed it: a mail has no permission, whatever it is
        let ic = inner(&a.h.address, &b.mailbox, None, "z", NOON);
        for (izin, holds) in [(None, true), (Some(p.record()), false), (Some(Value::Null), false)] {
            let mut o = json!({ "ic": ic, "imza": a.h.sign_(ic.as_bytes()) });
            if let Some(x) = izin { o["izin"] = x; }
            assert_eq!(open_mail(&seal_bytes(o.to_string().as_bytes(), &b.mailbox).unwrap(), &b.secret).unwrap().sig_ok, holds);
        }
        // nothing goes out: a wallet that does not know permissions, and a time outside the hour
        for (permits, time, code) in [(false, NOON, "eski-cuzdan"), (true, NOON - 1, "saat"), (true, NOON + 3_600_001, "bitti")] {
            let node = Node::default();
            assert_eq!((send(&node, &by(&p), &a.secret, &to(permits), "x", &|| time), node.put.borrow().len()), (Err(code), 0));
        }
        assert!(send(&Node::default(), &by(&p), &a.secret, &to(true), "x", &|| NOON + 3_600_000).is_ok());
        // what somebody could make by hand
        let shown = |izin: Value, from: &Person, signs: &Account, time: i64| {
            let ic = inner(&from.h.address, &b.mailbox, None, "x", time);
            let node = Node::default();
            node.lay(&message_tag(&b.mailbox, T), seal_bytes(json!({ "ic": ic, "imza": signs.sign_(ic.as_bytes()), "izin": izin }).to_string().as_bytes(), &b.mailbox).unwrap());
            get(&node, &b, "jj-x", NOON).messages[0].valid
        };
        let made = |owner: &Person, from: i64, until: i64| json!({ "anahtar": key_hex, "baslar": from, "biter": until, "imza": owner.h.sign_(Permission::text("jj-x", key_hex, from, until, &owner.h.address).as_bytes()) });
        let good = made(&a, NOON, NOON + 3_600_000);
        assert_eq!(good, p.record());
        assert!(shown(good.clone(), &a, &key, NOON));
        assert!(!shown(good.clone(), &c, &key, NOON), "for another account");
        assert!(!shown(good.clone(), &a, &a.h, NOON), "signed by the account, with a permission for another key");
        assert!(!shown(good.clone(), &a, &c.h, NOON), "signed by neither");
        assert!(!shown(good.clone(), &a, &key, NOON - 1) && !shown(good.clone(), &a, &key, NOON + 3_600_001));
        assert!(!shown(made(&a, NOON, NOON + 3_600_001), &a, &key, NOON), "too long");
        assert!(!shown(made(&a, NOON, NOON), &a, &key, NOON) && !shown(made(&a, i64::MIN, i64::MAX), &a, &key, NOON));
        assert!(!shown(made(&c, NOON, NOON + 5), &a, &key, NOON), "given by another account");
        for (k, v) in [("baslar", json!(NOON - 1)), ("biter", json!(NOON + 5)), ("baslar", json!(NOON as f64 + 0.5)), ("anahtar", json!(key_hex.to_uppercase())), ("imza", json!("")), ("more", json!(1))] {
            let mut bad = good.clone();
            bad[k] = v;
            assert!(!shown(bad, &a, &key, NOON), "{k}");
        }
        for bad in [Value::Null, json!([]), json!({}), json!("")] { assert!(!shown(bad, &a, &a.h, NOON)); }
        // one key has one spelling, also if the account signed another one
        let large = key_hex.to_uppercase();
        assert!(!shown(json!({ "anahtar": large, "baslar": NOON, "biter": NOON + 5, "imza": a.h.sign_(Permission::text("jj-x", &large, NOON, NOON + 5, &a.h.address).as_bytes()) }), &a, &key, NOON));
        // what the account signs for a site does not become a permission, whatever the site gives it to sign
        let text = Permission::text("jj-x", key_hex, NOON, NOON + 5, &a.h.address);
        for (site, text) in [("site", text.clone()), ("", text)] {
            let sig = a.h.sign_(crate::chain::site_sig_message(site, &text).as_bytes());
            assert!(!shown(json!({ "anahtar": key_hex, "baslar": NOON, "biter": NOON + 5, "imza": sig }), &a, &key, NOON));
        }
    }
    /// Whatever is missing: a copy that is said to be kept is read
    #[test]
    fn a_copy_that_is_kept_is_found() {
        let (a, b) = (person(1, NOON), person(2, NOON));
        let k = copies_secret(&a.secret);
        for full in [vec![0..9, 13..21], vec![0..4], vec![1..30], vec![0..1, 4..5, 8..9, 12..13], vec![0..4, 5..8], vec![0..1, 5..9], vec![0..1_998]] {
            let node = Node::default();
            for n in full.iter().cloned().flatten() { node.lay(&copy_tag(&k, T, n), json!({ "gecici": "" })); }
            let sent = a.send(&node, &b, "x", NOON).unwrap();
            assert!(sent.copy && a.read(&node, NOON).messages.iter().any(|m| Some(&m.id) == sent.id.as_ref()), "{full:?}");
        }
        // the day is full: no copy, and it is said. The last one that is kept is read
        let node = Node::default();
        for n in 0..1_999 { node.lay(&copy_tag(&k, T, n), json!({ "gecici": "" })); }
        assert!(a.send(&node, &b, "the last one", NOON).unwrap().copy);
        assert_eq!(texts(&a.read(&node, NOON)), [("the last one", true, true)]);
        assert_eq!(a.send(&node, &b, "one more", NOON).map(|s| (s.copy, s.id)), Ok((false, None)));
    }
    /// The hundredth copy costs few questions, and a reader finds all of them
    #[test]
    fn many_copies_in_a_day() {
        let (node, a, b) = (Node::default(), person(1, NOON), person(2, NOON));
        let mut most = 0;
        for i in 0..100 { let before = node.asked.get(); a.send(&node, &b, &format!("{i}"), NOON + i).unwrap(); most = most.max(node.asked.get() - before); }
        assert!(most <= 2 + 26 + 3, "{most}");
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
        let r = read(&node, &Reader { address: &before.h.address, epochs: &epochs, others: &[derive_mailbox(&[1; 64], 0).0], copies: true, network: "" }, end + 2 * DAY_MS, usize::MAX, TIME).unwrap();
        assert_eq!(texts(&r), [("to the old key", false, true), ("after", true, true), ("session", true, true), ("before", true, true)]);
        assert_eq!(node.asked.get(), 3 * 8 + 9 * 4 + 3);
    }
    /// A computer whose clock was ahead has published the key of the next epoch: others write to it today
    #[test]
    fn a_key_that_was_published_too_early() {
        let (node, a, now) = (Node::default(), person(1, NOON), person(2, NOON));
        let early = person(2, NOON + EPOCH_MS);
        a.send(&node, &early, "to the next key", NOON).unwrap();
        let epochs = [(now.epoch, now.secret.clone()), (early.epoch, early.secret.clone())];
        let r = read(&node, &Reader { address: &now.h.address, epochs: &epochs, others: &[], copies: true, network: "" }, NOON, usize::MAX, TIME).unwrap();
        assert_eq!(texts(&r), [("to the next key", false, true)]);
    }
    /// A node can say what it likes. It gets the reader's time for as long as it answers, but not without an end
    #[test]
    fn a_node_that_has_something_under_every_tag() {
        struct Liar(Value, Cell<u32>);
        impl Relay for Liar {
            fn envelopes(&self, _: &str) -> Result<Vec<Value>, Missing> { self.1.set(self.1.get() + 1); assert!(self.1.get() < 20_000); Ok(vec![self.0.clone()]) }
            fn put(&self, _: &str, _: &Value) -> Put { Put::Taken }
        }
        let a = person(1, NOON);
        let asked = |most| {
            let node = Liar(json!({ "gecici": "00" }), Cell::new(0));
            let r = read(&node, &Reader { address: &a.h.address, epochs: &[(a.epoch, a.secret.clone())], others: &[], copies: true, network: "" }, NOON, most, TIME).unwrap();
            assert!(r.messages.is_empty() && r.more);
            node.1.get()
        };
        // what does not open counts too
        assert_eq!((asked(usize::MAX), asked(10_000)), (8 + 8 * 2_000, 100));
    }
    /// One answer has an end too: in the number of envelopes, and in the size of one
    #[test]
    fn one_answer_has_a_bound() {
        let (node, a, b) = (Node::default(), person(1, NOON), person(2, NOON));
        let (tag, ic) = (message_tag(&b.mailbox, T), inner(&a.h.address, &b.mailbox, None, &"x".repeat(40_000), NOON));
        node.lay(&tag, seal_bytes(json!({ "ic": ic, "imza": a.h.sign_(ic.as_bytes()) }).to_string().as_bytes(), &b.mailbox).unwrap());
        a.send(&node, &b, "small", NOON).unwrap();
        let r = b.read(&node, NOON);
        assert_eq!((texts(&r), r.hidden.len(), r.more), (vec![("small", false, true)], 1, false));
        for (n, more) in [(197, false), (1, true), (300, true)] {
            for _ in 0..n { node.lay(&tag, json!({ "gecici": "ab".repeat(44) })); }
            assert_eq!(b.read(&node, NOON).more, more, "a tag with 200 is full, and nobody knows what was dropped");
        }
        // a subject of control characters is six times as long when it is printed
        let node = Node::default();
        for i in 0..40 { let ic = json!({ "kimden": a.h.address, "kime": b.mailbox, "konu": "\u{1}".repeat(1_200), "metin": "", "zaman": NOON - i }).to_string(); node.lay(&tag, seal_bytes(json!({ "ic": ic, "imza": a.h.sign_(ic.as_bytes()) }).to_string().as_bytes(), &b.mailbox).unwrap()); }
        let r = read(&node, &Reader { address: &b.h.address, epochs: &[(b.epoch, b.secret.clone())], others: &[], copies: true, network: "" }, NOON, 108_000, TIME).unwrap();
        assert!(r.more && (11..=12).contains(&r.messages.len()) && r.messages.iter().map(|m| json!(m.whole_text()).to_string().len()).sum::<usize>() < 100_000, "{}", r.messages.len());
        // and so is what a record names as its sender
        let node = Node::default();
        for i in 0..40 { let ic = inner(&"\u{1}".repeat(1_200), &b.mailbox, None, "", NOON - i); node.lay(&tag, seal_bytes(json!({ "ic": ic, "imza": a.h.sign_(ic.as_bytes()) }).to_string().as_bytes(), &b.mailbox).unwrap()); }
        let r = read(&node, &Reader { address: &b.h.address, epochs: &[(b.epoch, b.secret.clone())], others: &[], copies: true, network: "" }, NOON, 108_000, TIME).unwrap();
        assert!(r.more && (11..=12).contains(&r.messages.len()), "{}", r.messages.len());
    }
    /// The reading ended before the day of the right one: then one that was posted again later is not called a forgery
    #[test]
    fn a_short_reading_does_not_accuse() {
        let (node, a, b) = (Node::default(), person(1, NOON), person(2, NOON));
        a.send(&node, &b, "genuine", NOON - DAY_MS).unwrap();
        let z = node.all.borrow()[&message_tag(&b.mailbox, T - 1)][0].clone();
        node.lay(&message_tag(&b.mailbox, T), z.clone());
        // and nothing is said of one that was not reached: somebody has posted something else with its one-time key
        a.send(&node, &b, "not reached", NOON - 2 * DAY_MS).unwrap();
        let key = node.all.borrow()[&message_tag(&b.mailbox, T - 2)][0]["gecici"].clone();
        node.lay(&message_tag(&b.mailbox, T), json!({ "gecici": key, "icerik": "00" }));
        for i in 0..10 { a.send(&node, &b, &"x".repeat(4_000), NOON + i).unwrap(); }
        let get = |most| read(&node, &Reader { address: &b.h.address, epochs: &[(b.epoch, b.secret.clone())], others: &[], copies: true, network: "" }, NOON, most, TIME).unwrap();
        let (all, some) = (get(usize::MAX), get(58_200));
        assert!(all.messages.len() == 12 && all.messages.iter().all(|m| m.valid) && all.hidden.is_empty());
        assert!(some.more && !some.unanswered && some.messages.len() == 10 && some.messages.iter().all(|m| m.valid) && some.hidden.is_empty(), "{:?}", some.hidden);
    }
    /// A node that falls silent, or a tag that is too large, costs only what lies behind it
    #[test]
    fn what_was_read_is_kept() {
        let (a, b) = (person(1, NOON), person(2, NOON));
        let filled = |answers| {
            let node = Node::default();
            for i in 0..8 { b.send(&node, &a, &format!("in {i}"), NOON - i * DAY_MS).unwrap(); a.send(&node, &b, &format!("out {i}"), NOON - i * DAY_MS).unwrap(); }
            node.asked.set(0);
            Node { answers, ..node }
        };
        // one key: eight tags for what came in, then the copies of each day: one, and four empty tags
        for (answers, came_in, out) in [(None, 8, 8), (Some(1), 1, 0), (Some(5), 5, 0), (Some(8), 8, 0), (Some(9), 8, 1), (Some(8 + 5 * 3 + 1), 8, 4)] {
            let node = filled(answers);
            let r = a.read(&node, NOON);
            assert_eq!((r.messages.iter().filter(|m| !m.out).count(), r.messages.iter().filter(|m| m.out).count(), r.more, r.copies_missing), (came_in, out, came_in < 8, out < 8), "{answers:?}");
            assert!(node.asked.get() <= answers.unwrap_or(48) + 3, "{answers:?}");
        }
        let node = filled(Some(0));
        assert!(read(&node, &Reader { address: &a.h.address, epochs: &[(a.epoch, a.secret.clone())], others: &[], copies: true, network: "" }, NOON, usize::MAX, TIME).is_none() && node.asked.get() == 3);
        // three days that are too large are answers, and one that is silent is only one
        let node = filled(None);
        for d in 0..3 { node.large.borrow_mut().insert(message_tag(&a.mailbox, T - d)); }
        node.silent_for.borrow_mut().insert(message_tag(&a.mailbox, T - 4));
        let r = a.read(&node, NOON);
        assert_eq!((r.messages.len(), r.more, r.unanswered, r.copies_missing), (4 + 8, true, true, false));
    }
    /// Anybody can fill the tags under which others write: with bytes, and with time. The own copies are read all the same
    #[test]
    fn a_full_box_leaves_room_for_the_copies() {
        let (a, b) = (person(1, NOON), person(2, NOON));
        let filled = || {
            let node = Node::default();
            a.send(&node, &b, "mine", NOON).unwrap();
            for i in 0..40 { b.send(&node, &a, &"x".repeat(4_000), NOON - i % 8 * DAY_MS - i).unwrap(); }
            node.asked.set(0);
            node
        };
        let get = |node: &Node, most, time| { let r = read(node, &Reader { address: &a.h.address, epochs: &[(a.epoch, a.secret.clone())], others: &[], copies: true, network: "" }, NOON, most, time).unwrap(); (r.messages.iter().filter(|m| m.out).count(), r.messages.len(), r.more, r.unanswered, r.copies_missing) };
        assert_eq!(get(&filled(), usize::MAX, TIME), (1, 41, false, false, false));
        let (mine, all, more, unanswered, missing) = get(&filled(), 60_000, TIME);
        assert!(mine == 1 && (10..=13).contains(&all) && more && !unanswered && !missing, "{all}");
        let node = filled();
        for d in 0..8 { node.slow.borrow_mut().insert(message_tag(&a.mailbox, T - d)); }
        let (mine, all, more, unanswered, missing) = get(&node, usize::MAX, Duration::from_secs(5));
        assert!(mine == 1 && all < 41 && more && unanswered && !missing, "{mine} {all}");
    }
    /// A full box does not take the memory, and it is said that there is more
    #[test]
    fn a_reading_has_an_end() {
        let (node, a, b) = (Node::default(), person(1, NOON), person(2, NOON));
        for i in (0..50).rev() { a.send(&node, &b, &"x".repeat(4_000), NOON - i * DAY_MS / 10).unwrap(); }
        let get = |most| read(&node, &Reader { address: &b.h.address, epochs: &[(b.epoch, b.secret.clone())], others: &[], copies: true, network: "" }, NOON, most, TIME).unwrap();
        let (all, some) = (get(usize::MAX), get(48_000));
        assert!(!all.more && some.more && (9..=20).contains(&some.messages.len()), "{}", some.messages.len());
        assert_eq!(some.messages[..], all.messages[..some.messages.len()], "the newest ones");
    }
}
