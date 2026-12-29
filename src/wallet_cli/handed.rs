//! Payments that were handed to a node and are not in a block for good. A node holds what waits in its memory only: if it stops before another node or a block has
//! it, a payment that the wallet called sent is gone. So the signed bytes are kept in `handed-over.json` next to the key that signed them, and commands that talk to a
//! node hand them over again. The bytes are the same, with the same number of the account, so however often they go out they can be paid only once.
//! Rules, each in one place:
//! 1. `Handed::send` and `Handed::raise` write the bytes before a node gets them, under the lock that also covers the question for the number. What the user is told has
//!    not gone (a refusal, no connection) is taken out again; what may have gone stays.
//! 2. `Handed::go_on` hands over by itself what is not older than `BY_ITSELF`, and says so each time. Older ones are shown, and go out only when the user says so.
//! 3. `may_take`: a new transaction gets the next number only if no open entry of the account can stand in its way without the user knowing it. Two payments are both paid only if the user
//!    was told that they can be. The steps of a swap or a name that have an end by the clock are not stopped; `takes` says what they do.
//! 4. An entry ends with a block that stays (`Chain::stays`). Either that block has the payment, or another transaction
//!    of the account with its number. As long as the second one can still be left, the payment may go (`State::May`), and nobody is told to send it anew. What did not go is said by every command that
//!    looks for a day, and the entry stays as closed for `SHOWN_CLOSED`, so that it does not hang on one line that somebody reads. A closed one is never handed over again.
//! What is said on stderr begins with the same words each time, and with other words for each meaning, for a program that reads it: `handed over again:`, `tried again, no clear answer:`, `REFUSED FOR NOW:`, `TOO OLD TO GO BY ITSELF:`, `ANOTHER ONE WAITS IN PLACE OF:`, `MAY NOT GO:`, `DID NOT GO:`, `NOT KNOWN WHAT BECAME OF:` (PROTOCOL.md, "A payment that a node loses").
//! The file holds no key: signed payments, so whom this account paid, how much and when. A node is believed here as everywhere in the wallet: one that lies about
//! a block and its depth can make an entry end too early. If it so brings the wallet to say that a payment did not go, and the user sends it anew, both can be paid (THREAT_MODEL.md).
use super::{date_text, is_name, jj, names::array, now_, Outcome, NOT_KNOWN, REFUSALS};
use crate::chain::{full, height_of, sha, signed_by_sender, tx_fee, Config};
use crate::client::{get_json, hand_over, hand_over_within, Lost};
use crate::services::{is_address, write_address};
use serde_json::{json, Value};
use std::cell::RefCell;
use std::collections::{HashMap, HashSet};
use std::fs::{File, OpenOptions, TryLockError};
use std::path::{Path, PathBuf};
use std::time::{Duration, Instant};

/// So long after the user's word a payment is handed over without asking again
const BY_ITSELF: i64 = 24 * 3_600_000;
/// So long a payment that is over stays in the file, for `history` and `send-again`
const SHOWN_CLOSED: i64 = 7 * 24 * 3_600_000;
/// Of those that were paid no more than this: the file has a limit, and what can still go must fit in it
const MOST_PAID: usize = 500;
const MOST_BYTES: u64 = 4 << 20;
/// The most blocks that are looked through: a node is not believed without an end. The usual end is the time of signing
const MOST_BLOCKS: i64 = 200_000;
/// A block with the payment can say an earlier time than the wallet's clock did when it was signed, by no more than this
const EARLIER: i64 = 3 * 3_600_000;
/// A time that lies further ahead than this was written by a clock that has been set back since
const AHEAD: i64 = 10 * 60_000;

/// One payment. `txs`: the same payment with one fee or, after `raise`, several, the lowest first; at most one of them can enter the chain, because they have one number.
/// `signed`: when it was made; `asked`: when the user last said that it is to go; `block`, `hash`: the block in which this program saw it, or, with `other`, another transaction of
/// the account with its number. `turn`: which was asked for later, by a count and not by a clock. `tip`: the height of the node when it was signed, if it said one. `closed`: when this program saw that it is over: with a block, that block stays; without one nobody knows by what its number was used
#[derive(Clone, PartialEq, Debug)]
pub(super) struct Entry { network: String, signed: i64, asked: i64, turn: i64, tip: Option<i64>, block: Option<(i64, String)>, other: bool, closed: Option<i64>, txs: Vec<Value> }
/// What this run saw of an entry
#[derive(Clone, Copy, PartialEq, Debug)]
pub(super) enum State {
    Waits,
    /// in this block, or this node is not there yet
    Block(i64),
    /// this node does not have it, and the user has a line on stderr about it
    Away,
    Unknown,
    /// another transaction with its number waits at the node
    Rival,
    /// this block has another transaction with its number, and can still be left
    May(i64),
    /// the same, and it stays
    Closed(i64),
    /// its number was used, and nobody knows by what
    Lost,
    /// in this block, and it stays
    Paid(i64),
}
/// What the user said yes to: the equal payments that were named (`ids`), and `instead`, the one in whose place the new one goes. Without that, the new one is one more
#[derive(Default)]
pub(super) struct Meant { pub ids: Vec<String>, pub instead: Option<String> }
/// The number that is free for a transaction which is not kept, for as long as this is held
#[must_use = "another run can take the number as soon as this is dropped"]
pub(super) struct Number<'a> { pub next: i64, held: Open<'a>, #[allow(clippy::type_complexity)] again: Box<dyn Fn(&[Entry]) -> Option<i64> + 'a> }
impl Number<'_> {
    /// Signs with the number and hands over. A node counts what can no longer be paid in the next number until something is handed in: if the answer is `seq`, the number is read once more,
    /// under the same rule and the same lock, and if it is another one, it is tried once with that
    pub fn hand<T>(&self, give: impl Fn(i64) -> T, seq: impl Fn(&T) -> bool) -> T {
        let r = give(self.next);
        match seq(&r).then(|| (self.again)(&self.held.l)).flatten().filter(|n| *n != self.next) { Some(n) => give(n), None => r }
    }
}
/// `next`: the next number of the account at the end of this look, by the node. `there`: the node showed the noted block in this look; otherwise only the file speaks of it. `tip`: of the node, for one that
/// is to be looked for elsewhere
#[derive(Clone, Debug)]
pub(super) struct Seen { pub e: Entry, pub s: State, pub next: Option<i64>, pub there: bool, pub tip: Option<i64> }
/// Everything but the fee and the signature: `raise` changes only these two (chain.rs, `replace_tx`)
fn terms(t: &Value) -> Vec<(&String, &Value)> { t.as_object().into_iter().flatten().filter(|(k, _)| *k != "ucret" && *k != "imza").collect() }
fn same(a: &Value, b: &Value) -> bool { let (x, y) = (terms(a), terms(b)); x.len() == y.len() && x.iter().all(|p| y.contains(p)) }
fn is_hash(x: &str) -> bool { x.len() == 64 && x.bytes().all(|b| b.is_ascii_digit() || (b'a'..=b'f').contains(&b)) }
fn number(t: &Value) -> i64 { full(t.get("sira")).unwrap_or(-1) }
/// A kind that is kept. The others come later, or have a file of their own (`names.rs`, the swaps)
fn is_kept(t: &Value) -> bool { t["tur"] == "para" || t["tur"] == "devir" }

