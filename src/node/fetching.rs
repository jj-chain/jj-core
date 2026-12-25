//! Fetching the blocks that this node lacks. PROTOCOL.md, "Fetching missing blocks".
//!
//! A peer names a tip, and this node goes down from it until a block follows on one that it has. Only then can anything be checked, so an invented chain looks like a
//! real one until its end. Nobody is judged by his pace: peers fetch in turns (`Lane`), and what came is kept (`Store`), so a turn can end at any time and nothing
//! is lost. An honest peer beside k others that invent chains needs about k + 1 times as long, however long those chains are.
use super::peer_http::peer_bytes;
use super::*;
use std::collections::BTreeSet;

type Hash = [u8; 32];
fn key(h: &str) -> Option<Hash> { if !lower_hex(h, 64) { return None; } hex::decode(h).ok()?.try_into().ok() }
/// What the first block of a network without a name follows on: "0"
const ZERO: Hash = [0; 32];
fn before(b: &Value) -> Option<Hash> { match b["onceki"].as_str()? { "0" => Some(ZERO), h => key(h) } }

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
/// What was fetched is kept for so long after the peer's last turn
const KEPT: Duration = Duration::from_secs(3600);

// ---------------------------------------------------------------- what is kept
struct Body { height: i64, prev: Hash, text: Box<str>, by: Arc<str> }
/// Stands for blocks whose text was dropped, from this one down to `lowest`: the next one below them is `below`
struct Mark { height: i64, lowest: i64, below: Hash, by: Arc<str> }
#[derive(Default)]
struct Owner { bodies: BTreeSet<(i64, Hash)>, bytes: usize, marks: BTreeSet<(i64, Hash)>, turn: Option<Instant> }
/// Blocks that have been fetched and are not in the chain yet: each has the hash that it was asked for, more is not known of it. They are found by their hash, so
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
        while self.bytes > self.most && !self.bodies.is_empty() { self.thin(alone); }
    }
    fn take(&mut self, h: &Hash) -> Option<Body> {
        let b = self.bodies.remove(h)?;
        let size = b.text.len() + Store::EACH;
        self.bytes -= size;
        if let Some(o) = self.owners.get_mut(&b.by) { o.bodies.remove(&(b.height, *h)); o.bytes -= size; }
        Some(b)
    }
    fn unmark(&mut self, h: &Hash) { if let Some(m) = self.marks.remove(h) { if let Some(o) = self.owners.get_mut(&m.by) { o.marks.remove(&(m.height, *h)); } } }
    /// The highest blocks of whoever holds most, as many as come in one answer, become a mark. Never more than a quarter of his: the lowest ones are needed next
    fn thin(&mut self, alone: Option<i64>) {
        let Some((by, o)) = self.owners.iter().max_by_key(|x| x.1.bytes) else { return };
        let (by, Some(&(height, top))) = (by.clone(), o.bodies.last()) else { return };
        let room = RUN_BYTES.min(o.bytes / 4);
        let (mut at, mut lowest, mut bytes, mut n) = (top, height, 0, 0);
        while let Some(b) = self.bodies.get(&at).filter(|b| b.by == by && n < RUN && (n == 0 || bytes + b.text.len() <= room && alone != Some(b.height))) {
            (n, bytes, lowest) = (n + 1, bytes + b.text.len(), b.height);
            let prev = b.prev;
            self.take(&at);
            at = prev;
        }
        self.owners.entry(by.clone()).or_default().marks.insert((height, top));
        self.marks.insert(top, Mark { height, lowest, below: at, by });
        while self.marks.len() > self.marks_most {
            let Some(h) = self.owners.values().max_by_key(|o| o.marks.len()).and_then(|o| o.marks.last()).map(|x| x.1) else { return };
            self.unmark(&h);
        }
    }
    fn forget(&mut self, by: &str) {
        let Some(o) = self.owners.remove(by) else { return };
        for (_, h) in o.bodies { if let Some(b) = self.bodies.remove(&h) { self.bytes -= b.text.len() + Store::EACH; } }
        for (_, h) in o.marks { self.marks.remove(&h); }
    }
    /// The turn of `by` begins: what nobody has used for an hour goes
    fn used(&mut self, by: &str, now: Instant) {
        let old: Vec<Arc<str>> = self.owners.iter().filter(|(p, o)| &***p != by && o.turn.map_or(true, |t| now.saturating_duration_since(t) > KEPT)).map(|x| x.0.clone()).collect();
        for p in old { self.forget(&p); }
        self.owners.entry(by.into()).or_default().turn = Some(now);
    }
    fn count(&self) -> usize { self.bodies.len() }
}

