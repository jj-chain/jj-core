//! Purchases of names that were begun and not finished. Between the two steps of `name-register` the salt of the commitment is kept in `name-commits.json`
//! next to the keystore. `names-unfinished` says what became of each of them, from the node's blocks, and `name-register` decides by the same look how to go on.
//! The salt goes into the reveal and nowhere else: no line, no error and no JSON of this file has it.
//! Three rules hold, each in one place:
//! 1. `change` is the only writer. It writes nothing that it cannot read back, and nothing that has lost a salt: else the file stays as it is.
//! 2. The file says what this program did (`Begun`), never what a node said of it. What became of a purchase is looked up anew by every run (`look`), and
//!    the list leaves one out only if this look sees its reveal some blocks deep, or the name in this account's hands.
//! 3. A purchase that is begun again takes the kept salt, so it is the same commitment: the chain refuses it (`commit-exists`) while it has it. If the first
//!    deposit may be burned, the chain is asked by the free reveal, and a new deposit is locked only after a yes in that run (`--new-deposit`, or typed).
//!    `--finish` never sends a commitment.
//! What one lying node can still do. It can state a height far too high when a commitment is sent. That height is lowered as soon as a run sees the commitment in
//! a block; if no run did, and the height was more than one `nameCommitMaxAge` too high, a later run can take the burned commitment for one that was never
//! mined, and lock a new deposit without a question. And if a reveal was handed to it, it can show it in a block that does not exist. The name then counts as bought and lost
//! again, and the next purchase locks a second deposit under a new salt. The first one stays in the file and in the list, but of the two only one can be
//! finished (the older one goes first), and the deposit of the other burns.
//! A salt whose reveal was sent is public and is used again all the same: who kept that reveal learns early which name is bought. Our commitment is older, if the chain
//! has it: where the first one was refused, a purchase that is taken up again after one `nameCommitMaxAge` shows its name and salt before it is on the chain.
use super::{accounts_of, get_json, is_name, jj, short, tip_height, Outcome};
use crate::chain::{full, height_of, min_name_deposit, name_commit_hash, name_price, sha, signed_by_sender, Config, NAME_YEAR};
use crate::services::{is_address, write_address};
use serde_json::{json, Map, Value};
use std::fs::{File, OpenOptions, TryLockError};
use std::path::{Path, PathBuf};
use std::time::{Duration, Instant};

/// The most blocks that are looked through: the rules of a node are not believed without an end
const MOST_BLOCKS: i64 = 20_000;
const MOST_BYTES: u64 = 4 << 20;
/// `/pending` answers with so many at most (node.rs): in a list of this length one that is not there may still wait
const QUEUE_SHOWN: usize = 500;
/// A block this far below the tip counts as one that stays
const SURE: i64 = 6;