impl Entry {
    fn read(v: &Value) -> Option<Entry> {
        let o = v.as_object()?;
        if o.keys().any(|k| !["network", "signed", "asked", "turn", "tip", "block", "hash", "other", "closed", "txs"].contains(&k.as_str())) { return None; }
        let time = |k: &str| full(o.get(k)).filter(|t| (0..i64::MAX / 4).contains(t));
        let block = match (o.get("block"), o.get("hash")) { (None, None) => None, (h, x) => Some((full(h).filter(|h| *h >= 0)?, x?.as_str().filter(|x| is_hash(x))?.to_string())) };
        let other = match o.get("other") { None => false, Some(x) => x.as_bool().filter(|x| *x && block.is_some())? };
        let closed = match o.get("closed") { None => None, Some(_) => Some(time("closed")?) };
        let tip = match o.get("tip") { None => None, Some(_) => Some(time("tip")?) };
        let e = Entry { network: o.get("network")?.as_str().filter(|n| n.is_empty() || crate::join::name_ok(n))?.into(), signed: time("signed")?, asked: time("asked")?, turn: if o.contains_key("turn") { time("turn")? } else { 0 }, tip, block, other, closed, txs: o.get("txs")?.as_array()?.clone() };
        let first = e.txs.first()?;
        let right = |t: &Value| is_kept(t) && same(first, t) && number(t) >= 0 && t["al"].as_str().map_or(false, is_address) && signed_by_sender(t)
            && t.get("ag").map_or(true, |a| a == e.network.as_str()) && if t["tur"] == "para" { full(t.get("miktar")).map_or(t["miktar"].is_u64(), |n| n > 0) } else { t["isim"].as_str().map_or(false, is_name) };
        e.txs.iter().all(right).then_some(e)
    }
    fn json(&self) -> Value {
        let mut v = json!({ "network": self.network, "signed": self.signed, "asked": self.asked, "txs": self.txs });
        if self.turn > 0 { v["turn"] = json!(self.turn); }
        if let Some(h) = self.tip { v["tip"] = json!(h); }
        if let Some((h, hash)) = &self.block { (v["block"], v["hash"]) = (json!(h), json!(hash)); }
        if self.other { v["other"] = json!(true); }
        if let Some(t) = self.closed { v["closed"] = json!(t); }
        v
    }
    fn tx(&self) -> &Value { &self.txs[0] }
    pub fn number(&self) -> i64 { number(self.tx()) }
    fn height(&self) -> i64 { self.block.as_ref().map_or(0, |b| b.0) }
    /// what the file alone says of it
    fn noted(&self) -> State {
        match (&self.block, self.other, self.closed) { (Some((h, _)), true, Some(_)) => State::Closed(*h), (Some((h, _)), false, Some(_)) => State::Paid(*h), (None, _, Some(_)) => State::Lost, (Some((h, _)), true, _) => State::May(*h), (Some((h, _)), false, _) => State::Block(*h), _ => State::Unknown }
    }
    /// its block was left, or was never known
    fn no_block(&mut self) { (self.block, self.other) = (None, false); }
    pub fn from(&self) -> &str { self.tx()["gon"].as_str().unwrap_or("") }
    /// What the user calls it by: it does not change with the fee
    pub fn id(&self) -> String { sha(&format!("{}|{}", self.network, json!(terms(self.tx()))))[..8].into() }
    fn add(&mut self, t: Value) { if !self.txs.contains(&t) { self.txs.push(t); self.txs.sort_by_key(tx_fee); } }
    /// "the payment of 5,00 JJ to jj1..., signed 28.12.2026 09:01"
    pub fn what(&self) -> String {
        let (t, to) = (self.tx(), self.tx()["al"].as_str().and_then(write_address).unwrap_or_default());
        let what = if t["tur"] == "para" { format!("payment of {} to {}", full(t.get("miktar")).map_or("more than a chain takes".into(), |n| format!("{} JJ", jj(n))), to) } else { format!("transfer of {}.jj to {}", t["isim"].as_str().unwrap_or(""), to) };
        format!("the {}, signed {}", what, if self.signed == 0 { "while the clock of this computer was ahead".into() } else { date_text(self.signed) })
    }
    /// For `history`: when it was signed, its kind there, the amount (0 for a name), the highest fee and the other side
    pub fn row(&self) -> (i64, &'static str, i64, i64, String) {
        let (t, fee, signed) = (self.tx(), self.txs.last().map_or(0, tx_fee), if self.signed == 0 { self.closed.unwrap_or_else(now_) } else { self.signed });
        if t["tur"] == "para" { (signed, "sent", full(t.get("miktar")).unwrap_or(0), fee, t["al"].as_str().and_then(write_address).unwrap_or_default()) } else { (signed, "name-given", 0, fee, format!("{}.jj", t["isim"].as_str().unwrap_or(""))) }
    }
    /// How many blocks reach back from `tip` to its signing, by the pace of this network and with a quarter more, and at least to where the node was then
    pub fn far(&self, rules: &Value, now: i64, tip: Option<i64>) -> i64 {
        let pace = full(rules.get("blockTime")).filter(|t| *t > 0).unwrap_or(crate::chain::BLOCK_TIME as i64);
        let then = tip.zip(self.tip).map_or(0, |(now, then)| now - then + 1);
        ((now.saturating_sub(self.signed).max(0) + EARLIER) / pace * 5 / 4 + 1).max(then).min(MOST_BLOCKS)
    }
    fn by_itself(&self, now: i64) -> bool { (-AHEAD..BY_ITSELF).contains(&(now - self.asked)) }
}
fn parse(text: &[u8]) -> Option<Vec<Entry>> {
    let v = crate::strict::json(text)?;
    let o = v.as_object().filter(|o| o.len() == 1)?;
    o.get("payments")?.as_array()?.iter().map(Entry::read).collect()
}
/// A reason of the node in words
fn why(reason: &str) -> String {
    match reason {
        "balance" | "replace-balance" => "the balance does not cover it now".into(),
        "seq" => "an earlier transaction of this account is missing there".into(),
        "fee" => "its fee is below what the node takes now".into(),
        r => format!("reason: {}", r),
    }
}

/// What a node made of a transaction. An error page, a time-out of something in between, or a word that no chain says is no refusal: then it can have been taken
enum Word { Taken, Refused(String), NotSent, NotKnown }
fn word(r: Result<(u16, Value), Lost>) -> Word {
    match r {
        Ok((200, v)) => match v.get("sonuc") { Some(Value::Null) => Word::Taken, Some(Value::String(r)) if REFUSALS.contains(&r.as_str()) || r == "free-limit" || r == "recipient" => Word::Refused(r.clone()), _ => Word::NotKnown },
        // said before the transaction is looked at
        Ok((_, v)) => match v["hata"].as_str() { Some(r @ ("opening" | "closed" | "too-large")) => Word::Refused(r.into()), _ => Word::NotKnown },
        Err(Lost::NotSent) => Word::NotSent,
        Err(Lost::Unknown) => Word::NotKnown,
    }
}

