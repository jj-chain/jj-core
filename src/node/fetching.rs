//! Fetching the blocks that this node lacks. PROTOCOL.md, "Fetching missing blocks".
//!
//! A peer names a tip, and this node goes down from it until a block follows on one that it has. Only then can anything be checked, so an invented chain looks like a
//! real one until its end. Nobody is judged by his pace: peers fetch in turns (`Lane`), and what came is kept (`Store`), so a turn can end at any time and nothing
//! is lost. An honest peer beside k others that invent chains needs about k + 1 times as long, however long those chains are.
use super::peer_http::peer_bytes;
use super::*;
use crate::chain::{form_then_hash, Room};
use std::collections::BTreeSet;

type Hash = [u8; 32];
pub(super) fn key(h: &str) -> Option<Hash> { if !lower_hex(h, 64) { return None; } hex::decode(h).ok()?.try_into().ok() }
fn before(b: &Value) -> Option<Hash> { key(b["onceki"].as_str()?) }

/// So long one peer is asked for its chain while another one waits; the answer that is under way still comes
const TURN: Duration = Duration::from_secs(120);
/// An answer with several blocks should take about this long
const ANSWER: Duration = Duration::from_secs(20);
/// So many blocks at most are in one answer (`/blocks/<hash>`), and so many bytes, or one block
const RUN: usize = 500;
const RUN_BYTES: usize = 4 * 1024 * 1024;
/// After a connection that broke
const SHORT: Duration = Duration::from_secs(5);
/// After a chain that was refused: as long as it took, up to this
const LONG: Duration = Duration::from_secs(600);
/// What was fetched is kept for so long after the peer last had a turn, or waited for one
const KEPT: Duration = Duration::from_secs(3600);

// ---------------------------------------------------------------- what is kept
struct Body { height: i64, prev: Hash, text: Box<str>, by: Arc<str> }
/// Stands for blocks whose text was dropped, from this one down to `lowest`: the next one below them is `below`
struct Mark { height: i64, lowest: i64, below: Hash, by: Arc<str> }
#[derive(Default)]
struct Owner { bodies: BTreeSet<(i64, Hash)>, bytes: usize, marks: BTreeSet<(i64, Hash)>, last: Option<Instant> }
/// Blocks that have been fetched and are not in the chain yet: each has the form of a block and the hash that it was asked for, more is not known of it. They are found by their hash, so
/// another peer can go on with them. As text, because a parsed block takes many times as much.
///
/// If there is no room, whoever brought the most loses his highest blocks, so nobody can push out what another one brought. A mark stays in their place. So also a
/// chain that is larger than all this is gone down once only, and then filled up from below, piece by piece.
pub(super) struct Store { bodies: HashMap<Hash, Body>, marks: HashMap<Hash, Mark>, owners: BTreeMap<Arc<str>, Owner>, bytes: usize, most: usize, marks_most: usize }
impl Store {
    /// 64 MB for the blocks, with what the tables need for each of them (`EACH`), and 4 MB for the marks
    fn new() -> Store { Store::with(64 << 20, (4 << 20) / Store::MARK) }
    fn with(most: usize, marks_most: usize) -> Store { Store { bodies: HashMap::new(), marks: HashMap::new(), owners: BTreeMap::new(), bytes: 0, most, marks_most } }
    const EACH: usize = 300;
    const MARK: usize = 300;
    fn has(&self, h: &Hash) -> bool { self.bodies.contains_key(h) || self.marks.contains_key(h) }
    /// (its height, the lowest height it stands for, what comes below that)
    fn step(&self, h: &Hash) -> Option<(i64, i64, Hash)> {
        self.bodies.get(h).map(|b| (b.height, b.height, b.prev)).or_else(|| self.marks.get(h).map(|m| (m.height, m.lowest, m.below)))
    }
    /// `alone`: the block of this height is always the highest one of its mark (the entry checkpoint: a chain is recognised by it)
    fn put(&mut self, h: Hash, height: i64, prev: Hash, text: String, by: &str, alone: Option<i64>) {
        if self.has(&h) { return; }
        let by: Arc<str> = self.owners.get_key_value(by).map_or_else(|| by.into(), |x| x.0.clone());
        let size = text.len() + Store::EACH;
        let o = self.owners.entry(by.clone()).or_default();
        o.bodies.insert((height, h));
        o.bytes += size;
        self.bytes += size;
        self.bodies.insert(h, Body { height, prev, text: text.into(), by });
        while self.bytes > self.most && self.thin(alone, &h) {}
    }
    fn take(&mut self, h: &Hash) -> Option<Body> {
        let b = self.bodies.remove(h)?;
        let size = b.text.len() + Store::EACH;
        self.bytes -= size;
        if let Some(o) = self.owners.get_mut(&b.by) { o.bodies.remove(&(b.height, *h)); o.bytes -= size; }
        Some(b)
    }
    fn unmark(&mut self, h: &Hash) { if let Some(m) = self.marks.remove(h) { if let Some(o) = self.owners.get_mut(&m.by) { o.marks.remove(&(m.height, *h)); } } }
    /// The highest blocks of whoever holds most, as many as come in one answer, become a mark. Never more than a quarter of his: the lowest ones are needed next.
    /// `new` stays: whoever holds little would otherwise fetch the same block again and again. False: there is nothing else
    fn thin(&mut self, alone: Option<i64>, new: &Hash) -> bool {
        let Some((by, o, height, top)) = self.owners.iter().filter_map(|(by, o)| o.bodies.iter().rev().find(|b| b.1 != *new).map(|b| (by.clone(), o, b.0, b.1))).max_by_key(|x| x.1.bytes) else { return false };
        let room = RUN_BYTES.min(o.bytes / 4);
        let (mut at, mut lowest, mut bytes, mut n) = (top, height, 0, 0);
        while let Some(b) = self.bodies.get(&at).filter(|b| at != *new && b.by == by && n < RUN && (n == 0 || bytes + b.text.len() <= room && alone != Some(b.height))) {
            (n, bytes, lowest) = (n + 1, bytes + b.text.len(), b.height);
            let prev = b.prev;
            self.take(&at);
            at = prev;
        }
        self.owners.entry(by.clone()).or_default().marks.insert((height, top));
        self.marks.insert(top, Mark { height, lowest, below: at, by });
        while self.marks.len() > self.marks_most {
            let Some(h) = self.owners.values().max_by_key(|o| o.marks.len()).and_then(|o| o.marks.last()).map(|x| x.1) else { break };
            self.unmark(&h);
        }
        true
    }
    fn forget(&mut self, by: &str) {
        let Some(o) = self.owners.remove(by) else { return };
        for (_, h) in o.bodies { if let Some(b) = self.bodies.remove(&h) { self.bytes -= b.text.len() + Store::EACH; } }
        for (_, h) in o.marks { self.marks.remove(&h); }
    }
    /// What was brought by somebody who has had no turn for an hour goes. `current`: has a turn, or waits for one
    fn clear(&mut self, now: Instant, current: impl Fn(&str) -> bool) {
        for (p, o) in &mut self.owners { if o.last.is_none() || current(p) { o.last = Some(now); } }
        let old: Vec<Arc<str>> = self.owners.iter().filter(|x| x.1.last.map_or(false, |t| now.saturating_duration_since(t) > KEPT)).map(|x| x.0.clone()).collect();
        for p in old { self.forget(&p); }
    }
    fn count(&self) -> usize { self.bodies.len() }
}

