//! Where a node's rules come from. Rules decide what is valid, so they are never learned from whoever answers on the wire:
//!   1. rules.json in the data directory (a broken file refuses the start; with --rules-hash it must also match the hash);
//!   2. --rules-hash <sha256>: the file is fetched from a peer and taken only if its canonical form has exactly that hash, so
//!      the plain connection it comes over does not matter;
//!   3. a new chain: the options (--network, --block-time ...) make the rules locally; no peer is asked.
//! With none of these a node does not start, whatever its peers serve. After the start a peer's /rules is only compared, as they apply at the
//! current tip (`compare`).
use crate::chain::sha;
use serde_json::Value;
use std::collections::BTreeMap;

/// Canonical form: compact JSON, keys in the order the file carries them (the rule of the block byte measure, PROTOCOL.md)
pub fn canonical(rules: &Value) -> String { rules.to_string() }
/// SHA-256 of the canonical form, lower-case hex: what --rules-hash takes and /status `rulesHash` shows
pub fn hash(rules: &Value) -> String { sha(&canonical(rules)) }
/// the name of the network. Every network has one; empty: these are no rules that this program follows (`Config::check_params`)
pub fn network(rules: &Value) -> &str { rules.get("network").and_then(|v| v.as_str()).unwrap_or("") }
/// `--prober` against rules that are there. Whose records count is a rule, the same for every node and every start, so an option cannot change it. Err: what to tell the operator
pub fn agrees_on_prober(rules: &Value, option: Option<&String>) -> Result<(), String> {
    let named = |p: &str| rules.get("probers").and_then(|l| l.as_array()).map_or(false, |l| l.iter().any(|x| x.as_str() == Some(p)));
    match option { Some(p) if !named(p) => Err(format!("PROBER MISMATCH: the rules of this network do not name the prober {}. Whose records count is a rule; leave --prober out", p)), _ => Ok(()) }
}

/// What comparing a peer's rules with ours says at a tip
#[derive(Debug, PartialEq)]
pub enum Verdict {
    Same,
    /// they differ only above the tip: the first height from which the peer has rules we do not have, and the reverse
    Future { theirs: Option<i64>, ours: Option<i64> },
    /// the peer must go; the reason, as the log shows it
    Drop(String),
}
/// The rules as facts: (height from which it applies, key) -> values. None: the key has no height and applies always.
///   - a key ending in "Height" with an integer value applies from that height; 0 and null mean unset (Config::from_rules);
///   - `params` and every key ending in "Schedule": one fact per entry, from the entry's height;
///   - anything else, and anything malformed, has no height.
/// By the names, not by a list: a newer peer announces keys this release does not know yet.
fn facts(rules: &Value) -> BTreeMap<(Option<i64>, &str), Vec<&Value>> {
    let mut f: BTreeMap<(Option<i64>, &str), Vec<&Value>> = BTreeMap::new();
    for (key, v) in rules.as_object().into_iter().flatten() {
        if key.ends_with("Height") {
            if v.is_null() || v.as_i64() == Some(0) { continue; }
            f.insert((v.as_i64(), key), vec![v]);
        } else if key == "params" || key.ends_with("Schedule") {
            let heights: Option<Vec<i64>> = v.as_array().and_then(|l| l.iter().map(|e| e.get("height").and_then(|h| h.as_i64())).collect());
            match heights { Some(hs) => for (h, e) in hs.into_iter().zip(v.as_array().unwrap()) { f.entry((Some(h), key)).or_default().push(e); }, None => { f.insert((None, key), vec![v]); } }
        } else { f.insert((None, key), vec![v]); }
    }
    f
}
/// Compares a peer's rules with ours as they apply at `tip`. A difference in force (no height, or a height at or below the tip)
/// drops the peer; one that only starts above the tip does not, until the tip reaches it.
/// This decides only whom a node keeps as a peer. What a peer announces never makes its blocks valid, whether it says `{}` or repeats our own rules:
/// every block is checked with this node's rules (`Chain::add_block`).
pub fn compare(ours: &Value, theirs: &Value, tip: i64) -> Verdict {
    if network(ours) != network(theirs) { return Verdict::Drop(format!("other network): network '{}', ours '{}'", network(theirs), network(ours))); }
    if ours == theirs { return Verdict::Same; }
    let drop = || Verdict::Drop(format!("other rules): rules hash {}, ours {}", hash(theirs), hash(ours)));
    if !theirs.is_object() { return drop(); }
    let (us, them) = (facts(ours), facts(theirs));
    let (mut from_them, mut from_us): (Option<i64>, Option<i64>) = (None, None);
    for (one, other, first) in [(&them, &us, &mut from_them), (&us, &them, &mut from_us)] {
        for (k, _) in one.iter().filter(|(k, v)| other.get(*k) != Some(*v)) {
            match k.0 { Some(h) if h > tip => *first = Some(first.map_or(h, |x: i64| x.min(h))), _ => return drop() }
        }
    }
    if from_them.is_none() && from_us.is_none() { Verdict::Same } else { Verdict::Future { theirs: from_them, ours: from_us } }
}
/// the lines a future-only difference shows in the log and in /status `peerWarnings`
pub fn future_notes(peer: &str, theirs: Option<i64>, ours: Option<i64>) -> Vec<String> {
    let mut l = Vec::new();
    if let Some(h) = theirs { l.push(format!("{}: peer announces rules from height {} that this node does not have", peer, h)); }
    if let Some(h) = ours { l.push(format!("{}: this node has rules from height {} that the peer does not announce", peer, h)); }
    l
}
/// May a discovered node become a peer?
pub fn may_admit(ours: &Value, theirs: &Value, tip: i64) -> bool { !matches!(compare(ours, theirs, tip), Verdict::Drop(_)) }
/// The future-only differences of the current peers: the lines for /status, and what was logged already (once per peer, again only
/// when its lines change).
#[derive(Default)]
pub struct Notes { now: BTreeMap<String, Vec<String>>, logged: BTreeMap<String, Vec<String>>, kept: BTreeMap<String, i64> }
impl Notes {
    /// one comparison of `peer`; the lines to log now
    pub fn set(&mut self, peer: &str, v: &Verdict) -> Vec<String> {
        let Verdict::Future { theirs, ours } = v else { self.now.remove(peer); return Vec::new() };
        let l = future_notes(peer, *theirs, *ours);
        self.now.insert(peer.to_string(), l.clone());
        if self.logged.get(peer) == Some(&l) { return Vec::new(); }
        if self.logged.len() > 1000 { self.logged.clear(); }
        self.logged.insert(peer.to_string(), l.clone());
        l
    }
    /// after `set`: `peer` showed other rules, but stays (`PeerSet::only_warned`). `why` as in `Drop`; the line to log, once in ten minutes for each
    pub fn stays(&mut self, peer: &str, why: &str, now_ms: i64) -> Option<String> {
        let l = format!("{peer} shows other rules ({why}. It said so in plain, where anybody on the way can answer, so an entry of --peers stays; nothing is taken from it");
        self.now.insert(peer.to_string(), vec![l.clone()]);
        if self.kept.get(peer).map_or(false, |t| (0..600_000).contains(&(now_ms - t))) { return None; }
        self.kept.insert(peer.to_string(), now_ms);
        Some(l)
    }
    /// forgets peers that left the list
    pub fn keep(&mut self, peers: &[String]) { self.now.retain(|p, _| peers.contains(p)); self.kept.retain(|p, _| peers.contains(p)); }
    pub fn lines(&self) -> Vec<String> { self.now.values().flatten().cloned().collect() }
}