/// `said`: a command that stays on (`swaps --watch 1`) looks again and again, and says what has not changed once. `top`: the tip up to which the noted blocks were looked for last.
/// `most`: `MOST_BLOCKS`
pub(super) struct Handed { path: PathBuf, said: RefCell<HashSet<String>>, top: RefCell<String>, /** why the node did not take the one that the user chose (`send-again <id>`); that command says it in its one line */ pub refused: RefCell<String>, most: i64, /** so long a command that sends waits for another run, which can wait a minute for its node */ patience: Duration, /** the trials put others here */ put: Put, take: fn(&File) -> Result<(), TryLockError> }
type Put = fn(&Path, &[u8]) -> std::io::Result<std::io::Result<()>>;
/// The lock, and what the file held when it was taken
struct Open<'a> { at: &'a Path, _lock: File, l: Vec<Entry>, put: Put }
impl Open<'_> {
    /// of what is asked for now: later than all others
    fn turn(&self) -> i64 { self.l.iter().map(|e| e.turn).max().unwrap_or(0) + 1 }
    /// Nothing is written that cannot be read back
    fn write(&self) -> Outcome<()> {
        let bytes = json!({ "payments": self.l.iter().map(Entry::json).collect::<Vec<_>>() }).to_string();
        if bytes.len() as u64 > MOST_BYTES || parse(bytes.as_bytes()).as_ref() != Some(&self.l) { return Err(format!("NOT WRITTEN: {}. It could not be read again if this were written; it stays as it is.", self.at.display())); }
        // the new version is in force although its place in the folder may not outlast a power cut: what is in it can go, so nobody hears that nothing was sent
        if let Err(e) = (self.put)(self.at, bytes.as_bytes()).map_err(|e| format!("cannot write {}: {}.", self.at.display(), e))? { eprintln!("WARNING: {} was written, but it may be lost if the computer loses its power now: {}", self.at.display(), e); }
        Ok(())
    }
}
impl Handed {
    /// `key`: the keystore, or a node's identity file
    pub fn beside(key: &Path) -> Handed { Handed { path: key.parent().map(|p| p.join("handed-over.json")).unwrap_or_else(|| "handed-over.json".into()), said: Default::default(), top: Default::default(), refused: Default::default(), most: MOST_BLOCKS, patience: Duration::from_secs(150), put: crate::chain_file::replace_private_in_force, take: File::try_lock } }
    /// Says what stays as it is, once in a run
    pub fn once(&self, text: String) { if !self.said.borrow().contains(&text) { eprintln!("{text}"); self.said.borrow_mut().insert(text); } }
    fn load(&self) -> Outcome<Vec<Entry>> {
        let p = &self.path;
        let broken = || format!("UNREADABLE FILE: {} cannot be read. It holds payments that were signed and may not have gone yet. Do not delete it: move it to another folder and look at the history. A payment that is not there may still go: anybody who has it can hand it over.", p.display());
        match std::fs::metadata(p) {
            Err(e) if e.kind() == std::io::ErrorKind::NotFound => return Ok(Vec::new()),
            Ok(m) if m.is_file() && m.len() <= MOST_BYTES => {}
            _ => return Err(broken()),
        }
        parse(&std::fs::read(p).map_err(|_| broken())?).ok_or_else(broken)
    }
    /// While this is held no other run of this wallet takes a number for a payment or changes the file. None: another run had it all the time
    fn open(&self, time: Duration) -> Outcome<Option<Open<'_>>> {
        let (lock, end) = (OpenOptions::new().read(true).write(true).create(true).truncate(false).open(self.path.with_extension("lock")).map_err(|e| format!("cannot write {}: {}.", self.path.with_extension("lock").display(), e))?, Instant::now() + time);
        loop {
            match (self.take)(&lock) {
                Ok(()) => break,
                Err(TryLockError::WouldBlock) if Instant::now() < end => std::thread::sleep(Duration::from_millis(50)),
                Err(TryLockError::WouldBlock) => return Ok(None),
                Err(TryLockError::Error(e)) => return Err(format!("cannot lock {}: {}. If this folder cannot lock files (some network folders cannot), copy the keystore and handed-over.json together to a folder of this computer and use them there.", self.path.display(), e)),
            }
        }
        if crate::chain_file::unfinished(&self.path) { crate::chain_file::remove_unfinished(&self.path); }         // left by a run that was cut off while it wrote
        Ok(Some(Open { at: &self.path, _lock: lock, l: self.load()?, put: self.put }))
    }
    /// For a command that sends
    fn mine(&self) -> Outcome<Open<'_>> { self.open(self.patience).map_err(|e| format!("{e} Nothing was sent."))?.ok_or_else(|| "BUSY: another run of this wallet is sending at this moment. Nothing was sent.".into()) }

    /// Hands over what is kept for these accounts and not seen by the node, ends what has ended, and says both on stderr. -> what is left, with what was seen of it.
    /// `patient`: a command that sends waits for another run; one that only shows does not. `chosen`: the user says that this one is to go now, however old it is and whatever block was noted;
    /// it is among the answers also if it is not kept any more. Those that were paid are among them for a week (`State::Paid`)
    pub fn go_on(&self, node_: &str, rules: &Value, network: &str, accounts: &[&str], patient: bool, chosen: Option<&str>) -> Outcome<Vec<Seen>> {
        if !self.path.exists() { return Ok(Vec::new()); }
        let own = |e: &Entry| e.network == network && accounts.contains(&e.from());
        let mut o = if patient { self.mine()? } else { match self.open(Duration::from_secs(2))? { Some(o) => o,
            None => {
                self.once("note: another run of this wallet is using the file of kept payments; they were not looked at now.".into());
                // the file is replaced in one step, so it can be read all the same
                return Ok(self.load()?.into_iter().filter(own).map(|e| Seen { s: e.noted(), next: None, there: false, tip: None, e }).collect());
            } } };
        let (before, now, turn) = (o.l.clone(), now_(), o.turn());
        // what is over leaves after its time, whoever's it is: that needs no node
        for e in &mut o.l { if e.closed.is_some_and(|t| t > now + AHEAD) { e.closed = Some(now); } }
        o.l.retain(|e| e.closed.map_or(true, |t| now - t < SHOWN_CLOSED));
        let (mut l, others): (Vec<Entry>, Vec<Entry>) = std::mem::take(&mut o.l).into_iter().partition(own);
        let open = others.iter().filter(|e| e.closed.is_none()).count();
        if open > 0 { self.once(format!("note: {} also holds {} payment(s) of another network or another wallet. They are left alone.", self.path.display(), open)); }
        for e in &mut l {
            // written by a clock that was set back since: old for good, or it would be fresh again when that time comes
            if e.asked > now + AHEAD { e.asked = 0; }
            // when it was signed is not known then, and its block can be any one below the tip
            if e.signed > now + AHEAD { e.signed = 0; }
        }
        // the node takes the numbers of an account one after the other. Of several with one number the last word of the user counts: the one that is chosen now, or the newest
        l.sort_by_key(|e| (e.number(), chosen != Some(e.id().as_str()), std::cmp::Reverse(e.turn)));
        let mut went = false;
        let mut out: Vec<Seen> = Vec::new();
        let tip = || get_json(&format!("{}/tip", node_)).as_ref().and_then(height_of);
        for a in accounts {
            let (these, rest): (Vec<Entry>, Vec<Entry>) = l.into_iter().partition(|e| e.from() == *a);
            l = rest;
            if these.is_empty() { continue; }
            let (mut next, first) = (these.iter().any(|e| e.closed.is_none()).then(|| self.next(node_, a)).flatten(), out.len());
            let mut newer: Option<Entry> = None;
            for mut e in these {
                let mut s = e.noted();
                if e.closed.is_none() && next.is_some_and(|n| e.number() >= n) {
                    // a node that is still loading the chain, or lost its last blocks: it says nothing about a block that is above its tip. If it is not, that block was left
                    // for good. The user can say so (`chosen`): the same bytes cannot be paid twice
                    let chosen = chosen == Some(e.id().as_str());
                    if chosen || e.block.is_none() || tip().is_some_and(|t| t >= e.height()) {
                        let was = e.clone();
                        e.no_block();
                        if chosen { (e.asked, e.turn) = (now, turn); }
                        s = if let Some(n) = newer.as_ref().filter(|n| n.number() == e.number()) {
                            self.once(format!("GIVEN UP FOR A NEWER ONE: {}. This node does not have it, and it is not handed over by itself: {} has the same number, and you asked for that one later. Only one of the two can be paid. To hand over the earlier one all the same: send-again {}.", e.what(), n.what(), e.id()));
                            State::Away
                        } else if chosen || e.by_itself(now) {
                            let s = self.hand(node_, &e, &mut next, chosen);
                            went |= matches!(s, State::Waits | State::Unknown);
                            s
                        } else {
                            self.once(format!("TOO OLD TO GO BY ITSELF: {}. This node does not have it. It is more than a day old, so it is not handed over by itself any more. To hand it over: send-again {}. It cannot be called back: anybody who has it can still hand it over, until another transaction of this account has its number.", e.what(), e.id()));
                            State::Away
                        };
                        // nothing new is known of that block if the node did not take it
                        if chosen && s != State::Waits { (e.block, e.other) = (was.block, was.other); }
                    }
                }
                // the first one of a number is the one that goes, however many are behind it
                if e.closed.is_none() && newer.as_ref().map_or(true, |n| n.number() != e.number()) { newer = Some(e.clone()); }
                out.push(Seen { e, s, next: None, there: false, tip: None });
            }
            for x in &mut out[first..] {
                x.next = next;
                // one with the same number was taken after it, or the node's number is not known any more: then nothing can be said about what a new payment does to this one
                if x.s == State::Away && next.map_or(true, |n| n > x.e.number()) { x.s = State::Unknown; }
            }
        }
        self.look(node_, rules, &mut out);
        if out.iter().any(|x| x.s == State::Lost) { let t = tip(); for x in out.iter_mut().filter(|x| x.s == State::Lost) { x.tip = t; } }
        // `send-again <id>` says itself what became of its payment, in one line
        for Seen { e, s, tip, .. } in out.iter().filter(|x| chosen != Some(x.e.id().as_str())) {
            let fresh = e.closed.map_or(true, |t| now - t < BY_ITSELF);
            match s {
                State::May(h) => self.once(format!("MAY NOT GO: {}. Block {} has another transaction of this account with its number. That block can still be left; if it stays, this payment cannot go any more. Do not send it anew before that: both could be paid.", e.what(), h)),
                State::Closed(h) if fresh => self.once(format!("DID NOT GO: {}. Block {} has another transaction of this account with its number, so it cannot go any more. If it is still to be paid, send it anew.", e.what(), h)),
                State::Rival => self.once(format!("ANOTHER ONE WAITS IN PLACE OF: {}. Another transaction of this account with its number waits at the node. Once that one is in a block that stays, this payment cannot go any more. Do not send it anew before that: both could be paid.", e.what())),
                State::Lost if fresh => self.once(format!("NOT KNOWN WHAT BECAME OF: {}. It MAY HAVE BEEN PAID: its number was used, and this node does not show by what. It is not handed over any more. Before you pay again, look for it with another node: history --blocks {} --node <address>. This node does not show it.", e.what(), e.far(rules, now, *tip))),
                _ => {}
            }
        }
        // of those that were paid the newest stay
        o.l = out.iter().map(|x| x.e.clone()).chain(others).collect();
        let mut paid: Vec<(i64, usize)> = o.l.iter().enumerate().filter(|(_, e)| matches!(e.noted(), State::Paid(_))).map(|(i, e)| (-e.closed.unwrap_or(0), i)).collect();
        paid.sort_unstable();
        let too_many: HashSet<usize> = paid.into_iter().skip(MOST_PAID).map(|x| x.1).collect();
        o.l = std::mem::take(&mut o.l).into_iter().enumerate().filter(|(i, _)| !too_many.contains(i)).map(|(_, e)| e).collect();
        if o.l != before {
            if let Err(e) = o.write() {
                // what the node has taken by now is on its way, whatever became of the file
                if patient && !went && chosen.is_none() { return Err(format!("{e} Nothing was sent.")); }
                self.once(format!("WARNING: what was seen of the kept payments could not be noted: {e}"));
            }
        }
        Ok(out)
    }
    fn next(&self, node_: &str, account: &str) -> Option<i64> { get_json(&format!("{}/seq/{}", node_, account)).and_then(|v| full(v.get("sira"))) }
    /// The payments to the same recipient with the same amount that are not in a block, may not stay out of one, or may have been paid
    pub fn equal<'a>(kept: &'a [Seen], from: &str, to: &str, amount: i64) -> Vec<&'a Seen> {
        kept.iter().filter(|x| !matches!(x.s, State::Block(_) | State::Closed(_) | State::Paid(_)) && pays(&x.e, from, to, amount)).collect()
    }
    /// The payment that the user names, with this recipient and amount, if it is in a block, whether that block stays or not
    pub fn in_block<'a>(kept: &'a [Seen], id: &str, from: &str, to: &str, amount: i64) -> Option<(&'a Seen, i64)> {
        kept.iter().filter(|x| x.e.id() == id && pays(&x.e, from, to, amount)).find_map(|x| match x.s { State::Block(h) | State::Paid(h) => Some((x, h)), _ => None })
    }
    /// Before anything is signed: a node without a block in which this program saw one of the account's numbers would give that number out again
    pub fn not_behind(kept: &[Seen], from: &str) -> Outcome<()> {
        match kept.iter().find(|x| x.e.from() == from && matches!(x.s, State::Block(_) | State::May(_)) && x.next.is_some_and(|n| x.e.number() >= n)) { Some(x) => Err(behind(&x.e)), None => Ok(()) }
    }
    /// The rule of the numbers, under the lock: `next` goes to a new payment only if every open entry of the account that does not stand before it is one that the node does not have,
    /// and the user was told so in this run (`kept`, its line on stderr) while the same number was the next one. The same for the equal ones that the user was asked about (`meant`):
    /// what was said there about the numbers must still be so. The number of an equal one is taken only by a payment that is meant to go in its place
    fn may_take(&self, node_: &str, network: &str, from: &str, l: &[Entry], next: i64, kept: &[Seen], meant: &Meant) -> Outcome<()> {
        let mut replaces = false;
        for e in l.iter().filter(|e| e.network == network && e.from() == from && e.closed.is_none()) {
            let (id, seen) = (e.id(), kept.iter().find(|x| x.e.id() == e.id()));
            let told = seen.filter(|x| x.s == State::Away);
            if e.number() < next && !(told.is_some() && meant.ids.contains(&id)) { continue; }
            if e.block.is_none() && seen.is_some_and(|x| x.s == State::Unknown && x.next.is_none()) {
                return Err(format!("this node does not say what became of {}, and a new transaction could take its number. Nothing was sent. Try again later, or use another node (--node).", e.what()));
            }
            if e.block.is_some() && get_json(&format!("{}/tip", node_)).as_ref().and_then(height_of).map_or(true, |t| t < e.height()) { return Err(behind(e)); }
            if e.block.is_some() || told.map_or(true, |x| x.next != Some(next)) { return Err(CHANGED.into()); }
            if e.number() == next && meant.ids.contains(&id) { if meant.instead.as_ref() != Some(&id) { return Err(CHANGED.into()); } replaces = true; }
        }
        if meant.instead.is_some() && !replaces { return Err(CHANGED.into()); }
        Ok(())
    }
    /// For what is signed here and not kept (a bond, the first step of a name, the lock of a swap): the next number, by the same rule as for a payment, and nobody else takes it meanwhile
    pub fn number(&self, node_: &str, network: &str, from: &str, kept: &[Seen]) -> Outcome<Number<'_>> {
        if let Some(p) = self.path.parent() { std::fs::create_dir_all(p).map_err(|e| format!("cannot write {}: {}. Nothing was sent.", self.path.display(), e))?; }
        let o = self.mine()?;
        let next = self.next(node_, from).ok_or_else(|| format!("cannot reach node: {}", node_))?;
        self.may_take(node_, network, from, &o.l, next, kept, &Meant::default())?;
        let (node_, network, from, kept) = (node_.to_string(), network.to_string(), from.to_string(), kept.to_vec());
        let again = move |l: &[Entry]| self.next(&node_, &from).filter(|n| self.may_take(&node_, &network, &from, l, *n, &kept, &Meant::default()).is_ok());
        Ok(Number { next, held: o, again: Box::new(again) })
    }
    /// A step that has an end by the clock takes this number, and nothing stops it: whose number that was is said
    pub fn takes(&self, network: &str, from: &str, number: i64) {
        for e in self.load().unwrap_or_default().iter().filter(|e| e.network == network && e.from() == from && e.closed.is_none() && e.number() == number) {
            self.once(match &e.block {
                Some((h, _)) if !e.other => format!("WARNING: this node is behind: it does not have block {} yet, in which {} was seen, and this takes its number. If that block comes back, that payment is paid. Do not send it anew.", h, e.what()),
                _ => format!("WARNING: this takes the number of {}. Once this is in a block that stays, that payment cannot go any more. Do not send it anew before that: both could be paid.", e.what()),
            });
        }
    }
    /// Takes the next number, signs, keeps the bytes and hands them over. `kept`: what this run saw; `meant`: what the user said about equal payments. A refusal comes back as
    /// the node's answer
    pub fn send(&self, node_: &str, network: &str, from: &str, kept: &[Seen], meant: &Meant, sign: impl Fn(i64) -> Value) -> Outcome<Value> {
        if let Some(p) = self.path.parent() { std::fs::create_dir_all(p).map_err(|e| format!("cannot write {}: {}. Nothing was sent.", self.path.display(), e))?; }
        let mut o = self.mine()?;
        let next = self.next(node_, from).ok_or_else(|| format!("cannot reach node: {}", node_))?;
        self.may_take(node_, network, from, &o.l, next, kept, meant)?;
        let t = sign(next);
        if t["tur"] == "para" {
            if let Some(e) = o.l.iter().find(|e| e.network == network && (e.block.is_none() || e.other && e.closed.is_none()) && pays(e, from, t["al"].as_str().unwrap_or(""), full(t.get("miktar")).unwrap_or(0)) && !meant.ids.contains(&e.id())) {
                return Err(format!("another run of this wallet has just sent the same: {}. Nothing was sent now.", e.what()));
            }
        }
        let r = self.give(node_, network, &mut o, t, None)?;
        // as in `Number::hand`: the refused one is not in the file any more, and the node did not keep it
        if r["sonuc"] != "seq" { return Ok(r); }
        let Some(again) = self.next(node_, from).filter(|n| *n != next) else { return Ok(r) };
        self.may_take(node_, network, from, &o.l, again, kept, meant)?;
        self.give(node_, network, &mut o, sign(again), None)
    }
    /// The same payment with a higher fee. The one before stays beside it: which of the two enters a block is not known
    pub fn raise(&self, node_: &str, network: &str, old: &Value, new: Value) -> Outcome<Value> {
        if !is_kept(old) { return super::give(node_, "/tx", &json!({ "tx": new })); }
        if let Some(p) = self.path.parent() { std::fs::create_dir_all(p).map_err(|e| format!("cannot write {}: {}. Nothing was sent.", self.path.display(), e))?; }
        let mut o = self.mine()?;
        // it waited when the user was asked. If the node has lost it since, its number is free, and what else could take it is not known
        let from = old["gon"].as_str().unwrap_or("");
        if self.next(node_, from).ok_or_else(|| format!("cannot reach node: {}", node_))? <= number(old) { return Err(CHANGED.into()); }
        self.give(node_, network, &mut o, new, Some(old))
    }
    fn give(&self, node_: &str, network: &str, o: &mut Open, t: Value, old: Option<&Value>) -> Outcome<Value> {
        let (before, now, turn) = (o.l.clone(), now_(), o.turn());
        // one that is over and has the same number (another node, or a network that was begun anew) would have the same id
        o.l.retain(|e| !(e.network == network && e.closed.is_some() && same(e.tx(), &t)));
        let i = o.l.iter().position(|e| e.network == network && e.closed.is_none() && same(e.tx(), &t)).unwrap_or_else(|| {
            let tip = get_json(&format!("{}/tip", node_)).as_ref().and_then(height_of).filter(|h| *h >= 0);
            o.l.push(Entry { network: network.into(), signed: now, asked: now, turn, tip, block: None, other: false, closed: None, txs: Vec::new() });
            o.l.len() - 1
        });
        let e = &mut o.l[i];
        (e.asked, e.turn) = (now, turn);
        e.no_block();
        if let Some(old) = old { e.add(old.clone()); }
        e.add(t.clone());
        o.write().map_err(|e| format!("{} Nothing was sent.", e))?;
        // the user hears that it has not gone, so it must not go later. Whatever is not surely a word of the node leaves it in the file
        let refused = match word(hand_over(&format!("{}/tx", node_), &json!({ "tx": t }))) {
            Word::Taken => return Ok(json!({ "sonuc": null })),
            Word::NotKnown => { eprintln!("note: it is kept, and the next command hands it over again if the node does not have it. It can be paid only once."); return Err(NOT_KNOWN.into()); }
            Word::Refused(r) => Ok(json!({ "sonuc": r })),
            Word::NotSent => Err(format!("cannot reach node: {}", node_)),
        };
        o.l = before;
        if let Err(e) = o.write() { eprintln!("WARNING: this has not gone now, but it could not be taken out of the file of payments, so it may be handed over later: {}", e); }
        refused
    }
}
pub(crate) const CHANGED: &str = "the node's answer changed while this command ran: look again. Nothing was sent.";
fn behind(e: &Entry) -> String {
    format!("this node is behind: it does not have block {} yet, in which a {} of this wallet was seen. Nothing was sent. Wait until it has caught up, or use another node (--node). If that block is gone for good (the network was begun anew): send-again {}", e.height(), if e.other { "transaction" } else { "payment" }, e.id())
}
fn pays(e: &Entry, from: &str, to: &str, amount: i64) -> bool { let t = e.tx(); t["tur"] == "para" && t["gon"] == from && t["al"] == to && full(t.get("miktar")) == Some(amount) }