// ---------------------------------------------------------------- whose turn it is
/// How much is asked for at once: so much that an answer takes about 20 s, at most 500 blocks. A peer of before does not know `most` and sends its 500; if two answers
/// in a row do not arrive, the next `singles` blocks come one by one, which every peer can do, and after each further loss twice as many (`again`). Counted in
/// blocks and not in time, because most of the time others have their turns
struct Pace { n: usize, failed: usize, singles: usize, again: usize }
impl Default for Pace { fn default() -> Pace { Pace { n: 100, failed: 0, singles: 0, again: 100 } } }
impl Pace {
    fn runs(&self) -> bool { self.singles == 0 }
    /// Also the time of a single block says how many fit into one answer
    fn came(&mut self, run: bool, blocks: usize, took: Duration) {
        if run { (self.failed, self.again) = (0, 100); } else { self.singles = self.singles.saturating_sub(1); }
        let fits = (blocks as f64 * ANSWER.as_secs_f64() / took.as_secs_f64().max(0.001)) as usize;
        self.n = fits.clamp(2, (self.n.max(blocks) * 4).min(RUN));
    }
    fn lost(&mut self) {
        (self.n, self.failed) = ((self.n / 2).max(2), self.failed + 1);
        if self.failed >= 2 { (self.singles, self.again) = (self.again, (self.again * 2).min(8 * RUN)); }
    }
}
/// `waiting`: peers that named a block we do not have while another one was asked for its chain, and when. `turns`: when each had its last one, or
/// first waited for one: whoever comes under a new name stands behind all who wait already. So also one that left the list and comes back, and its place need not be
/// remembered. `chosen`: the one that `next_` named, and since when it waited. `on`: the one that has its turn.
/// `bare`: the block that it named without giving it, and whether it has come in the turn. `gave`: who had such a turn, which block, and what became of it if it
/// came (as `serve_block` says it); the thread that asks for the tips counts it (`Turns::after_turn`)
#[derive(Default)]
pub(super) struct Lane { chosen: Option<(String, Instant)>, on: Option<String>, bare: Option<(Hash, bool)>, pub(super) gave: Vec<(String, String, Option<String>)>, waiting: HashMap<String, Instant>, turns: HashMap<String, Instant>, resting: HashMap<String, Instant>, paces: HashMap<String, Pace> }
impl Lane {
    /// So long a name counts. The tips of all peers are asked for in this time
    const NAMED: Duration = Duration::from_secs(300);
    /// This peer names a block that we do not have, but another one has its turn
    pub(super) fn waits(&mut self, peer: &str, now: Instant) { if !self.rests(peer, now) { self.waiting.insert(peer.into(), now); self.turns.entry(peer.into()).or_insert(now); } }
    /// Does it wait for its turn?
    pub(super) fn is_waiting(&self, peer: &str, now: Instant) -> bool { !self.rests(peer, now) && self.waiting.get(peer).map_or(false, |t| now.saturating_duration_since(*t) < Lane::NAMED) }
    /// Not before somebody who has waited longer; then it waits too
    fn may(&mut self, peer: &str, now: Instant) -> bool {
        if self.rests(peer, now) { return false; }
        let own = self.turns.get(peer).copied().unwrap_or(now);
        let first = !self.waiting.keys().any(|p| p != peer && self.turns.get(p).map_or(false, |t| *t < own) && self.is_waiting(p, now));
        if !first { self.waits(peer, now); }
        first
    }
    pub(super) fn rests(&self, peer: &str, now: Instant) -> bool { later(self.resting.get(peer).copied(), now) }
    /// Who has waited longest since its last turn, or since it came. It goes on waiting until its turn begins, so nobody can take the turn meanwhile. If nothing has
    /// come of it by the next call (it named no tip, or gave no block), it waits no longer
    pub(super) fn next_(&mut self, peers: &[String], now: Instant) -> Option<String> {
        if let Some((p, t)) = self.chosen.take() { if self.waiting.get(&p) == Some(&t) { self.waiting.remove(&p); } }
        self.turns.retain(|p, _| peers.contains(p));
        self.resting.retain(|_, t| *t > now);
        self.paces.retain(|p, _| peers.contains(p));
        self.waiting.retain(|p, t| peers.contains(p) && now.saturating_duration_since(*t) < Lane::NAMED);
        let p = self.waiting.keys().filter(|p| !self.rests(p, now)).min_by_key(|p| (self.turns.get(*p), p.to_string()))?.clone();
        self.chosen = Some((p.clone(), self.waiting[&p]));
        Some(p)
    }
    fn other(&self, peer: &str, now: Instant) -> bool { self.waiting.keys().any(|p| p != peer && self.is_waiting(p, now)) }
    /// `peer` is not asked for its chain for a while; how long. Never long for the only one that could be asked. `beside`: another one has its turn now
    fn rest(&mut self, peer: &str, long: Option<Duration>, beside: bool, now: Instant) -> Duration {
        let time = long.filter(|_| beside || self.other(peer, now)).map_or(SHORT, |t| t.clamp(SHORT, LONG));
        self.waiting.remove(peer);
        self.resting.insert(peer.into(), now + time);
        time
    }
}
pub(super) struct Fetching { store: Store, pub(super) lane: Lane }
impl Default for Fetching { fn default() -> Fetching { Fetching { store: Store::new(), lane: Lane::default() } } }
impl Fetching {
    /// Every few seconds, whether somebody has a turn or not
    pub(super) fn clear(&mut self, now: Instant) { let Fetching { store, lane } = self; store.clear(now, |p| lane.on.as_deref() == Some(p) || lane.is_waiting(p, now)); }
    /// Whom to ask for its tip now: who waits for its turn to give us its chain comes first, unless somebody has one. `usual`: whose turn it is in the usual round
    pub(super) fn next_(&mut self, busy: bool, peers: &[String], now: Instant, usual: impl FnOnce() -> Option<String>) -> Option<String> {
        (!busy).then(|| self.lane.next_(peers, now)).flatten().or_else(usual)
    }
    /// Is this block here already? Then its peer need not be asked for it again
    pub(super) fn has(&self, hash: &str) -> bool { key(hash).map_or(false, |h| self.store.has(&h)) }
}
/// The block that a peer named. `block`: what it follows on and its text, if it came with it
struct Named { hash: Hash, height: i64, block: Option<(Hash, String)> }
/// A block that came with its name. The node has looked at it already: it answers "unknown-parent" only to a block with the right form and hash. But this is where it
/// goes into the store, so it is checked here too, and nothing depends on the order of the checks elsewhere.
fn came(b: &Value, limits: &Limits) -> Result<Named, &'static str> {
    let height = height_of(b).ok_or("height")?;
    let c = form_then_hash(b, None, &(limits.room)(height))?;
    Ok(Named { hash: key(&c.hash).ok_or("hash")?, height, block: Some((before(b).ok_or("unknown-parent")?, c.text)) })
}
/// The turn of `peer` begins
fn open(a: &mut Fetching, peer: &str, named: &mut Named, limits: &Limits, now: Instant) {
    a.lane.turns.insert(peer.into(), now);
    a.lane.waiting.remove(peer);
    a.lane.on = Some(peer.into());
    a.lane.bare = (named.block.is_none() && !a.store.has(&named.hash)).then_some((named.hash, false));
    let Some((prev, text)) = named.block.take() else { return };
    a.store.put(named.hash, named.height, prev, text, peer, limits.pin.as_ref().filter(|p| !p.2).map(|p| p.0));
}