// ---------------------------------------------------------------- the file
pub(super) fn path(keystore: &Path) -> PathBuf {
    keystore.parent().map(|p| p.join("name-commits.json")).unwrap_or_else(|| PathBuf::from("name-commits.json"))
}
/// One entry. `network`: None in a file of an earlier version, which did not write it; Some(""): the chain without a name. The heights are those of the node's
/// chain when this program did something: `made`: it sent the commitment (last), or the block in which it saw it, if that is lower; `refused`: it was given a
/// reason of the chain instead, and the commitment had not been sent before (that a node said so only chooses the words, and nothing is decided by it); `unsent`:
/// there was no connection, so no commitment of this entry ever left this computer. That is this program's own knowledge: no deposit can be locked, at any age.
/// It is taken away before the commitment is handed over; `sent`: it handed over the reveal. A version that was never released also wrote `blok` and `bitti`: they are read and not used
#[derive(Clone)]
pub(super) struct Begun { pub key: String, pub address: String, pub name: String, pub salt: zeroize::Zeroizing<String>, pub sig: String, network: Option<String>, pub deposit: i64, pub odd: Option<Value>, pub made: Option<i64>, pub refused: Option<i64>, pub unsent: Option<i64>, pub sent: Option<i64> }
/// `depozito`: the released version also wrote one that no chain takes, before a node could refuse it. It must not lock out the others: it is kept as it stands (`odd`), and as no chain took it,
/// nothing is locked
fn entry(key: &str, v: &Value) -> Option<Begun> {
    let o = v.as_object()?;
    if o.keys().any(|k| !["isim", "tuz", "depozito", "imza", "ag", "yapildi", "blok", "ret", "ayrilmadi", "gonderildi", "bitti"].contains(&k.as_str())) { return None; }
    let hex = |k: &str, n: usize| o.get(k)?.as_str().filter(|s| s.len() == n && s.bytes().all(|c| c.is_ascii_digit() || (b'a'..=b'f').contains(&c))).map(String::from);
    let height = |k: &str| match o.get(k) { None => Some(None), Some(x) => full(Some(x)).filter(|h| *h >= 0).map(Some) };
    let network = match o.get("ag") { None => None, Some(x) => Some(x.as_str().filter(|n| n.is_empty() || crate::join::name_ok(n))?.to_string()) };
    let mut parts = key.split('|');
    // address|name, and where that is taken address|name|network, and then address|name|network|2 and so on
    let (address, name, ending, number) = (parts.next()?, parts.next()?, parts.next(), parts.next());
    if parts.next().is_some() || number.map_or(false, |n| n.parse::<u32>().map_or(true, |x| x < 2 || x.to_string() != n)) || !is_address(address) || !is_name(name) || o.get("isim")?.as_str() != Some(name) || ending.is_some() && ending != network.as_deref() { return None; }
    height("blok")?; height("bitti")?;
    let amount = o.get("depozito")?;
    let deposit = full(Some(amount)).filter(|d| *d >= 0);
    if deposit.is_none() && !amount.is_u64() { return None; }
    Some(Begun { key: key.into(), address: address.into(), name: name.into(), salt: hex("tuz", 32)?.into(), sig: hex("imza", 128)?, network, deposit: deposit.unwrap_or(0), odd: deposit.is_none().then(|| amount.clone()), made: height("yapildi")?, refused: height("ret")?, unsent: height("ayrilmadi")?, sent: height("gonderildi")? })
}
/// All of it or nothing: what is written back later must not have lost an entry, and an entry that is wrong says nothing about the others
fn parse(text: &[u8]) -> Option<Vec<Begun>> {
    crate::strict::json(text)?.as_object()?.iter().map(|(k, v)| entry(k, v)).collect()
}
fn text(l: &[Begun]) -> String {
    Value::Object(l.iter().map(|b| {
        let mut v = json!({ "isim": b.name, "tuz": b.salt.as_str(), "depozito": b.deposit, "imza": b.sig });
        if let Some(x) = &b.odd { v["depozito"] = x.clone(); }
        if let Some(n) = &b.network { v["ag"] = json!(n); }
        for (k, h) in [("yapildi", b.made), ("ret", b.refused), ("ayrilmadi", b.unsent), ("gonderildi", b.sent)] { if let Some(h) = h { v[k] = json!(h); } }
        (b.key.clone(), v)
    }).collect::<Map<_, _>>()).to_string()
}
const NO_LOCKS: &str = "If this folder cannot lock files (some network folders cannot), copy the keystore and name-commits.json together to a folder of this computer and use them there.";
pub(super) fn lock_file(p: &Path) -> Outcome<File> {
    OpenOptions::new().read(true).write(true).create(true).truncate(false).open(p).map_err(|e| format!("cannot write {}: {}. Nothing was sent.", p.display(), e))
}
/// A run that was cut off while it wrote can leave the new version beside the file, with the salts in it. It is never read: the file itself is whole. Every run that
/// opens the file removes it first, under the lock, so that it is not taken away from one that is writing
fn sweep(p: &Path) {
    if crate::chain_file::unfinished(p) { if let Ok(lock) = lock_file(&p.with_extension("lock")) { if lock.lock().is_ok() { crate::chain_file::remove_unfinished(p); } } }
}
/// No file: nothing was begun
fn load(p: &Path) -> Outcome<Vec<Begun>> {
    let broken = || format!("{} cannot be read, so nothing in it is used and nothing was sent. Do not delete it: it holds what finishes the purchase of a name whose deposit is paid. Without it, moved to another folder, names can be bought again.", p.display());
    match std::fs::metadata(p) {
        Err(e) if e.kind() == std::io::ErrorKind::NotFound => return Ok(Vec::new()),
        Ok(m) if m.is_file() && m.len() <= MOST_BYTES => {}
        _ => return Err(broken()),
    }
    parse(&zeroize::Zeroizing::new(std::fs::read(p).map_err(|_| broken())?)).ok_or_else(broken)
}
/// Every salt that was in the file is in it afterwards, under its key, and the file can be read: that is looked up in the bytes that are written. Reads the file, changes it and writes it in one step, while no other run of this wallet does the same: two names bought at once keep both their salts
pub(super) fn change(p: &Path, f: impl FnOnce(&mut Vec<Begun>)) -> Outcome<()> {
    let lock = lock_file(&p.with_extension("lock"))?;
    lock.lock().map_err(|e| format!("cannot lock {}: {}. Nothing was sent. {}", p.display(), e, NO_LOCKS))?;
    let mut l = load(p)?;
    let before: Vec<_> = l.iter().map(|b| (b.key.clone(), b.salt.clone())).collect();
    f(&mut l);
    let bytes = zeroize::Zeroizing::new(text(&l));
    let back = parse(bytes.as_bytes()).filter(|r| bytes.len() as u64 <= MOST_BYTES && r.len() == l.len() && before.iter().all(|(k, s)| r.iter().any(|b| b.key == *k && b.salt == *s)));
    if back.is_none() { return Err(format!("{} would lose what finishes a purchase, or could not be read again; it stays as it is. Nothing was sent.", p.display())); }
    crate::chain_file::replace_private(p, bytes.as_bytes()).map_err(|e| format!("cannot write {}: {}", p.display(), e))
}
pub(super) fn mark(p: &Path, key: &str, f: impl Fn(&mut Begun)) -> Outcome<()> { change(p, |l| l.iter_mut().filter(|b| b.key == key).for_each(f)) }
/// A new salt: written before the commitment is sent, beside what is there
pub(super) fn keep(p: &Path, address: &str, name: &str, network: Option<&str>, salt: &str, sig: &str, deposit: i64, tip: i64) -> Outcome<Begun> {
    let mut b = Begun { key: String::new(), address: address.into(), name: name.into(), salt: salt.to_string().into(), sig: sig.into(), network: Some(network.unwrap_or("").into()), deposit, odd: None, made: Some(tip), refused: None, unsent: None, sent: None };
    change(p, |l| {
        let (first, second) = (format!("{}|{}", address, name), format!("{}|{}|{}", address, name, network.unwrap_or("")));
        b.key = [first, second.clone()].into_iter().chain((2..).map(|n| format!("{}|{}", second, n))).find(|k| l.iter().all(|x| x.key != *k)).unwrap();
        l.push(b.clone());
    })?;
    Ok(b)
}
/// An entry that names no network is of the keystore's: a keystore works with its own network only (`Net::keystore`)
fn here(b: &Begun, network: Option<&str>) -> bool { b.network.as_deref().map_or(true, |n| n == network.unwrap_or("")) }
/// All of this account here; one that names this network goes first
pub(super) fn of(p: &Path, address: &str, network: Option<&str>) -> Outcome<Vec<Begun>> {
    sweep(p);
    let mut l: Vec<Begun> = load(p)?.into_iter().filter(|b| b.address == address && here(b, network)).collect();
    l.sort_by_key(|b| b.network.is_none());
    Ok(l)
}