impl Handed {
    /// Hands over the one with the highest fee that the node takes. `next`: the account's next number, which is another one after that. `chosen`: the command says what came of it, so nothing is said here
    fn hand(&self, node_: &str, e: &Entry, next: &mut Option<i64>, chosen: bool) -> State {
        let say = |text: String| if !chosen { eprintln!("{text}"); };
        let mut reason = String::new();
        for t in e.txs.iter().rev() {
            match word(hand_over_within(&format!("{}/tx", node_), &json!({ "tx": t }), Duration::from_secs(20), 100_000)) {
                Word::Taken => { say(format!("handed over again: {}. The node did not have it. It is the same payment, not a new one.", e.what())); *next = Some(e.number() + 1); return State::Waits; }
                Word::Refused(r) => reason = r,
                Word::NotSent => { *next = None; return State::Unknown; }
                Word::NotKnown => { say(format!("tried again, no clear answer: {}. The node gave no answer that says what became of it. It is the same payment, not a new one.", e.what())); *next = None; return State::Unknown; }
            }
        }
        // it can have entered the queue on another way since the number was asked for
        if reason == "seq" { *next = self.next(node_, e.from()); if next.map_or(true, |n| n > e.number()) { return State::Unknown; } }
        if chosen { self.refused.replace(why(&reason)); return State::Away; }
        self.once(format!("REFUSED FOR NOW: {}. The node does not have it and does not take it now ({}). It is kept and tried again. Once another transaction of this account has its number, it cannot go any more.", e.what(), why(&reason)));
        State::Away
    }
    /// Where the entries are whose number is used: in which block, or in the queue. A block counts more than the queue: a node of an earlier version keeps a payment in its queue after another
    /// transaction with its number is in a block. A noted block is looked for again each time the chain has grown, since it can be left, and until it stays.
    /// All of it belongs to one tip: if the node has another one at the end, what was seen is thrown away and looked for again, and after a few times nothing is concluded
    fn look(&self, node_: &str, rules: &Value, l: &mut [Seen]) {
        let used = |x: &Seen| x.e.closed.is_none() && x.next.is_some_and(|n| x.e.number() < n);
        let mut blocks: HashMap<String, Looked> = HashMap::new();
        for _ in 0..4 {
            if !l.iter().any(used) { return; }
            let Some(c) = Chain::now(node_, rules) else { return };
            let grown = *self.top.borrow() != c.top;
            let open: Vec<usize> = (0..l.len()).filter(|i| used(&l[*i]) && (l[*i].e.block.is_none() || grown && c.tip >= l[*i].e.height())).collect();
            if open.is_empty() { break; }
            let mut found = self.walk(node_, &c, l, &open, &mut blocks);
            // where no block has its number the queue is asked, and then the number once more: a payment that waits is counted in it
            for (i, w) in &mut found {
                let x = &l[*i];
                if !matches!(w, Where::Nowhere | Where::TooFar | Where::NotShown) { continue; }
                let Some((waiting, whole)) = waiting(node_, x.e.from()) else { *w = Where::NotShown; continue };
                if let Some(t) = waiting.iter().find(|t| t["gon"] == x.e.from() && full(t.get("sira")) == Some(x.e.number()) && signed_by_sender(t)) { *w = if same(t, x.e.tx()) { Where::Waits } else { Where::Rival }; }
                else if !whole || self.next(node_, x.e.from()).map_or(true, |n| n <= x.e.number()) { *w = Where::NotShown; }
            }
            if get_json(&format!("{}/tip", node_)).and_then(|t| t["tepe"].as_str().map(String::from)).as_ref() != Some(&c.top) { continue; }
            self.top.replace(c.top.clone());
            for (i, w) in found {
                let x = &mut l[i];
                match w {
                    Where::Block(h, hash, own) => {
                        (x.e.block, x.e.other) = (Some((h, hash)), !own);
                        x.there = true;
                        if c.stays(h) { x.e.closed = Some(now_()); }
                        x.s = if own && c.stays(h) { State::Paid(h) } else { x.e.noted() };
                    }
                    Where::Waits => { x.e.no_block(); x.s = State::Waits; }
                    Where::Rival => { x.e.no_block(); x.s = State::Rival; }
                    Where::Nowhere | Where::TooFar => { x.e.no_block(); x.e.closed = Some(now_()); x.s = State::Lost; }
                    Where::NotShown => {}
                }
            }
            return;
        }
    }
    /// From the tip down to the first block that is older than the signing, and at least to the noted one and to where the node was at the signing (a clock can have been wrong): there either the same transaction is found again, or the chain has another block at that
    /// height. `blocks`: those that an earlier try has read
    fn walk(&self, node_: &str, c: &Chain, l: &[Seen], open: &[usize], blocks: &mut HashMap<String, Looked>) -> Vec<(usize, Where)> {
        let (mut open, mut found) = (open.to_vec(), Vec::new());
        let own: HashSet<String> = open.iter().map(|i| l[*i].e.from().to_string()).collect();
        let (mut at, mut next) = (c.top.clone(), c.tip);
        while !open.is_empty() && next >= 1 && c.tip - next < self.most {
            if !blocks.contains_key(&at) {
                // so many as reach the noted blocks, or the time of signing by the pace of the network
                let far = open.iter().map(|i| match &l[*i].e { e if e.block.is_some() => next - e.height() + 1, e => e.far(&c.rules, now_(), Some(next)) }).max().unwrap_or(1);
                let Ok(run) = array(node_, &format!("/blocks/{}?most={}", at, far.clamp(1, 500))) else { break };
                let (mut hash, mut h) = (at.clone(), next);
                for b in &run {
                    let below = b["onceki"].as_str().unwrap_or("").to_string();
                    if height_of(b) != Some(h) || !is_hash(&hash) || h > 1 && !is_hash(&below) { break; }
                    let txs = b["txler"].as_array().into_iter().flatten().filter(|t| t["gon"].as_str().is_some_and(|g| own.contains(g))).cloned().collect();
                    blocks.insert(std::mem::replace(&mut hash, below.clone()), Looked { below, time: full(b.get("zaman")), txs });
                    h -= 1;
                }
            }
            let Some(b) = blocks.get(&at) else { break };
            open.retain(|i| {
                let e = &l[*i].e;
                let r = match b.txs.iter().find(|t| t["gon"] == e.from() && full(t.get("sira")) == Some(e.number()) && signed_by_sender(t)) {
                    Some(t) => Where::Block(next, at.clone(), same(t, e.tx())),
                    None if b.time.is_some_and(|t| t < e.signed - EARLIER) && e.block.as_ref().map(|n| n.0).into_iter().chain(e.tip).all(|h| next <= h) => Where::Nowhere,
                    None => return true,
                };
                found.push((*i, r));
                false
            });
            (at, next) = (b.below.clone(), next - 1);
        }
        let end = if next < 1 { Where::Nowhere } else if c.tip - next >= self.most { Where::TooFar } else { Where::NotShown };
        found.extend(open.into_iter().map(|i| (i, end.clone())));
        found
    }
}
/// Of a block: the one below it, its time if the chain has one, and the transactions of the accounts that are looked for
struct Looked { below: String, time: Option<i64>, txs: Vec<Value> }
/// What a look says of an entry whose number is used. `Block`: its height and hash, and whether it has the payment itself or another transaction
#[derive(Clone)]
enum Where { Block(i64, String, bool), Waits, Rival, /** in no block since it was signed */ Nowhere, /** nobody looks further down */ TooFar, /** the node did not show it all */ NotShown }
/// What waits of this account, and whether that is all: a node of an earlier version shows only the first 500 of everybody
fn waiting(node_: &str, account: &str) -> Option<(Vec<Value>, bool)> {
    if let Ok(l) = array(node_, &format!("/pending/{}", account)) { return Some((l, true)); }
    array(node_, "/pending").ok().map(|l| { let whole = l.len() < 500; (l, whole) })
}
/// The node's chain when a look begins. None: the node does not answer
struct Chain { top: String, tip: i64, last: i64, depth: Option<i64>, rules: Value }
impl Chain {
    fn now(node_: &str, rules: &Value) -> Option<Chain> {
        let top = get_json(&format!("{}/tip", node_))?;
        let (tip, last, r) = (height_of(&top)?, get_json(&format!("{}/confirmed", node_)).as_ref().and_then(height_of).unwrap_or(0), Config::from_rules(rules, 0));
        Some(Chain { tip, top: top["tepe"].as_str()?.into(), last, depth: (!r.v2_on(tip)).then(|| r.state_depth.unwrap_or(300).max(1)), rules: rules.clone() })
    }
    /// The chain's own end of going back. A final block is never left. By depth only where no finality v2 is on (chain.rs, `prune_tree`): with it a node that was cut off can leave a branch of
    /// any depth for the one that the members made final (`resync`)
    fn stays(&self, h: i64) -> bool { h <= self.last || self.depth.is_some_and(|d| self.tip - h >= d) }
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::io::{Read, Write};
    use std::sync::{Arc, Mutex};
    fn handed(name: &str) -> (PathBuf, Handed) {
        let dir = std::env::temp_dir().join(format!("jj-handed-unit-{}-{}", name, std::process::id()));
        std::fs::create_dir_all(&dir).unwrap();
        let h = Handed { most: 20, patience: Duration::from_millis(200), ..Handed::beside(&dir.join("k.json")) };
        (dir, h)
    }
    fn kept(h: &Handed, block: Option<(i64, String)>, other: bool) -> String {
        let me = crate::wallet::account_from_seed([3; 32]);
        let t = crate::wallet::transfer_tx_(&me, &crate::wallet::account_from_seed([4; 32]).address, 5, 1, 0, Some("n-1"));
        let mut o = h.mine().unwrap();
        o.l = vec![Entry { network: "n-1".into(), signed: 1, asked: 1, turn: 0, tip: None, block, other, closed: None, txs: vec![t] }];
        o.write().unwrap();
        me.address.clone()
    }
    /// A chain of `tip` blocks, one a minute, in which nothing is but `with`, in the block of that height. `tips`: the tips that it names one after the other, the last one for ever.
    /// -> its address, and what was asked
    fn node_with(tips: Vec<i64>, with: Option<(i64, Value)>, queue: Vec<Value>) -> (String, Arc<Mutex<Vec<String>>>) { node_of(true, tips, with, queue) }
    /// `own`: it answers `/pending/<address>`, as a node does since this program has that question; before it said 404
    fn node_of(own: bool, tips: Vec<i64>, with: Option<(i64, Value)>, queue: Vec<Value>) -> (String, Arc<Mutex<Vec<String>>>) {
        let l = std::net::TcpListener::bind("127.0.0.1:0").unwrap();
        let (url, asks) = (format!("http://{}", l.local_addr().unwrap()), Arc::new(Mutex::new(Vec::new())));
        let seen = asks.clone();
        std::thread::spawn(move || { let mut tips = tips; for mut s in l.incoming().flatten() {
            let mut b = [0u8; 4096];
            let n = s.read(&mut b).unwrap_or(0);
            let path = String::from_utf8_lossy(&b[..n]).split(' ').nth(1).unwrap_or("").to_string();
            let hash = |h: i64| format!("{:064x}", h);
            let v = match path.as_str() {
                // it takes one, or says nothing that is clear
                "/tx" if with.is_some() => json!({ "sonuc": null }),
                "/tip" => { let t = if tips.len() > 1 { tips.remove(0) } else { tips[0] }; json!({ "yukseklik": t, "tepe": hash(t) }) }
                "/pending" => json!(queue.iter().take(500).collect::<Vec<_>>()), "/confirmed" => json!({ "yukseklik": 0 }),
                p if p.starts_with("/pending/") && own => json!(queue.iter().filter(|t| t["gon"] == p[9..]).take(500).collect::<Vec<_>>()),
                p if p.starts_with("/pending/") => json!({ "hata": "yok" }),
                p if p.starts_with("/seq/") => json!({ "sira": 1 }),
                p => { let h = p.strip_prefix("/blocks/").and_then(|x| i64::from_str_radix(&x[..64], 16).ok()).unwrap_or(0); json!((0..5).map(|i| json!({ "yukseklik": h - i, "onceki": hash(h - i - 1), "zaman": (h - i) * 60_000, "txler": with.iter().filter(|w| w.0 == h - i).map(|w| &w.1).collect::<Vec<_>>() })).collect::<Vec<_>>()) }
            }.to_string();
            seen.lock().unwrap().push(path);
            let _ = s.write_all(format!("HTTP/1.0 200 OK\r\nContent-Length: {}\r\n\r\n{}", v.len(), v).as_bytes());
        } });
        (url, asks)
    }
    fn node(tip: i64, with: Option<(i64, Value)>) -> (String, Arc<Mutex<Vec<String>>>) { node_with(vec![tip], with, Vec::new()) }
    fn blocks(asks: &Mutex<Vec<String>>) -> usize { asks.lock().unwrap().iter().filter(|p| p.starts_with("/blocks/")).count() }
    fn at(h: i64) -> String { format!("{:064x}", h) }
    /// the same account's other transaction with the number 0
    fn other() -> Value { crate::wallet::transfer_tx_(&crate::wallet::account_from_seed([3; 32]), &crate::wallet::account_from_seed([5; 32]).address, 7, 1, 0, Some("n-1")) }
    fn signed(h: &Handed, time: i64) { let mut o = h.mine().unwrap(); o.l[0].signed = time; o.write().unwrap(); }
    /// A node is not asked for blocks without an end, and what is looked for in vain is looked for once. A noted block that was not compared ends nothing: then it is not known what became of the payment
    #[test]
    fn the_look_has_an_end() {
        let (dir, h) = handed("end");
        let (url, asks) = node(1000, None);
        let rules = json!({ "stateDepth": 5 });
        for (block, other) in [(None, false), (Some(900), false), (Some(900), true), (Some(990), false)] {
            let me = kept(&h, block.map(|b| (b, "a".repeat(64))), other);
            h.top.borrow_mut().clear();
            asks.lock().unwrap().clear();
            let l = h.go_on(&url, &rules, "n-1", &[&me], true, None).unwrap();
            assert_eq!((l[0].s, l[0].e.block.clone(), l.len()), (State::Lost, None, 1), "{block:?} {other}");
            assert_eq!(blocks(&asks), 4, "20 blocks, 5 at a time: {block:?}");
            h.go_on(&url, &rules, "n-1", &[&me], true, None).unwrap();
            assert_eq!(blocks(&asks), 4, "not again: {block:?}");
        }
        std::fs::remove_dir_all(dir).unwrap();
    }
    /// A noted block that is deep is compared with the one that the chain has there, and the other transaction in it decides
    #[test]
    fn a_noted_block_is_compared_before_it_ends_anything() {
        for (with, noted_other, end) in [(Some(other()), true, Some(State::Closed(900))), (Some(other()), false, Some(State::Closed(900))), (None, true, Some(State::Lost)), (None, false, Some(State::Lost))] {
            let (dir, h) = handed("deep");
            let h = Handed { most: 1000, ..h };
            let me = kept(&h, Some((900, "a".repeat(64))), noted_other);
            let (url, _) = node(1000, with.map(|t| (900, t)));
            let l = h.go_on(&url, &json!({ "stateDepth": 5 }), "n-1", &[&me], true, None).unwrap();
            assert_eq!(l.first().map(|x| x.s), end);
            std::fs::remove_dir_all(dir).unwrap();
        }
        // and the payment itself is there: it stays for a week as one that is over, and is named only to whoever asks for it
        let (dir, h) = handed("deep");
        let h = Handed { most: 1000, ..h };
        let me = kept(&h, Some((900, at(900))), false);
        let t = h.load().unwrap()[0].clone();
        let (url, _) = node(1000, Some((900, t.tx().clone())));
        assert_eq!(h.go_on(&url, &json!({ "stateDepth": 5 }), "n-1", &[&me], true, Some(&t.id())).unwrap()[0].s, State::Paid(900));
        assert!(h.load().unwrap()[0].closed.is_some());
        // from now on the file is enough, whatever a node says
        for chosen in [None, Some(t.id())] { let l = h.go_on("http://127.0.0.1:1", &json!({ "stateDepth": 5 }), "n-1", &[&me], true, chosen.as_deref()).unwrap(); assert!(l.len() == 1 && l[0].s == State::Paid(900)); }
        assert!(h.said.borrow().is_empty());
        std::fs::remove_dir_all(dir).unwrap();
    }
    /// A payment is in no block that is older than its signing, so nothing is looked for below
    #[test]
    fn the_time_of_signing_ends_the_look() {
        let (dir, h) = handed("time");
        let h = Handed { most: 100_000, ..h };
        let me = kept(&h, None, false);
        signed(&h, 5000 * 60_000);
        let (url, asks) = node(5010, None);
        assert_eq!(h.go_on(&url, &json!({}), "n-1", &[&me], true, None).unwrap()[0].s, State::Lost);
        // ten blocks since, and three hours more
        assert_eq!(blocks(&asks), (10 + 180) / 5 + 1);
        // what waits is found with less than all: a full queue does not change that
        let t = { kept(&h, None, false); signed(&h, 5000 * 60_000); h.load().unwrap()[0].tx().clone() };
        let (url, asks) = node_with(vec![5010], None, vec![t; 500]);
        assert_eq!(h.go_on(&url, &json!({}), "n-1", &[&me], true, None).unwrap()[0].s, State::Waits);
        assert_eq!(blocks(&asks), (10 + 180) / 5 + 1);
        // a queue that is not shown whole and does not show it: nothing is concluded
        let (url, _) = node_of(false, vec![5010], None, vec![other_account(); 500]);
        assert_eq!(h.go_on(&url, &json!({}), "n-1", &[&me], true, None).unwrap()[0].s, State::Unknown);
        assert!(h.load().unwrap()[0].closed.is_none());
        // a node that shows what waits of one account shows it however full the queue is
        let mut queue = vec![other_account(); 500];
        queue.push(h.load().unwrap()[0].tx().clone());
        for (own, end) in [(false, State::Unknown), (true, State::Waits)] {
            h.top.borrow_mut().clear();
            let (url, _) = node_of(own, vec![5010], None, queue.clone());
            assert_eq!(h.go_on(&url, &json!({}), "n-1", &[&me], true, None).unwrap()[0].s, end);
        }
        std::fs::remove_dir_all(dir).unwrap();
    }
    /// A clock that was ahead when it was signed does not end the look above the block that has it
    #[test]
    fn a_time_of_signing_that_is_ahead_says_nothing() {
        let (dir, h) = handed("ahead");
        let me = kept(&h, None, false);
        let t = h.load().unwrap()[0].tx().clone();
        signed(&h, now_() + BY_ITSELF);
        let (url, asks) = node(1000, Some((998, t)));
        let l = h.go_on(&url, &json!({ "stateDepth": 5 }), "n-1", &[&me], true, None).unwrap();
        assert_eq!((l[0].s, l[0].there, l[0].e.signed), (State::Block(998), true, 0));
        assert!(l[0].e.what().ends_with(", signed while the clock of this computer was ahead"), "{}", l[0].e.what());
        // in no block: the bound of blocks ends it
        let me = kept(&h, None, false);
        signed(&h, now_() + BY_ITSELF);
        h.top.borrow_mut().clear();
        asks.lock().unwrap().clear();
        let (url, asks) = node(1000, None);
        assert_eq!((h.go_on(&url, &json!({}), "n-1", &[&me], true, None).unwrap()[0].s, blocks(&asks)), (State::Lost, 4));
        std::fs::remove_dir_all(dir).unwrap();
    }
    /// The clock was ahead at the signing, was set right, and its wrong time has passed since: the height of the node at the signing is what counts
    #[test]
    fn a_wrong_time_that_has_passed_does_not_end_the_look() {
        let (dir, h) = handed("passed");
        let h = Handed { most: 1000, ..h };
        for (tip, end) in [(None, State::Lost), (Some(699), State::Block(700))] {
            let me = kept(&h, None, false);
            let mut o = h.mine().unwrap();
            // by this time the block 700 was long there; the chain has a block a minute, from 1970 on
            (o.l[0].signed, o.l[0].tip) = (995 * 60_000, tip);
            let t = o.l[0].tx().clone();
            o.write().unwrap();
            drop(o);
            h.top.borrow_mut().clear();
            let l = h.go_on(&node(1000, Some((700, t))).0, &json!({ "stateDepth": 500 }), "n-1", &[&me], true, None).unwrap();
            assert_eq!(l[0].s, end, "{tip:?}");
        }
        // and the blocks that are named for another node reach as far
        let mut e = h.load().unwrap()[0].clone();
        e.signed = now_();
        assert_eq!((e.far(&json!({ "blockTime": 60_000 }), now_(), Some(1000)), e.far(&json!({ "blockTime": 60_000 }), now_(), None)), (302, 226));
        std::fs::remove_dir_all(dir).unwrap();
    }
    /// A signing notes where the node is
    #[test]
    fn the_height_at_the_signing_is_noted() {
        let (dir, h) = handed("noted");
        let me = crate::wallet::account_from_seed([3; 32]);
        let to = crate::wallet::account_from_seed([4; 32]).address;
        let (url, _) = node(1000, Some((1, other())));
        h.send(&url, "n-1", &me.address, &[], &Meant::default(), |n| crate::wallet::transfer_tx_(&me, &to, 5, 1, n, Some("n-1"))).unwrap();
        assert_eq!(h.load().unwrap().iter().map(|e| (e.tip, e.turn)).collect::<Vec<_>>(), [(Some(1000), 1)]);
        std::fs::remove_dir_all(dir).unwrap();
    }
    /// Three with one number, none of which the node takes, and clocks that say the opposite: the last word of the user is a count, and each line names the one that goes
    #[test]
    fn of_several_with_one_number_the_last_word_counts() {
        let (dir, h) = handed("turns");
        let me = crate::wallet::account_from_seed([3; 32]);
        let new = |amount: i64, asked: i64, turn: i64| Entry { network: "n-1".into(), signed: now_(), asked, turn, tip: None, block: None, other: false, closed: None, txs: vec![crate::wallet::transfer_tx_(&me, &crate::wallet::account_from_seed([4; 32]).address, amount, 1, 1, Some("n-1"))] };
        let mut o = h.mine().unwrap();
        // the last one was asked for while the clock was hours ahead, and that time is taken for none
        o.l = vec![new(11, now_() - 1000, 1), new(12, now_() - 5000, 2), new(13, now_() + BY_ITSELF, 3)];
        o.write().unwrap();
        drop(o);
        let (url, asks) = node(1000, None);
        let l = h.go_on(&url, &json!({}), "n-1", &[&me.address], true, None).unwrap();
        assert_eq!(l.iter().map(|x| full(x.e.tx().get("miktar")).unwrap()).collect::<Vec<_>>(), [13, 12, 11]);
        assert!(!asks.lock().unwrap().iter().any(|p| p == "/tx"), "the last one is too old by its time, and no other goes for it");
        let said: Vec<String> = h.said.borrow().iter().filter(|l| l.starts_with("GIVEN UP FOR A NEWER ONE: ")).cloned().collect();
        assert!(said.len() == 2 && said.iter().all(|l| l.contains(&format!("{} has the same number", l_of(&h, 13).what()))), "{said:?}");
        // whoever is chosen is the last one from now on
        let id = l_of(&h, 11).id();
        h.go_on(&url, &json!({}), "n-1", &[&me.address], true, Some(&id)).unwrap();
        assert_eq!(l_of(&h, 11).turn, 4);
        std::fs::remove_dir_all(dir).unwrap();
    }
    fn l_of(h: &Handed, amount: i64) -> Entry { h.load().unwrap().into_iter().find(|e| e.tx()["miktar"] == amount).unwrap() }
    /// Another keystore in the same folder, or another network: what is over there leaves by the same limits, and only what is open is counted
    #[test]
    fn what_is_over_leaves_whoever_it_belongs_to() {
        let (dir, h) = handed("others");
        let me = kept(&h, None, false);
        let stranger = crate::wallet::account_from_seed([8; 32]);
        let old = |i: i64, closed: Option<i64>| Entry { network: "n-1".into(), signed: 1, asked: 1, turn: 0, tip: None, block: closed.map(|_| (900, at(900))), other: false, closed, txs: vec![crate::wallet::transfer_tx_(&stranger, &me, 5, 1, i, Some("n-1"))] };
        let left = |l: Vec<Entry>| { let mut o = h.mine().unwrap(); o.l = l; o.write().unwrap(); drop(o); h.said.borrow_mut().clear(); h.go_on("http://127.0.0.1:1", &json!({}), "n-1", &[&me], true, None).unwrap(); h.load().unwrap().iter().map(Entry::number).collect::<Vec<_>>() };
        let now = now_();
        assert_eq!(left(vec![old(0, Some(now - SHOWN_CLOSED - 1000)), old(1, Some(now - SHOWN_CLOSED + 60_000))]), [1]);
        assert!(h.said.borrow().is_empty(), "{:?}", h.said.borrow());
        assert_eq!(left(vec![old(0, Some(now)), old(1, None)]), [0, 1]);
        assert!(h.said.borrow().iter().any(|l| l.contains("also holds 1 payment(s) of another network or another wallet")), "{:?}", h.said.borrow());
        let n = MOST_PAID as i64 + 3;
        assert_eq!(left((0..n).map(|i| old(i, Some(now - (n - i) * 1000))).collect()), (3..n).collect::<Vec<_>>());
        std::fs::remove_dir_all(dir).unwrap();
    }
    /// What was handed over before the file could not be written is on its way: that is not called "nothing was sent". Where nothing went, nothing is sent after it
    #[test]
    fn a_failed_note_does_not_hide_what_went() {
        let me = crate::wallet::account_from_seed([3; 32]);
        let new = |n: i64, asked: i64| Entry { network: "n-1".into(), signed: 1, asked, turn: 0, tip: None, block: None, other: false, closed: None, txs: vec![crate::wallet::transfer_tx_(&me, &crate::wallet::account_from_seed([4; 32]).address, 5, 1, n, Some("n-1"))] };
        // the last one is chosen and in a block already: nothing goes, and `send-again` still says what became of it
        for (l, chosen, goes, fine) in [(vec![new(0, 1), new(1, now_())], false, true, true), (vec![new(0, 1), new(1, 1)], false, false, false), (vec![new(1, 1)], true, true, true), (vec![new(0, 1)], true, false, true)] {
            let (dir, h) = handed("note");
            let first = l[0].tx().clone();
            let mut o = h.mine().unwrap();
            o.l = l;
            o.write().unwrap();
            drop(o);
            let h = Handed { put: |_, _| Err(std::io::Error::other("full")), ..h };
            // the number 1 is the next one, and a block has the number 0
            let (url, asks) = node(1000, Some((998, first)));
            let id = h.load().unwrap()[0].id();
            let r = h.go_on(&url, &json!({ "stateDepth": 5 }), "n-1", &[&me.address], true, chosen.then_some(id.as_str()));
            assert_eq!(asks.lock().unwrap().iter().any(|p| p == "/tx"), goes);
            let said = h.said.borrow().iter().any(|l| l.starts_with("WARNING: what was seen of the kept payments could not be noted: cannot write ") && l.ends_with(": full."));
            assert_eq!((r.is_ok(), said), (fine, fine), "{r:?}");
            assert!(fine || r.as_ref().is_err_and(|e| e.starts_with("cannot write ") && e.ends_with(": full. Nothing was sent.")), "{r:?}");
            std::fs::remove_dir_all(dir).unwrap();
        }
    }
    /// A file that would not be read again is not written
    #[test]
    fn a_file_that_could_not_be_read_again_is_not_written() {
        let (dir, h) = handed("again");
        let me = kept(&h, None, false);
        let before = std::fs::read(&h.path).unwrap();
        let mut o = h.mine().unwrap();
        o.l[0].txs[0]["miktar"] = json!(6);
        assert!(o.write().is_err_and(|e| e.starts_with("NOT WRITTEN: ") && e.ends_with("it stays as it is.")));
        drop(o);
        assert_eq!(std::fs::read(&h.path).unwrap(), before);
        // and a command says that nothing was sent: the network's name is longer than any that is read
        let r = h.send(&node(1000, None).0, &"n".repeat(300), &me, &[], &Meant::default(), |n| crate::wallet::transfer_tx_(&crate::wallet::account_from_seed([3; 32]), &me, 5, 1, n, Some("n-1")));
        assert!(r.as_ref().is_err_and(|e| e.starts_with("NOT WRITTEN: ") && e.ends_with("it stays as it is. Nothing was sent.")), "{r:?}");
        std::fs::remove_dir_all(dir).unwrap();
    }
    /// A folder on a drive that knows no locks
    #[test]
    fn a_folder_that_cannot_lock_sends_nothing() {
        let (dir, h) = handed("nolock");
        let me = kept(&h, None, false);
        let h = Handed { take: |_| Err(TryLockError::Error(std::io::Error::other("no locks here"))), ..h };
        let r = h.send("http://127.0.0.1:1", "n-1", &me, &[], &Meant::default(), |_| panic!("nothing is signed"));
        assert!(r.as_ref().is_err_and(|e| e.starts_with("cannot lock ") && e.ends_with("Nothing was sent.")), "{r:?}");
        std::fs::remove_dir_all(dir).unwrap();
    }
    /// Those that were paid leave room for those that can still go
    #[test]
    fn of_those_that_were_paid_the_newest_stay() {
        let (dir, h) = handed("many");
        let me = crate::wallet::account_from_seed([3; 32]);
        let n = MOST_PAID as i64 + 3;
        let mut o = h.mine().unwrap();
        o.l = (0..n).map(|i| Entry { network: "n-1".into(), signed: 1, asked: 1, turn: 0, tip: None, block: Some((900, at(900))), other: false, closed: Some(now_() - (n - i) * 1000), txs: vec![crate::wallet::transfer_tx_(&me, &crate::wallet::account_from_seed([4; 32]).address, 5, 1, i, Some("n-1"))] }).collect();
        o.write().unwrap();
        drop(o);
        h.go_on("http://127.0.0.1:1", &json!({}), "n-1", &[&me.address], true, None).unwrap();
        let left: Vec<i64> = h.load().unwrap().iter().map(Entry::number).collect();
        assert_eq!(left, (3..n).collect::<Vec<_>>());
        std::fs::remove_dir_all(dir).unwrap();
    }
    fn other_account() -> Value { crate::wallet::transfer_tx_(&crate::wallet::account_from_seed([8; 32]), &crate::wallet::account_from_seed([5; 32]).address, 7, 1, 0, Some("n-1")) }
    /// A block counts more than the queue: an earlier node keeps a payment in its queue whose number is used
    #[test]
    fn a_block_wins_over_the_queue() {
        let (dir, h) = handed("queue");
        let me = kept(&h, None, false);
        let t = h.load().unwrap()[0].tx().clone();
        let (url, _) = node_with(vec![1000], Some((998, other())), vec![t]);
        assert_eq!(h.go_on(&url, &json!({ "stateDepth": 5 }), "n-1", &[&me], true, None).unwrap()[0].s, State::May(998));
        std::fs::remove_dir_all(dir).unwrap();
    }
    /// What was seen while the node changed its chain says nothing. It is looked for again, and a node that never stands still ends nothing
    #[test]
    fn a_look_belongs_to_one_tip() {
        for (tips, end) in [(vec![1000, 1001], State::Closed(990)), ((0..100).map(|i| 1000 + i).collect(), State::Unknown)] {
            let (dir, h) = handed("tips");
            let me = kept(&h, None, false);
            let (url, asks) = node_with(tips, Some((990, other())), Vec::new());
            assert_eq!(h.go_on(&url, &json!({ "stateDepth": 5 }), "n-1", &[&me], true, None).unwrap()[0].s, end);
            assert_eq!(h.load().unwrap()[0].closed.is_some(), end != State::Unknown);
            assert!(asks.lock().unwrap().iter().filter(|p| *p == "/tip").count() <= 8);
            std::fs::remove_dir_all(dir).unwrap();
        }
    }
    /// With finality v2 a node can leave a branch of any depth, so only a final block ends an entry
    #[test]
    fn depth_ends_nothing_where_blocks_become_final() {
        for (rules, end) in [(json!({ "stateDepth": 5 }), State::Closed(900)), (json!({ "stateDepth": 5, "finalityV2Height": 1001 }), State::Closed(900)), (json!({ "stateDepth": 5, "finalityV2Height": 1000 }), State::May(900))] {
            let (dir, h) = handed("final");
            let h = Handed { most: 1000, ..h };
            let me = kept(&h, None, false);
            let (url, _) = node(1000, Some((900, other())));
            assert_eq!(h.go_on(&url, &rules, "n-1", &[&me], true, None).unwrap()[0].s, end, "{rules}");
            std::fs::remove_dir_all(dir).unwrap();
        }
    }
    /// The file could not be written: nothing goes. It was, and only its place in the folder is not sure: it goes
    #[test]
    fn what_could_not_be_written_is_not_sent() {
        for (put, goes) in [(Put::from(|_: &Path, _: &[u8]| Err(std::io::Error::other("full"))) as Put, false), (|p, b| { std::fs::write(p, b)?; Ok(Err(std::io::Error::other("no sync"))) }, true)] {
            let (dir, h) = handed("put");
            let h = Handed { put, ..h };
            let me = crate::wallet::account_from_seed([3; 32]);
            let (url, asks) = node(1000, None);
            let r = h.send(&url, "n-1", &me.address, &[], &Meant::default(), |n| crate::wallet::transfer_tx_(&me, &crate::wallet::account_from_seed([4; 32]).address, 5, 1, n, Some("n-1")));
            assert_eq!(asks.lock().unwrap().iter().any(|p| p == "/tx"), goes, "{r:?}");
            assert_eq!((r.unwrap_err().ends_with("Nothing was sent."), h.load().unwrap().len()), (!goes, usize::from(goes)));
            std::fs::remove_dir_all(dir).unwrap();
        }
    }
    /// A step with an end by the clock takes the number of a kept payment: whoever reads stderr is told, once
    #[test]
    fn whose_number_is_taken_is_said() {
        let (dir, h) = handed("takes");
        let me = kept(&h, None, false);
        for (net, n) in [("n-2", 0), ("n-1", 1)] { h.takes(net, &me, n); }
        assert!(h.said.borrow().is_empty());
        h.takes("n-1", &me, 0);
        assert!(h.said.borrow().iter().all(|l| l.starts_with("WARNING: this takes the number of the payment of 0,00000005 JJ to ")) && h.said.borrow().len() == 1, "{:?}", h.said.borrow());
        // whether it is to be sent anew hangs on a block that stays, and not on the first one
        assert!(h.said.borrow().iter().all(|l| l.ends_with("Once this is in a block that stays, that payment cannot go any more. Do not send it anew before that: both could be paid.")));
        // it was in a block that this node does not have: the payment may be paid already
        for (other, first) in [(false, "WARNING: this node is behind: it does not have block 900 yet, in which the payment of 0,00000005 JJ to "), (true, "WARNING: this takes the number of the payment of ")] {
            h.said.borrow_mut().clear();
            kept(&h, Some((900, at(900))), other);
            h.takes("n-1", &me, 0);
            assert!(h.said.borrow().iter().all(|l| l.starts_with(first) && l.contains("Do not send it anew") && !l.contains("send it anew then")) && h.said.borrow().len() == 1, "{:?}", h.said.borrow());
        }
        std::fs::remove_dir_all(dir).unwrap();
    }
    /// Under the lock the rule holds by itself, whatever the command has asked before: the number of an equal payment goes only to the one that is meant in its place, and that one has to be there still
    #[test]
    fn a_yes_without_the_payment_in_whose_place_it_goes_signs_nothing() {
        let (dir, h) = handed("instead");
        let me = kept(&h, None, false);
        let (url, asks) = node(1000, None);
        // the node names 1 as the next number
        let mut o = h.mine().unwrap();
        o.l[0].txs = vec![crate::wallet::transfer_tx_(&crate::wallet::account_from_seed([3; 32]), &crate::wallet::account_from_seed([4; 32]).address, 5, 1, 1, Some("n-1"))];
        o.write().unwrap();
        drop(o);
        let seen = [Seen { s: State::Away, next: Some(1), there: false, tip: None, e: h.load().unwrap()[0].clone() }];
        let id = seen[0].e.id();
        let send = |meant: &Meant| h.send(&url, "n-1", &me, &seen, meant, |_| panic!("nothing is signed"));
        assert_eq!(send(&Meant { ids: vec![id.clone()], instead: None }), Err(CHANGED.into()));
        // another run has ended it since the question
        let mut o = h.mine().unwrap();
        o.l.clear();
        o.write().unwrap();
        drop(o);
        assert_eq!(send(&Meant { ids: vec![id.clone()], instead: Some(id) }), Err(CHANGED.into()));
        assert!(!asks.lock().unwrap().iter().any(|p| p == "/tx"));
        std::fs::remove_dir_all(dir).unwrap();
    }
    /// The number of something that is not kept is nobody else's until it has gone
    #[test]
    fn a_number_is_held_until_it_is_used() {
        let (dir, h) = handed("held");
        let (url, _) = node(1000, None);
        let me = crate::wallet::account_from_seed([3; 32]).address.clone();
        let n = h.number(&url, "n-1", &me, &[]).unwrap();
        assert_eq!(n.next, 1);
        assert!(h.mine().is_err_and(|e| e.starts_with("BUSY: ")));
        drop(n);
        assert!(h.mine().is_ok());
        std::fs::remove_dir_all(dir).unwrap();
    }
    /// `swaps --watch 1` looks every second
    #[test]
    fn a_noted_block_is_looked_for_when_the_chain_has_grown() {
        let (dir, h) = handed("grown");
        let me = kept(&h, Some((998, "a".repeat(64))), false);
        let t = h.load().unwrap()[0].tx().clone();
        let (url, asks) = node(1000, Some((998, t)));
        for _ in 0..3 { assert_eq!(h.go_on(&url, &json!({ "stateDepth": 5 }), "n-1", &[&me], true, None).unwrap()[0].s, State::Block(998)); }
        assert_eq!(blocks(&asks), 1);
        std::fs::remove_dir_all(dir).unwrap();
    }
    #[test]
    fn a_command_that_sends_does_not_wait_for_ever() {
        let (dir, h) = handed("busy");
        let me = kept(&h, None, false);
        let held = h.mine().unwrap();
        for r in [h.go_on("http://127.0.0.1:1", &json!({}), "n-1", &[&me], true, None).map(|_| ()), h.send("http://127.0.0.1:1", "n-1", &me, &[], &Meant::default(), |_| panic!("nothing is signed")).map(|_| ())] {
            assert_eq!(r, Err("BUSY: another run of this wallet is sending at this moment. Nothing was sent.".into()));
        }
        drop(held);
        std::fs::remove_dir_all(dir).unwrap();
    }
}