// ---------------------------------------------------------------- one turn
/// How long one read of an answer may take, and how many bytes it may have: a run (`run`) or a single block, where a block may have `block` bytes
fn measure(run: bool, block: usize) -> (Duration, usize) { if run { (Duration::from_secs(20), RUN_BYTES + block) } else { (Duration::from_secs(3), block) } }
/// What the node says at the beginning of a turn
pub(super) struct Limits {
    /// not below this: the pruned state or finality. If the chain does not meet ours above it, it cannot be taken this way
    pub(super) floor: i64,
    /// the entry checkpoint, and whether our chain has it
    pub(super) pin: Option<(i64, String, bool)>,
    /// how large may a block of this height be
    pub(super) room: Box<dyn Fn(i64) -> Room + Send>,
}
/// The node, the peer and the clock. A trait, so that the tests need no network and no time
trait Way {
    fn now(&self) -> Instant;
    fn pause(&self, time: Duration);
    /// the first of these blocks that a block can follow on, and its height (None: a branch that this node ignores)
    fn known(&self, l: &[Hash]) -> Option<(usize, Option<i64>)>;
    /// is the entry checkpoint still missing in our chain?
    fn awaits_pin(&self) -> bool;
    /// The answer of the peer: with `most` a list of so many blocks from this one down, without it one block. `block`: how large one may be
    fn ask(&self, hash: &Hash, most: Option<usize>, block: usize) -> Option<Vec<u8>>;
    /// this block belongs below the entry checkpoint, or is it
    fn leads_to_pin(&self, hash: &Hash);
    /// hands a block to the node; None: taken
    fn add(&self, block: Value, tip: bool) -> Option<String>;
    fn say(&self, text: String);
    /// so many hashes are in the list now. For the tests
    fn holds(&self, _hashes: usize) {}
}
#[derive(Debug, PartialEq)]
enum End {
    /// the block that the peer named is in our chain, or on a branch of it
    Here,
    /// the turn is over: another one waits
    Over,
    /// no answer
    Broke,
    /// not now, and not the fault of the peer: a clock that is behind, a node that ends
    Later(String),
    Refused(String),
    /// the chain does not contain the entry checkpoint
    OtherChain,
    /// it leaves ours too far below
    Floor,
}
/// `said`: the log has the beginning of it, so it gets the end too
fn turn(w: &dyn Way, all: &Mutex<Fetching>, peer: &str, tip: (Hash, i64), limits: &Limits, said: &mut bool) -> End {
    let begin = w.now();
    let store = || all.lock().unwrap();
    let alone = limits.pin.as_ref().filter(|p| !p.2).map(|p| p.0);
    let pin = limits.pin.as_ref().and_then(|p| Some((p.0, key(&p.1)?)));
    // from the tip down: what stands between it and the block that is looked for. The blocks and marks themselves are in the store
    let (mut path, mut want, mut height): (Vec<Hash>, Hash, i64) = (Vec::new(), tip.0, tip.1);
    let (mut has_pin, mut handed) = (alone.is_none(), false);
    // `many`: more than a few blocks are missing; `ground`: the height of the highest block of this chain that the node has, as far as it is known
    let (mut many, mut ground) = (false, limits.floor);
    loop {
        // down, through what is there already
        let base = loop {
            let mut l = vec![(want, height)];
            { let s = store(); while let Some((_, lowest, below)) = s.store.step(&l.last().unwrap().0).filter(|_| l.len() < RUN) { l.push((below, lowest - 1)); } }
            let first = w.known(&l.iter().map(|x| x.0).collect::<Vec<_>>());
            for (h, y) in &l[..first.map_or(l.len(), |f| f.0)] {
                (want, height) = (*h, *y);
                // our chain has the entry checkpoint and this one leaves it below: nothing of it could be taken
                if limits.pin.as_ref().map_or(false, |p| p.2 && height <= p.0) { return End::OtherChain; }
                if height <= limits.floor { return End::Floor; }
                if let (Some((at, hash)), Some(_)) = (&pin, alone) { if *at == height { if *hash != want { return End::OtherChain; } has_pin = true; } }
                let s = store();
                if s.store.has(&want) { path.push(want); many |= path.len() >= SINGLES || s.store.marks.contains_key(&want); }
            }
            if let Some((i, y)) = first {
                // its blocks do not have the heights that they say: no node takes the lowest of them
                if y.map_or(false, |y| y != l[i].1) { store().store.forget(peer); return End::Refused("height".into()); }
                ground = l[i].1;
                break l[i].0;
            }
            if store().store.has(&want) { continue; }
            // it is not there: fetch it, and what is below it
            if let Some(end) = fetch(w, all, peer, begin, (want, height), many, ground, limits, alone) { return end; }
            // what just came may be part of a mark by now, which begins further up
            { let s = store(); while !s.store.has(&want) { let Some(h) = path.pop() else { (want, height) = tip; break }; if let Some(x) = s.store.step(&h) { (want, height) = (h, x.0); } } }
            if many && !*said { *said = true; w.say(format!("this node is behind {} by more than {} blocks: fetching them", peer, SINGLES)); }
            w.holds(path.len());
            if path.len() > 10 * RUN { let s = store(); if path.len() > s.store.bodies.len() + s.store.marks.len() + RUN { path = Vec::new(); } }
        };
        // the entry checkpoint is not in our chain yet: nothing of this chain is taken before it is known to contain that block
        // unless it has come from somebody else meanwhile: then this chain, which follows on ours, was not followed down to it
        if !has_pin && w.awaits_pin() { return End::OtherChain; }
        if *said && !handed { handed = true; w.say(format!("the chain of {} follows on a block that this node has; checking it, {} blocks are here", peer, store().store.count())); }
        // up, as far as the blocks are there
        let mut at = base;
        let next = loop {
            let Some(h) = path.pop() else { if at == tip.0 { store().store.forget(peer); return End::Here; } break tip };
            let step = store().store.step(&h);
            // its text was dropped, and the mark for it stands higher
            let Some((y, _, below)) = step else { continue };
            if below != at { path.push(h); let low = store().store.step(&h).map_or(y, |x| x.1); break (below, low - 1); }
            if store().store.marks.contains_key(&h) { store().store.unmark(&h); break (h, y); }
            let Some(body) = store().store.take(&h) else { continue };
            if alone.map_or(false, |p| y <= p) { w.leads_to_pin(&h); }
            match serde_json::from_str(&body.text).ok().map(|b| w.add(b, h == tip.0)) {
                Some(None) => (at, ground) = (h, y),
                Some(Some(why)) if why == "exists" => (at, ground) = (h, y),
                Some(Some(why)) if ["closed", "time-ahead", "height", "unknown-parent"].contains(&why.as_str()) => { store().store.put(h, y, body.prev, body.text.into(), &body.by, alone); return End::Later(why); }
                // Somebody else brought it. The hash does not cover everything that can stand in a block, so the peer that names this chain may have it right
                _ if &*body.by != peer => {
                    let mut s = store();
                    s.store.forget(&body.by);
                    let (now, by) = (w.now(), body.by);
                    s.lane.rest(&by, Some(LONG), true, now);
                    drop(s);
                    w.say(format!("a block that {} had sent for the chain of {} is bad: what it sent is dropped, and it is not asked for blocks for {} s", by, peer, LONG.as_secs()));
                    break (h, y);
                }
                why => { store().store.forget(peer); return End::Refused(why.flatten().unwrap_or("format".into())); }
            }
        };
        (want, height) = next;
    }
}
/// Fetches the block `want` and perhaps more below it into the store. None: at least this one is there
fn fetch(w: &dyn Way, all: &Mutex<Fetching>, peer: &str, begin: Instant, (want, height): (Hash, i64), many: bool, ground: i64, limits: &Limits, alone: Option<i64>) -> Option<End> {
    let now = w.now();
    // before every request: one that trickles, or never comes to its end, takes up to two minutes
    let over = || { let now = w.now(); now.saturating_duration_since(begin) >= TURN && all.lock().unwrap().lane.other(peer, now) };
    if over() { return Some(End::Over); }
    let block = (limits.room)(height).bytes.max(0) as usize;
    let most = { let mut a = all.lock().unwrap(); let p = a.lane.paces.entry(peer.into()).or_default(); (many && p.runs()).then_some(p.n.min((height - ground).max(1) as usize)) };
    // Puts the blocks of an answer into the store. Some(Ok(n)): so many; Some(Err(why)): one is wrong. None: no block in it, but no wrong one either. It was cut off, or
    // it is no such list at all, because something on the way answered instead of the peer (both only without encryption): it counts as no answer, and nobody lied
    let read = |answer: Vec<u8>, run: bool| -> Option<Result<usize, &'static str>> {
        let (mut next, mut y, mut n, mut bad) = (want, height, 0, None);
        let whole = each_block(&answer, run, |b| {
            // a run goes further down than needed: what is known already is not looked at
            if n > 0 && y <= ground { return true; }
            let good = if b["hash"].as_str() == Some(&hex::encode(next)) { form_then_hash(&b, Some(y), &(limits.room)(y)) } else { Err("hash") };
            let (prev, text) = match good.and_then(|c| Ok((before(&b).ok_or("unknown-parent")?, c.text))) { Ok(x) => x, Err(why) => { bad = Some(why); return false } };
            let mut a = all.lock().unwrap();
            a.store.put(next, y, prev, text, peer, alone);
            if let Some(x) = a.lane.bare.as_mut().filter(|x| x.0 == next) { x.1 = true; }
            (next, y, n) = (prev, y - 1, n + 1);
            true
        });
        // a list without a block is an answer, and a wrong one
        if let Some(why) = bad.or((whole && n == 0).then_some("empty")) { Some(Err(why)) } else { (n > 0).then_some(Ok(n)) }
    };
    let mut asked = now;
    let mut came = most.and_then(|n| w.ask(&want, Some(n), block)).and_then(|a| read(a, true));
    let run = came.is_some();
    if most.is_some() && !run { all.lock().unwrap().lane.paces.entry(peer.into()).or_default().lost(); }
    for i in 0..=RETRIES {
        if came.is_some() { break; }
        if i > 0 { w.pause(Duration::from_secs(1)); }
        if over() { return Some(End::Over); }
        asked = w.now();
        came = w.ask(&want, None, block).and_then(|a| read(a, false));
    }
    let took = w.now().saturating_duration_since(asked);
    match came {
        None => Some(End::Broke),
        Some(Err(why)) => { all.lock().unwrap().store.forget(peer); Some(End::Refused(format!("an answer without the right block: {}", why))) }
        Some(Ok(n)) => { all.lock().unwrap().lane.paces.entry(peer.into()).or_default().came(run, n, took); None }
    }
}
/// Reads the blocks of an answer one after the other, so that never more than one is there in its parsed form. `list`: they stand in a list. True: to its end, and each
/// one was taken
fn each_block(answer: &[u8], list: bool, mut take: impl FnMut(Value) -> bool) -> bool {
    struct Each<F>(F);
    impl<'de, F: FnMut(Value) -> bool> serde_core::de::Visitor<'de> for Each<F> {
        type Value = ();
        fn expecting(&self, f: &mut std::fmt::Formatter) -> std::fmt::Result { f.write_str("a list of blocks") }
        fn visit_seq<A: serde_core::de::SeqAccess<'de>>(mut self, mut l: A) -> Result<(), A::Error> { while let Some(b) = l.next_element::<Value>()? { if !(self.0)(b) { return Err(serde_core::de::Error::custom("refused")); } } Ok(()) }
    }
    if list { return serde_core::Deserializer::deserialize_seq(&mut serde_json::Deserializer::from_slice(answer), Each(take)).is_ok(); }
    serde_json::from_slice(answer).map_or(false, |b| take(b))
}