/// what the operator gave the node
#[derive(Default)]
pub struct Given<'a> {
    /// content of rules.json, if the file exists
    pub file: Option<&'a str>,
    pub hash: Option<&'a str>,
    pub network: Option<&'a str>,
    /// new data directory and --block-time: the options make the rules
    pub create: bool,
    pub peers: &'a [String],
    /// how often the peers are asked
    pub rounds: usize,
    /// the data directory already holds a chain
    pub has_chain: bool,
}
#[derive(Debug, PartialEq)]
pub enum Start {
    File(Value),
    /// from a peer, with exactly the hash the operator gave
    Verified(Value),
    Create,
}
const BOTH: &str = "give this node the network's rules first: put the rules file in the data directory as rules.json, or pass --rules-hash <sha256 of the canonical rules> (an operator you trust reads it from /status rulesHash or the start log) to take exactly that file from a peer. (Only a NEW network starts from options: --network <name> --block-time <seconds>)";

/// Decides where the rules come from. `fetch` asks one peer for /rules; `pause` waits between rounds. Err: the node must not start.
pub fn load(g: &Given, mut fetch: impl FnMut(&str) -> Option<Value>, mut pause: impl FnMut()) -> Result<Start, String> {
    if let Some(h) = g.hash { if h.len() != 64 || !h.bytes().all(|c| c.is_ascii_digit() || (b'a'..=b'f').contains(&c)) { return Err(format!("RULES HASH INVALID: '{}' is not 64 lower-case hex characters", h)); } }
    if let Some(text) = g.file {
        let k = serde_json::from_str::<Value>(text).ok().filter(|k| k.is_object()).ok_or("RULES FILE BROKEN: rules.json in the data directory is not a JSON object; restore it")?;
        if let Some(h) = g.hash { if hash(&k) != h { return Err(format!("RULES HASH MISMATCH: rules.json has hash {}, --rules-hash says {}", hash(&k), h)); } }
        return Ok(Start::File(k));
    }
    if let Some(h) = g.hash {
        let mut seen: Vec<String> = Vec::new();
        for round in 0..g.rounds.max(1) {
            if round > 0 { pause(); }
            for e in g.peers { if let Some(k) = fetch(e) {
                let theirs = hash(&k);
                if theirs == h && k.is_object() { return Ok(Start::Verified(k)); }
                let line = format!("{} has {}", e, theirs);
                if !seen.contains(&line) { seen.push(line); }
            } }
        }
        return Err(if seen.is_empty() { "RULES NOT FOUND: --rules-hash was given but no peer answered with rules (is --peers right, and is one of them up?)".to_string() } else { format!("RULES HASH MISMATCH: no peer serves the rules with hash {} ({})", h, seen.join("; ")) });
    }
    if g.create { return if g.network.is_some() { Ok(Start::Create) } else { Err("NETWORK NAME MISSING: a new network needs a name: --network <name> (lowercase letters, digits, hyphen; at most 32)".into()) }; }
    if g.has_chain && g.network.is_none() { return Err(format!("RULES MISSING: the data directory has a chain (zincir.jsonl) but no rules.json. Without its rules the chain cannot be read, and blocks of another chain would be added to the same file; {}", BOTH)); }
    Err(match g.network {
        Some(n) => format!("RULES MISSING: joining network '{}' needs its rules; {}", n, BOTH),
        None => format!("RULES MISSING: this node does not know which network to join, and rules are not taken from a peer unchecked; {}", BOTH),
    })
}