// ---------------------------------------------------------------- one run at a time
/// Held while `name-register` works on this name for this account. The system lets go of it when the program ends, however it ends; the empty file stays
pub(super) struct Held(#[allow(dead_code)] File);
fn held_path(p: &Path, address: &str, name: &str, network: Option<&str>) -> PathBuf {
    p.with_file_name(format!("name-{}.lock", &sha(&format!("{}|{}|{}", address, name, network.unwrap_or("")))[..16]))
}
pub(super) fn hold(p: &Path, address: &str, name: &str, network: Option<&str>) -> Outcome<Held> {
    let f = lock_file(&held_path(p, address, name, network))?;
    let end = Instant::now() + Duration::from_secs(2);              // `names-unfinished` takes it for a moment to see whether it is free
    loop {
        match f.try_lock() {
            Ok(()) => return Ok(Held(f)),
            Err(TryLockError::WouldBlock) if Instant::now() < end => std::thread::sleep(Duration::from_millis(50)),
            Err(TryLockError::WouldBlock) => return Err(format!("BUSY: another run of this wallet is buying {}.jj at this moment. Nothing was sent.", name)),
            Err(TryLockError::Error(e)) => return Err(format!("cannot lock the purchase of {}.jj: {}. Nothing was sent. {}", name, e, NO_LOCKS)),
        }
    }
}
fn is_held(p: &Path, b: &Begun, network: Option<&str>) -> bool {
    File::open(held_path(p, &b.address, &b.name, network)).map_or(false, |f| matches!(f.try_lock_shared(), Err(TryLockError::WouldBlock)))
}

// ---------------------------------------------------------------- what the chain says
#[derive(Clone, Copy, Debug, PartialEq)]
pub(super) enum State {
    /// the reveal can go out: name-register goes on from here
    Ready,
    /// in the queue, or in a block and not deep enough yet
    Waiting,
    /// the reveal is in the queue, or in a block and not deep enough yet
    Sent { block: Option<i64> },
    /// too old to be used, and this look sees it in a block: the deposit is gone
    Burned,
    /// too old to be used, and the reveal was handed over: what became of that is too far back to be seen
    Past,
    /// as Unknown(Nowhere), and a node had said that it did not take it
    Refused,
    /// the commitment never left this computer
    Unsent,
    /// somebody else has the name. back: a reveal still brings the deposit back
    Taken { back: bool },
    /// the name is this account's already
    Own,
    Unknown(Why),
    /// the reveal is some blocks deep, or the name is here: nothing is left to do
    Done,
}
#[derive(Clone, Copy, Debug, PartialEq)]
pub(super) enum Why {
    /// the node's chain ends below a height at which this program did something
    Behind { tip: i64, begun: i64 },
    /// the node shows a part of its queue only, and the commitment is not in that part
    Queue,
    /// the node does not have the blocks that would tell
    Blocks,
    /// neither in a block that counts nor in the queue, and every block since it was made was looked through: the chain does not have it
    Nowhere,
    /// as Nowhere, but it is older than the blocks that count, or its age is not known: a block of before may have had it
    Old,
}
impl Why {
    fn word(&self) -> &'static str { match self { Why::Behind { .. } => "behind", Why::Queue => "queue", Why::Blocks => "blocks", Why::Nowhere => "nowhere", Why::Old => "old" } }
}
impl std::fmt::Display for Why {
    fn fmt(&self, f: &mut std::fmt::Formatter) -> std::fmt::Result {
        match self {
            Why::Behind { tip, begun } => write!(f, "not known: this node is at block {}, behind block {} of this purchase", tip, begun),
            Why::Queue => write!(f, "not known: more transactions wait than this node shows, and the commitment is not among those it shows"),
            Why::Blocks => write!(f, "not known: this node does not have the blocks that would tell what became of it"),
            Why::Nowhere => write!(f, "not known: this node has the commitment neither waiting nor in a block since it was sent"),
            Why::Old => write!(f, "not known: this node has the commitment neither waiting nor in a block that still counts. If an older block had it, its deposit is burned"),
        }
    }
}
/// `wait`: blocks until the reveal may go out; `left`: blocks in which it still may. `old`: its time may be over, so a deposit may be burned: sending it
/// again costs another one. The noted height alone does not say that it is not: a node stated it, so all blocks have to have been seen. `ask`: this look does not tell whether a reveal is still taken, and the chain does (a reveal has no fee and locks nothing)
pub(super) struct Look { pub state: State, pub height: Option<i64>, pub wait: Option<i64>, left: Option<i64>, pub deposit: i64, owner: Option<String>, pub old: bool, pub ask: bool }

pub(super) fn array(node_: &str, path_: &str) -> Outcome<Vec<Value>> {
    get_json(&format!("{}{}", node_, path_)).and_then(|v| match v { Value::Array(l) => Some(l), _ => None }).ok_or_else(|| format!("cannot reach node: {}", node_))
}
/// As the chain knows it: by sender and hash. `raise` signs one that waits again, so its signature is not always the one that was kept
pub(super) fn is_commitment(t: &Value, b: &Begun) -> bool {
    t["tur"] == "isim-niyet" && t["gon"] == b.address.as_str() && t["ozet"] == name_commit_hash(&b.name, &b.salt, &b.address).as_str() && signed_by_sender(t)
}
fn is_reveal(t: &Value, b: &Begun) -> bool {
    t["tur"] == "isim" && t["gon"] == b.address.as_str() && t["isim"] == b.name.as_str() && t["tuz"] == b.salt.as_str() && signed_by_sender(t)
}
/// Each entry, from the last blocks back to where a commitment can still be used, and as far again for one that is not found there: what burned not long ago is seen. -> (height of the chain, one look per entry)
pub(super) fn look(node_: &str, rules: &Value, l: &[Begun]) -> Outcome<(i64, Vec<Look>)> {
    for _ in 0..5 { if let Some(x) = look_once(node_, rules, l)? { return Ok(x); } }
    Err("the node's chain moved during each look. Try again. Nothing was sent.".into())
}
/// None: a block came meanwhile, and the answers do not belong together
fn look_once(node_: &str, rules: &Value, l: &[Begun]) -> Outcome<Option<(i64, Vec<Look>)>> {
    let config = Config::from_rules(rules, 0);
    let waiting = array(node_, "/pending")?;         // before the tip: what a block takes from the queue after this is in the blocks that are looked through
    let full_queue = waiting.len() >= QUEUE_SHOWN;
    let tip_now = || get_json(&format!("{}/tip", node_)).ok_or_else(|| format!("cannot reach node: {}", node_));
    let top = tip_now()?;
    let tip = height_of(&top).filter(|h| (0..i64::MAX / 4).contains(h)).ok_or("the node gives no height of its chain. Nothing was sent.")?;
    let (min, max) = (config.param("nameCommitMinAge", tip + 1), config.param("nameCommitMaxAge", tip + 1));
    if !(1..=10_000).contains(&min) || !(1..=1_000_000).contains(&max) { return Err("the node's rules for names cannot be. Nothing was sent.".into()); }
    let floor = (tip + 1 - max).max(1);              // the lowest block whose commitment the next block still takes
    let low = (floor - max).max(1);
    let mut found: Vec<Option<(i64, i64)>> = vec![None; l.len()];            // the block of the commitment, and its deposit
    let mut seen: Vec<(i64, Value)> = Vec::new();                            // the registrations of these names, with their blocks
    let (mut at, mut next) = (top["tepe"].as_str().unwrap_or("").to_string(), tip);
    'blocks: while next >= low && tip - next < MOST_BLOCKS && found.iter().any(Option::is_none) && at.len() == 64 && at.bytes().all(|c| c.is_ascii_hexdigit()) {
        let run = match array(node_, &format!("/blocks/{}", at)) {
            Ok(run) if !run.is_empty() => run,
            _ if next == tip => return Err(format!("cannot reach node: {}", node_)),          // the newest ones it has: without them a commitment that only waits would look like one of long ago
            _ => break,                                                                       // a node that began at a checkpoint has no older ones
        };
        for b in &run {
            if next < low { break 'blocks; }
            if height_of(b) != Some(next) { return Err("the node's blocks do not follow each other. Nothing was sent.".into()); }
            for t in b["txler"].as_array().into_iter().flatten() {
                if t["tur"] == "isim" && l.iter().any(|b| t["isim"] == b.name.as_str()) { seen.push((next, t.clone())); }
                if t["tur"] == "isim-niyet" { for (f, b) in found.iter_mut().zip(l) { if f.is_none() && is_commitment(t, b) { *f = Some((next, full(t.get("depozito")).unwrap_or(0))); } } }
            }
            next -= 1;
        }
        at = run[run.len() - 1]["onceki"].as_str().unwrap_or("").to_string();
    }
    let (whole, all) = (next < floor, next < low);
    let mut looks = Vec::new();
    for (b, f) in l.iter().zip(found) {
        let record = get_json(&format!("{}/name/{}", node_, b.name)).filter(|r| r.is_object()).ok_or_else(|| format!("cannot reach node: {}", node_))?;
        let owner = record["sahip"].as_str().filter(|a| is_address(a)).map(String::from);
        let (own, other) = (owner.as_deref() == Some(b.address.as_str()), owner.as_deref().map_or(false, |o| o != b.address));
        // a node that lies about its height leaves a height that cannot be: then the age is not known
        let old = b.made.filter(|m| *m <= tip + max).map_or(true, |m| m + 1 < floor) || !all;
        let mut k = Look { state: State::Done, height: f.map(|x| x.0), wait: None, left: None, deposit: f.map_or(b.deposit, |x| x.1), owner: owner.filter(|_| other), old, ask: false };
        let queued = waiting.iter().any(|t| is_commitment(t, b));
        // the same salt can have been revealed before, for an earlier commitment
        let revealed = seen.iter().filter(|(r, t)| !queued && f.map_or(true, |x| *r > x.0) && is_reveal(t, b)).map(|x| x.0).max();
        let begun = b.made.max(b.sent).unwrap_or(0);
        k.state = if let Some(r) = revealed { if tip + 1 - r >= SURE { State::Done } else { k.height = Some(r); State::Sent { block: Some(r) } } }
            else if waiting.iter().any(|t| is_reveal(t, b)) { State::Sent { block: None } }
            else if let Some((height, deposit)) = f.filter(|x| x.0 >= floor) {
                (k.wait, k.left) = (Some((min - (tip + 1 - height)).max(0)), Some(height + max - tip));
                if other {
                    // It comes back for a race that was lost honestly (chain.rs, `name_reveal`): the name was free when this purchase began, or it would not have begun,
                    // so what counts is that the present ownership started in a later block. It ends whole years after its start
                    let end = record["bitis"].as_i64().unwrap_or(0);
                    let later = seen.iter().any(|(r, t)| *r > height && *r < end && (end - r) % NAME_YEAR == 0 && t["gon"] != b.address.as_str() && t["tuz"].is_string() && signed_by_sender(t));
                    State::Taken { back: later && deposit >= min_name_deposit(name_price(&b.name), config.param("nameDepositBps", tip + 1)) }
                } else if own { State::Own } else if k.wait > Some(0) { State::Waiting } else { State::Ready }
            }
            else if queued { if other { State::Taken { back: false } } else if own { State::Own } else { State::Waiting } }
            else if own { State::Done }              // too long ago to be seen
            // below the floor, whatever height was noted. But one that was sent again later has the same hash, and may wait where the node does not show it
            else if let Some((height, _)) = f { if full_queue && b.made > Some(height) { State::Unknown(Why::Queue) } else { State::Burned } }
            else if b.unsent.is_some() { State::Unsent }
            else if !whole { State::Unknown(Why::Blocks) }
            else if begun > tip { State::Unknown(Why::Behind { tip, begun }) }
            else if full_queue { State::Unknown(Why::Queue) }
            else if !old && b.refused.is_some() { State::Refused }
            else if !old { State::Unknown(Why::Nowhere) }
            else if b.sent > b.made { State::Past }          // the reveal of an earlier round says nothing about this one
            else { State::Unknown(Why::Old) };
        k.ask = match k.state { State::Burned | State::Past | State::Unknown(Why::Blocks | Why::Behind { .. }) => true, State::Unknown(_) => old || f.is_some(), _ => false };
        if k.state != State::Burned && f.map_or(false, |x| x.0 < floor) && !matches!(k.state, State::Sent { .. }) { (k.height, k.deposit) = (None, b.deposit); }
        looks.push(k);
    }
    Ok((tip_now()?["tepe"] == top["tepe"]).then_some((tip, looks)))
}
/// The entries of a name in the order in which they are gone on with. None: a purchase takes a new salt. Of two that can be finished the older one goes first, because
/// its time ends first; then those about which the chain is asked
pub(super) fn choose(name: &str, mut l: Vec<(Begun, Look)>) -> Vec<(Begun, Look)> {
    let rank = |(b, k): &(Begun, Look)| match k.state {
        _ if b.name != name => 0,
        State::Ready | State::Waiting | State::Sent { block: None } | State::Taken { back: true } => 4,
        State::Sent { .. } => 3,
        State::Done => 0,
        _ if k.ask => 2,
        _ => 1,
    };
    l.retain(|x| rank(x) > 0);
    l.sort_by_key(|x| { let at = x.1.height.or(x.0.made).unwrap_or(0); std::cmp::Reverse((rank(x), if rank(x) == 4 { -at } else { at })) });
    l
}
/// Is a registration of this name by this account in the queue already. None: it is not in the part that the node shows
pub(super) fn already_sent(node_: &str, address: &str, name: &str) -> Outcome<Option<bool>> {
    let l = array(node_, "/pending")?;
    let there = l.iter().any(|t| t["tur"] == "isim" && t["gon"] == address && t["isim"] == name);
    Ok((there || l.len() < QUEUE_SHOWN).then_some(there))
}

// ---------------------------------------------------------------- names-unfinished
/// Asks for no password and changes nothing
pub(super) fn list(keystore: &Path, k: &Value, node_: &str, rules: &Value, network: Option<&str>, data: bool, command: &dyn Fn(&str, usize, bool) -> String) -> Outcome<()> {
    let (p, accounts) = (path(keystore), accounts_of(k));
    sweep(&p);
    let l: Vec<Begun> = load(&p)?.into_iter().filter(|b| here(b, network) && accounts.contains(&b.address.as_str())).collect();
    let (tip, looks) = if l.is_empty() { (tip_height(node_)?, Vec::new()) } else { look(node_, rules, &l)? };
    let mut out = Vec::new();
    let shown: Vec<_> = l.iter().zip(&looks).filter(|(_, k)| k.state != State::Done || !data && k.owner.is_some()).collect();        // done and somebody else's: a person is told so
    for (b, k) in shown.iter().copied() {
        let account = accounts.iter().position(|a| *a == b.address).unwrap_or(0);
        let busy = is_held(&p, b, network);
        let back = match k.state { State::Taken { back } => Some(back), _ => None };
        if data {
            let state = if busy { "busy" } else { match k.state { State::Ready => "ready", State::Waiting => "waiting", State::Sent { .. } => "sent", State::Burned => "burned", State::Past => "past", State::Refused => "refused", State::Unsent => "unsent", State::Taken { .. } => "taken", State::Own => "own", State::Unknown(_) | State::Done => "unknown" } };
            let why = match k.state { State::Unknown(w) if !busy => Some(w.word()), _ => None };
            out.push(json!({ "name": b.name, "account": account, "address": write_address(&b.address), "network": network, "state": state, "why": why, "height": k.height, "wait": k.wait, "left": k.left, "deposit": (b.odd.is_none() || k.height.is_some()).then(|| json!({ "coin": "JJ", "units": k.deposit, "places": 8 })), "depositBack": back, "owner": k.owner.as_deref().and_then(write_address) }));
            continue;
        }
        let (again, deposit) = (command(&b.name, account, true), jj(k.deposit));
        let left = k.left.map(|n| format!(" ({} blocks left)", n)).unwrap_or_default();
        let owner = k.owner.as_deref().map(short).unwrap_or_default();
        let new = if owner.is_empty() { format!("Buying the name again costs a new deposit: {}", command(&b.name, account, false)) } else { format!("The name belongs to {}", owner) };
        let says = if busy { "another run of this wallet is finishing it at this moment".into() } else { match k.state {
            State::Ready => format!("can be finished: {}{}", again, left),
            State::Waiting => match k.wait { Some(n) => format!("waiting for {} more blocks, then: {}{}", n, again, left), None => format!("the commitment waits for a block; then: {}", again) },
            State::Sent { block: None } => "the second step is sent and waits for the next block".into(),
            State::Sent { block: Some(r) } if !owner.is_empty() => format!("the second step is in block {}, and the name belongs to {}", r, owner),
            State::Sent { block: Some(r) } => format!("the second step is in block {}; it is finished {} blocks later", r, SURE - 1),
            State::Burned => format!("too late: the deposit of {} JJ is burned. {}", deposit, new),
            State::Past => format!("the second step was sent; what became of it is too far back to be seen. If it never got into a block, the deposit of {} JJ is burned. {}", deposit, new),
            State::Taken { back: true } => format!("{} was faster. The deposit of {} JJ comes back {}with: {}{}", owner, deposit, k.wait.filter(|n| *n > 0).map(|n| format!("after {} more blocks ", n)).unwrap_or_default(), again, left),
            State::Taken { back: false } => format!("the name belongs to {}. The deposit of {} JJ does not come back", owner, deposit),
            State::Own => format!("the name is yours already; the deposit of {} JJ is not needed for it and burns{}. (The chain would take it for one more year; this wallet does not do that)", deposit, left),
            State::Refused => format!("a node said that it did not take the commitment, and this one has it neither waiting nor in a block. {}", if owner.is_empty() { format!("Buy it with: {}", command(&b.name, account, false)) } else { new }),
            State::Unsent => format!("the commitment never left this computer, so no deposit is locked. {}", if owner.is_empty() { format!("Buy it with: {}", command(&b.name, account, false)) } else { new }),
            State::Unknown(w) if !owner.is_empty() && w != Why::Blocks => format!("{}. {}", w, new),
            State::Unknown(Why::Old) => format!("{}. {}", Why::Old, new),
            State::Unknown(Why::Blocks) => format!("{}{}. This asks the chain itself, and locks no deposit: {}", Why::Blocks, if k.old { "; it may be too old" } else { "" }, again),
            State::Unknown(Why::Nowhere) => format!("{}. The same one can be sent again, with its deposit: {}", Why::Nowhere, command(&b.name, account, false)),
            State::Unknown(w) => format!("{}. Look again later, or with another node", w),
            State::Done => format!("the second step is done, and the name belongs to {}", owner),
        } };
        println!("{}.jj  (account {})  {}{}", b.name, account, k.height.map(|h| format!("commitment in block {}  ", h)).unwrap_or_default(), says);
    }
    if data { println!("{}", json!({ "type": "names-unfinished", "network": network, "height": tip, "names": out })); }
    else if shown.is_empty() { println!("no unfinished purchase of a name"); }
    else { println!("network {} · chain height {}", network.unwrap_or("without a name"), tip); }
    Ok(())
}

#[cfg(test)]
mod tests {
    use super::*;
    fn good() -> (String, Value) {
        let a = crate::wallet::account(&[7; 64], 0).address;
        (format!("{}|alice", a), json!({ "isim": "alice", "tuz": "ab".repeat(16), "depozito": 5, "imza": "cd".repeat(64) }))
    }
    #[test]
    fn a_file_is_read_whole_or_not_at_all() {
        let (key, v) = good();
        let file = |k: &str, v: &Value| { let mut o = Map::new(); o.insert(key.clone(), good().1); o.insert(k.into(), v.clone()); Value::Object(o).to_string() };
        assert_eq!(parse(file(&key, &v).as_bytes()).map(|l| l.len()), Some(1));
        let other = key.replace("alice", "bob");
        let with = |k: &str, x: Value| { let mut v = v.clone(); v["isim"] = json!("bob"); v[k] = x; v };
        assert_eq!(parse(file(&other, &with("ag", json!("a-net"))).as_bytes()).map(|l| l.len()), Some(2));
        assert_eq!(parse(file(&format!("{other}|a-net"), &with("ag", json!("a-net"))).as_bytes()).map(|l| l.len()), Some(2));
        for (k, x) in [("isim", json!("alice")), ("isim", json!(5)), ("tuz", json!("AB".repeat(16))), ("tuz", json!("ab")), ("tuz", Value::Null), ("depozito", json!(-1)), ("depozito", json!(1.5)), ("depozito", json!("5")),
                       ("imza", json!("cd")), ("ag", json!("../x")), ("ag", Value::Null), ("yapildi", json!(-1)), ("blok", json!("7")), ("gonderildi", json!(-1)), ("ret", json!("x")), ("bitti", json!(1.5)), ("sira", json!([1])), ("more", json!(1))] {
            assert!(parse(file(&other, &with(k, x.clone())).as_bytes()).is_none(), "{k}: {x}");
        }
        for k in ["", "|", "bob", "x|bob", &format!("{other}|"), &format!("{other}|b-net"), &format!("{other}|a-net|x"), &format!("{other}|a-net|1"), &format!("{other}|a-net|02"), &format!("{other}|a-net|2|2"), &key.replace("alice", "../x")] { assert!(parse(file(k, &with("ag", json!("a-net"))).as_bytes()).is_none(), "{k}"); }
        let one = format!("\"{}\":{}", key, v);
        for t in ["", "[]", "null", "{", "{}x", &format!("{{{one},{one}}}")] { assert!(parse(t.as_bytes()).is_none(), "{t}"); }
        assert_eq!(parse(b"{}").map(|l| l.len()), Some(0));
    }
    #[test]
    fn the_file_is_replaced_in_one_step_and_no_entry_of_another_run_goes() {          // it holds the salts: without them a paid commitment cannot be revealed
        let dir = std::env::temp_dir().join(format!("jj-commits-{}", std::process::id()));
        let _ = std::fs::remove_dir_all(&dir);
        std::fs::create_dir_all(&dir).unwrap();
        let (p, a) = (path(&dir.join("cuzdan.json")), crate::wallet::account(&[7; 64], 0).address);
        let add = |name: &str, network: Option<&str>| keep(&p, &a, name, network, &"ab".repeat(16), &"cd".repeat(64), 5, 9).unwrap();
        let first = add("one", None);
        std::fs::hard_link(&p, dir.join("old")).unwrap();
        std::thread::scope(|s| for n in 0..8 { let add = &add; s.spawn(move || add(&format!("n{n}"), None)); });
        assert_eq!((load(&p).unwrap().len(), load(&dir.join("old")).unwrap().len()), (9, 1), "the old version was not written over");
        // the same words on another network: each network finds its own purchase, and a second purchase of one stands beside the first
        let there = add("one", Some("a-net"));
        assert_ne!(first.key, there.key);
        let found = |n: Option<&str>| of(&p, &a, n).unwrap().into_iter().find(|b| b.name == "one").map(|b| b.key);
        assert_eq!((found(None), found(Some("a-net")), found(Some("b-net"))), (Some(first.key.clone()), Some(there.key.clone()), None));
        let more: Vec<String> = (0..3).map(|_| add("one", Some("a-net")).key).collect();
        assert_eq!(more, [2, 3, 4].map(|n| format!("{a}|one|a-net|{n}")));
        assert_eq!(load(&p).unwrap().len(), 13, "and the file is read again with all of them");
        // nothing takes a salt out of the file or writes another one over it
        let bytes = std::fs::read(&p).unwrap();
        assert!(change(&p, |l| l.retain(|b| b.key != first.key)).is_err() && change(&p, |l| l[0].salt = "00".repeat(16).into()).is_err() && change(&p, |l| l.clear()).is_err());
        assert_eq!(std::fs::read(&p).unwrap(), bytes);
        // nor writes what it would not read again: one such entry would lock all the others out
        let bad: [fn(&mut Vec<Begun>); 5] = [|l| l[0].deposit = -1, |l| l[0].made = Some(-1), |l| l[0].refused = Some(1 << 60), |l| l[0].sent = Some(-5), |l| { let b = l[0].clone(); l.push(b); }];
        for f in bad { assert!(change(&p, f).unwrap_err().contains("it stays as it is")); }
        assert!(change(&p, |l| for n in 0..20_000 { let mut b = l[0].clone(); b.key = format!("{}|{}", first.key, n); l.push(b); }).is_err());
        assert!(change(&p, |l| for n in 2..20_000 { let mut b = l[0].clone(); (b.key, b.network) = (format!("{}|zz|{}", first.key, n), Some("zz".into())); l.push(b); }).is_err(), "longer than what is read");
        assert_eq!(std::fs::read(&p).unwrap(), bytes);
        mark(&p, &first.key, |b| b.sent = Some(7)).unwrap();
        assert_eq!(load(&p).unwrap().iter().find(|b| b.key == first.key).unwrap().sent, Some(7));
        // a file that is no list is not written over
        std::fs::write(&p, "{").unwrap();
        assert!(mark(&p, "x", |_| ()).is_err() && of(&p, &a, None).is_err());
        assert_eq!(std::fs::read(&p).unwrap(), b"{");
        let _ = std::fs::remove_dir_all(&dir);
    }
}