// ---------------------------------------------------------------- in the node
struct Peer<'a> { main_: &'a mpsc::Sender<Event>, peer: &'a str, named: bool }
impl Way for Peer<'_> {
    fn now(&self) -> Instant { Instant::now() }
    fn pause(&self, time: Duration) { std::thread::sleep(time); }
    fn known(&self, l: &[Hash]) -> Option<(usize, Option<i64>)> {
        let l: Vec<String> = l.iter().map(hex::encode).collect();
        // the child of an ignored block is refused: there is no need to go further down
        read(self.main_, move |z| l.iter().position(|h| z.states.contains_key(h) || z.is_ignored(h)).map(|i| (i, z.height_of(&l[i]))))?
    }
    fn awaits_pin(&self) -> bool { read(self.main_, |z| z.awaits_pin()).unwrap_or(true) }
    fn ask(&self, hash: &Hash, most: Option<usize>, block: usize) -> Option<Vec<u8>> {
        let (hash, (step, limit)) = (hex::encode(hash), measure(most.is_some(), block));
        peer_bytes(&address(self.peer, &hash, most), step, block, limit)
    }
    fn leads_to_pin(&self, hash: &Hash) { let _ = self.main_.send(Event::Path { peer: self.peer.into(), path: Some(vec![hex::encode(hash)]) }); }
    fn add(&self, block: Value, tip: bool) -> Option<String> {
        let (g, a) = mpsc::channel();
        let fetched_from = (!tip || self.named).then(|| self.peer.to_string());
        if self.main_.send(Event::Block { block, sender: None, fetched_from, propagate: false, response: Some(g) }).is_err() { return Some("closed".into()); }
        a.recv().unwrap_or(Some("closed".into()))
    }
    fn say(&self, text: String) { let _ = self.main_.send(Event::Say(text)); }
}
/// Where a peer has this block, or with `most` so many from this one down
fn address(peer: &str, hash: &str, most: Option<usize>) -> String { match most { Some(n) => format!("{}/blocks/{}?most={}", peer, hash, n), None => format!("{}/block/{}", peer, hash) } }
/// Asks the node for something about its chain
fn read<T: Send + 'static>(main_: &mpsc::Sender<Event>, f: impl FnOnce(&Chain) -> T + Send + 'static) -> Option<T> {
    let (g, a) = mpsc::channel();
    main_.send(Event::Read(Box::new(move |z| { let _ = g.send(f(z)); }))).ok()?;
    a.recv().ok()
}
/// The turn of `peer`, which named the block `b`, or one of this hash and height that it has not given yet. `named`: this node asked it for its tip; otherwise
/// somebody pushed the block and may have named any address
pub(super) fn start(main_: mpsc::Sender<Event>, busy: Arc<AtomicBool>, all: Arc<Mutex<Fetching>>, peer: String, b: Result<Value, (String, i64)>, named: bool, limits: Limits) {
    let block = match &b {
        Ok(b) => came(b, &limits),
        Err((h, y)) => key(h).map(|hash| Named { hash, height: *y, block: None }).ok_or("format"),
    };
    drop(b);
    // no turn can begin with this. Without a rest it would be asked before all others again and again. Not if the block was pushed: anybody can write any address
    let mut block = match block {
        Ok(x) => x,
        Err(why) => { if named { let t = unusable(&mut all.lock().unwrap(), &peer, why, Instant::now()); let _ = main_.send(Event::Say(t)); } return }
    };
    // another one was quicker: this one has its turn after it. Not if the block was pushed: anybody can write any address, and a peer names its tip soon anyway
    if busy.swap(true, Ordering::SeqCst) { if named { all.lock().unwrap().lane.waits(&peer, Instant::now()); } return; }
    let begin = Instant::now();
    { let mut a = all.lock().unwrap(); if !a.lane.may(&peer, begin) { busy.store(false, Ordering::SeqCst); return; } open(&mut a, &peer, &mut block, &limits, begin); }
    let (w, mut said) = (Peer { main_: &main_, peer: &peer, named }, false);
    let end = turn(&w, &all, &peer, (block.hash, block.height), &limits, &mut said);
    if let (End::OtherChain, true) = (&end, named) { let _ = main_.send(Event::Path { peer: peer.clone(), path: None }); }
    if let End::Floor = end { let _ = main_.send(Event::SyncFloor(peer.clone())); }
    if let Some(t) = close(&mut all.lock().unwrap(), &peer, &end, begin.elapsed(), Instant::now(), said) { w.say(t); }
    busy.store(false, Ordering::SeqCst);
}
/// `peer` named a block that is none: `came` refused it, or its hash is no hash
fn unusable(a: &mut Fetching, peer: &str, why: &str, now: Instant) -> String {
    a.lane.turns.insert(peer.into(), now);
    // a longer rest that is under way goes on
    let before = a.lane.resting.get(peer).copied();
    let until = before.max(Some(now + a.lane.rest(peer, None, false, now))).unwrap();
    a.lane.resting.insert(peer.into(), until);
    format!("the block that {} names is refused ({}): it is not asked for blocks for {} s", peer, why, until.saturating_duration_since(now).as_secs())
}
/// What follows from the end of a turn, and the line about it. `said`: the log has the beginning
fn close(a: &mut Fetching, peer: &str, end: &End, took: Duration, now: Instant, said: bool) -> Option<String> {
    a.lane.turns.insert(peer.into(), now);
    a.lane.on = None;
    // `Here` without it: somebody else has brought it meanwhile
    if let Some((h, came)) = a.lane.bare.take().filter(|x| x.1 || !matches!(end, End::Here)) {
        let why = match end { End::Refused(why) => why, End::Later(why) if why == "time-ahead" => why, _ => "unknown-parent" };
        a.lane.gave.push((peer.into(), hex::encode(h), came.then(|| why.into())));
    }
    if let End::OtherChain = end { a.store.forget(peer); }
    let kept = a.store.count();
    match end {
        End::Over => { a.lane.waits(peer, now); Some(format!("fetching from {} pauses after {} s, because another peer waits for its turn; {} blocks are kept", peer, took.as_secs(), kept)) }
        End::Broke => { let t = a.lane.rest(peer, None, false, now); Some(format!("fetching from {} broke off; {} blocks are kept, and it is asked again after {} s", peer, kept, t.as_secs())) }
        End::Refused(why) => { let t = a.lane.rest(peer, Some(took), false, now); Some(format!("the chain of {} is refused ({}): what it sent is dropped, {} blocks of others are kept, and it is not asked for blocks for {} s", peer, why, kept, t.as_secs())) }
        End::Later(why) => { let t = a.lane.rest(peer, None, false, now); said.then(|| format!("the chain of {} cannot be taken now ({}); {} blocks are kept, and it is asked again after {} s", peer, why, kept, t.as_secs())) }
        End::Floor => said.then(|| format!("the chain of {} parts from ours too far below; {} blocks are kept", peer, kept)),
        End::OtherChain => said.then(|| format!("the chain of {} does not contain the entry checkpoint: what it sent is dropped, {} blocks of others are kept", peer, kept)),
        End::Here => said.then(|| format!("the blocks of {} are here; {} blocks are kept", peer, kept)),
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::cell::{Cell, RefCell};
    const S: fn(u64) -> Duration = Duration::from_secs;

    const ROOT: Hash = [7; 32];
    /// A chain above ROOT: blocks of about `size` bytes, the lowest first
    fn chain(name: &str, n: usize, size: usize) -> Vec<(Hash, Value)> {
        let (mut l, mut prev) = (Vec::new(), hex::encode(ROOT));
        for i in 1..=n {
            let mut b = json!({ "yukseklik": i, "onceki": prev, "kazan": name, "zorluk": 8, "txler": ["x".repeat(size.saturating_sub(270))], "odeme": {}, "nonce": 0, "zaman": i, "is": 1 });
            prev = crate::chain::block_hash(&b);
            b["hash"] = prev.clone().into();
            l.push((key(&prev).unwrap(), b));
        }
        l
    }
    /// A peer behind a line. `late`: one way; `rate`: bytes a second; `runs`: gives lists; `old`: does not know `most`; `lost`: which requests get no answer, `cut`:
    /// which get half of one; `endless`: each answer trickles and has no end. `page`: which get a page of something on the way instead. `carried`: bytes that came over the line, also those of answers that were lost later
    struct Line { blocks: HashMap<Hash, Value>, tip: (Hash, i64), late: Duration, rate: f64, runs: bool, old: bool, lost: Box<dyn Fn(usize) -> bool>, cut: Box<dyn Fn(usize) -> bool>, page: Box<dyn Fn(usize) -> bool>, endless: bool, asked: Cell<usize>, given: Cell<usize>, carried: Cell<usize> }
    fn line(c: &[(Hash, Value)], late_ms: u64, rate: usize) -> Line {
        Line { blocks: c.iter().cloned().collect(), tip: (c.last().unwrap().0, c.len() as i64), late: Duration::from_millis(late_ms), rate: rate as f64, runs: true, old: false, lost: Box::new(|_| false), cut: Box::new(|_| false), page: Box::new(|_| false), endless: false, asked: Cell::new(0), given: Cell::new(0), carried: Cell::new(0) }
    }
    fn limits(floor: i64, pin: Option<(i64, String, bool)>, bytes: usize) -> Limits { Limits { floor, pin, room: Box::new(move |_| Room { txs: 1, bytes: bytes as i64 }) } }
    /// The node, its clock, and its peers by name. `limit`: no trial takes longer. `comes`: blocks that somebody else brings at the n-th request
    struct World { start: Instant, now: Cell<Duration>, limit: Cell<Duration>, comes: RefCell<Option<(usize, Vec<Hash>)>>, chain: RefCell<HashMap<Hash, i64>>, path: RefCell<Vec<Hash>>, why: RefCell<HashMap<Hash, String>>, peers: BTreeMap<String, Line>, all: Mutex<Fetching>, said: RefCell<Vec<String>>, size: usize, floor: i64, pin: Option<(i64, String, bool)>, most_held: Cell<usize>, most_path: Cell<usize>, looked: Cell<usize> }
    fn world(peers: Vec<(&str, Line)>) -> World {
        World { start: Instant::now(), now: Cell::new(S(10_000)), limit: Cell::new(S(30_000)), comes: Default::default(), chain: RefCell::new(HashMap::from([(ROOT, 0)])), path: Default::default(), why: Default::default(), peers: peers.into_iter().map(|(n, l)| (n.to_string(), l)).collect(), all: Default::default(), said: Default::default(), size: 1_000_000, floor: 0, pin: None, most_held: Cell::new(0), most_path: Cell::new(0), looked: Cell::new(0) }
    }
    impl World {
        fn has(&self, h: &Hash) -> bool { self.chain.borrow().contains_key(h) }
        fn passed(&self) -> Duration { self.now.get() - S(10_000) }
        fn clear(&self) { self.all.lock().unwrap().clear(Way::now(&At(self, ""))); }
        fn kept(&self) -> usize { self.all.lock().unwrap().store.count() }
        /// one turn, as `start` does it. `with_text`: the named block has come with its name
        fn turn(&self, peer: &str) -> End { self.turn_with(peer, true) }
        fn turn_with(&self, peer: &str, with_text: bool) -> End {
            let (l, now) = (&self.peers[peer], Way::now(&At(self, peer)));
            let limits = limits(self.floor, self.pin.clone(), self.size);
            let b = &l.blocks[&l.tip.0];
            let (mut named, mut said) = (if with_text { came(b, &limits).ok().unwrap() } else { Named { hash: l.tip.0, height: l.tip.1, block: None } }, false);
            open(&mut self.all.lock().unwrap(), peer, &mut named, &limits, now);
            let end = turn(&At(self, peer), &self.all, peer, l.tip, &limits, &mut said);
            let t = close(&mut self.all.lock().unwrap(), peer, &end, Way::now(&At(self, peer)) - now, Way::now(&At(self, peer)), said);
            self.said.borrow_mut().extend(t);
            end
        }
        /// The peers name their tips, one every 2.5 s, until the one of `peer` is here
        fn until(&self, peer: &str, most: Duration) -> usize {
            self.limit.set(most * 2);
            let (names, mut i, mut turns) = (self.peers.keys().cloned().collect::<Vec<_>>(), 0, 0);
            while !self.has(&self.peers[peer].tip.0) {
                assert!(self.passed() < most, "{:?}: {:?}", self.passed(), self.said.borrow());
                self.now.set(self.now.get() + Duration::from_millis(2500));
                self.clear();
                let now = Way::now(&At(self, peer));
                let p = self.all.lock().unwrap().next_(false, &names, now, || { i += 1; Some(names[i % names.len()].clone()) }).unwrap();
                if self.has(&self.peers[&p].tip.0) || !self.all.lock().unwrap().lane.may(&p, now) { continue; }
                self.turn(&p);
                turns += 1;
            }
            turns
        }
    }
    struct At<'a>(&'a World, &'a str);
    impl Way for At<'_> {
        fn now(&self) -> Instant { self.0.start + self.0.now.get() }
        fn pause(&self, t: Duration) { self.0.now.set(self.0.now.get() + t); }
        fn holds(&self, n: usize) { self.0.most_path.set(self.0.most_path.get().max(n)); }
        fn known(&self, l: &[Hash]) -> Option<(usize, Option<i64>)> {
            // a turn that goes round without a request has no other bound here
            self.0.looked.set(self.0.looked.get() + 1);
            assert!(self.0.looked.get() < 100_000, "it goes round for ever: {:?}", self.0.said.borrow());
            l.iter().enumerate().find_map(|(i, h)| Some((i, Some(*self.0.chain.borrow().get(h)?))))
        }
        fn awaits_pin(&self) -> bool { self.0.pin.as_ref().map_or(false, |p| !self.0.has(&key(&p.1).unwrap())) }
        fn ask(&self, hash: &Hash, most: Option<usize>, block: usize) -> Option<Vec<u8>> {
            let l = &self.0.peers[self.1];
            // meanwhile the others name their tips
            { let mut a = self.0.all.lock().unwrap(); for (p, o) in &self.0.peers { if p != self.1 && !self.0.has(&o.tip.0) { a.lane.waits(p, Way::now(self)); } } self.0.most_held.set(self.0.most_held.get().max(a.store.bytes)); }
            l.asked.set(l.asked.get() + 1);
            assert!(l.asked.get() < 5_000 && l.given.get() < 50_000 && self.0.passed() < self.0.limit.get(), "it goes on for ever: {:?}", self.0.said.borrow());
            self.0.clear();
            if let Some((_, c)) = { let mut c = self.0.comes.borrow_mut(); if c.as_ref().map_or(false, |c| c.0 <= l.asked.get()) { c.take() } else { None } } { self.0.chain.borrow_mut().extend(c.into_iter().zip(1..)); }
            // the connection, the upgrade, the handshake and the request: four ways there and back
            self.pause(l.late * 8);
            let (step, limit) = measure(most.is_some(), block);
            if (l.lost)(l.asked.get()) { self.pause(step); return None; }
            let mut list = Vec::new();
            let (mut at, mut bytes) = (*hash, 0);
            while let Some(b) = l.blocks.get(&at).filter(|_| list.len() < most.map_or(1, |n| if l.old { RUN } else { n }) && bytes <= RUN_BYTES) { let t = b.to_string(); bytes += t.len(); list.push(t); let Some(p) = before(b) else { break }; at = p; }
            if list.is_empty() || most.is_some() && !l.runs { return None; }
            assert!(bytes <= limit + 65_536, "{bytes}");
            // the end of the answer moves on with what comes, but not beyond the time for one block (`Span::Grows`); and the sender has an end too
            let time = |bytes| crate::p2p::time_to_send(bytes, step * 2);
            let (takes, may) = (Duration::from_secs_f64(if l.endless { 1e6 } else { bytes as f64 / l.rate }), if l.endless { time(block) } else { time(bytes.min(block)).min(time_for_answer(bytes, S(60))) });
            self.pause(takes.min(may));
            l.carried.set(l.carried.get() + (takes.min(may).as_secs_f64() * l.rate) as usize);
            if takes > may { return None; }
            if (l.page)(l.asked.get()) { return Some(b"<html>please sign in</html>".to_vec()); }
            if (l.cut)(l.asked.get()) { let mut t = format!("[{}]", list.join(",")); if most.is_none() { t.remove(0); } t.truncate(t.len() / 2); return Some(t.into_bytes()); }
            l.given.set(l.given.get() + list.len());
            Some(if most.is_some() { format!("[{}]", list.join(",")) } else { list.remove(0) }.into_bytes())
        }
        fn leads_to_pin(&self, hash: &Hash) { self.0.path.borrow_mut().push(*hash); }
        fn add(&self, b: Value, _: bool) -> Option<String> {
            let h = key(b["hash"].as_str().unwrap()).unwrap();
            if let Some(w) = self.0.why.borrow().get(&h) { return Some(w.clone()); }
            if b["txler"][0] == "spoiled" { return Some("tx-sig".into()); }
            if self.0.has(&h) { return Some("exists".into()); }
            if !self.0.has(&before(&b).unwrap()) { return Some("unknown-parent".into()); }
            self.0.chain.borrow_mut().insert(h, height_of(&b).unwrap());
            None
        }
        fn say(&self, t: String) { self.0.said.borrow_mut().push(t); }
    }

    /// The only peer, on lines down to the slowest one, with blocks of any size: it always comes to its end, and hardly anything is sent twice
    #[test]
    fn the_only_peer_always_finishes() {
        for (n, size, late, rate) in [(2000, 400, 300, 9_000), (2000, 1_500, 300, 9_000), (1500, 2_000, 1000, 8_300), (300, 40_000, 1000, 8_300), (12, 950_000, 1000, 8_300), (3000, 1_000, 20, 1_000_000)] {
            let c = chain("a", n, size);
            let bytes: usize = c.iter().map(|b| b.1.to_string().len()).sum();
            let w = world(vec![("a", line(&c, late, rate))]);
            let least = S(bytes as u64 / rate as u64);
            let turns = w.until("a", least * 4 + S(600));
            let given = w.peers["a"].given.get();
            println!("{n} blocks of {size}, {late} ms, {rate} B/s: {:?}, the line alone {least:?}; {turns} turns, {given} blocks sent, {} requests, {} of {bytes} bytes", w.passed(), w.peers["a"].asked.get(), w.peers["a"].carried.get());
            assert!(w.peers["a"].carried.get() < bytes + bytes / 4 && given <= n + n / 10 && w.passed() < least * 2 + S(600), "{given}");
            assert_eq!(w.all.lock().unwrap().store.bytes, 0);
            assert_eq!(w.said.borrow().last().unwrap(), "the blocks of a are here; 0 blocks are kept");
        }
        // a few blocks are nothing to speak of
        let w = world(vec![("a", line(&chain("a", 9, 400), 300, 9_000))]);
        assert_eq!((w.turn("a"), w.said.borrow().len()), (End::Here, 0));
    }
    /// What one request says to the peer
    #[test]
    fn a_run_is_asked_for_with_its_number() {
        assert_eq!((address("http://a:1", "ab", Some(40)), address("http://a:1", "ab", None)), ("http://a:1/blocks/ab?most=40".into(), "http://a:1/block/ab".into()));
    }
    /// Something on the way answers instead of the peer (a line without encryption): nothing is lost, and the peer is not refused
    #[test]
    fn a_page_from_somebody_else_is_no_answer() {
        let c = chain("a", 3000, 1_000);
        let w = world(vec![("a", Line { page: Box::new(|i| i % 3 == 0), ..line(&c, 50, 100_000) })]);
        assert_eq!((w.turn("a"), w.peers["a"].given.get() <= 3000), (End::Here, true));
        let w = world(vec![("a", Line { page: Box::new(|i| i >= 14), ..line(&c, 50, 100_000) })]);
        assert_eq!(w.turn("a"), End::Broke);
        assert!(w.kept() > 1000 && w.said.borrow().last().unwrap().contains("broke off"), "{:?}", w.said.borrow());
    }
    /// It names a block and does not give it in its turn either: that is a miss (`Turns::asked`). Not if the block came, or is here from before
    #[test]
    fn a_turn_without_the_named_block_is_a_miss() {
        let c = chain("a", 30, 500);
        let gave = |w: &World| std::mem::take(&mut w.all.lock().unwrap().lane.gave).into_iter().map(|x| { assert_eq!((x.0.as_str(), x.1), ("a", hex::encode(c[29].0))); x.2.unwrap_or_default() }).collect::<Vec<_>>();
        let (no, yes) = (vec![String::new()], vec!["unknown-parent".to_string()]);
        let w = world(vec![("a", Line { lost: Box::new(|_| true), ..line(&c, 50, 100_000) })]);
        assert_eq!((w.turn_with("a", false), gave(&w)), (End::Broke, no.clone()));
        assert_eq!((w.turn("a"), gave(&w)), (End::Broke, vec![]));
        assert_eq!((w.turn_with("a", false), gave(&w)), (End::Broke, vec![]), "it is here");
        let w = world(vec![("a", Line { lost: Box::new(|i| i > 1), ..line(&c, 50, 100_000) })]);
        assert_eq!((w.turn_with("a", false), gave(&w)), (End::Broke, yes.clone()), "it came in the turn");
        let w = world(vec![("a", line(&c, 50, 100_000))]);
        assert_eq!((w.turn_with("a", false), gave(&w)), (End::Here, yes));
        // it came, and the node does not take it: why
        for why in ["time-ahead", "bad-pow"] {
            let w = world(vec![("a", line(&c, 50, 100_000))]);
            w.why.borrow_mut().insert(c[29].0, why.into());
            assert!(matches!(w.turn_with("a", false), End::Later(x) | End::Refused(x) if x == why) && gave(&w) == [why]);
        }
        // something else instead of it, and a height that ends the turn before anything is asked for
        let mut l = line(&c, 50, 100_000);
        l.blocks.insert(c[29].0, c[28].1.clone());
        let w = world(vec![("a", l)]);
        assert!(matches!(w.turn_with("a", false), End::Refused(_)) && gave(&w) == no);
        let mut w = world(vec![("a", line(&c, 50, 100_000))]);
        w.floor = 30;
        assert_eq!((w.turn_with("a", false), gave(&w)), (End::Floor, no));
    }
    /// A peer of before sends its 500 blocks whatever it is asked for
    #[test]
    fn a_peer_that_does_not_know_most_serves_a_catch_up() {
        for (n, size, late, rate, most) in [(5000, 1_000, 50, 1_000_000, 60), (5000, 400, 50, 125_000, 90), (1000, 40_000, 100, 1_000_000, 90), (400, 40_000, 300, 9_000, 4000)] {
            let c = chain("a", n, size);
            let w = world(vec![("a", Line { old: true, ..line(&c, late, rate) })]);
            w.until("a", S(most));
            println!("{n} blocks of {size}, {late} ms, {rate} B/s: {:?}, {} blocks sent", w.passed(), w.peers["a"].given.get());
            assert!(w.peers["a"].given.get() <= n + n / 10 + RUN);
        }
    }
    /// Answers that do not come, and a line that is gone for a while late in a long catch-up: what is there stays there
    #[test]
    fn a_break_costs_nothing_that_is_there() {
        let c = chain("a", 3000, 1_000);
        let w = world(vec![("a", Line { lost: Box::new(|i| i % 3 == 0), ..line(&c, 50, 100_000) })]);
        w.until("a", S(900));
        assert!(w.peers["a"].given.get() <= 3000);
        // from the 14th request on nothing comes, for ten requests
        let w = world(vec![("a", Line { lost: Box::new(|i| (14..24).contains(&i)), ..line(&c, 50, 100_000) })]);
        assert_eq!(w.turn("a"), End::Broke);
        let there = w.all.lock().unwrap().store.count();
        assert!(there > 1000, "{there}");
        assert!(w.said.borrow().last().unwrap().ends_with(&format!("{there} blocks are kept, and it is asked again after 5 s")), "{:?}", w.said.borrow());
        let given = w.peers["a"].given.get();
        w.until("a", S(600));
        assert!(w.peers["a"].given.get() - given <= 3000 - there + 1);
        // another peer goes on with what the first one brought
        let w = world(vec![("a", Line { lost: Box::new(|i| i >= 14), ..line(&c, 50, 100_000) }), ("b", line(&c, 50, 100_000))]);
        assert_eq!((w.turn("a"), w.turn("b")), (End::Broke, End::Here));
        assert!(w.peers["b"].given.get() <= 3000 - there + 1);
    }
    /// Three peers invent chains without an end, one block at a time and slowly. The honest one needs four times as long as alone, and a turn of each
    #[test]
    fn liars_cost_their_turns_and_no_more() {
        let c = chain("honest", 6000, 1_000);
        let alone = world(vec![("h", line(&c, 100, 9_000))]);
        alone.until("h", S(2000));
        let alone = alone.passed();
        let liars: Vec<_> = (0..3).map(|i| chain(&format!("l{i}"), 3000, 400)).collect();
        // the turns of the liars begin first
        let mut l: Vec<_> = ["a", "b", "c"].into_iter().zip(&liars).map(|(n, c)| (n, Line { runs: false, ..line(c, 350, 100_000) })).collect();
        l.push(("h", line(&c, 100, 9_000)));
        let w = world(l);
        w.until("h", S(20_000));
        println!("alone {alone:?}, beside three liars {:?}", w.passed());
        assert!(alone > TURN * 4 && w.passed() < alone * 4 + (TURN + S(60)) * 4, "alone {alone:?}, beside three liars {:?}", w.passed());
        assert!(liars.iter().all(|c| !w.has(&c[0].0)));
        assert!(w.said.borrow().iter().any(|t| t.starts_with("fetching from a pauses after 12") && t.contains("because another peer waits for its turn; ")), "{:?}", w.said.borrow());
        // nobody else waits: it goes on
        let w = world(vec![("h", line(&c, 100, 9_000))]);
        assert_eq!(w.turn("h"), End::Here);
    }
    /// Larger than all that may be kept: gone down once, then filled up from below
    #[test]
    fn a_chain_larger_than_the_store_comes_in_pieces() {
        let c = chain("a", 4000, 1_000);
        // 12,000 of them: the list of hashes is cut down to what is still here
        let long = chain("a", 12_000, 250);
        for (c, old, most, sent) in [(&c, false, 300_000, 8_000), (&c, true, 1_000_000, 12_000), (&long, false, 1_000_000, 26_000)] {
            let w = world(vec![("a", Line { old, ..line(c, 50, 1_000_000) })]);
            w.all.lock().unwrap().store = Store::with(most, 1000);
            w.until("a", S(600));
            println!("{} blocks sent, {} bytes held, {} hashes in the list", w.peers["a"].given.get(), w.most_held.get(), w.most_path.get());
            assert!(w.most_path.get() <= 11 * RUN && (c.len() < 12_000 || w.most_path.get() > 10 * RUN), "{}", w.most_path.get());
            assert!(w.peers["a"].given.get() <= sent && w.most_held.get() <= most && w.most_held.get() > most / 2);
            let a = w.all.lock().unwrap();
            assert_eq!((a.store.bytes, a.store.bodies.len(), a.store.marks.len(), a.store.owners.len()), (0, 0, 0, 0));
        }
    }
    /// Whoever brings most loses his own, and the marks have a bound too
    #[test]
    fn nobody_pushes_out_what_another_one_brought() {
        // what PROTOCOL.md promises
        let s = Store::new();
        assert!(s.most == 64 << 20 && s.marks_most * Store::MARK <= 4 << 20 && s.marks_most > 10_000);
        let (honest, liar) = (chain("h", 40, 1_000), chain("l", 3000, 1_000));
        let mut s = Store::with(100_000, 3);
        let put = |s: &mut Store, c: &[(Hash, Value)], by: &str| for (h, b) in c.iter().rev() { s.put(*h, height_of(b).unwrap(), before(b).unwrap(), b.to_string(), by, None); };
        put(&mut s, &honest[..30], "h");
        put(&mut s, &liar, "l");
        assert!(honest[..30].iter().all(|x| s.bodies.contains_key(&x.0)) && s.bytes <= 100_000 && s.marks.len() <= 3);
        // the lowest ones stay: with them the chain goes on
        assert!(s.bodies.contains_key(&liar[0].0) && !s.bodies.contains_key(&liar[2999].0));
        s.forget("l");
        assert_eq!((s.bodies.len(), s.marks.len()), (30, 0));
        // an hour after it had a turn or waited for one it goes
        let now = Instant::now();
        s.clear(now, |_| false);
        s.clear(now + S(3000), |p| p == "h");
        s.clear(now + S(6600), |_| false);
        assert_eq!(s.count(), 30);
        s.clear(now + S(6601), |_| false);
        assert_eq!((s.count(), s.bytes), (0, 0));
    }
    /// The store is full of what many others brought, each a little: the one who needs a block gets it all the same, and does not fetch it again and again
    #[test]
    fn the_block_that_just_came_stays() {
        let c = chain("h", 40, 5_000);
        let w = world(vec![("h", line(&c, 50, 1_000_000))]);
        let mut s = Store::with(20_000, 100);
        for i in 0..20 { let (h, b) = &chain(&format!("l{i}"), 1, 700)[0]; s.put(*h, 1, ROOT, b.to_string(), &format!("l{i}"), None); }
        w.all.lock().unwrap().store = s;
        w.limit.set(S(200));
        assert_eq!(w.turn("h"), End::Here);
        assert!(w.peers["h"].given.get() < 120, "{}", w.peers["h"].given.get());
        // of a few blocks only the highest quarter goes at once: the lowest ones are needed next
        let mut s = Store::with(60_000, 100);
        let few = chain("f", 30, 2_000);
        for (i, (h, b)) in few.iter().enumerate().rev() { s.put(*h, i as i64 + 1, few.get(i.wrapping_sub(1)).map_or(ROOT, |x| x.0), b.to_string(), "f", None); }
        assert!(s.bytes > 40_000 && s.bodies.contains_key(&few[0].0) && s.bodies.contains_key(&few[9].0), "{} bytes, {} blocks", s.bytes, s.count());
        // the highest ones go down to it, on another branch than most: it stays
        let mut s = Store::with(0, 100);
        let (low, high) = (chain("low", 8, 2_000), chain("high", 2, 100));
        for (i, (h, b)) in low.iter().enumerate() { s.most = usize::MAX; s.put(*h, i as i64 + 1, ROOT, b.to_string(), "h", None); }
        s.put(high[1].0, 20, high[0].0, high[1].1.to_string(), "h", None);
        s.most = s.bytes;
        s.put(high[0].0, 19, ROOT, high[0].1.to_string(), "h", None);
        assert!(s.bodies.contains_key(&high[0].0) && !s.bodies.contains_key(&high[1].0));
        // one block that is larger than everything
        let mut s = Store::with(1_000, 100);
        s.put(c[0].0, 1, ROOT, c[0].1.to_string(), "h", None);
        assert_eq!(s.count(), 1);
    }
    /// Many may wait before it: its blocks stay as long as it waits, and an hour longer
    #[test]
    fn what_was_brought_stays_as_long_as_its_peer_waits() {
        let (c, now) = (chain("a", 1, 500), Instant::now());
        let mut f = Fetching::default();
        f.store.put(c[0].0, 1, ROOT, c[0].1.to_string(), "a", None);
        for i in 0..=90 { let t = now + S(120 * i); f.lane.waits("a", t); f.clear(t); }
        f.clear(now + S(120 * 90 + 3600));
        assert_eq!(f.store.count(), 1);
        f.clear(now + S(120 * 90 + 3600 + 300));
        assert_eq!(f.store.count(), 0);
    }
    /// A turn of more than an hour, and then the turn of another peer: what the first one brought is still there. An hour later it is not
    #[test]
    fn a_turn_of_more_than_an_hour_loses_nothing() {
        let (a, b) = (chain("a", 120, 500), chain("b", 120, 500));
        let slow = |c, lost| Line { runs: false, lost: Box::new(move |i| i >= lost), ..line(c, 5_000, 9_000) };
        let w = world(vec![("a", slow(&a, 115)), ("b", slow(&b, 1000))]);
        // nobody else waits
        w.chain.borrow_mut().insert(b[119].0, 120);
        assert_eq!(w.turn("a"), End::Broke);
        let kept = w.kept();
        assert!(w.passed() > S(4000) && kept > 90, "{:?}, {kept}", w.passed());
        w.chain.borrow_mut().remove(&b[119].0);
        w.chain.borrow_mut().insert(a[119].0, 120);
        // that turn takes longer than an hour too, and "a" has none and does not wait
        assert_eq!(w.turn("b"), End::Here);
        assert!(w.passed() > S(8000));
        assert_eq!(w.kept(), 0);
        // it waits
        let w = world(vec![("a", slow(&a, 115)), ("b", slow(&b, 1000))]);
        w.chain.borrow_mut().insert(b[119].0, 120);
        assert_eq!(w.turn("a"), End::Broke);
        w.clear();
        assert_eq!(w.kept(), kept);
        w.chain.borrow_mut().remove(&b[119].0);
        w.now.set(w.now.get() + S(6));
        assert_eq!(w.turn("b"), End::Over);
        assert!(w.all.lock().unwrap().store.owners[&*Arc::<str>::from("a")].bodies.len() == kept);
    }
    /// Two liars that come back under a new name after each turn: whoever waits is behind those only that waited before
    #[test]
    fn a_new_name_does_not_go_first() {
        let (mut l, mut now) = (Lane::default(), Instant::now());
        for i in 0..20 {
            let names = [format!("a{i}"), format!("b{i}"), "h".to_string()];
            // the honest one comes in the third round. Those who came at the same time may go before it, the later ones not; and after its turn it is behind them
            for p in &names[..if i < 3 { 2 } else { 3 }] { l.waits(p, now); }
            let p = l.next_(&names, now).unwrap();
            assert_eq!(p == "h", i >= 4 && i % 2 == 0, "{i}: {p}");
            now += TURN;
            if p == "h" { l.turns.insert(p.clone(), now); l.waiting.remove(&p); }
        }
        // also if it never had one
        let mut l = Lane::default();
        l.waits("h", now);
        for i in 0..3 { l.waits(&format!("a{i}"), now + S(1)); }
        assert!(!l.may("a0", now + S(2)) && !l.may("new", now + S(2)) && l.may("h", now + S(2)));
        // it left the list, and comes back: its rest goes on, and its place is the last one
        l.rest("a0", Some(S(100)), true, now);
        assert_eq!(l.next_(&["h", "a1"].map(String::from), now + S(3)), Some("h".into()));
        assert!(l.rests("a0", now + S(99)) && !l.turns.contains_key("a0"));
    }
    /// Between the choice of the next one and the beginning of its turn it is asked for its tip: nobody takes the turn meanwhile
    #[test]
    fn nobody_takes_the_turn_of_the_next_one() {
        let (mut l, now) = (Lane::default(), Instant::now());
        let peers = ["a", "b"].map(String::from);
        l.waits("a", now);
        l.waits("b", now + S(1));
        assert_eq!(l.next_(&peers, now + S(2)), Some("a".into()));
        assert!(l.is_waiting("a", now + S(2)) && !l.may("b", now + S(2)) && l.may("a", now + S(2)));
        // it did not come to its turn
        assert_eq!(l.next_(&peers, now + S(5)), Some("b".into()));
        assert!(!l.is_waiting("a", now + S(5)));
        // it came too late, and waits again
        l.waits("b", now + S(6));
        assert_eq!(l.next_(&peers, now + S(7)), Some("b".into()));
        // another one has the turn when this one is ready for it
        let (main_, _events) = mpsc::channel();
        let all = Arc::new(Mutex::new(Fetching::default()));
        for named in [false, true] {
            start(main_.clone(), Arc::new(AtomicBool::new(true)), all.clone(), "a".into(), Err(("ab".repeat(32), 5)), named, limits(0, None, 1000));
            assert_eq!(all.lock().unwrap().lane.is_waiting("a", Instant::now()), named);
        }
    }
    /// An answer that trickles and has no end takes one time, not one for each repetition
    #[test]
    fn a_peer_that_trickles_has_one_turn_like_the_others() {
        let (c, d) = (chain("a", 400, 1_000), chain("h", 400, 1_000));
        let w = world(vec![("a", Line { endless: true, ..line(&c, 100, 9_000) }), ("h", line(&d, 100, 100_000))]);
        assert_eq!(w.turn("a"), End::Over);
        assert!(w.passed() < TURN + S(130), "{:?}", w.passed());
        // with a run at the end of the turn
        let w = world(vec![("a", Line { lost: Box::new(|i| i == 0), ..line(&c, 100, 9_000) }), ("h", line(&d, 100, 100_000))]);
        w.all.lock().unwrap().lane.paces.entry("a".into()).or_default().n = 2;
        assert!(matches!(w.turn("a"), End::Here | End::Over) && w.passed() < TURN + S(170), "{:?}", w.passed());
    }
    /// An answer that ends in the middle is no lie: nothing is forgotten, and what came before the cut is used
    #[test]
    fn an_answer_that_was_cut_off_is_no_lie() {
        let c = chain("a", 300, 1_000);
        let w = world(vec![("a", Line { cut: Box::new(|i| i > 5), ..line(&c, 50, 100_000) })]);
        assert_eq!((w.turn("a"), w.kept()), (End::Broke, 6));
        let w = world(vec![("a", Line { cut: Box::new(|i| i % 2 == 0 && i > 10), ..line(&c, 50, 100_000) })]);
        w.until("a", S(300));
        assert!(w.peers["a"].asked.get() < 60);
    }
    /// The blocks say other heights than they have: found out where they meet our chain
    #[test]
    fn heights_that_are_not_true_are_refused() {
        let mut c = Vec::new();
        let mut prev = hex::encode(ROOT);
        for i in 101..=150 {
            let mut b = json!({ "yukseklik": i, "onceki": prev, "kazan": "x", "zorluk": 8, "txler": [], "odeme": {}, "nonce": 0, "zaman": i, "is": 1 });
            prev = crate::chain::block_hash(&b);
            b["hash"] = prev.clone().into();
            c.push((key(&prev).unwrap(), b));
        }
        let w = world(vec![("a", Line { tip: (c[49].0, 150), ..line(&c, 50, 100_000) })]);
        assert_eq!((w.turn("a"), w.kept(), w.chain.borrow().len()), (End::Refused("height".into()), 0, 1));
        assert!(before(&json!({ "onceki": "0" })).is_none() && before(&json!({ "onceki": hex::encode(ROOT) })) == Some(ROOT));
    }
    /// The hash covers only the signature of a transaction. A copy with another transaction under the same signature does not cost the honest peer its chain
    #[test]
    fn a_spoiled_copy_is_fetched_again_from_the_peer_whose_chain_it_is() {
        let c = chain("a", 600, 500);
        let mut spoiled = c.clone();
        for x in &mut spoiled[..300] { x.1["txler"][0] = json!("spoiled"); }
        let w = world(vec![("l", line(&spoiled, 50, 100_000)), ("h", line(&c, 50, 100_000))]);
        for (h, b) in &spoiled { w.all.lock().unwrap().store.put(*h, height_of(b).unwrap(), before(b).unwrap(), b.to_string(), "l", None); }
        assert_eq!(w.turn("h"), End::Here);
        assert!(w.all.lock().unwrap().lane.rests("l", Way::now(&At(&w, "h")) + S(500)));
        assert!(w.said.borrow().iter().any(|t| t.starts_with("a block that l had sent for the chain of h is bad")));
        // by itself it is refused
        let w = world(vec![("l", line(&spoiled, 50, 100_000))]);
        assert_eq!(w.turn("l"), End::Refused("tx-sig".into()));
        assert_eq!((w.all.lock().unwrap().store.count(), w.said.borrow().last().unwrap().as_str()), (0, "the chain of l is refused (tx-sig): what it sent is dropped, 0 blocks of others are kept, and it is not asked for blocks for 5 s"));
    }
    /// A block that is too large, and one that is not the one that was asked for
    #[test]
    fn a_bad_block_ends_the_turn() {
        let mut c = chain("a", 100, 500);
        assert_eq!(came(&c[99].1, &limits(0, None, 400)).err(), Some("too-large"));
        // its newest block is small, the one below it is not
        let mut tip = json!({ "yukseklik": 101, "onceki": hex::encode(c[99].0), "kazan": "a", "zorluk": 8, "txler": [], "odeme": {}, "nonce": 0, "zaman": 101, "is": 1 });
        let hash = crate::chain::block_hash(&tip);
        tip["hash"] = hash.clone().into();
        let w = World { size: 400, ..world(vec![("a", line(&[&c[..], &[(key(&hash).unwrap(), tip)]].concat(), 50, 100_000))]) };
        assert!(matches!(w.turn("a"), End::Refused(why) if why.ends_with(": too-large")) && w.kept() == 0 && w.peers["a"].given.get() > 0);
        for i in [95, 50] {
            let right = std::mem::replace(&mut c[i].1["nonce"], json!(7));
            let w = world(vec![("a", line(&c, 50, 100_000))]);
            assert!(matches!(w.turn("a"), End::Refused(why) if why.ends_with(": hash")), "{i}");
            c[i].1["nonce"] = right;
        }
        // what the node says to a block: refused, or not now
        for (why, end, kept) in [("bad-pow", End::Refused("bad-pow".into()), 0), ("time-ahead", End::Later("time-ahead".into()), 51)] {
            let w = world(vec![("a", line(&c, 50, 100_000))]);
            w.why.borrow_mut().insert(c[49].0, why.into());
            assert_eq!(w.turn("a"), end);
            assert_eq!((w.all.lock().unwrap().store.count(), w.has(&c[48].0), w.has(&c[49].0)), (kept, true, false));
            if kept > 0 { assert_eq!(w.said.borrow().last().unwrap(), "the chain of a cannot be taken now (time-ahead); 51 blocks are kept, and it is asked again after 5 s"); }
        }
    }
    /// A block with a wrong form costs no hash, whether it was asked for or came with its name, and nothing of it is kept
    #[test]
    fn a_block_with_a_wrong_form_is_refused_before_it_is_hashed() {
        use crate::chain::tests::{changed, hashes, wrong_forms};
        let c = chain("a", 5, 500);
        let good = &c[4].1;
        let mut l: Vec<(&str, Value, u64)> = wrong_forms(good).into_iter().map(|(why, b)| (why, b, 0)).collect();
        l.push(("too-large", changed(good, |b| { b.insert("txler".into(), json!([1, 2])); }), 0));
        l.push(("too-large", changed(good, |b| { b.insert("txler".into(), json!(["x".repeat(2000)])); }), 0));
        l.push(("unknown-parent", changed(good, |b| { b.insert("onceki".into(), json!("0")); }), 1));
        let mut false_hash = good.clone();
        false_hash["hash"] = json!("ab".repeat(32));
        l.push(("hash", false_hash, 1));
        for (why, b, n) in l {
            let tip = key(b["hash"].as_str().unwrap()).unwrap();
            // only its name is known, and the peer is asked for it
            let w = world(vec![("a", line(&[(tip, b.clone())], 50, 100_000))]);
            assert_eq!(hashes(|| fetch(&At(&w, "a"), &w.all, "a", Way::now(&At(&w, "a")), (tip, 5), false, 0, &limits(0, None, 1000), None)), (Some(End::Refused(format!("an answer without the right block: {why}"))), n), "{b}");
            assert_eq!(w.kept(), 0);
            // it came with its name
            for named in [true, false] {
                let ((main_, events), all) = (mpsc::channel(), Arc::new(Mutex::new(Fetching::default())));
                assert_eq!(hashes(|| start(main_, Arc::new(AtomicBool::new(false)), all.clone(), "a".into(), Ok(b.clone()), named, limits(0, None, 1000))).1, n, "{b}");
                let said: Vec<String> = events.try_iter().map(|e| match e { Event::Say(t) => t, _ => panic!("the node is asked for something") }).collect();
                assert_eq!(said.len(), usize::from(named));
                assert!(said.iter().all(|t| t.starts_with(&format!("the block that a names is refused ({why})"))), "{said:?}");
                assert!(all.lock().unwrap().store.count() == 0 && !all.lock().unwrap().has(b["hash"].as_str().unwrap()));
            }
        }
    }
    /// The entry checkpoint: another chain is left as soon as it has another block at that height, and of the right one nothing is taken before it is recognised,
    /// also if its text had to be dropped meanwhile
    #[test]
    fn the_checkpoint_is_looked_for_on_the_way() {
        let (c, other) = (chain("a", 1000, 1_000), chain("b", 1000, 1_000));
        let pin = |x: &(Hash, Value), reached| Some((height_of(&x.1).unwrap(), hex::encode(x.0), reached));
        for most in [64 << 20, 200_000] {
            let w = World { pin: pin(&c[600], false), ..world(vec![("a", line(&c, 50, 1_000_000)), ("b", line(&other, 50, 1_000_000))]) };
            w.all.lock().unwrap().store = Store::with(most, 1000);
            assert_eq!(w.turn("b"), End::OtherChain);
            assert!(w.chain.borrow().len() == 1 && w.peers["b"].given.get() < 1000 - 1, "{}, {}", w.chain.borrow().len(), w.peers["b"].given.get());
            assert_eq!(w.kept(), 0);
            assert_eq!(w.turn("a"), End::Here);
            assert_eq!(w.path.borrow().len(), 601);
        }
        // too short to contain it
        let w = World { pin: pin(&c[600], false), ..world(vec![("a", line(&c[..500], 50, 1_000_000))]) };
        assert_eq!((w.turn("a"), w.chain.borrow().len()), (End::OtherChain, 1));
        // somebody else brings it while this one is on its way down: then it follows on ours above that height, and is followed no further
        let w = World { pin: pin(&c[600], false), ..world(vec![("a", line(&c, 50, 1_000_000))]) };
        *w.comes.borrow_mut() = Some((11, c[..700].iter().map(|x| x.0).collect()));
        assert_eq!((w.turn("a"), w.path.borrow().len()), (End::Here, 0));
        // ours has it, and this one leaves it below
        let w = World { pin: pin(&c[600], true), ..world(vec![("b", line(&other, 50, 1_000_000))]) };
        assert_eq!(w.turn("b"), End::OtherChain);
        assert!(w.peers["b"].given.get() < 950);
        assert_eq!(w.said.borrow().last().unwrap().split(':').next(), Some("the chain of b does not contain the entry checkpoint"));
    }
    /// A chain that leaves ours further below than this node may go back is given up as soon as that is seen
    #[test]
    fn a_chain_that_parts_too_far_below_is_not_fetched_to_its_end() {
        let c = chain("a", 2000, 500);
        let w = World { floor: 1500, ..world(vec![("a", line(&c, 50, 1_000_000))]) };
        assert_eq!(w.turn("a"), End::Floor);
        assert!((490..=1010).contains(&w.peers["a"].given.get()) && w.chain.borrow().len() == 1, "{}", w.peers["a"].given.get());
        assert!(w.said.borrow().last().unwrap().starts_with("the chain of a parts from ours too far below; "));
    }
    /// A break costs 5 seconds, a chain that is refused as long as its turn took: both while another peer waits
    #[test]
    fn a_break_is_no_lie() {
        let c = chain("a", 3000, 1_000);
        let (d, now) = (chain("b", 10, 500), |w: &World| Way::now(&At(w, "a")));
        let w = world(vec![("a", Line { lost: Box::new(|i| i >= 14), ..line(&c, 50, 20_000) }), ("b", line(&d, 50, 100_000))]);
        assert_eq!(w.turn("a"), End::Broke);
        let rests = |w: &World, s| w.all.lock().unwrap().lane.rests("a", now(w) + S(s));
        assert!(w.passed() > S(20) && rests(&w, 4) && !rests(&w, 5), "{:?}", w.passed());
        let mut bad = c.clone();
        bad[2500].1["nonce"] = json!(7);
        let w = world(vec![("a", line(&bad, 50, 20_000)), ("b", line(&d, 50, 100_000))]);
        assert!(matches!(w.turn("a"), End::Refused(_)));
        let took = w.passed().as_secs();
        assert!(took > 10 && rests(&w, took - 1) && !rests(&w, took + 1), "{took}");
        // our clock is behind: that says nothing about the peer
        let w = world(vec![("a", line(&c, 50, 40_000)), ("b", line(&d, 50, 100_000))]);
        w.why.borrow_mut().insert(c[2990].0, "time-ahead".into());
        assert_eq!(w.turn("a"), End::Later("time-ahead".into()));
        assert!(w.passed() > S(20) && rests(&w, 4) && !rests(&w, 5), "{:?}", w.passed());
    }
    /// A mark never covers the height of the entry checkpoint: only its first block can be compared
    #[test]
    fn the_height_of_the_checkpoint_stays_visible() {
        let c = chain("a", 1000, 1_000);
        let mut s = Store::with(200_000, 1000);
        for (h, b) in c.iter().rev() { s.put(*h, height_of(b).unwrap(), before(b).unwrap(), b.to_string(), "a", Some(601)); }
        assert!(s.marks.len() > 1 && !s.bodies.contains_key(&c[600].0) && s.marks.values().any(|m| m.height == 601), "{}", s.marks.len());
        assert!(s.marks.values().all(|m| m.height == 601 || !(m.lowest..=m.height).contains(&601)));
    }
    #[test]
    fn who_comes_next_and_how_long_somebody_rests() {
        let (mut l, now) = (Lane::default(), Instant::now() + S(10));
        let peers = ["a", "b", "c"].map(String::from);
        for p in &peers { l.waits(p, now); }
        l.turns.insert("a".into(), now + S(5));
        l.turns.insert("b".into(), now + S(1));
        assert!(!l.may("a", now) && l.may("c", now));
        assert_eq!([0; 4].map(|_| l.next_(&peers, now)), [Some("c".into()), Some("b".into()), Some("a".into()), None]);
        l.waits("a", now);
        assert!(l.next_(&peers, now + S(300)).is_none() && l.next_(&peers[1..], now).is_none());
        // the only one that could be asked never rests long
        assert_eq!(l.rest("a", Some(S(900)), false, now), SHORT);
        l.waits("b", now);
        assert_eq!((l.rest("a", Some(S(900)), false, now), l.rest("a", Some(S(100)), false, now), l.rest("a", None, false, now)), (LONG, S(100), SHORT));
        // who waits is asked before the usual round, unless somebody has a turn; and a block that is none costs the place in front
        let mut f = Fetching::default();
        let peers = ["a", "b"].map(String::from);
        for (i, p) in peers.iter().enumerate() { f.lane.waits(p, now + S(i as u64)); }
        let next = |f: &mut Fetching, busy| f.next_(busy, &peers, now + S(2), || Some("usual".into())).unwrap();
        assert_eq!((next(&mut f, true).as_str(), next(&mut f, false).as_str()), ("usual", "a"));
        assert_eq!(unusable(&mut f, "a", "format", now + S(2)), "the block that a names is refused (format): it is not asked for blocks for 5 s");
        f.lane.waits("b", now + S(3));
        f.lane.rest("c", Some(S(600)), true, now);
        assert!(unusable(&mut f, "c", "format", now + S(9)).ends_with("591 s") && f.lane.rests("c", now + S(599)) && !f.lane.rests("c", now + S(600)));
        assert!(f.lane.rests("a", now + S(6)) && !f.lane.may("a", now + S(8)) && f.lane.may("b", now + S(8)));
        l.waits("a", now);
        assert!(!l.may("a", now) && !l.waiting.contains_key("a") && l.rests("a", now + S(4)) && !l.rests("a", now + S(5)));
    }
    #[test]
    fn how_many_blocks_are_asked_for_at_once() {
        // a peer puts the 4 MB of a run together before the first byte leaves; from a slow disk that takes seconds, and one block does not
        assert!(measure(true, 1_000_000).0 >= S(15) && measure(false, 1_000_000).0 <= S(5));
        let mut p = Pace::default();
        p.came(true, 100, S(5));
        assert_eq!(p.n, 400);
        p.came(true, 400, S(80));
        assert_eq!(p.n, 100);
        p.came(true, 100, Duration::ZERO);
        assert_eq!(p.n, 400);
        p.lost();
        assert!(p.n == 200 && p.runs());
        // two in a row: 100 blocks one by one, and after the next loss 200; a run that comes makes it 100 again
        let singles = |p: &mut Pace| { let mut n = 0; while !p.runs() { p.came(false, 1, S(1)); n += 1; } n };
        p.lost();
        assert_eq!(singles(&mut p), 100);
        p.lost();
        assert_eq!(singles(&mut p), 200);
        p.came(true, 10, S(1));
        p.lost();
        assert!(p.runs());
        p.lost();
        assert_eq!(singles(&mut p), 100);
        for _ in 0..20 { p.lost(); }
        assert_eq!(singles(&mut p), 8 * RUN);
        // blocks that take long: never below two, or it would stay with one for ever
        p.came(true, 1, S(100));
        assert!(p.n == 2 && p.runs());
        p.came(true, 2, S(1));
        assert_eq!(p.n, 8);
        // the speed of single blocks says how large the first run may be
        let mut p = Pace::default();
        for _ in 0..10 { p.came(false, 1, S(5)); }
        assert_eq!(p.n, 4);
    }
}