// ---------------------------------------------------------------- whose turn it is
/// How much is asked for at once: so much that an answer takes about 20 s, at most 500 blocks. A peer of before does not know `most` and sends its 500; if two answers
/// in a row do not arrive, the blocks come one by one for a while, which every peer can do
struct Pace { n: usize, failed: usize, singles: Option<Instant> }
impl Default for Pace { fn default() -> Pace { Pace { n: 100, failed: 0, singles: None } } }
impl Pace {
    fn runs(&self, now: Instant) -> bool { self.n > 1 && !later(self.singles, now) }
    fn came(&mut self, blocks: usize, took: Duration) {
        self.failed = 0;
        let fits = (blocks as f64 * ANSWER.as_secs_f64() / took.as_secs_f64().max(0.001)) as usize;
        self.n = fits.clamp(1, (self.n.max(blocks) * 4).min(RUN));
    }
    fn lost(&mut self, now: Instant) {
        (self.n, self.failed) = ((self.n / 2).max(2), self.failed + 1);
        if self.failed >= 2 { (self.failed, self.singles) = (0, Some(now + LONG)); }
    }
}
/// `waiting`: peers that named a block we do not have while another one was asked for its chain, and when. `turns`: when each had its last one
#[derive(Default)]
pub(super) struct Lane { waiting: HashMap<String, Instant>, turns: HashMap<String, Instant>, resting: HashMap<String, Instant>, paces: HashMap<String, Pace> }
impl Lane {
    /// So long a name counts. The tips of all peers are asked for in this time
    const NAMED: Duration = Duration::from_secs(300);
    /// This peer names a block that we do not have, but another one has its turn
    pub(super) fn waits(&mut self, peer: &str, now: Instant) { if !self.rests(peer, now) { self.waiting.insert(peer.into(), now); } }
    /// Not before somebody who has waited longer; then it waits too
    fn may(&mut self, peer: &str, now: Instant) -> bool {
        if self.rests(peer, now) { return false; }
        let own = self.turns.get(peer);
        let first = !self.waiting.keys().any(|p| p != peer && self.turns.get(p) < own && !self.rests(p, now));
        if !first { self.waits(peer, now); }
        first
    }
    pub(super) fn rests(&self, peer: &str, now: Instant) -> bool { later(self.resting.get(peer).copied(), now) }
    /// Who has waited longest since its last turn, or had none
    pub(super) fn next_(&mut self, peers: &[String], now: Instant) -> Option<String> {
        for l in [&mut self.turns, &mut self.resting] { l.retain(|p, _| peers.contains(p)); }
        self.paces.retain(|p, _| peers.contains(p));
        self.waiting.retain(|p, t| peers.contains(p) && now.saturating_duration_since(*t) < Lane::NAMED);
        let p = self.waiting.keys().filter(|p| !self.rests(p, now)).min_by_key(|p| (self.turns.get(*p), p.to_string()))?.clone();
        self.waiting.remove(&p);
        Some(p)
    }
    fn other(&self, peer: &str, now: Instant) -> bool { self.waiting.iter().any(|(p, t)| p != peer && !self.rests(p, now) && now.saturating_duration_since(*t) < Lane::NAMED) }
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

// ---------------------------------------------------------------- one turn
/// What the node says at the beginning of a turn
pub(super) struct Limits {
    /// not below this: the pruned state or finality. If the chain does not meet ours above it, it cannot be taken this way
    pub(super) floor: i64,
    /// the entry checkpoint, and whether our chain has it
    pub(super) pin: Option<(i64, String, bool)>,
    /// how large may a block be
    pub(super) size: Box<dyn Fn(i64) -> usize + Send>,
}
/// The node, the peer and the clock. A trait, so that the tests need no network and no time
trait Way {
    fn now(&self) -> Instant;
    fn pause(&self, time: Duration);
    /// the first of these blocks that a block can follow on
    fn known(&self, l: &[Hash]) -> Option<usize>;
    /// The answer of the peer: with `most` a list of so many blocks from this one down, without it one block. `block`: how large one may be
    fn ask(&self, hash: &Hash, most: Option<usize>, block: usize) -> Option<Vec<u8>>;
    /// this block belongs below the entry checkpoint, or is it
    fn leads_to_pin(&self, hash: &Hash);
    /// hands a block to the node; None: taken
    fn add(&self, block: Value, tip: bool) -> Option<String>;
    fn say(&self, text: String);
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
fn turn(w: &dyn Way, all: &Mutex<Fetching>, peer: &str, tip: (Hash, i64), limits: &Limits) -> End {
    let begin = w.now();
    let store = || all.lock().unwrap();
    let alone = limits.pin.as_ref().filter(|p| !p.2).map(|p| p.0);
    let pin = limits.pin.as_ref().and_then(|p| Some((p.0, key(&p.1)?)));
    // from the tip down: what stands between it and the block that is looked for. The blocks and marks themselves are in the store
    let (mut path, mut want, mut height): (Vec<Hash>, Hash, i64) = (Vec::new(), tip.0, tip.1);
    let (mut has_pin, mut said, mut handed) = (alone.is_none(), false, false);
    // `many`: more than a few blocks are missing; `ground`: the height of the highest block of this chain that the node has, as far as it is known
    let (mut many, mut ground) = (false, limits.floor);
    loop {
        // down, through what is there already
        let base = loop {
            let mut l = vec![(want, height)];
            { let s = store(); while let Some((_, lowest, below)) = s.store.step(&l.last().unwrap().0).filter(|_| l.len() < RUN) { l.push((below, lowest - 1)); } }
            let first = w.known(&l.iter().map(|x| x.0).collect::<Vec<_>>());
            for (h, y) in &l[..first.unwrap_or(l.len())] {
                (want, height) = (*h, *y);
                // our chain has the entry checkpoint and this one leaves it below: nothing of it could be taken
                if limits.pin.as_ref().map_or(false, |p| p.2 && height <= p.0) { return End::OtherChain; }
                if height <= limits.floor { return End::Floor; }
                if let (Some((at, hash)), Some(_)) = (&pin, alone) { if *at == height { if *hash != want { return End::OtherChain; } has_pin = true; } }
                let s = store();
                if s.store.has(&want) { path.push(want); many |= path.len() >= SINGLES || s.store.marks.contains_key(&want); }
            }
            if let Some(i) = first { ground = l[i].1; break l[i].0; }
            if store().store.has(&want) { continue; }
            // it is not there: fetch it, and what is below it
            if let Some(end) = fetch(w, all, peer, begin, (want, height), many, ground, limits, alone) { return end; }
            // what just came may be part of a mark by now, which begins further up
            { let s = store(); while !s.store.has(&want) { let Some(h) = path.pop() else { (want, height) = tip; break }; if let Some(x) = s.store.step(&h) { (want, height) = (h, x.0); } } }
            if many && !said { said = true; w.say(format!("this node is behind {} by more than {} blocks: fetching them", peer, SINGLES)); }
            if path.len() > 10 * RUN { let s = store(); if path.len() > 2 * (s.store.bodies.len() + s.store.marks.len()) + RUN { path.retain(|h| s.store.has(h)); } }
        };
        // the entry checkpoint is not in our chain yet: nothing of this chain is taken before it is known to contain that block
        if !has_pin { return End::OtherChain; }
        if said && !handed { handed = true; w.say(format!("the chain of {} follows on a block that this node has; checking it, {} blocks are here", peer, store().store.count())); }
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
    if now.saturating_duration_since(begin) >= TURN && all.lock().unwrap().lane.other(peer, now) { return Some(End::Over); }
    let block = (limits.size)(height);
    let most = { let mut a = all.lock().unwrap(); let p = a.lane.paces.entry(peer.into()).or_default(); (many && p.runs(now)).then_some(p.n.min((height - ground).max(1) as usize)) };
    let mut answer = most.and_then(|n| w.ask(&want, Some(n), block));
    let run = answer.is_some();
    if most.is_some() && !run { all.lock().unwrap().lane.paces.entry(peer.into()).or_default().lost(w.now()); }
    for i in 0..=RETRIES {
        if answer.is_some() { break; }
        if i > 0 { w.pause(Duration::from_secs(1)); }
        answer = w.ask(&want, None, block);
    }
    let Some(answer) = answer else { return Some(End::Broke) };
    let took = w.now().saturating_duration_since(now);
    let (mut next, mut y, mut n, mut bad) = (want, height, 0, false);
    let whole = each_block(&answer, run, |b| {
        // a run goes further down than needed: what is known already is not looked at
        if n > 0 && y <= ground { return true; }
        // the hash with a finality records field (v2) or without it (as before); add_block decides which one the height needs
        let hash = hex::encode(next);
        let good = b["hash"].as_str() == Some(&hash) && height_of(&b) == Some(y) && (crate::chain::block_hash(&b) == hash || block_hash_legacy(&b) == hash);
        let text = if good { b.to_string() } else { String::new() };
        let Some(prev) = before(&b).filter(|_| good && text.len() <= (limits.size)(y)) else { bad = true; return false };
        all.lock().unwrap().store.put(next, y, prev, text, peer, alone);
        (next, y, n) = (prev, y - 1, n + 1);
        true
    });
    if n == 0 || bad || !whole { all.lock().unwrap().store.forget(peer); return Some(End::Refused("a block it sent is not the one it was asked for, or too large".into())); }
    if run { all.lock().unwrap().lane.paces.entry(peer.into()).or_default().came(n, took); }
    None
}
/// Reads the blocks of an answer one after the other, so that never more than one is there in its parsed form. `list`: they stand in a list. False: it is no such answer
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
    fn known(&self, l: &[Hash]) -> Option<usize> {
        let l: Vec<String> = l.iter().map(|h| if *h == ZERO { "0".into() } else { hex::encode(h) }).collect();
        // the child of an ignored block is refused: there is no need to go further down
        read(self.main_, move |z| l.iter().position(|h| z.states.contains_key(h) || z.is_ignored(h)))?
    }
    fn ask(&self, hash: &Hash, most: Option<usize>, block: usize) -> Option<Vec<u8>> {
        let hash = hex::encode(hash);
        match most {
            Some(n) => peer_bytes(&format!("{}/blocks/{}?most={}", self.peer, hash, n), Duration::from_secs(20), block, RUN_BYTES + block),
            None => peer_bytes(&format!("{}/block/{}", self.peer, hash), Duration::from_secs(3), block, block),
        }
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
/// Asks the node for something about its chain
fn read<T: Send + 'static>(main_: &mpsc::Sender<Event>, f: impl FnOnce(&Chain) -> T + Send + 'static) -> Option<T> {
    let (g, a) = mpsc::channel();
    main_.send(Event::Read(Box::new(move |z| { let _ = g.send(f(z)); }))).ok()?;
    a.recv().ok()
}
/// The turn of `peer`, which named the block `b`. `named`: this node asked it for its tip; otherwise somebody pushed the block and may have named any address
pub(super) fn start(main_: mpsc::Sender<Event>, busy: Arc<AtomicBool>, all: Arc<Mutex<Fetching>>, peer: String, b: Value, named: bool, limits: Limits) {
    if busy.swap(true, Ordering::SeqCst) { return; }
    if !all.lock().unwrap().lane.may(&peer, Instant::now()) { busy.store(false, Ordering::SeqCst); return; }
    let (w, begin) = (Peer { main_: &main_, peer: &peer, named }, Instant::now());
    let (Some(hash), Some(height), Some(prev)) = (b["hash"].as_str().and_then(key), height_of(&b), before(&b)) else { busy.store(false, Ordering::SeqCst); return };
    let text = b.to_string();
    drop(b);
    let good = text.len() <= (limits.size)(height);
    { let mut a = all.lock().unwrap(); a.store.used(&peer, begin); a.lane.turns.insert(peer.clone(), begin); a.lane.waiting.remove(&peer); if good { a.store.put(hash, height, prev, text, &peer, limits.pin.as_ref().filter(|p| !p.2).map(|p| p.0)); } }
    let end = if good { turn(&w, &all, &peer, (hash, height), &limits) } else { End::Refused("too-large".into()) };
    if let End::OtherChain = end { all.lock().unwrap().store.forget(&peer); if named { let _ = main_.send(Event::Path { peer: peer.clone(), path: None }); } }
    if let End::Floor = end { let _ = main_.send(Event::SyncFloor(peer.clone())); }
    if let Some(t) = close(&mut all.lock().unwrap(), &peer, &end, begin.elapsed(), Instant::now()) { w.say(t); }
    busy.store(false, Ordering::SeqCst);
}
/// What follows from the end of a turn, and the line about it
fn close(a: &mut Fetching, peer: &str, end: &End, took: Duration, now: Instant) -> Option<String> {
    a.lane.turns.insert(peer.into(), now);
    let kept = a.store.count();
    match end {
        End::Over => { a.lane.waits(peer, now); Some(format!("fetching from {} pauses after {} s, because another peer waits for its turn; {} blocks are kept", peer, took.as_secs(), kept)) }
        End::Broke => { let t = a.lane.rest(peer, None, false, now); Some(format!("fetching from {} broke off; {} blocks are kept, and it is asked again after {} s", peer, kept, t.as_secs())) }
        End::Refused(why) => { let t = a.lane.rest(peer, Some(took), false, now); Some(format!("the chain of {} is refused ({}); it is not asked for blocks for {} s", peer, why, t.as_secs())) }
        End::Later(_) => { a.lane.rest(peer, None, false, now); None }
        End::Here | End::OtherChain | End::Floor => None,
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::cell::{Cell, RefCell};
    const S: fn(u64) -> Duration = Duration::from_secs;

    /// A chain above ZERO: blocks of about `size` bytes, the lowest first
    fn chain(name: &str, n: usize, size: usize) -> Vec<(Hash, Value)> {
        let (mut l, mut prev) = (Vec::new(), "0".to_string());
        for i in 1..=n {
            let mut b = json!({ "yukseklik": i, "onceki": prev, "kazan": name, "zorluk": 8, "txler": ["x".repeat(size.saturating_sub(250))], "odeme": {}, "nonce": 0 });
            prev = crate::chain::block_hash(&b);
            b["hash"] = prev.clone().into();
            l.push((key(&prev).unwrap(), b));
        }
        l
    }
    /// A peer behind a line. `late`: one way; `rate`: bytes a second; `runs`: gives lists; `old`: does not know `most`; `lost`: which requests get no answer
    struct Line { blocks: HashMap<Hash, Value>, tip: (Hash, i64), late: Duration, rate: f64, runs: bool, old: bool, lost: Box<dyn Fn(usize) -> bool>, asked: Cell<usize>, given: Cell<usize> }
    fn line(c: &[(Hash, Value)], late_ms: u64, rate: usize) -> Line {
        Line { blocks: c.iter().cloned().collect(), tip: (c.last().unwrap().0, c.len() as i64), late: Duration::from_millis(late_ms), rate: rate as f64, runs: true, old: false, lost: Box::new(|_| false), asked: Cell::new(0), given: Cell::new(0) }
    }
    /// The node, its clock, and its peers by name
    struct World { start: Instant, now: Cell<Duration>, chain: RefCell<HashSet<Hash>>, path: RefCell<Vec<Hash>>, why: RefCell<HashMap<Hash, String>>, peers: BTreeMap<String, Line>, all: Mutex<Fetching>, said: RefCell<Vec<String>>, size: usize, floor: i64, pin: Option<(i64, String, bool)>, most_held: Cell<usize> }
    fn world(peers: Vec<(&str, Line)>) -> World {
        World { start: Instant::now(), now: Cell::new(S(10_000)), chain: RefCell::new(HashSet::from([ZERO])), path: Default::default(), why: Default::default(), peers: peers.into_iter().map(|(n, l)| (n.to_string(), l)).collect(), all: Default::default(), said: Default::default(), size: 1_000_000, floor: 0, pin: None, most_held: Cell::new(0) }
    }
    impl World {
        fn has(&self, h: &Hash) -> bool { self.chain.borrow().contains(h) }
        fn passed(&self) -> Duration { self.now.get() - S(10_000) }
        /// one turn, as `start` does it
        fn turn(&self, peer: &str) -> End {
            let (l, now) = (&self.peers[peer], Way::now(&At(self, peer)));
            let limits = Limits { floor: self.floor, pin: self.pin.clone(), size: { let s = self.size; Box::new(move |_| s) } };
            let b = &l.blocks[&l.tip.0];
            { let mut a = self.all.lock().unwrap(); a.store.used(peer, now); a.lane.turns.insert(peer.into(), now); a.lane.waiting.remove(peer); a.store.put(l.tip.0, l.tip.1, before(b).unwrap(), b.to_string(), peer, None); }
            let end = turn(&At(self, peer), &self.all, peer, l.tip, &limits);
            let t = close(&mut self.all.lock().unwrap(), peer, &end, Way::now(&At(self, peer)) - now, Way::now(&At(self, peer)));
            self.said.borrow_mut().extend(t);
            end
        }
        /// The peers name their tips, one every 2.5 s, until the one of `peer` is here
        fn until(&self, peer: &str, most: Duration) -> usize {
            let (names, mut i, mut turns) = (self.peers.keys().cloned().collect::<Vec<_>>(), 0, 0);
            while !self.has(&self.peers[peer].tip.0) {
                assert!(self.passed() < most, "{:?}: {:?}", self.passed(), self.said.borrow());
                self.now.set(self.now.get() + Duration::from_millis(2500));
                let now = Way::now(&At(self, peer));
                let waits = self.all.lock().unwrap().lane.next_(&names, now);
                let p = waits.unwrap_or_else(|| { i += 1; names[i % names.len()].clone() });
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
        fn known(&self, l: &[Hash]) -> Option<usize> { l.iter().position(|h| self.0.has(h)) }
        fn ask(&self, hash: &Hash, most: Option<usize>, block: usize) -> Option<Vec<u8>> {
            let l = &self.0.peers[self.1];
            // meanwhile the others name their tips
            { let mut a = self.0.all.lock().unwrap(); for (p, o) in &self.0.peers { if p != self.1 && !self.0.has(&o.tip.0) { a.lane.waits(p, Way::now(self)); } } self.0.most_held.set(self.0.most_held.get().max(a.store.bytes)); }
            l.asked.set(l.asked.get() + 1);
            assert!(l.asked.get() < 20_000, "it goes on for ever: {:?}", self.0.said.borrow());
            // the connection, the upgrade, the handshake and the request: four ways there and back
            self.pause(l.late * 8);
            let step = if most.is_some() { S(20) } else { S(3) };
            if (l.lost)(l.asked.get()) { self.pause(step); return None; }
            let mut list = Vec::new();
            let (mut at, mut bytes) = (*hash, 0);
            while let Some(b) = l.blocks.get(&at).filter(|_| list.len() < most.map_or(1, |n| if l.old { RUN } else { n }) && bytes <= RUN_BYTES) { let t = b.to_string(); bytes += t.len(); list.push(t); at = before(b).unwrap(); }
            if list.is_empty() || most.is_some() && !l.runs { return None; }
            // as `Span::Grows` with twice the step
            let (takes, may) = (bytes as f64 / l.rate, (step * 2).as_secs_f64() + bytes.min(block) as f64 / crate::p2p::SLOWEST_LINE as f64);
            self.pause(Duration::from_secs_f64(takes.min(may)));
            if takes > may { return None; }
            l.given.set(l.given.get() + list.len());
            Some(if most.is_some() { format!("[{}]", list.join(",")) } else { list.remove(0) }.into_bytes())
        }
        fn leads_to_pin(&self, hash: &Hash) { self.0.path.borrow_mut().push(*hash); }
        fn add(&self, b: Value, _: bool) -> Option<String> {
            let h = key(b["hash"].as_str().unwrap()).unwrap();
            if let Some(w) = self.0.why.borrow().get(&h) { return Some(w.clone()); }
            if b.get("junk").is_some() { return Some("format".into()); }
            if self.0.has(&h) { return Some("exists".into()); }
            if !self.0.has(&before(&b).unwrap()) { return Some("unknown-parent".into()); }
            self.0.chain.borrow_mut().insert(h);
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
            println!("{n} blocks of {size}, {late} ms, {rate} B/s: {:?}, the line alone {least:?}; {turns} turns, {given} blocks sent, {} requests", w.passed(), w.peers["a"].asked.get());
            assert!(given <= n + n / 10 && w.passed() < least * 2 + S(600), "{given}");
            assert_eq!(w.all.lock().unwrap().store.bytes, 0);
        }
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
        for (old, most, sent) in [(false, 300_000, 8_000), (true, 1_000_000, 12_000)] {
            let w = world(vec![("a", Line { old, ..line(&c, 50, 1_000_000) })]);
            w.all.lock().unwrap().store = Store::with(most, 1000);
            w.until("a", S(600));
            println!("{} blocks sent, {} bytes held", w.peers["a"].given.get(), w.most_held.get());
            assert!(w.peers["a"].given.get() <= sent && w.most_held.get() <= most && w.most_held.get() > most / 2);
            let a = w.all.lock().unwrap();
            assert_eq!((a.store.bytes, a.store.bodies.len(), a.store.marks.len(), a.store.owners.len()), (0, 0, 0, 0));
        }
    }
    /// Whoever brings most loses his own, and the marks have a bound too
    #[test]
    fn nobody_pushes_out_what_another_one_brought() {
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
        // an hour after the last turn it goes
        let now = Instant::now();
        s.used("h", now);
        s.used("x", now + S(3600));
        assert_eq!(s.count(), 30);
        s.used("x", now + S(3601));
        assert_eq!((s.count(), s.bytes), (0, 0));
    }
    /// The hash does not cover what else stands in a block. A copy with something more in it does not cost the honest peer its chain
    #[test]
    fn a_spoiled_copy_is_fetched_again_from_the_peer_whose_chain_it_is() {
        let c = chain("a", 600, 500);
        let mut spoiled = c.clone();
        for x in &mut spoiled[..300] { x.1["junk"] = json!(1); }
        let w = world(vec![("l", line(&spoiled, 50, 100_000)), ("h", line(&c, 50, 100_000))]);
        w.all.lock().unwrap().store.used("l", Way::now(&At(&w, "l")));
        for (h, b) in &spoiled { w.all.lock().unwrap().store.put(*h, height_of(b).unwrap(), before(b).unwrap(), b.to_string(), "l", None); }
        assert_eq!(w.turn("h"), End::Here);
        assert!(w.all.lock().unwrap().lane.rests("l", Way::now(&At(&w, "h")) + S(500)));
        // by itself it is refused
        let w = world(vec![("l", line(&spoiled, 50, 100_000))]);
        assert_eq!(w.turn("l"), End::Refused("format".into()));
        assert_eq!((w.all.lock().unwrap().store.count(), w.said.borrow().last().unwrap().as_str()), (0, "the chain of l is refused (format); it is not asked for blocks for 5 s"));
    }
    /// A block that is too large, and one that is not the one that was asked for
    #[test]
    fn a_bad_block_ends_the_turn() {
        let mut c = chain("a", 100, 500);
        let w = World { size: 400, ..world(vec![("a", line(&c, 50, 100_000))]) };
        assert!(matches!(w.turn("a"), End::Refused(_)));
        assert_eq!(w.all.lock().unwrap().store.count(), 0);
        for i in [95, 50] {
            let right = std::mem::replace(&mut c[i].1["nonce"], json!(7));
            let w = world(vec![("a", line(&c, 50, 100_000))]);
            assert!(matches!(w.turn("a"), End::Refused(_)), "{i}");
            c[i].1["nonce"] = right;
        }
        // what the node says to a block: refused, or not now
        for (why, end, kept) in [("bad-pow", End::Refused("bad-pow".into()), 0), ("time-ahead", End::Later("time-ahead".into()), 51)] {
            let w = world(vec![("a", line(&c, 50, 100_000))]);
            w.why.borrow_mut().insert(c[49].0, why.into());
            assert_eq!(w.turn("a"), end);
            assert_eq!((w.all.lock().unwrap().store.count(), w.has(&c[48].0), w.has(&c[49].0)), (kept, true, false));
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
            w.all.lock().unwrap().store.forget("b");
            assert_eq!(w.turn("a"), End::Here);
            assert_eq!(w.path.borrow().len(), 601);
        }
        // too short to contain it
        let w = World { pin: pin(&c[600], false), ..world(vec![("a", line(&c[..500], 50, 1_000_000))]) };
        assert_eq!((w.turn("a"), w.chain.borrow().len()), (End::OtherChain, 1));
        // ours has it, and this one leaves it below
        let w = World { pin: pin(&c[600], true), ..world(vec![("b", line(&other, 50, 1_000_000))]) };
        assert_eq!(w.turn("b"), End::OtherChain);
        assert!(w.peers["b"].given.get() < 600);
    }
    /// A chain that leaves ours further below than this node may go back is given up as soon as that is seen
    #[test]
    fn a_chain_that_parts_too_far_below_is_not_fetched_to_its_end() {
        let c = chain("a", 2000, 500);
        let w = World { floor: 1500, ..world(vec![("a", line(&c, 50, 1_000_000))]) };
        assert_eq!(w.turn("a"), End::Floor);
        assert!((490..=1010).contains(&w.peers["a"].given.get()) && w.chain.borrow().len() == 1, "{}", w.peers["a"].given.get());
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
        l.turns.insert("a".into(), now - S(5));
        l.turns.insert("b".into(), now - S(9));
        assert!(!l.may("a", now) && l.may("c", now));
        assert_eq!([0; 4].map(|_| l.next_(&peers, now)), [Some("c".into()), Some("b".into()), Some("a".into()), None]);
        l.waits("a", now);
        assert!(l.next_(&peers, now + S(300)).is_none() && l.next_(&peers[1..], now).is_none());
        // the only one that could be asked never rests long
        assert_eq!(l.rest("a", Some(S(900)), false, now), SHORT);
        l.waits("b", now);
        assert_eq!((l.rest("a", Some(S(900)), false, now), l.rest("a", Some(S(100)), false, now), l.rest("a", None, false, now)), (LONG, S(100), SHORT));
        l.waits("a", now);
        assert!(!l.may("a", now) && !l.waiting.contains_key("a") && l.rests("a", now + S(4)) && !l.rests("a", now + S(5)));
        let mut p = Pace::default();
        p.came(100, S(5));
        assert_eq!(p.n, 400);
        p.came(400, S(80));
        assert_eq!(p.n, 100);
        p.came(100, Duration::ZERO);
        assert_eq!(p.n, 400);
        p.lost(now);
        assert!(p.n == 200 && p.runs(now));
        p.lost(now);
        assert!(!p.runs(now) && !p.runs(now + S(599)) && p.runs(now + LONG));
    }
}
