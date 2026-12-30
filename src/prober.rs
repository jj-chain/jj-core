//! JJ PROBER (same job as the original JavaScript prober, built into the one program): sends unannounced probe work to nodes and writes
//! the results to the chain as signed transactions: one per result, or one per round from `proberRecordHeight` on (`probes`). A node's score comes from here; a node whose score is above the threshold gets that work's share, and a node with a message score joins block finality.
//!   mesaj : leaves a real envelope, asks for it back. An entry that did so well for some time is asked in one round of four, by chance (`Turns`)
//!   site  : picks a page on the network and asks "what is this page's hash" with a random salt (impossible to answer without the page).
//!           Publishes its own probe page and refreshes it now and then, so the work can be measured even when the network has no pages.
//!   isim  : asks for a name registered on the chain; a node that names the correct owner gets the name share (not measured if the network has no names)
//!   mail  : leaves an encrypted mail at one of its own nodes; a few rounds later asks ALL nodes for it (measures both storage and propagation)
//! Usage: jjnet prober --nodes http://127.0.0.1:7801,http://127.0.0.1:7802 --key <file> [--own 1] [--interval 900] [--mail-wait 4] [--exit-with-parent]
//!        --own: so many entries at the beginning of --nodes are the prober's own nodes (docs/PROBERS.md, "Its own nodes"). Their word is taken for what the others are
//!        measured by and for what is in the chain, and they get the rounds. All others are only measured
//!        --interval: seconds between two rounds. On a network without finality v2 set 300 (docs/PROBERS.md, "Interval")
//!        jjnet prober --key <file> --address      only prints the prober's address (to be put in rules.json)
//! The key file has the same format as the JavaScript prober's ({ gizli: PKCS8 hex }); its content is never printed anywhere.
mod ask;
use ask::{Asks, Ends, Keep, No};
#[cfg(not(test))]
use crate::wallet::prepare_stamp;
#[cfg(test)]
use tests::prepare_stamp;
use crate::wallet::{account_from_seed, derive_mailbox, open_mail, write_mail, site_manifest, Account};
use crate::services::{base64_encode, mail_stamp_text, message_stamp_text, file_hash, random32, site_proof, Identity, MAIL_BITS, MESSAGE_BITS};
use crate::probes::{self, Answer, Outbox, View};
use serde_json::{json, Value};
use std::collections::{BTreeMap, HashMap, HashSet, VecDeque};
use std::path::{Path, PathBuf};
use std::time::{Duration, Instant, SystemTime, UNIX_EPOCH};
use x25519_dalek::StaticSecret;

/// seconds between two rounds without --interval (docs/PROBERS.md, "Interval": what it means for scores, membership and the size of the chain)
pub const DEFAULT_INTERVAL: f64 = 900.0;

fn now_() -> i64 { SystemTime::now().duration_since(UNIX_EPOCH).map(|d| d.as_millis() as i64).unwrap_or(0) }
fn clock() -> String { let s = now_() / 1000 % 86400; format!("{:02}:{:02}:{:02}", s / 3600, s / 60 % 60, s % 60) }
/// The trials have small servers on a busy computer
const TIMES: u64 = if cfg!(test) { 4 } else { 1 };
/// What an answer may have at most, in bytes. Of all of it only the fields below are kept (`ask`)
const SMALL: usize = 1 << 20;
/// `/status` lists every balance, and the lists of an own node grow with the network
const LARGE: usize = 32 << 20;
/// the list of a prober's nodes, as long as the rules let it become
const VIEW_MOST: usize = SMALL + 100 * crate::chain::PROBER_NODES_MOST as usize;
/// the largest file of a site is 8 MB
const FILE: usize = 9 << 20;
fn ms(n: u64) -> Duration { Duration::from_millis(n * TIMES) }
fn short(duration_ms: u64) -> Ends { Ends { first: ms(duration_ms), all: ms(duration_ms), most: SMALL } }
/// an answer that may be long: it has to begin in time, and then has ten seconds
fn long(duration_ms: u64) -> Ends { Ends { first: ms(duration_ms), all: ms(10_000), most: LARGE } }
/// What an entry is asked in a round, and the time that each request has, whatever the others took: about itself, an envelope there and back, a page, the mail, a name
fn ends_of() -> [Ends; 6] { [long(2500), short(2500), short(2500), short(6000), long(4000), short(3000)] }
/// the work of the stamps for an envelope and for a mail. The trials leave many, and look at what comes of them
const STAMPS: (i64, i64) = if cfg!(test) { (8, 9) } else { (MESSAGE_BITS, MAIL_BITS) };
/// between an envelope's way there and back
fn pause() -> Duration { Duration::from_millis(200) }
/// `/status` of an entry that is only measured is read up to its identity
const ABOUT: usize = 64 << 10;
/// The most entries that are asked at once. Each costs the memory of one answer on its way, about 1 MB (`ask`)
const WORKERS: usize = 64;
/// With so many at once all entries are done in what `stamps` leaves of half the interval, also if each takes all its time. false: that is more than `WORKERS`
fn workers(interval: Duration, stamps: Duration, entries: usize) -> (usize, bool) {
    let worst = ends_of().iter().map(|e| e.all).sum::<Duration>() + ends_of()[0].first + ms(1000);         // the first one can wait for a place to look its name up
    match (1..=WORKERS).find(|w| worst * entries.div_ceil(*w) as u32 <= (interval / 2).saturating_sub(stamps) * TIMES as u32) { Some(w) => (w, true), None => (WORKERS, false) }
}
/// `one` for each number below `n`, so many at once; what it gives, in their order. None: it broke, and only this one. If the system gives fewer threads, there are fewer at once
fn side_by_side<T: Send>(n: usize, workers: usize, one: impl Fn(usize) -> T + Sync) -> Vec<Option<T>> {
    let next = std::sync::atomic::AtomicUsize::new(0);
    let work = || {
        let mut l = Vec::new();
        loop { let i = next.fetch_add(1, std::sync::atomic::Ordering::Relaxed); if i >= n { break; } l.push((i, std::panic::catch_unwind(std::panic::AssertUnwindSafe(|| one(i))).ok())); }
        #[cfg(test)]
        return (l, tests::held_at_most());
        #[cfg(not(test))]
        (l, 0)
    };
    let done: Vec<_> = std::thread::scope(|s| {
        let l: Vec<_> = (0..workers.min(n)).map_while(|_| std::thread::Builder::new().spawn_scoped(s, work).ok()).collect();
        let here = l.is_empty().then(work);
        l.into_iter().map(|h| h.join().unwrap()).chain(here).collect()
    });
    #[cfg(test)]
    tests::held_beside(done.iter().map(|x| x.1).sum());
    let mut all: Vec<(usize, Option<T>)> = done.into_iter().flat_map(|x| x.0).collect();
    all.sort_by_key(|x| x.0);
    all.into_iter().map(|x| x.1).collect()
}
const TEXT: Keep = Keep::One(200);
const STATUS: Keep = Keep::Of(&[("adres", TEXT), ("yukseklik", TEXT), ("agSaati", TEXT), ("sonZaman", TEXT), ("kural", Keep::Of(&[("timedHeight", TEXT), ("blockTime", TEXT), ("proberRecordHeight", TEXT), ("network", TEXT)]))]);
/// what a node says to something that was handed to it
const DONE: Keep = Keep::Of(&[("tamam", TEXT), ("sonuc", TEXT), ("hata", TEXT), ("bits", TEXT)]);
const ENVELOPE: Keep = Keep::Of(&[("icerik", TEXT)]);
const MAIL: Keep = Keep::Of(&[("zarf", Keep::Of(&[("gecici", TEXT), ("iv", TEXT), ("etiket", TEXT), ("icerik", Keep::One(2 * crate::wallet::MAIL_ENVELOPE_MAX))]))]);
const SITE: Keep = Keep::Of(&[("ozetler", Keep::List(crate::services::SITE_FILE_COUNT, &TEXT))]);
const PROOF: Keep = Keep::Of(&[("kanit", TEXT)]);
const OWNER: Keep = Keep::Of(&[("sahip", TEXT)]);
const SEQ: Keep = Keep::Of(&[("sira", TEXT)]);
const VIEW: Keep = Keep::Of(&[("height", TEXT), ("compact", TEXT), ("mined", TEXT), ("waiting", TEXT), ("nodesMax", TEXT), ("nodes", Keep::List(crate::chain::PROBER_NODES_MOST as usize, &TEXT))]);
/// One of the elements that come one after the other, each as likely as the others, without keeping them
struct OneOf<T> { seen: u64, dice: u64, is: Option<T> }
impl<T> OneOf<T> {
    fn new() -> OneOf<T> { OneOf { seen: 0, dice: u64::from_le_bytes(random32()[..8].try_into().unwrap()), is: None } }
    fn comes(&mut self, x: impl FnOnce() -> T) {
        self.seen += 1;
        self.dice = self.dice.wrapping_mul(6364136223846793005).wrapping_add(1442695040888963407);
        if (self.dice >> 32) * self.seen < 1 << 32 { self.is = Some(x()); }
    }
}

fn random_hex(byte: usize) -> String { hex::encode(&random32()[..byte.min(32)]) }
fn random_order(count_: usize) -> usize { (u64::from_le_bytes(random32()[..8].try_into().unwrap()) % count_.max(1) as u64) as usize }
/// text for a URL: every byte other than letters, digits and - . _ ~ becomes %XX
fn escape(s: &str) -> String {
    s.bytes().map(|c| if c.is_ascii_alphanumeric() || b"-._~".contains(&c) { (c as char).to_string() } else { format!("%{:02X}", c) }).collect()
}
fn probe_page() -> Vec<u8> {
    format!("<!doctype html><meta charset=\"utf-8\"><title>JJ probe page</title>\n<body style=\"margin:0;background:#1A0D2E;color:#e9e4f5;font:16px/1.6 system-ui,sans-serif;display:grid;place-items:center;min-height:100vh\">\n<div style=\"max-width:34em;padding:2em;border-left:2px solid #D97706\"><h1 style=\"font-weight:300;margin:0 0 .4em\">JJ probe page</h1>\n<p>This page does not live on a server; it lives on the nodes of the JJ network. The prober refreshes it now and then and asks every node\n\"do you really hold this page\"; a node that holds it gets the site share.</p>\n<p style=\"color:#8d86a0\">refreshed: {} · {}</p></div></body>", now_(), random_hex(6)).into_bytes()
}

/// seconds between two looks at the node while a round is not in the chain yet (only with `proberRecordHeight` in the rules)
const LOOK: f64 = 5.0;

/// Why a node is not up to date
#[derive(Clone, Copy, Debug, PartialEq)]
enum Late { NoAnswer, NoUse, NoLook, NoName, NameUnknown, Broke, Cut, NoBlock, NoTime, Untimed, Below, OtherIdentity, OtherNetwork, Old(i64) }
impl std::fmt::Display for Late {
    fn fmt(&self, f: &mut std::fmt::Formatter<'_>) -> std::fmt::Result {
        match self {
            Late::NoAnswer => write!(f, "it does not answer"), Late::NoUse => write!(f, "it gives no answer that can be used"), Late::NoLook => write!(f, "the prober itself could not look up its name"), Late::NoName => write!(f, "there is no such name"), Late::NameUnknown => write!(f, "its name led nowhere"),
            Late::Broke => write!(f, "the program itself broke while it asked it"), Late::Cut => write!(f, "its answer is cut (too long, too slow, or too many open brackets or digits)"), Late::NoBlock => write!(f, "it has no block yet"), Late::NoTime => write!(f, "it does not say how old its newest block is"),
            Late::Untimed => write!(f, "it is below the height from which blocks have a time"), Late::Below => write!(f, "its height or the next number at it is below what was seen before"),
            Late::OtherIdentity => write!(f, "it does not give the identity as which it is measured"), Late::OtherNetwork => write!(f, "its rules name another network than the one that this run is on"),
            Late::Old(m) => write!(f, "its newest block is {} minutes old", m),
        }
    }
}
impl From<No> for Late { fn from(e: No) -> Late { match e { No::Silent => Late::NoAnswer, No::Bad => Late::NoUse, No::Cut => Late::Cut, No::Here => Late::NoLook, No::NoName => Late::NoName, No::Unknown => Late::NameUnknown } } }
/// Is a node up to date by its own word (`/status`)? Its newest block is not older than `OLD` block times by its own clock. No answer is no yes, and neither is one
/// that leaves out the time of the block, on a network whose blocks carry one
fn up_to_date(status: Option<&Value>) -> Result<(), Late> {
    let Some(d) = status else { return Err(Late::NoAnswer) };
    let Some(height) = crate::chain::height_of(d) else { return Err(Late::NoUse) };
    if height == 0 { return Err(Late::NoBlock); }
    if !d["kural"].is_object() { return Err(Late::NoTime); }
    let timed = d["kural"]["timedHeight"].as_i64().unwrap_or(0);
    let (Some(now), Some(tip)) = (d["agSaati"].as_i64(), d["sonZaman"].as_i64()) else { return if timed == 0 { Ok(()) } else if height < timed { Err(Late::Untimed) } else { Err(Late::NoTime) } };
    let age = now.saturating_sub(tip);
    if age as f64 > OLD * d["kural"]["blockTime"].as_f64().filter(|x| *x > 0.0).unwrap_or(crate::chain::BLOCK_TIME) { Err(Late::Old(age / 60_000)) } else { Ok(()) }
}
/// What an entry did with one question. `Cut`, `Full` (its store has no room) and `NoName` (its name is gone) say nothing for or against it, as long as they stay rare
#[derive(Clone, Copy, Debug, PartialEq)]
enum Did { Yes, No, Cut, Full, NoName }
impl Did {
    fn of(yes: bool) -> Did { if yes { Did::Yes } else { Did::No } }
    /// the log's word for what goes on, and why something was not measured
    fn words(self) -> (&'static str, &'static str) {
        match self { Did::Full => ("full", "its store is full"), Did::NoName => ("without a name that leads somewhere", "its name leads nowhere"), _ => ("cut", "an answer was cut (too long, too slow, or too many open brackets or digits)") }
    }
}
/// A failure is what a node said, or that it said nothing. What is about names comes for no question but the first one, about its identity: after that the address is known
impl From<No> for Did { fn from(e: No) -> Did { match e { No::Bad | No::Silent => Did::No, No::Cut | No::Here => Did::Cut, No::NoName | No::Unknown => Did::NoName } } }
/// For each entry and kind there is a number: an answer that is cut or `full`, or a name that is gone, adds `CUT`, a good one takes one off. One that would bring it above `CUTS` is a failure instead
const CUT: u32 = 8;
const CUTS: u32 = 24;
/// from so many rounds in a row on in which a kind was not measured there is a louder line
const UNMEASURED: u32 = 12;
/// so many rounds that wait are worth a line of their own
const MANY: usize = 5;
/// The time between two blocks varies by chance; so many block times without one happen hardly ever while the network mines
const OLD: f64 = 30.0;

/// from this height on a block takes records; 0: never
fn record_height(rules: &Value) -> i64 { rules["proberRecordHeight"].as_i64().unwrap_or(0) }
fn network_of(rules: &Value) -> Option<String> { rules["network"].as_str().filter(|a| !a.is_empty()).map(String::from) }
const USAGE: &str = "usage: jjnet prober --nodes <url,url> --key <file> [--own 1] [--interval 900] | --key <file> --address";
/// `--own`: so many entries at the beginning of `--nodes`
fn own_count(option: Option<&String>, nodes: usize) -> Result<usize, String> {
    if nodes == 0 { return Err(format!("--nodes names no node\n{}", USAGE)); }
    match option { None => Ok(1), Some(x) => x.parse().ok().filter(|n| (1..=nodes).contains(n)).ok_or(format!("--own says how many entries at the beginning of --nodes are your own nodes: 1 to {}", nodes)) }
}
/// What outlasts the program, beside the key
fn state_file(key: &Path) -> PathBuf { let mut f = key.as_os_str().to_owned(); f.push(".state"); f.into() }
/// What the prober knows of a network: the highest next number that was believed, and the identity of each entry
#[derive(Clone, Debug, Default, PartialEq)]
struct Kept { next: i64, entries: BTreeMap<String, String> }
/// None: it is not in this form
fn read_state(v: &Value) -> Option<(String, BTreeMap<String, Kept>)> {
    let networks = v["networks"].as_object()?.iter().map(|(name, k)| {
        let entries = k["entries"].as_object()?.iter().map(|(u, a)| Some((u.clone(), a.as_str().filter(|a| crate::services::is_address(a))?.to_string()))).collect::<Option<_>>()?;
        Some((name.clone(), Kept { next: k["next"].as_i64().filter(|n| (0..1 << 53).contains(n))?, entries }))
    }).collect::<Option<_>>()?;
    Some((v["prober"].as_str()?.to_string(), networks))
}
/// Each entry has a line of its own: an operator can take one out (docs/PROBERS.md)
fn state_text(prober: &str, networks: &BTreeMap<String, Kept>) -> String {
    let l: serde_json::Map<String, Value> = networks.iter().map(|(name, k)| (name.clone(), json!({ "next": k.next, "entries": k.entries }))).collect();
    format!("{:#}\n", json!({ "prober": prober, "networks": l }))
}

struct Outcome { url: String, address: String, work: &'static str, success: bool }
/// A mail that was left at the own node `at`
struct Pending { kind: i64, tag: String, text: String, at: String }
/// Who is asked for `mesaj` in a round. An envelope stays at all nodes for a week, so an entry whose results were good `STEADY` times in a row in this run is asked in one round of
/// `one_in` only. Every other one is asked in each round: one that is new, that comes back, or that has just failed. The chance comes from the random numbers of this computer and
/// from nothing else, and nobody is told: a node cannot reckon in which rounds it is asked
struct Turns { one_in: usize, good: HashMap<String, u32> }
/// After so many good results in a row a score is 0.6 or more, wherever it began: so nobody is asked less often on the way there
const STEADY: u32 = 9;
impl Turns {
    /// `same`: the identity of an entry, if it is known. Two entries of one node have one result, and the good one counts: so if one is asked, the other one is too
    fn draw(&self, entries: &[String], same: impl Fn(&str) -> Option<String>) -> Vec<bool> {
        let alone: Vec<bool> = entries.iter().map(|u| self.good.get(u).is_none_or(|n| *n < STEADY) || random_order(self.one_in) == 0).collect();
        let who: Vec<Option<String>> = entries.iter().map(|u| same(u)).collect();
        (0..entries.len()).map(|i| alone[i] || who[i].is_some() && (0..entries.len()).any(|j| alone[j] && who[j] == who[i])).collect()
    }
    fn note(&mut self, entry: &str, good: bool) { let n = self.good.entry(entry.into()).or_default(); *n = if good { n.saturating_add(1) } else { 0 }; }
}
struct Prober {
    k: Account, nodes: Vec<String>, mail_wait: i64,
    asks: Asks,
    /// so many entries are asked at once
    workers: usize,
    /// from the end of a round to the next one, and the round in which it was last said that a round can take longer than half of it
    interval: Duration, said_long: i64,
    /// the round in which entries were last named that have never said who they are, and the one in which it was last said that the state cannot be written
    said_unknown: i64, said_unwritten: Option<i64>,
    /// the number for the cuts of this entry and kind (`CUT`), and whether it was said that they count as failed
    cuts: HashMap<(String, &'static str), (u32, bool)>,
    turns: Turns,
    /// for each kind the rounds in a row in which it was not measured
    unmeasured: [u32; 4],
    pages: HashMap<String, Vec<u8>>, page_order: VecDeque<String>,   // file hash -> content (verified), at most 12
    mail_secret: StaticSecret, mail_public: String, mail_queue: VecDeque<Pending>,
    /// the page to ask for in the next round, from those that the own node in use named in this one: so it had a round's time to reach the others
    drawn: Option<String>,
    seq: Option<i64>, kind: i64, last_page: i64,
    /// rounds on their way into the chain, the network's name, and whether the next block takes records (only with `proberRecordHeight`)
    outbox: Outbox, network: Option<String>,
    /// this run stays on the network of the first own node that could be used
    fixed: bool,
    /// so many entries of `nodes`, from the first on, are its own. No other one is ever asked for what counts, however late or silent these are
    own: usize,
    /// own nodes that said in this round that they are up to date; the one that has the job; what the rules of an own node said last
    fit: HashSet<String>, uses: Option<String>, rules: Option<Value>,
    /// what each own node said last of its rules
    rules_of: HashMap<String, Value>,
    /// the round in which it was last said that no own node is up to date
    said_late: Option<i64>,
    /// the round in which the own nodes were last compared, and the next number that each of them said then
    compared: Option<i64>, numbers: Vec<(String, i64)>,
    /// what outlasts the program, for each network by its name: also the identity of each entry, so that a score can drop when it is not there. In which file, and what stands there
    kept: BTreeMap<String, Kept>, file: Option<PathBuf>, written: String,
    /// the network whose number has been taken from there
    taken: Option<String>,
    /// what the operator should know, not printed yet
    lines: Vec<String>,
    #[cfg(test)]
    heard: Vec<String>,
}
impl Prober {
    fn new(k: Account, nodes: Vec<String>, own: usize, mail_wait: i64) -> Prober {
        let (mail_secret, mail_public) = derive_mailbox(&random32(), 0);            // new on every start, only for probe mails
        Prober { k, nodes, mail_wait, asks: Asks::default(), workers: 1, interval: Duration::from_secs(300), said_long: -1_000_000_000, said_unknown: -1_000_000_000, said_unwritten: None, cuts: HashMap::new(), turns: Turns { one_in: if cfg!(test) { 1 } else { 4 }, good: HashMap::new() }, unmeasured: [0; 4], pages: HashMap::new(), page_order: VecDeque::new(), drawn: None, mail_secret, mail_public, mail_queue: VecDeque::new(), seq: None, kind: 0, last_page: -1_000_000_000, outbox: Outbox::default(), network: None, fixed: false,
            own: own.max(1), fit: HashSet::new(), uses: None, rules: None, rules_of: HashMap::new(), said_late: None, compared: None, numbers: Vec::new(), kept: BTreeMap::new(), file: None, written: String::new(), taken: None, lines: Vec::new(), #[cfg(test)] heard: Vec::new() }
    }
    /// Reads what an earlier run has left there, and keeps it there from now on. With a file that cannot be read nothing begins: what it knew would be lost without a word
    fn keeps(&mut self, file: PathBuf) -> Result<(), String> {
        let named = |why: String| format!("{}: {}. It holds the next number in the chain and the identities of the entries of --nodes. Put it right, or move it away: then the prober begins without them", file.display(), why);
        match std::fs::read_to_string(&file) {
            Ok(s) => {
                let (prober, kept) = serde_json::from_str(&s).ok().and_then(|v| read_state(&v)).ok_or_else(|| named("this is not the state of a prober".into()))?;
                if prober != self.k.address { return Err(named(format!("it belongs to the prober {}, and this one is {}", prober, self.k.address))); }
                for (name, k) in &kept {
                    // 0: none was ever believed, or the network has no records, and then none is kept
                    if k.next > 0 { self.lines.push(format!("kept from before, network \"{}\": {} is the next number in the chain", name, k.next)); }
                    for (u, a) in &k.entries { self.lines.push(format!("kept from before, network \"{}\": {} is measured as {}", name, u, a)); }
                }
                (self.kept, self.written) = (kept, s);
            }
            Err(e) if e.kind() == std::io::ErrorKind::NotFound => {}
            Err(e) => return Err(named(format!("cannot be read ({})", e))),
        }
        self.file = Some(file);
        Ok(())
    }
    /// what is known of the network that the prober is on
    fn here(&mut self) -> &mut Kept { self.kept.entry(self.network.clone().unwrap_or_default()).or_default() }
    /// As soon as the network is known. A number of another network says nothing about this one
    fn use_number(&mut self) {
        if self.taken.is_some() { return; }
        self.taken = Some(self.network.clone().unwrap_or_default());
        let next = self.here().next;
        self.outbox.go_on_from(next);
    }
    fn keep_state(&mut self) {
        if self.taken == Some(self.network.clone().unwrap_or_default()) { let next = self.outbox.passed(); self.here().next = next; }
        let text = state_text(&self.k.address, &self.kept);
        let Some(f) = self.file.as_ref().filter(|_| text != self.written) else { return };
        // what is not there yet is tried again each time, and said once in a round
        match crate::chain_file::replace(f, text.as_bytes()) {
            Ok(()) => self.written = text,
            Err(e) => if self.said_unwritten.replace(self.kind) != Some(self.kind) { self.lines.push(format!("WARNING: cannot write {}: {}. It is tried again", f.display(), e)); }
        }
    }
    /// The entry's identity on this network. One entry has one: the first that it gives, for as long as the file is there
    fn identity(&mut self, url: &str, said: Option<&str>) -> Option<String> {
        let kept = self.here();
        if let Some(a) = kept.entries.get(url) { return Some(a.clone()); }
        let a = said?.to_string();
        let same = kept.entries.iter().find(|x| *x.1 == a).map(|x| x.0.clone());
        kept.entries.insert(url.into(), a.clone());
        self.lines.push(match same { None => format!("{} is measured as {}", url, a), Some(u) => format!("WARNING: {} is measured as {}, like {}: they count as one node", url, a, u) });
        Some(a)
    }
    /// Can this own node be used, by its own word? The first one that can says on which network this run is
    fn usable(&mut self, u: &str, state: Result<&Value, Late>) -> Result<(), Late> {
        let d = state?;
        up_to_date(Some(d))?;
        let network = network_of(&d["kural"]);
        if self.fixed && network != self.network { return Err(Late::OtherNetwork); }
        let is = d["adres"].as_str().filter(|a| crate::services::is_address(a)).ok_or(Late::OtherIdentity)?;
        if self.kept.get(network.as_deref().unwrap_or_default()).and_then(|k| k.entries.get(u)).map_or(false, |a| a != is) { return Err(Late::OtherIdentity); }
        if !self.fixed { self.on(network); self.fixed = true; self.use_number(); }
        Ok(())
    }
    /// The network of this run, or what stands for it as long as no own node could be used. What was measured under one name is not signed under another
    fn on(&mut self, network: Option<String>) {
        if network != self.network && !self.outbox.is_empty() {
            self.lines.push(format!("WARNING: the network is \"{}\" and not \"{}\", as was said before: the {} rounds that wait are dropped", network.as_deref().unwrap_or(""), self.network.as_deref().unwrap_or(""), self.outbox.rounds()));
            self.outbox = Outbox::default();
        }
        self.network = network;
    }
    fn own(&self) -> &[String] { &self.nodes[..self.own.min(self.nodes.len())] }
    fn say(&mut self) {
        #[cfg(test)]
        self.heard.extend(self.lines.iter().cloned());
        for l in self.lines.drain(..) { println!("{} prober {}", clock(), l); }
    }
    /// This own node has the job from now on. `why`: what is wrong with those before it
    fn use_node(&mut self, u: &str, why: &[(String, Late)]) {
        if self.uses.as_deref() == Some(u) { return; }
        let first = self.uses.replace(u.into()).is_none() && why.is_empty();
        if !first { self.lines.push(format!("the rounds go to {} now{}", u, why.iter().map(|(u, l)| format!("; {}: {}", u, l)).collect::<String>())); }
    }
    /// No own node is up to date: one line in each round
    fn nobody(&mut self, why: &[(String, Late)]) {
        if self.said_late.replace(self.kind) == Some(self.kind) { return; }
        self.uses = Some(String::new());
        self.lines.push(format!("WARNING: no node of its own is up to date{}: the rounds wait, and no page, no name and no mail is asked for{}", why.iter().map(|(u, l)| format!("; {}: {}", u, l)).collect::<String>(),
            if self.own().len() < self.nodes.len() { ". The other entries of --nodes are only measured; if more of them are yours, --own says how many" } else { "" }));
    }
    /// What all own nodes that are up to date say alike. None: one of them says something else, or nothing
    fn agreed<T: PartialEq>(of: &[String], ask: impl Fn(&str) -> Option<T>) -> Option<T> {
        let mut l = of.iter().map(|u| ask(u));
        let first = l.next()??;
        l.all(|x| x.as_ref() == Some(&first)).then_some(first)
    }
    /// The stamps of a round, all before anybody is asked: the work for one never runs in the time of a request. One goes with everything that is left at a node: only a network with
    /// the fee rule looks at it, and whether this is one would be the word of an own node. They do not grow old: what one is made over has no height and no time in it.
    /// The first is for the mail, the others are for an envelope for each entry that is asked for `mesaj`
    fn stamps(&mut self, mut of: Vec<(String, i64, Value)>) -> Option<Vec<Value>> {
        let begin = Instant::now();
        let made = side_by_side(of.len(), std::thread::available_parallelism().map_or(1, |n| n.get()), |i| prepare_stamp(&of[i].0, of[i].1));
        let (n, fits) = workers(self.interval, begin.elapsed(), self.nodes.len());
        self.workers = n;
        if !fits && self.kind - self.said_long >= 20 {
            self.said_long = self.kind;
            self.lines.push(format!("WARNING: {} entries, and {} are asked at once at most. The stamps of this round took {} s: if many entries take all their time, it takes longer than half the interval", self.nodes.len(), n, begin.elapsed().as_secs()));
        }
        for (x, stamp) in of.iter_mut().zip(made) { x.2["damga"] = json!(stamp?); }
        Some(of.into_iter().map(|x| x.2).collect())
    }
    fn one_kind(&mut self) {
        self.asks.anew();
        let (own, nodes) = (self.own, self.nodes.clone());
        let (text, tag) = (random_hex(12), random_hex(12));
        let Some(envelope) = write_mail(&self.k, &self.mail_public, "deneme", &text, now_()) else { self.lines.push("WARNING: no mail can be written: this round is not made".into()); return self.say() };
        let mut to_leave = vec![(mail_stamp_text(&tag, &envelope), STAMPS.1, json!({ "etiket": tag, "zarf": envelope }))];
        // its own nodes in every round: nobody can fail without the good answer of one. What is written of them follows the same chance as for all others
        let kept = self.kept.get(self.network.as_deref().unwrap_or_default()).map(|k| k.entries.clone()).unwrap_or_default();
        let turn = self.turns.draw(&nodes, |u| kept.get(u).cloned());
        for _ in (0..nodes.len()).filter(|i| turn[*i] || *i < own) {
            let (tag, r) = (random_hex(12), [random32(), random32()].concat());
            let envelope = json!({ "icerik": base64_encode(&r[..48]) });
            to_leave.push((message_stamp_text(&tag, &envelope), STAMPS.0, json!({ "etiket": tag, "zarf": envelope })));
        }
        let Some(mut to_leave) = self.stamps(to_leave) else { self.lines.push("WARNING: the stamps cannot be made: this round is not made".into()); return self.say() };
        let new_mail = to_leave.remove(0);
        let mut to_leave = to_leave.into_iter();
        let to_leave: Vec<Option<Value>> = (0..nodes.len()).map(|i| if turn[i] || i < own { to_leave.next() } else { None }).collect();
        let [about, there, back, proof, letter, owner] = ends_of();
        let (mut states, mut none): (HashMap<String, Value>, HashMap<String, No>) = Default::default();
        // of one that is only measured the identity is needed and nothing else: it comes before the lists, so their length does not matter. An own node whose whole answer cannot be used
        // is not up to date; as an entry it is measured by the same question as all others
        let said = { let asks = &self.asks; side_by_side(nodes.len(), self.workers, |i| {
            let whole = if i < own { asks.get(&nodes[i], "/status", about, &STATUS) } else { Err(No::Cut) };
            let late = whole.as_ref().err().copied();
            let is = match whole { Err(No::Cut | No::Bad) => asks.first(&nodes[i], "/status", Ends { most: ABOUT, ..about }, "adres").map(|a| json!({ "adres": a })), x => x };
            (is, late)
        }) };
        // where the program itself broke, nothing is known of the entry
        let mut broke: HashSet<String> = HashSet::new();
        // of the own nodes: why the whole answer is none
        let mut no_whole: HashMap<String, Late> = HashMap::new();
        for (url, d) in nodes.iter().zip(said) {
            let Some((d, late)) = d else { broke.insert(url.clone()); no_whole.insert(url.clone(), Late::Broke); continue };
            if let Some(e) = late { no_whole.insert(url.clone(), e.into()); }
            match d { Ok(d) => { states.insert(url.clone(), d); } Err(e) => { none.insert(url.clone(), e); } }
        }
        let list = |of: &dyn Fn(&String) -> bool| nodes.iter().filter(|u| of(u)).map(|u| u.as_str()).collect::<Vec<_>>().join(", ");
        // what the prober itself could not do says nothing of an entry: no place or no thread to look its name up, or nobody answered the lookup. Where the system does not tell that from
        // a name that is gone, another entry by name that is only measured has to have led to a public address: own nodes and names of the own network can be known without a name server
        let not_looked = list(&|u| none.get(u) == Some(&No::Here));
        if !not_looked.is_empty() { self.lines.push(format!("WARNING: the prober itself could not look up the names of {}: not measured in this round", not_looked)); }
        let gone_or_not = !self.asks.tells && nodes[own.min(nodes.len())..].iter().any(|u| self.asks.leads_out(u));
        let not_known = list(&|u| none.get(u) == Some(&No::Unknown) && !gone_or_not);
        if !not_known.is_empty() { self.lines.push(format!("WARNING: the names of {} led nowhere, and it is not known whether they are gone or cannot be looked up here: not measured in this round", not_known)); }
        let unseen: HashSet<String> = nodes.iter().filter(|u| matches!(none.get(*u), Some(No::Here | No::Unknown)) && !(gone_or_not && none.get(*u) == Some(&No::Unknown))).cloned().collect();
        if states.is_empty() {
            if !broke.is_empty() { self.lines.push(format!("WARNING: the program itself broke while it asked {}: not measured in this round", list(&|u| broke.contains(u)))); }
            self.lines.push("WARNING: no node of --nodes gives a /status that can be used: this round is not made".into());
            return self.say();
        }
        // What the others are measured by (the pages, the owner of a name) comes from own nodes that are up to date, and from nobody else
        let looks: Vec<(String, Result<(), Late>)> = self.own().to_vec().into_iter().map(|u| { let is = self.usable(&u, match no_whole.get(&u) { Some(l) => Err(*l), None => states.get(&u).ok_or(Late::NoAnswer) }); (u, is) }).collect();
        let ready: Vec<String> = looks.iter().filter(|x| x.1.is_ok()).map(|x| x.0.clone()).collect();
        let late: Vec<(String, Late)> = looks.iter().take_while(|x| x.1.is_err()).filter_map(|x| Some((x.0.clone(), x.1.err()?))).collect();
        self.fit = ready.iter().cloned().collect();
        for u in self.own().to_vec() { if let Some(d) = states.get(&u).filter(|d| d["kural"].is_object()) { self.rules_of.insert(u, d["kural"].clone()); } }
        // One that is not up to date may have an old rules file. Its rules count only as long as nobody else has said any: whether a round can wait
        if let Some(k) = ready.first().or(self.own().iter().find(|u| self.rules_of.contains_key(*u)).filter(|_| self.rules.is_none())).and_then(|u| self.rules_of.get(u)) { self.rules = Some(k.clone()); }
        if let Some(k) = &self.rules {
            for u in self.own().to_vec() { if self.rules_of.get(&u).map_or(false, |x| (record_height(x), network_of(x)) != (record_height(k), network_of(k))) { self.lines.push(format!("WARNING: the rules of {} are others than those that are used (proberRecordHeight or network)", u)); } }
        }
        match ready.first() { Some(u) => { let u = u.clone(); self.use_node(&u, &late) } None => self.nobody(&late) }
        let Some(rules) = self.rules.clone() else { self.lines.push("WARNING: none of its own nodes has answered since the start: this round is not written".into()); return self.say(); };
        // the network name (on a named network a tx carries it)
        if !self.fixed { self.on(network_of(&rules)); }
        // Whoever gives another identity than its own, or none that an identity can be, has failed in this round
        let (mut known, mut wrong): (HashMap<String, String>, HashSet<String>) = Default::default();
        for url in self.nodes.clone() {
            let said = states.get(&url).map(|d| d["adres"].as_str().filter(|a| crate::services::is_address(a)).map(String::from));
            let is = self.identity(&url, said.as_ref().and_then(|a| a.as_deref()));
            if let Some(said) = said.filter(|a| a.is_none() || *a != is) {
                let what = said.map_or("no identity (adres)".to_string(), |a| format!("the identity {}", a));
                self.lines.push(format!("WARNING: {} gives {}: {}", url, what, is.as_ref().map_or("it is not measured".to_string(), |a| if ready.is_empty() { format!("nothing is written in this round for {}, as which it is measured", a) } else { format!("everything counts as failed for {}, as which it is measured", a) })));
                states.remove(&url);
                wrong.insert(url.clone());
            }
            if let Some(a) = is { known.insert(url, a); }
        }
        let unknown = |e: No| list(&|u| !known.contains_key(u) && !unseen.contains(u) && none.get(u) == Some(&e));
        let (silent, no_use, no_name) = (unknown(No::Silent), unknown(No::Bad), [unknown(No::NoName), unknown(No::Unknown)].into_iter().filter(|l| !l.is_empty()).collect::<Vec<_>>().join(", "));
        if !(silent.is_empty() && no_use.is_empty() && no_name.is_empty()) && self.kind - self.said_unknown >= 20 {
            self.said_unknown = self.kind;
            // with records the scores of a node without results are deleted (docs/PROBERS.md, "Nodes that are no longer tested")
            let score = if record_height(&rules) != 0 { "is deleted after some time without results" } else { "stands still" };
            for (what, l) in [("no answer", silent), ("no /status that can be used", no_use), ("a name that leads nowhere", no_name)] { if !l.is_empty() { self.lines.push(format!("WARNING: {}, and it is not known who they are: {}. They are not measured, and a score that they have {}", what, l, score)); } }
        }
        self.keep_state();
        let mut result: Vec<Outcome> = Vec::new();
        // what the own node in use does not take or give, and what is not asked for that reason
        let mut misses: Vec<String> = Vec::new();
        let why = |e: No| Late::from(e).to_string();
        let taken = |r: Result<(u16, Value), No>| match r { Ok((_, v)) if v["tamam"] == true => None, Ok((_, v)) => Some(format!("it says no: {}", v["hata"].as_str().map_or("without a reason".into(), |w| w.chars().filter(|c| c.is_ascii_alphanumeric() || *c == '-').collect::<String>()))), Err(e) => Some(why(e)) };
        // ---- site: the page that was drawn a round ago, if the own nodes still name it; every node is asked for its salted hash
        let mut page = None;
        if let (Some(u), Some(hash_)) = (ready.first(), self.drawn.take()) {
            let names = |u: &String| self.asks.each(u, "/sites", long(3000), &SITE, |s| s["ozetler"].as_array().map_or(false, |o| o.iter().any(|x| *x == hash_.as_str())));
            let first = names(u);
            if let Err(e) = first { misses.push(format!("it does not name its pages (/sites: {}), so no page is asked for", why(e))); }
            else if first == Ok(false) { misses.push("it does not name the page any more that was drawn a round ago, so none is asked for".into()); }
            else if !ready[1..].iter().all(|u| names(u) == Ok(true)) {
                self.lines.push("WARNING: its own nodes do not name the same pages: no page is asked for in this round".into());
            } else {
                // the own nodes name the page, and they give it: no other one spends its time on that
                if !self.pages.contains_key(&hash_) {
                    for url in &ready {
                        let inner = self.asks.bytes(url, &format!("/file/{}", escape(&hash_)), Ends { first: ms(8000), all: ms(30_000), most: FILE }).ok();
                        if let Some(inner) = inner.filter(|inner| file_hash(inner) == hash_) {
                            self.pages.insert(hash_.clone(), inner); self.page_order.push_back(hash_.clone());
                            if self.page_order.len() > 12 { if let Some(old) = self.page_order.pop_front() { self.pages.remove(&old); } }
                            break;
                        }
                    }
                }
                if self.pages.contains_key(&hash_) { page = Some(hash_); }
                else { self.lines.push(format!("WARNING: none of its own nodes gives the file {} that they name: no page is asked for in this round", hash_)); }
            }
        }
        // ---- mail: leave one at an own node, which passes it on; ask all nodes for the one left mail_wait rounds ago. Whether they should have it, an own node says too
        if let Some(target) = ready.first() {
            match taken(self.asks.post(target, "/mail", &new_mail, short(4000), &DONE)) {
                None => self.mail_queue.push_back(Pending { kind: self.kind, tag, text, at: target.clone() }),
                Some(w) => misses.push(format!("it does not take the probe mail ({}), so {} rounds from now there is none to ask for", w, self.mail_wait)),
            }
        }
        // one in a round: a record has one mail result for each node
        let mail = if self.mail_queue.front().map_or(false, |m| self.kind - m.kind >= self.mail_wait) { self.mail_queue.pop_front() } else { None };
        // ---- name: one that is registered on the chain; a node that names the correct owner gets the name share
        let mut right = None;
        let mut one = OneOf::new();
        // a network without names has nothing to measure there
        let mut nothing_there = false;
        if let Some(u) = ready.first() {
            match self.asks.each(u, "/name-list", long(3000), &TEXT, |x| { one.comes(|| x.as_str().unwrap_or("").to_string()); false }) {
                Ok(_) => nothing_there = one.is.is_none(),
                Err(e) => { one.is = None; misses.push(format!("it does not name the names (/name-list: {}), so no name is asked for", why(e))); }
            }
        }
        if let (Some(u), false) = (ready.first(), misses.is_empty()) { self.lines.push(format!("WARNING: its own node {}: {}", u, misses.join("; "))); }
        if let Some(name) = one.is.map(|n| escape(&n)) {
            let path_ = format!("/name/{}", name);
            let correct = Self::agreed(&ready, |u| self.asks.get(u, &path_, short(3000), &OWNER).ok().and_then(|d| d["sahip"].as_str().map(|s| s.to_string())));
            if correct.is_none() { self.lines.push(format!("WARNING: its own nodes do not name the same owner for {}.jj, or none: no name is asked for in this round", name)); }
            right = correct.map(|c| (path_, c));
        }
        // ---- now every entry is asked, several at once and each one thing after the other
        let (asks, secret) = (&self.asks, &self.mail_secret);
        let page = page.and_then(|h| Some((self.pages.get(&h)?, h)));
        // all mail under the tag comes in one answer, the oldest first; the reading ends with this one
        let has_mail = |url: &str| mail.as_ref().map(|m| asks.each(url, &format!("/mail/{}", m.tag), letter, &MAIL, |x| open_mail(&x["zarf"], secret).map_or(false, |a| a.text == m.text)).map_or_else(Did::from, Did::of));
        let message = |url: &str, g: &Value| {
            match asks.post(url, "/envelope", g, there, &DONE) {
                Ok(x) if x.1["tamam"] == true => {
                    std::thread::sleep(pause());
                    asks.each(url, &format!("/envelope/{}", g["etiket"].as_str().unwrap_or("")), back, &ENVELOPE, |z| z["icerik"] == g["zarf"]["icerik"]).map_or_else(Did::from, Did::of)
                }
                // somebody else can have filled it
                Ok(x) if x.1["hata"] == "full" => Did::Full,
                // it has room only for one with more work than is usual
                Ok(x) if x.1["hata"] == "stamp" && crate::chain::full(x.1.get("bits")).is_some_and(|b| b > STAMPS.0) => Did::Full,
                Ok(_) => Did::No,
                Err(e) => e.into(),
            }
        };
        let asked = [true, page.is_some(), mail.is_some(), right.is_some()];
        // for each kind that is asked for in this round
        let showed: Vec<Option<[Option<Did>; 4]>> = side_by_side(nodes.len(), self.workers, |i| {
            let url = nodes[i].as_str();
            if broke.contains(url) || unseen.contains(url) { return [None; 4]; }
            if !states.contains_key(url) { return asked.map(|a| a.then_some(none.get(url).map_or(Did::No, |e| (*e).into()))); }
            let of_page = |(inner, hash_): &(&Vec<u8>, String)| {
                let salt = random_hex(16);
                let expected = site_proof(inner, &salt);
                asks.get(url, &format!("/site-proof/{}?salt={}", hash_, salt), proof, &PROOF).map_or_else(Did::from, |c| Did::of(expected.is_some() && c["kanit"].as_str() == expected.as_deref()))
            };
            let of_name = |(path_, correct): &(String, String)| asks.get(url, path_, owner, &OWNER).map_or_else(Did::from, |c| Did::of(c["sahip"].as_str() == Some(correct.as_str())));
            [to_leave[i].as_ref().map(|g| message(url, g)), page.as_ref().map(of_page), has_mail(url), right.as_ref().map(of_name)]
        });
        broke.extend(nodes.iter().zip(&showed).filter(|x| x.1.is_none()).map(|x| x.0.clone()));
        let showed: Vec<[Option<Did>; 4]> = showed.into_iter().map(|s| s.unwrap_or([None; 4])).collect();
        if !broke.is_empty() { self.lines.push(format!("WARNING: the program itself broke while it asked {}: not measured in this round", list(&|u| broke.contains(u)))); }
        // ---- THE PRINCIPLE: a failure of an entry is written only if an own node passed the very same question in the same round. Of an entry that gave no /status, or another identity,
        // that question is /status, and the own node in use has answered it; else it is the request of the kind
        let used = ready.first();
        // the mail: did it reach a node where it was not left? With a second own node that one says so; one own node alone can only show that it has it. What came in between could have
        // changed the answers, so it is asked once more before anybody fails
        let had: Vec<&String> = nodes.iter().zip(&showed).filter(|(u, s)| s[2] == Some(Did::Yes) && ready.contains(u)).map(|x| x.0).collect();
        let left_at = mail.as_ref().map(|m| m.at.as_str());
        let others: Vec<&String> = had.iter().copied().filter(|u| ready.len() == 1 || left_at != Some(u.as_str())).collect();
        let by_request = |what: &dyn Fn(Did) -> bool| nodes.iter().zip(&showed).any(|(u, s)| states.contains_key(u) && s[2].is_some_and(what));
        let reached = !others.is_empty() && (!by_request(&|d| d != Did::Yes) || others.iter().any(|u| has_mail(u) == Some(Did::Yes)));
        if mail.is_some() && used.is_some() {
            if had.is_empty() { self.lines.push("WARNING: none of its own nodes has the mail that was left there: nobody is measured by it in this round".into()); }
            else if by_request(&|d| d == Did::No) && !reached {
                self.lines.push(if others.is_empty() { format!("WARNING: of its own nodes only {} has the mail, where it was left: nobody fails for it in this round", left_at.unwrap_or("")) } else { "WARNING: none of its own nodes has the mail any more that was left there: nobody fails for it in this round".into() });
            }
        }
        let mut left_out: Vec<(Did, String)> = Vec::new();
        for (w, work) in ["mesaj", "site", "mail", "isim"].into_iter().enumerate() {
            let of_own = used.and_then(|u| nodes.iter().position(|x| x == u)).and_then(|i| showed[i][w]);
            // `passed`: a failure can be written, and the number of the cuts moves; `counts`: a good answer is written
            let passed = if work == "mail" { reached } else { of_own == Some(Did::Yes) };
            let counts = if work == "mail" { !had.is_empty() } else { passed || used.is_none() };
            if let (Some(u), true, false, true) = (used, asked[w], passed, work != "mail") {
                let why = match of_own { Some(Did::Cut) => "its answer is cut", Some(Did::Full) => "its store is full", Some(_) => "it fails", None => "the program broke" };
                self.lines.push(format!("WARNING: its own node {} does not do {} itself ({}): nobody is measured by it in this round", u, work, why));
            }
            // the first mail is due only after so many rounds
            let due = match work { "mail" => self.kind >= self.mail_wait, "isim" => !nothing_there, _ => true };
            self.unmeasured[w] = if asked[w] && counts || !due { 0 } else { self.unmeasured[w] + 1 };
            if self.unmeasured[w] >= UNMEASURED { self.lines.push(format!("WARNING: {} has not been measured for {} rounds: scores of nodes that are up stand still", work, self.unmeasured[w])); }
            for (url, did) in nodes.iter().zip(&showed).zip(&turn).filter_map(|((u, s), turn)| Some((u, s[w].filter(|_| w != 0 || *turn)?))) {
                let by_status = !states.contains_key(url);
                if !counts && !by_status { continue; }
                // a debt is one of the kind, so it moves only when the own node passed the kind
                let shown = if by_status && did == Did::No { used.is_some() } else { passed };
                // it has not said yet who it is
                let Some(address) = known.get(url) else { if did == Did::Cut { left_out.push((did, format!("{} {}", url, work))); } continue };
                let (number, said) = self.cuts.entry((url.clone(), work)).or_default();
                let success = match did {
                    Did::Yes => {
                        if shown { *number = number.saturating_sub(1); }
                        // the next cut would be none again
                        if *said && *number + CUT <= CUTS { *said = false; self.lines.push(format!("{} {}: an answer that is cut or full, or a name that is gone, counts as not measured again", url, work)); }
                        Some(true)
                    }
                    Did::No => { if !shown { continue; } Some(false) }
                    _ if !shown => None,
                    _ if *number + CUT <= CUTS => { *number += CUT; None }
                    _ => {
                        if !std::mem::replace(said, true) { self.lines.push(format!("WARNING: {} {} goes on being {}: from now on that counts as failed", url, work, did.words().0)); }
                        Some(false)
                    }
                };
                if w == 0 { self.turns.note(url, success == Some(true)); }
                match success { Some(success) => result.push(Outcome { url: url.clone(), address: address.clone(), work, success }), None => left_out.push((did, format!("{} {}", url, work))) }
            }
        }
        for what in [Did::Cut, Did::Full, Did::NoName] {
            let l: Vec<&str> = left_out.iter().filter(|x| x.0 == what).map(|x| x.1.as_str()).collect();
            if !l.is_empty() { self.lines.push(format!("not measured, because {}: {}", what.words().1, l.join(", "))); }
        }
        // ---- now that everybody was asked: refresh the probe page now and then, and draw the page for the next round, a random file of a random site that the own node names
        if let Some(u) = ready.first() {
            if self.kind - self.last_page >= 30 {
                let inner = probe_page();
                let manifest = site_manifest(&self.k, &[("index.html".to_string(), inner.clone())], now_());
                match taken(self.asks.post(u, "/site", &json!({ "beyan": manifest, "icerik": base64_encode(&inner) }), short(5000), &DONE)) {
                    None => self.last_page = self.kind,
                    Some(w) => self.lines.push(format!("WARNING: its own node {}: it does not take the probe page ({}), so in the next round a page is asked for only if it names another one", u, w)),
                }
            }
            let mut one = OneOf::new();
            let mut take = |s: Value| { if let Some(l) = s["ozetler"].as_array().filter(|l| !l.is_empty()) { one.comes(|| l[random_order(l.len())].as_str().unwrap_or("").to_string()); } false };
            let read = self.asks.each(u, "/sites", long(3000), &SITE, &mut take);
            self.drawn = one.is.filter(|o| read.is_ok() && !o.is_empty());
            if self.drawn.is_none() { self.lines.push(format!("WARNING: its own node {}: {}, so in the next round no page is asked for", u, read.map_or_else(|e| format!("it does not name its pages (/sites: {})", why(e)), |_| "it has no page".into()))); }
        }
        // ---- write the results to the chain
        self.report(&result);
        if result.is_empty() && (asked[1..].contains(&true) || turn.contains(&true)) { self.lines.push("WARNING: nothing was measured in this round: nothing is written".into()); }
        // one result for each node and kind, in both forms: the good one counts
        let round = probes::merge(result.into_iter().map(|o| probes::Outcome { address: o.address, work: o.work, success: o.success }).collect());
        if record_height(&rules) != 0 {
            if !self.outbox.push(round) { self.lines.push(format!("WARNING: {} rounds wait for the chain; the oldest is given up", probes::WAITING)); }
            let asked = self.hand_over();
            // while its own node is below what was believed before, that is not a number in the chain: the round's line is about the wait
            if let Some(w) = self.outbox.waits().filter(|_| asked) { self.lines.push(format!("WARNING: the rounds wait: {} {}", self.uses.as_deref().unwrap_or(""), w)); }
            // also when something failed: with one own node this is all that shows whether the rounds come into the chain
            else if self.kind % 20 == 0 || self.outbox.rounds() == MANY { self.lines.push(format!("the next number in the chain is {}, and {} rounds wait", self.outbox.passed(), self.outbox.rounds())); }
            return self.say();
        }
        // without records nothing waits: what cannot be given now is not written
        let Some(open_) = ready.first() else { self.lines.push("WARNING: this round is not written".into()); return self.say(); };
        if self.seq.is_none() || self.kind % 10 == 0 { if let Some(s) = self.asks.get(open_, &format!("/seq/{}", self.k.address), short(3000), &SEQ).ok().and_then(|s| s["sira"].as_i64()) { self.seq = Some(s); } }
        let Some(mut seq) = self.seq else { self.lines.push(format!("WARNING: {} does not say the next number: this round is not written", open_)); return self.say() };
        for s in &round {
            let tx = self.k.signed(crate::wallet::add_network(vec![("tur", json!("deneme")), ("gon", json!(self.k.address)), ("dugum", json!(s.address)), ("is", json!(s.work)), ("basari", json!(s.success)), ("sira", json!(seq))], self.network.as_deref()));
            let (code_, data) = self.asks.post(open_, "/tx", &json!({ "tx": tx }), short(3000), &DONE).unwrap_or((0, Value::Null));
            if code_ == 200 && data.get("sonuc") == Some(&Value::Null) { seq += 1; self.seq = Some(seq); continue; }
            self.lines.push(format!("WARNING: {}: a result was {}; the rest of this round is not written", open_, data["sonuc"].as_str().map_or("not answered".into(), |w| format!("refused: {}", w))));
            self.seq = None;
            break;
        }
        self.say();
    }
    /// the round in the prober's own log
    fn report(&mut self, result: &[Outcome]) {
        let remaining: Vec<String> = result.iter().filter(|s| !s.success).map(|s| format!("{} {}", s.url.trim_start_matches("http://"), s.work)).collect();
        if !remaining.is_empty() { self.lines.push(format!("FAILED: {}", remaining.join(", "))); }
        else if self.kind % 20 == 0 && !result.is_empty() { self.lines.push(format!("{} probes ok ({} nodes)", result.len(), self.nodes.len())); }
    }
    fn view(&self, u: &str) -> Result<View, No> { self.asks.get(u, &format!("/probe-list/{}", self.k.address), Ends { most: VIEW_MOST, ..short(3000) }, &VIEW).and_then(|v| View::from_json(&v).ok_or(No::Bad)) }
    /// The node that gets what waits, and what it says: the first own one that is up to date. One that is still syncing names old numbers, takes a record with one,
    /// and the results are lost when it comes to the blocks that have that number already. One whose height or number is below what was seen before comes last: only if no other
    /// own node is up to date does the wait begin after which it is believed
    fn whom_to_ask(&mut self) -> Option<(String, View)> {
        let (mut why, mut below) = (Vec::new(), None);
        for u in self.own().to_vec() {
            let v = match self.view(&u) { Ok(v) => v, Err(e) => { self.fit.remove(&u); why.push((u, e.into())); continue } };
            // its word from the beginning of the round holds, unless it was started anew or has lost its blocks since; and before the first look nothing is known that shows that
            if !self.fit.contains(&u) || self.outbox.is_new() || self.outbox.is_below(&v) {
                let state = self.asks.get(&u, "/status", long(2500), &STATUS);
                if let Some(k) = state.as_ref().ok().map(|d| &d["kural"]).filter(|k| k.is_object()) { self.rules_of.insert(u.clone(), k.clone()); }
                if let Err(l) = self.usable(&u, state.as_ref().map_err(|e| (*e).into())) { self.fit.remove(&u); why.push((u, l)); continue; }
                self.fit.insert(u.clone());
            }
            // which form the next block takes follows from the rules, and one that says something else would stop this run or begin it anew
            let from = self.rules_of.get(&u).map_or(0, record_height);
            if v.compact != (from != 0 && v.height >= from) {
                if self.said_late.replace(self.kind) != Some(self.kind) { self.lines.push(format!("WARNING: {} says that block {} takes {}, and its rules say something else: it is not believed", u, v.height, if v.compact { "records" } else { "single results" })); }
                continue;
            }
            if self.outbox.is_below(&v) { why.push((u.clone(), Late::Below)); below = below.or(Some((u, v))); continue; }
            self.use_node(&u, &why);
            return Some((u, v));
        }
        if let Some((u, v)) = below { why.retain(|x| x.0 != u); self.use_node(&u, &why); return Some((u, v)); }
        if why.len() == self.own().len() { self.nobody(&why); }
        None
    }
    /// Sends what waits in the outbox, as far as that node can take it now. It is one of the prober's own (`--own`), and it is believed: it can say that a round is in the
    /// chain, or take it and keep it, and then that round is lost. What no node can do is have one round signed under a second number (`Outbox`)
    /// false: there was no node to ask
    fn hand_over(&mut self) -> bool {
        self.asks.anew();
        let Some((url, view)) = self.whom_to_ask() else { self.say(); return false };
        let (k, asks) = (&self.k, &self.asks);
        let notes = self.outbox.step(k, &view, self.network.as_deref(), |tx| {
            let (code_, data) = asks.post(&url, "/tx", &json!({ "tx": tx }), short(3000), &DONE).unwrap_or((0, Value::Null));
            match (code_, data.get("sonuc")) { (200, Some(Value::Null)) => Answer::Taken, (200, Some(Value::String(why))) => Answer::Refused(why.clone()), _ => Answer::Unknown }
        });
        for n in notes { self.lines.push(format!("WARNING: {}: {}", url, n)); }
        self.keep_state();
        self.compare(&url, view.mined);
        self.say();
        true
    }
    /// Once in a round: do the own nodes have the same results in the chain? What one of them had a round ago had time enough to come to all
    fn compare(&mut self, used: &str, mined: i64) {
        if self.compared.replace(self.kind) == Some(self.kind) { return; }
        let mut now = Vec::new();
        for u in self.own() {
            let said = if u == used { Some(mined) } else if self.fit.contains(u) { self.view(u).ok().map(|v| v.mined) } else { None };
            if let Some(n) = said { now.push((u.clone(), n)); }
        }
        let before = std::mem::replace(&mut self.numbers, now);
        let Some((who, most)) = before.iter().max_by_key(|x| x.1) else { return };
        for (u, n) in self.numbers.iter().filter(|x| x.1 < *most) { self.lines.push(format!("WARNING: {} said a round ago that the next number in the chain is {}, and {} says {} now", who, most, u, n)); }
    }
    /// waits for the next round, and meanwhile follows what is not in the chain yet
    fn wait(&mut self, interval: Duration) {
        let (end, look) = (Instant::now() + interval, Duration::from_secs_f64((interval.as_secs_f64() / 3.0).clamp(0.5, LOOK)));
        loop {
            let left = end.saturating_duration_since(Instant::now());
            if left.is_zero() { return; }
            std::thread::sleep(if self.outbox.is_empty() { left } else { left.min(look) });
            if !self.outbox.is_empty() && Instant::now() < end { self.hand_over(); }
        }
    }
}

pub fn run(o: HashMap<String, String>) {
    let path_ = match o.get("key") { Some(y) => y.clone(), None => { eprintln!("{}", USAGE); std::process::exit(1); } };
    let identity = match Identity::from_file(Path::new(&path_)) { Ok(k) => k, Err(e) => { eprintln!("ERROR: {}", e); std::process::exit(1); } };
    let k = account_from_seed(identity.seed());
    if o.contains_key("address") { println!("{}", k.address); return; }
    // --exit-with-parent: the prober exits when the launching program closes (stdin pipe closes); tests start it this way
    if o.contains_key("exit-with-parent") { std::thread::spawn(|| { let mut t = [0u8; 64]; while matches!(std::io::Read::read(&mut std::io::stdin(), &mut t), Ok(n) if n > 0) {} std::process::exit(0); }); }
    let nodes: Vec<String> = o.get("nodes").map(|d| d.split(',').filter(|x| !x.is_empty()).map(|x| x.to_string()).collect()).unwrap_or_default();
    let number = |name: &str, v: f64| o.get(name).and_then(|x| x.parse::<f64>().ok()).filter(|x| *x > 0.0).unwrap_or(v);
    let interval = Duration::from_millis((number("interval", DEFAULT_INTERVAL) * 1000.0) as u64);
    let own = own_count(o.get("own"), nodes.len()).unwrap_or_else(|e| { eprintln!("ERROR: {}", e); std::process::exit(1) });
    let mut d = Prober::new(k, nodes.clone(), own, number("mail-wait", 4.0) as i64);
    d.interval = interval;
    if let Err(e) = d.keeps(state_file(Path::new(&path_))) { eprintln!("ERROR: {}", e); std::process::exit(1); }
    println!("{} prober started, address {} nodes {}, its own: {} (--own {}); the other {} are only measured", clock(), &d.k.address[24..36], nodes.len(), nodes[..own].join(", "), own, nodes.len() - own);
    d.say();
    loop { d.one_kind(); d.kind += 1; d.wait(interval); }
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::io::{BufRead, BufReader, Read, Write};
    use std::sync::{Arc, Mutex};

    const NOW: i64 = 1_000_000_000_000;
    /// A node as far as the prober asks it here: what it says, and the txs that it was given. `mute`: no answer to /status; `page`: the one page that it has and names
    #[derive(Clone)]
    struct Said { network: &'static str, off: bool, mute: bool, height: i64, age: Option<i64>, mined: i64, compact: bool, from: i64, owner: &'static str, page: &'static str, txs: Vec<Value>, statuses: usize,
        /// what it says of itself instead of its identity (`changes`: another one each time); `fails`: it does nothing right; what the chain says instead of `height`, `compact` and `mined`; why it refuses a tx
        names: Option<String>, changes: bool, fails: bool, view: Option<Value>, refuses: Option<&'static str>,
        /// bytes without end where the path begins with this, or a byte now and then
        floods: Option<&'static str>, drips: bool,
        /// it holds as many envelopes, or as many mails, as it may; where the path begins with one of these it says nothing that is right; so many times `bad`, `hangs` and `floods` do not hold yet
        full: bool, wants: Option<i64>, full_mail: bool, bad: Vec<&'static str>, after: usize,
        /// so many MB of small lists in a good answer to `/status`; ms before each answer
        wide: usize, slow: u64,
        /// large mails under every tag, before or after the one that was left there; how often it is asked for mail before it has none any more; it names its page and does not give it
        crowd: usize, crowd_first: bool, mail_asks: usize, no_file: bool,
        /// after its identity `/status` goes on without an end; how often it was asked for a file
        long_tail: bool, files: usize,
        /// when it was asked for the first time; where the path begins with this: no answer at all; this text and then 24 MB of one letter; it wants a stamp with an envelope
        first: Option<Instant>, hangs: Option<&'static str>, one_long: Option<(&'static str, &'static str, u8)>, strict: bool,
        /// the mail and the envelopes that it has. Nodes that pass mail on to each other have one map
        mail: Arc<Mutex<HashMap<String, Value>>> }
    static NUMBER: std::sync::atomic::AtomicUsize = std::sync::atomic::AtomicUsize::new(1);
    fn identity() -> String { format!("302a300506032b6570032100{:064x}", NUMBER.fetch_add(1, std::sync::atomic::Ordering::SeqCst)) }
    impl Said {
        fn status(&self, address: &str) -> Value {
            json!({ "adres": if self.changes { identity() } else { self.names.clone().unwrap_or(address.into()) }, "yukseklik": self.height - 1, "agSaati": NOW, "sonZaman": self.age.map(|a| NOW - a * 60_000), "kural": { "blockTime": 60_000, "timedHeight": 1, "network": self.network, "proberRecordHeight": self.from } })
        }
    }
    /// the stamps that were made, by what they are made over, and when they were ready
    static STAMPED: Mutex<BTreeMap<String, Instant>> = Mutex::new(BTreeMap::new());
    pub(super) fn prepare_stamp(what: &str, bits: i64) -> u64 {
        let n = crate::wallet::prepare_stamp(what, bits);
        STAMPED.lock().unwrap().insert(what.into(), Instant::now());
        n
    }
    struct Stub { url: String, address: String, said: Arc<Mutex<Said>> }
    impl Stub {
        fn new(height: i64, age: i64) -> Stub {
            let address = identity();
            let l = std::net::TcpListener::bind("127.0.0.1:0").unwrap();
            let said = Arc::new(Mutex::new(Said { network: "box", off: false, mute: false, height, age: Some(age), mined: 0, compact: true, from: 1, owner: "right", page: "a page", txs: vec![], statuses: 0, names: None, changes: false, fails: false, view: None, refuses: None, floods: None, drips: false, full: false, wants: None, full_mail: false, bad: vec![], after: 0, wide: 0, slow: 0, crowd: 0, crowd_first: false, mail_asks: usize::MAX, no_file: false, long_tail: false, files: 0, first: None, hangs: None, one_long: None, strict: false, mail: Default::default() }));
            let (s, a, url) = (said.clone(), address.clone(), format!("http://{}", l.local_addr().unwrap()));
            std::thread::spawn(move || for mut c in l.incoming().flatten() {
                let Ok(half) = c.try_clone() else { continue };
                let (mut r, mut line, mut length) = (BufReader::new(half), String::new(), 0);
                if r.read_line(&mut line).is_err() { continue; }
                s.lock().unwrap().first.get_or_insert_with(Instant::now);
                loop { let mut h = String::new(); if r.read_line(&mut h).unwrap_or(0) < 3 { break; } if let Some(n) = h.to_lowercase().strip_prefix("content-length:") { length = n.trim().parse().unwrap_or(0); } }
                let mut body = Vec::new();
                let _ = r.take(length).read_to_end(&mut body);
                let slow = s.lock().unwrap().slow;
                if slow > 0 { std::thread::sleep(Duration::from_millis(slow)); }
                let mut s = s.lock().unwrap();
                let path_ = line.split(' ').nth(1).unwrap_or("");
                if s.off || s.mute && path_ == "/status" { continue; }
                let mut odd = s.bad.iter().copied().chain(s.hangs).chain(s.floods).any(|p| path_.starts_with(p));
                if odd && s.after > 0 { s.after -= 1; odd = false; }
                if odd && s.hangs.map_or(false, |p| path_.starts_with(p)) { std::thread::spawn(move || { std::thread::sleep(Duration::from_secs(60)); drop(c); }); continue; }
                if let Some((_, begin, letter)) = s.one_long.filter(|x| path_.starts_with(x.0)) {
                    drop(s);
                    let _ = c.write_all(format!("HTTP/1.1 200 OK\r\n\r\n{begin}").as_bytes());
                    for _ in 0..24 * 16 { if c.write_all(&[letter; 1 << 16]).is_err() { break; } }
                    continue;
                }
                if s.drips && path_ == "/status" || odd && s.floods.map_or(false, |p| path_.starts_with(p) && (p != "/" || path_ != "/status")) {
                    // it has an end, for the sake of the computer if the prober has none
                    let (piece, pause, times) = if s.drips { (vec![b' '], 100, 3000) } else { (vec![b' '; 1 << 16], 0, 1600) };
                    drop(s);
                    let _ = c.write_all(b"HTTP/1.1 200 OK\r\n\r\n");
                    for _ in 0..times { if c.write_all(&piece).is_err() { break; } std::thread::sleep(Duration::from_millis(pause)); }
                    continue;
                }
                if s.wide > 0 && path_ == "/status" {
                    let (rest, times) = (s.status(&a).to_string(), s.wide * 4);
                    drop(s);
                    let _ = c.write_all(b"HTTP/1.1 200 OK\r\n\r\n{\"wide\":[");
                    let piece = "[0],".repeat(1 << 16);
                    for _ in 0..times { if c.write_all(piece.as_bytes()).is_err() { break; } }
                    let _ = c.write_all(format!("[0]],{}", &rest[1..]).as_bytes());
                    continue;
                }
                if s.long_tail && path_ == "/status" {
                    drop(s);
                    let _ = c.write_all(format!("HTTP/1.1 200 OK\r\n\r\n{{\"ad\":\"x\",\"adres\":\"{a}\",\"bakiye\":{{").as_bytes());
                    for i in 0..3000 { if c.write_all(format!("\"{i}\":1,").as_bytes()).is_err() { break; } std::thread::sleep(Duration::from_millis(100)); }
                    continue;
                }
                if path_.starts_with("/file/") { s.files += 1; }
                if path_.starts_with("/mail/") { if s.mail_asks == 0 { s.mail = Default::default(); } else { s.mail_asks -= 1; } }
                let g = serde_json::from_slice::<Value>(&body).unwrap_or(Value::Null);
                let page = s.page.as_bytes();
                let answer = if odd && s.bad.iter().any(|p| path_.starts_with(p)) { Value::Null }
                    else if path_ == "/status" { s.statuses += 1; s.status(&a) }
                    else if path_ == "/tx" { if s.refuses.is_none() { s.txs.push(g["tx"].clone()); } json!({ "sonuc": s.refuses }) }
                    else if path_.starts_with("/probe-list/") && s.view.is_some() { s.view.clone().unwrap() }
                    else if path_.starts_with("/probe-list/") { json!({ "height": s.height, "compact": s.compact, "mined": s.mined, "waiting": 0, "nodesMax": 5000, "nodes": [] }) }
                    else if path_.starts_with("/seq/") { json!({ "sira": s.mined }) }
                    else if s.fails { Value::Null }
                    else if s.full && path_ == "/envelope" { json!({ "hata": "full" }) }
                    else if let (Some(bits), "/envelope") = (s.wants, path_) { json!({ "hata": "stamp", "bits": bits }) }
                    else if s.full_mail && path_ == "/mail" { json!({ "hata": "full" }) }
                    else if s.strict && path_ == "/envelope" && !crate::services::stamp_ok(&message_stamp_text(g["etiket"].as_str().unwrap(), &g["zarf"]), g.get("damga"), STAMPS.0) { json!({ "hata": "stamp" }) }
                    else if path_ == "/mail" || path_ == "/envelope" { s.mail.lock().unwrap().insert(g["etiket"].as_str().unwrap().into(), g["zarf"].clone()); json!({ "tamam": true }) }
                    else if let Some(tag) = path_.strip_prefix("/envelope/") { json!([s.mail.lock().unwrap().get(tag)]) }
                    else if let Some(tag) = path_.strip_prefix("/mail/") {
                        let (kept, large) = (json!({ "zarf": s.mail.lock().unwrap().get(tag) }), json!({ "zarf": { "icerik": "0".repeat(if s.crowd > 0 { 400_000 } else { 0 }) } }));
                        let mut l = vec![large; s.crowd];
                        l.insert(if s.crowd_first { s.crowd } else { 0 }, kept);
                        json!(l)
                    }
                    else if path_ == "/site" { json!({ "tamam": true }) }
                    else if path_ == "/name-list" { json!(["n"]) }
                    else if path_ == "/name/n" { json!({ "sahip": s.owner }) }
                    else if path_ == "/sites" { json!([{ "ozetler": [file_hash(page)] }]) }
                    else if let Some(q) = path_.strip_prefix(&format!("/site-proof/{}?salt=", file_hash(page))) { json!({ "kanit": site_proof(page, q) }) }
                    else { Value::Null };
                let answer = if path_ == format!("/file/{}", file_hash(page)) && !s.no_file { page.to_vec() } else { answer.to_string().into_bytes() };
                let _ = write!(c, "HTTP/1.1 200 OK\r\ncontent-length: {}\r\nconnection: close\r\n\r\n", answer.len());
                let _ = c.write_all(&answer);
            });
            Stub { url, address, said }
        }
        fn is(&self, f: impl FnOnce(&mut Said)) { f(&mut self.said.lock().unwrap()); }
        /// what comes to one of them comes to the other
        fn friend(self, of: &Stub) -> Stub { let m = of.said.lock().unwrap().mail.clone(); self.is(|s| s.mail = m); self }
        /// the txs since the last time
        fn got(&self) -> Vec<Value> { std::mem::take(&mut self.said.lock().unwrap().txs) }
    }
    /// as if a round had gone before, in which the page of the first one was drawn
    fn prober(l: &[&Stub], own: usize) -> Prober {
        let mut d = Prober::new(account_from_seed([1; 32]), l.iter().map(|s| s.url.clone()).collect(), own, 4);
        d.drawn = Some(file_hash(l[0].said.lock().unwrap().page.as_bytes()));
        d
    }
    /// what it said, but for the lines about new entries and about the results
    fn heard(d: &mut Prober) -> Vec<String> { std::mem::take(&mut d.heard).into_iter().filter(|l| !l.contains(" is measured as ") && !l.starts_with("FAILED: ") && !l.contains(" probes ok (")).collect() }
    /// What the program holds in memory, counted for each thread by itself: the small servers of the trials run in others
    struct Counting;
    thread_local! { static HELD: std::cell::Cell<(isize, isize)> = const { std::cell::Cell::new((0, 0)) }; }
    fn count(n: isize) { let _ = HELD.try_with(|h| { let now = h.get().0 + n; h.set((now, h.get().1.max(now))); }); }
    unsafe impl std::alloc::GlobalAlloc for Counting {
        unsafe fn alloc(&self, l: std::alloc::Layout) -> *mut u8 { count(l.size() as isize); std::alloc::System.alloc(l) }
        unsafe fn dealloc(&self, p: *mut u8, l: std::alloc::Layout) { count(-(l.size() as isize)); std::alloc::System.dealloc(p, l) }
        unsafe fn realloc(&self, p: *mut u8, l: std::alloc::Layout, n: usize) -> *mut u8 { count(n as isize - l.size() as isize); std::alloc::System.realloc(p, l, n) }
    }
    #[global_allocator]
    static COUNTING: Counting = Counting;
    /// A round that must come to its end, and how many bytes more than before it held at most
    fn watched(what: &str, mut d: Prober) -> (Prober, Vec<String>, isize) {
        let (say, hear) = std::sync::mpsc::channel();
        std::thread::spawn(move || { HELD.with(|h| h.set((0, 0))); let l = next_round(&mut d); let most = HELD.with(|h| h.get().1); let _ = say.send((d, l, most)); });
        hear.recv_timeout(Duration::from_secs(150)).unwrap_or_else(|_| panic!("{what}: the round has no end"))
    }
    /// what this thread has held at most, and what others held beside it
    pub(super) fn held_at_most() -> isize { HELD.with(|h| h.get().1) }
    pub(super) fn held_beside(n: isize) { count(n); count(-n); }
    fn next_round(d: &mut Prober) -> Vec<String> { d.kind += 1; d.one_kind(); heard(d) }
    /// what a record says of a node about one kind: None not measured
    fn says(tx: &Value, of: &Stub, work: &str) -> Option<bool> {
        let new = tx["yeni"].as_str().unwrap();
        let at = new.find(&of.address).expect("this node is in it");
        let byte = u8::from_str_radix(&new[at + 88..at + 90], 16).unwrap();
        match byte >> (6 - 2 * probes::WORKS.iter().position(|w| *w == work).unwrap()) & 3 { 0 => None, x => Some(x == 2) }
    }

    /// the same for a record that names the node anew; None also if it is not in it
    fn says_at(tx: &Value, address: &str, work: &str) -> Option<bool> {
        let new = tx["yeni"].as_str().unwrap();
        let byte = u8::from_str_radix(&new[new.find(address)? + 88..][..2], 16).unwrap();
        probes::result(byte, probes::WORKS.iter().position(|w| *w == work).unwrap())
    }

    #[test]
    fn a_node_is_up_to_date_by_its_own_word() {
        let s = |height: i64, tip: Value, block: Value| up_to_date(Some(&json!({ "yukseklik": height, "agSaati": 10_000_000, "sonZaman": tip, "kural": { "blockTime": block, "timedHeight": 5 } })));
        assert_eq!((s(5, json!(10_000_000 - 300_000), json!(10_000)), s(5, json!(10_000_000 - 300_001), json!(10_000))), (Ok(()), Err(Late::Old(5))));
        assert_eq!((s(5, json!(8_300_000), json!(null)), s(5, json!(8_100_000), json!(null))), (Ok(()), Err(Late::Old(31))), "a block a minute without the rule");
        assert_eq!((s(5, json!(null), json!(10_000)), s(4, json!(null), json!(10_000)), s(0, json!(null), json!(10_000)), s(5, json!(11_000_000), json!(10_000))), (Err(Late::NoTime), Err(Late::Untimed), Err(Late::NoBlock), Ok(())));
        assert_eq!(up_to_date(Some(&json!({ "yukseklik": 5 }))), Err(Late::NoTime), "one that says no rules has not said that its blocks have no time");
        assert_eq!((up_to_date(None), up_to_date(Some(&Value::Null))), (Err(Late::NoAnswer), Err(Late::NoUse)));
    }
    /// The network stands still, and the own node says so. Another one says that it goes on: it judges nobody and gets nothing
    #[test]
    fn nobody_takes_the_place_of_an_own_node() {
        let (own, liar) = (Stub::new(100, 31), Stub::new(100, 0));
        liar.is(|s| (s.owner, s.page) = ("wrong", "another page"));
        let mut d = prober(&[&own, &liar], 1);
        for _ in 0..2 {
            let l = next_round(&mut d);
            assert!(l.len() == 1 && l[0].contains("no node of its own is up to date") && l[0].contains(&own.url) && l[0].contains("31 minutes old") && !l[0].contains(&liar.url), "{l:?}");
            // one line in a round, also if it looks again and again
            for _ in 0..3 { d.hand_over(); }
            assert_eq!(heard(&mut d), [""; 0]);
        }
        assert!(own.got().is_empty() && liar.got().is_empty() && d.outbox.rounds() == 2);
        // also when the own one does not answer at all, or leaves out the time
        own.is(|s| s.off = true);
        assert!(next_round(&mut d)[0].contains("does not answer"));
        own.is(|s| (s.off, s.age) = (false, None));
        assert!(next_round(&mut d)[0].contains("does not say how old"));
        assert!(own.got().is_empty() && liar.got().is_empty() && d.outbox.rounds() == 4);
        // blocks again: it gets the first round, and in that nobody was asked for a page or a name
        own.is(|s| (s.height, s.age) = (101, Some(0)));
        let l = next_round(&mut d);
        assert!(l.len() == 2 && l[0].contains(&format!("go to {} now", own.url)) && l[1].ends_with("and 5 rounds wait"), "{l:?}");
        let l = own.got();
        assert!(l.len() == 1 && liar.got().is_empty());
        for n in [&own, &liar] { assert_eq!((says(&l[0], n, "site"), says(&l[0], n, "isim"), says(&l[0], n, "mesaj")), (None, None, Some(true))); }
        // the network stands still again, at a height that is known: a new round does not go out either
        own.is(|s| s.age = Some(31));
        assert!(next_round(&mut d).len() == 1 && own.got().is_empty() && liar.got().is_empty());
    }
    #[test]
    fn own_nodes_that_do_not_agree_judge_nobody() {
        let (a, b, other) = (Stub::new(100, 0), Stub::new(100, 0), Stub::new(100, 0));
        other.is(|s| (s.owner, s.page) = ("wrong", "another page"));
        let round = |own: usize| { let mut d = prober(&[&a, &b, &other], own); let l = next_round(&mut d); let mut t = a.got(); assert!(t.len() == 1 && b.got().is_empty() && other.got().is_empty()); (t.remove(0), l) };
        let (t, l) = round(2);
        assert_eq!((l.len(), [&a, &b, &other].map(|n| (says(&t, n, "site"), says(&t, n, "isim")))), (0, [(Some(true), Some(true)), (Some(true), Some(true)), (Some(false), Some(false))]));
        b.is(|s| s.owner = "wrong");
        let (t, l) = round(2);
        assert!(l.len() == 1 && l[0].contains("same owner for n.jj"), "{l:?}");
        assert_eq!([&a, &b, &other].map(|n| (says(&t, n, "site"), says(&t, n, "isim"))), [(Some(true), None), (Some(true), None), (Some(false), None)]);
        b.is(|s| (s.owner, s.page) = ("right", "another page"));
        let (t, l) = round(2);
        assert!(l.len() == 1 && l[0].contains("the same pages"), "{l:?}");
        assert_eq!([&a, &b, &other].map(|n| (says(&t, n, "site"), says(&t, n, "isim"))), [(None, Some(true)), (None, Some(true)), (None, Some(false))]);
        // one that is not up to date has no say, and without --own 2 the second one is like any other
        b.is(|s| s.age = Some(60));
        assert_eq!(round(2).1, [""; 0]);
        assert_eq!(says(&round(1).0, &b, "site"), Some(false));
    }
    #[test]
    fn the_first_own_node_that_is_up_to_date_gets_the_rounds() {
        let b = Stub::new(100, 0);
        let a = Stub::new(3, 50_000).friend(&b);
        let mut d = prober(&[&a, &b], 2);
        let l = next_round(&mut d);
        assert!(l.len() == 1 && l[0].contains(&format!("go to {} now; {}: its newest block is 50000 minutes old", b.url, a.url)), "{l:?}");
        assert_eq!((a.got().len(), b.got().len()), (0, 1));
        assert_eq!(next_round(&mut d), [""; 0]);
        b.got();
        a.is(|s| (s.height, s.age) = (101, Some(0)));
        let l = next_round(&mut d);
        assert!(l.len() == 1 && l[0].ends_with(&format!("go to {} now", a.url)), "{l:?}");
        assert_eq!((a.got().len(), b.got().len()), (1, 0));
        // it loses its blocks while a round waits
        a.is(|s| (s.height, s.age) = (3, Some(50_000)));
        b.is(|s| s.height = 101);
        d.hand_over();
        let l = heard(&mut d);
        assert!(l.len() == 1 && l[0].contains("its newest block is 50000 minutes old"), "it is asked once more, and not only found to be below: {l:?}");
        assert_eq!((a.got().len(), b.got().len()), (0, 1));
        // the first one says what is in the chain, and the second one does not know it a round later
        a.is(|s| (s.height, s.age, s.mined) = (102, Some(0), 3));
        b.is(|s| (s.height, s.mined) = (102, 0));
        assert_eq!(next_round(&mut d).len(), 1);
        let l = next_round(&mut d);
        assert!(l.len() == 1 && l[0].contains(&format!("{} said a round ago that the next number in the chain is 3, and {} says 0 now", a.url, b.url)), "{l:?}");
        b.is(|s| s.mined = 3);
        assert_eq!(next_round(&mut d), ["the next number in the chain is 3, and 5 rounds wait"]);
    }
    /// Node and prober start together. The node does not answer yet when the round begins, and is far behind when it does
    #[test]
    fn a_node_that_has_said_nothing_yet_is_asked_first() {
        let (a, b) = (Stub::new(50, 9_000), Stub::new(100, 0));
        a.is(|s| s.mute = true);
        let mut d = prober(&[&a, &b], 1);
        // no rules yet: which form a result has is not known
        let l = next_round(&mut d);
        assert!(l.len() == 2 && l[1].contains("this round is not written"), "{l:?}");
        a.is(|s| (s.mute, s.age) = (false, Some(0)));
        next_round(&mut d);
        assert_eq!(a.got().len(), 1);
        // a new run: up to date when the round began, and gone back before the first look
        let mut d = prober(&[&a, &b], 1);
        (d.rules, d.fit) = (Some(json!({ "proberRecordHeight": 1 })), HashSet::from([a.url.clone()]));
        d.rules_of.insert(a.url.clone(), json!({ "proberRecordHeight": 1 }));
        d.outbox.push(vec![probes::Outcome { address: a.address.clone(), work: "site", success: true }]);
        a.is(|s| s.age = Some(9_000));
        d.hand_over();
        assert_eq!((a.got().len(), b.got().len(), d.outbox.rounds()), (0, 0, 1));
    }
    #[test]
    fn a_form_that_the_rules_do_not_have_is_not_believed() {
        let a = Stub::new(100, 0);
        a.is(|s| (s.from, s.compact) = (200, true));
        let mut d = prober(&[&a], 1);
        let l = next_round(&mut d);
        assert!(l.len() == 1 && l[0].contains("block 100 takes records, and its rules say something else"), "{l:?}");
        d.hand_over();
        assert!(a.got().is_empty() && heard(&mut d).is_empty());
        a.is(|s| s.compact = false);
        next_round(&mut d);
        assert!(!a.got().is_empty(), "it goes on at once");
        a.is(|s| s.height = 200);
        assert!(next_round(&mut d)[0].contains("block 200 takes single results"));
        assert!(a.got().is_empty());
    }
    /// Without records in the rules nothing waits, and nothing is given to a node that is behind either
    #[test]
    fn without_records_a_round_is_not_written_at_a_late_node() {
        let (a, b) = (Stub::new(100, 31), Stub::new(100, 0));
        for x in [&a, &b] { x.is(|s| s.from = 0); }
        let mut d = prober(&[&a, &b], 1);
        let l = next_round(&mut d);
        assert!(l.len() == 2 && l[1].contains("this round is not written") && a.got().is_empty() && b.got().is_empty(), "{l:?}");
        a.is(|s| s.age = Some(0));
        next_round(&mut d);
        // `mesaj` and `isim` of both; no page was drawn in the round before
        assert!(a.got().len() == 4 && b.got().is_empty());
        for x in [&a, &b] { x.is(|s| s.off = true); }
        let l = next_round(&mut d);
        assert!(l.len() == 1 && l[0].contains("no node of --nodes gives a /status that can be used"), "{l:?}");
    }
    fn chain_for(k: &Account) -> crate::chain::Chain {
        let c = crate::chain::Config::from_rules(&json!({ "network": "box", "networkSigHeight": 1, "timedHeight": 1, "blockTime": 1, "initialWork": 16, "strictBlockHeight": 1, "feeHeight": 1, "scoreHeight": 1, "proberSetHeight": 1, "proberRecordHeight": 1, "probers": [k.address] }), 1);
        c.check_params().unwrap();
        crate::chain::Chain::new_(c)
    }
    /// what the prober's records in the chain say of one address, for each kind in the order of the rounds
    fn written(txs: &[Value], address: &str) -> [Vec<bool>; 4] {
        let (mut out, mut list): ([Vec<bool>; 4], Vec<String>) = Default::default();
        for t in txs {
            let (numbers, new) = (hex::decode(t["sonuc"].as_str().unwrap()).unwrap(), t["yeni"].as_str().unwrap());
            let mut l: Vec<(String, u8)> = list.iter().cloned().zip(numbers).collect();
            for x in new.as_bytes().chunks(90) { let x = std::str::from_utf8(x).unwrap(); list.push(x[..88].into()); l.push((x[..88].into(), u8::from_str_radix(&x[88..], 16).unwrap())); }
            for (_, b) in l.iter().filter(|x| x.0 == address) { for w in 0..4 { if let Some(r) = probes::result(*b, w) { out[w].push(r); } } }
        }
        out
    }
    /// Whatever an entry does that is not the prober's own: the rounds end, the chain takes their records, and what they say of the others is right
    #[test]
    fn another_entry_decides_about_itself_only() {
        let joined = format!("{}02{}", identity(), identity());
        let good = |rounds: usize| [vec![true; rounds], vec![true; rounds], vec![true; rounds - 1], vec![true; rounds]];
        for (what, set) in [
            ("an identity that is none", &(|s: &mut Said, _: &str| s.names = Some("x".into())) as &dyn Fn(&mut Said, &str)),
            ("two in one", &|s, _| s.names = Some(joined.clone())),
            ("capital letters", &|s, _| s.names = Some(s.names.clone().unwrap_or(identity()).to_uppercase())),
            ("another one each time", &|s, _| s.changes = true),
            ("the one of somebody else, and nothing done", &|s, of| (s.names, s.fails) = (Some(of.into()), true)),
            ("mail that it keeps", &|s, _| s.mail = Default::default()),
            ("a byte now and then", &|s, _| s.drips = true),
            ("bytes without end", &|s, _| s.floods = Some("/")),
            ("bytes without end about itself", &|s, _| s.floods = Some("/status")),
            ("a long list behind its identity", &|s, _| s.long_tail = true),
            ("a large answer about itself", &|s, _| s.wide = 24),
            ("a long key about itself", &|s, _| s.one_long = Some(("/status", "{\"", b'x'))),
            ("brackets about itself", &|s, _| s.one_long = Some(("/status", "{\"x\":", b'['))),
            ("a long text for each answer", &|s, _| s.one_long = Some(("/envelope/", "[{\"icerik\":\"", b'x'))),
        ] {
            // the own node, an honest one, and the one that this is about; in the middle, so that somebody is asked after it
            let own = Stub::new(1, 0);
            let (honest, odd) = (Stub::new(1, 0).friend(&own), Stub::new(1, 0).friend(&own));
            odd.is(|s| set(s, &honest.address));
            let mut d = prober(&[&own, &odd, &honest], 1);
            d.mail_wait = 1;
            let (mut z, mut txs, begin) = (chain_for(&d.k), Vec::new(), Instant::now());
            for round in 1..=3 {
                own.is(|s| (s.view, s.height) = (Some(z.probe_view(&d.k.address).json()), z.height_at(&z.tip) + 1));
                // the genesis block is no block yet
                if round == 1 { own.is(|s| s.height = 2); }
                let (back, l, held) = watched(what, d);
                d = back;
                assert!(held < 2 << 20, "{what}, round {round}: {held} bytes");
                let mut got = own.got();
                assert!(got.len() == 1 && odd.got().is_empty() && honest.got().is_empty(), "{what}, round {round}: {got:?}");
                assert_eq!(z.admit_tx(&got[0], 5000, 25), None, "{what}, round {round}");
                let (mut b, w) = z.candidate(&d.k.address, 100, 0);
                crate::chain::find_work(&mut b, w, 1, 0, u64::MAX).unwrap();
                z.add_block(&b, i64::MAX).unwrap();
                txs.append(&mut got);
                // who has no identity, or another one, is named
                let named = ["an identity that is none", "two in one", "capital letters", "a byte now and then", "bytes without end", "bytes without end about itself", "a large answer about itself", "a long key about itself", "brackets about itself", "a long text for each answer"].contains(&what) || what == "another one each time" && round > 1;
                assert_eq!(l.iter().filter(|l| l.contains(&odd.url)).count(), usize::from(named), "{what}, round {round}: {l:?}");
            }
            for n in [&own, &honest] { assert_eq!(written(&txs, &n.address), good(3), "{what}"); }
            // three entries, so no more than three nodes in the prober's list, and what the odd one gets
            let list = z.probe_view(&d.k.address).nodes;
            let odd_one: Vec<_> = list.iter().filter(|n| **n != own.address && **n != honest.address).map(|n| written(&txs, n)).collect();
            let want = match what {
                "another one each time" => vec![[vec![true, false, false], vec![true, false, false], vec![false; 2], vec![true, false, false]]],
                "mail that it keeps" => vec![[vec![true; 3], vec![true; 3], vec![false; 2], vec![true; 3]]],
                "a long list behind its identity" => vec![good(3)],
                // the first three cuts say nothing
                "a long text for each answer" => { let mut l = good(3); l[0].clear(); vec![l] }
                _ => vec![],
            };
            assert_eq!(odd_one, want, "{what}");
            assert!(begin.elapsed() < Duration::from_secs(240), "{what}: {:?}", begin.elapsed());
        }
    }
    #[test]
    fn one_result_for_a_node_and_kind_also_without_records() {
        let own = Stub::new(100, 0);
        let (honest, odd) = (Stub::new(100, 0).friend(&own), Stub::new(100, 0));
        own.is(|s| s.from = 0);
        for (first, second) in [(&honest, &odd), (&odd, &honest)] {
            odd.is(|s| (s.names, s.fails) = (Some(honest.address.clone()), true));
            let mut d = prober(&[&own, first, second], 1);
            next_round(&mut d);
            let l = own.got();
            assert_eq!(l.iter().filter(|t| t["dugum"] == honest.address.as_str()).map(|t| (t["is"].as_str().unwrap(), t["basari"] == true)).collect::<Vec<_>>(), [("mesaj", true), ("site", true), ("isim", true)]);
        }
        // a refusal is said
        own.is(|s| s.refuses = Some("kind"));
        let l = next_round(&mut prober(&[&own, &honest], 1));
        assert!(l.len() == 1 && l[0].contains(&own.url) && l[0].contains("refused: kind"), "{l:?}");
        // and in the outbox, once in a round, below the height for records
        own.is(|s| (s.from, s.compact) = (200, false));
        let mut d = prober(&[&own, &honest], 1);
        assert!(next_round(&mut d).iter().filter(|l| l.contains("a result was refused: kind")).count() == 1);
        d.hand_over();
        assert_eq!(heard(&mut d), [""; 0]);
    }
    /// The mail is left at an own node. If no own node has it when it is asked for, it says nothing about the others
    #[test]
    fn a_mail_that_no_own_node_has_fails_nobody() {
        let own = Stub::new(100, 0);
        let (honest, far) = (Stub::new(100, 0).friend(&own), Stub::new(100, 0));
        let mut d = prober(&[&honest, &own, &far], 2);
        (d.mail_wait, d.kind) = (1, 1);
        next_round(&mut d);
        assert!(far.said.lock().unwrap().mail.lock().unwrap().len() == 1, "its own envelope only");
        honest.got();
        // this one lost it, and the other own one has it: that is a failure
        honest.is(|s| s.mail = Default::default());
        for n in [&honest, &own] { n.is(|s| s.mined = 1); }
        assert_eq!(next_round(&mut d), [""; 0]);
        let t = honest.got();
        assert_eq!([&honest, &own, &far].map(|n| says(&t[0], n, "mail")), [Some(false), Some(true), Some(false)]);
        // now both lost it, and one that is only measured has it: that is no proof
        let kept = far.said.lock().unwrap().mail.clone();
        far.is(|s| s.mail = honest.said.lock().unwrap().mail.clone());          // where it was left
        for n in [&honest, &own] { n.is(|s| s.mail = Default::default()); }
        for n in [&honest, &own] { n.is(|s| s.mined = 2); }
        let l = next_round(&mut d);
        assert!(l.len() == 1 && l[0].contains("none of its own nodes has the mail"), "{l:?}");
        assert_eq!([&honest, &own, &far].map(|n| says(&honest.said.lock().unwrap().txs[0], n, "mail")), [None; 3]);
        // with no own node up to date none is left anywhere
        for n in [&honest, &own] { n.is(|s| s.age = Some(60)); }
        far.is(|s| s.mail = kept);
        let before = d.mail_queue.len();
        next_round(&mut d);
        assert!(d.mail_queue.len() < before.max(1) && far.said.lock().unwrap().mail.lock().unwrap().len() == 3, "envelopes only");
    }
    /// What others leave under the tag of the mail says nothing against a node that has it, and neither does an own node that has lost it since
    #[test]
    fn what_comes_to_the_mail_later_fails_nobody() {
        let own = Stub::new(100, 0);
        let (honest, far) = (Stub::new(100, 0).friend(&own), Stub::new(100, 0));
        let round = |set: &dyn Fn()| {
            for n in [&own, &honest] { n.is(|s| (s.crowd, s.crowd_first, s.mail_asks) = (0, false, usize::MAX)); }
            let mut d = prober(&[&own, &honest, &far], 1);
            (d.mail_wait, d.kind) = (1, 1);
            next_round(&mut d);
            own.got();
            own.is(|s| s.mined = 1);
            set();
            let (_, l, held) = watched("mail", d);
            own.is(|s| s.mined = 0);
            assert!(held < 8 << 20, "{held} bytes");
            let t = own.got();
            ([&own, &honest, &far].map(|n| says(&t[0], n, "mail")), l)
        };
        let (yes, no) = (Some(true), Some(false));
        assert_eq!(round(&|| ()), ([yes, yes, no], vec![]));
        // behind it the reading has ended; before it there can be more than an answer may have
        assert_eq!(round(&|| honest.is(|s| s.crowd = 100)), ([yes, yes, no], vec![]));
        assert_eq!(round(&|| honest.is(|s| (s.crowd, s.crowd_first) = (5, true))), ([yes, yes, no], vec![]));
        let (r, l) = round(&|| honest.is(|s| (s.crowd, s.crowd_first) = (100, true)));
        assert!(r == [yes, None, no] && l.len() == 1 && l[0].contains("not measured") && l[0].ends_with(&format!("{} mail", honest.url)), "{r:?} {l:?}");
        // the own node had it when it was asked first, and not after the others
        let (r, l) = round(&|| own.is(|s| s.mail_asks = 1));
        assert!(r == [yes, yes, None] && l.len() == 1 && l[0].contains("has the mail any more"), "{r:?} {l:?}");
        // the own ones share it with the honest one: that map was emptied for the own one only
        own.is(|s| s.mail = honest.said.lock().unwrap().mail.clone());
        let (r, _) = round(&|| own.is(|s| (s.crowd, s.crowd_first) = (100, true)));
        assert_eq!(r, [None; 3], "its own answer was cut");
    }
    /// Each request has its whole time: one that hangs costs an entry that kind and no other, and one that takes long for each fails nothing
    #[test]
    fn a_request_has_its_time_whatever_the_others_took() {
        let s = Duration::from_secs;
        assert_eq!([(300, 0, 1), (300, 0, 4), (300, 0, 26), (300, 3, 26), (300, 60, 26), (300, 0, 256), (300, 0, 257), (300, 28, 256), (300, 28, 192), (300, 200, 1), (900, 0, 50)].map(|(i, t, n)| workers(s(i), s(t), n)),
            [(1, true), (1, true), (7, true), (9, true), (13, true), (64, true), (64, false), (64, false), (64, true), (64, false), (5, true)]);
        let own = Stub::new(100, 0);
        let others: Vec<Stub> = (0..25).map(|_| Stub::new(100, 0).friend(&own)).collect();
        for n in &others[3..7] { n.is(|s| s.hangs = Some("/site-proof/")); }
        others[7].is(|s| s.slow = 1200 * TIMES);
        let mut d = prober(&std::iter::once(&own).chain(&others).collect::<Vec<_>>(), 1);
        (d.mail_wait, d.kind) = (1, 1);
        for round in 0..2 {
            let begin = Instant::now();
            assert_eq!(next_round(&mut d), [""; 0]);
            // one after the other the four that hang would take this long already
            assert!(begin.elapsed() < 4 * ends_of()[3].all, "{:?}", begin.elapsed());
            let t = own.got();
            own.is(|s| s.mined += 1);
            for (i, n) in others.iter().enumerate() { assert_eq!(["mesaj", "site", "mail", "isim"].map(|w| says(&t[0], n, w)), [Some(true), Some(!(3..7).contains(&i)), (round > 0).then_some(true), Some(true)], "round {round}, {i}"); }
        }
    }
    /// Everything that is left at a node in a round had its stamp before anybody was asked for anything in that round
    #[test]
    fn the_stamps_are_made_before_anybody_is_asked() {
        let nodes = [Stub::new(100, 0), Stub::new(100, 0), Stub::new(100, 0)];
        let mut d = prober(&nodes.iter().collect::<Vec<_>>(), 1);
        for round in 0..2 {
            for n in &nodes { n.is(|s| { s.first = None; s.mail.lock().unwrap().clear() }); }
            next_round(&mut d);
            nodes[0].is(|s| s.mined += 1);
            let first = nodes.iter().map(|n| n.said.lock().unwrap().first.unwrap()).min().unwrap();
            let left: Vec<String> = nodes.iter().flat_map(|n| n.said.lock().unwrap().mail.lock().unwrap().iter().map(|(tag, z)| if z.get("gecici").is_some() { mail_stamp_text(tag, z) } else { message_stamp_text(tag, z) }).collect::<Vec<_>>()).collect();
            assert_eq!(left.len(), nodes.len() + 1, "an envelope for each, and a mail");
            let made = STAMPED.lock().unwrap();
            for x in &left { assert!(*made.get(x).expect("made elsewhere") <= first, "round {round}: a stamp was made after the first request"); }
        }
    }
    /// The time of the stamps is a part of the round, and a line says when a round can take longer than half the interval
    #[test]
    fn the_stamps_of_a_round_are_counted() {
        let own = Stub::new(100, 0);
        let mut d = prober(&[&own], 1);
        let mut said = |interval: Duration, kind: i64| { (d.interval, d.kind) = (interval, kind); let l = next_round(&mut d); l.iter().any(|l| l.starts_with("WARNING: 1 entries, and 64 are asked at once at most")) };
        let s = Duration::from_secs;
        assert_eq!([(300, 1), (1, 2), (1, 3), (1, 21), (1, 22), (300, 50)].map(|(i, k)| said(s(i), k)), [false, true, false, false, true, false]);
        // half the interval is enough for the requests, and a thousandth of a second is left
        d.interval = (ends_of().iter().map(|e| e.all).sum::<Duration>() + ms(1000)) / TIMES as u32 * 2 + Duration::from_millis(2);
        d.asks.anew();
        let of = |bits: i64| vec![("x".to_string(), bits, json!({}))];
        let l = d.stamps(of(18)).unwrap();
        assert!(crate::services::stamp_ok("x", l[0].get("damga"), 18));
        assert_eq!(d.workers, WORKERS, "with the stamp it is too much");
    }
    #[test]
    fn many_long_answers_at_once_have_a_limit_in_memory() {
        let own = Stub::new(100, 0);
        let others: Vec<Stub> = (0..WORKERS).map(|_| Stub::new(100, 0).friend(&own)).collect();
        for (i, n) in others.iter().enumerate() { n.is(|s| s.one_long = Some([("/mail/", "[{\"zarf\":{\"icerik\":\"", b'a'), ("/mail/", "[{\"zarf\":{\"icerik\":", b'1'), ("/mail/", "[", b'1')][i % 3])); }
        let mut d = prober(&std::iter::once(&own).chain(&others).collect::<Vec<_>>(), 1);
        // so short that all are asked at once
        (d.mail_wait, d.kind, d.interval) = (1, 1, Duration::from_secs(80));
        next_round(&mut d);
        assert_eq!(d.workers, WORKERS);
        own.is(|s| s.mined = 1);
        let (_, _, held) = watched("many long answers", d);
        println!("held by {WORKERS} at once: {held}");
        assert!(held < (WORKERS as isize) << 20, "{held} bytes");
    }
    /// What an entry has said of itself holds beyond the end of the program, and is written where the operator sees it
    #[test]
    fn an_entry_keeps_its_identity_over_a_restart() {
        let dir = std::env::temp_dir().join(format!("jj-prober-identity-{}", std::process::id()));
        std::fs::create_dir_all(&dir).unwrap();
        let (own, odd) = (Stub::new(100, 0), Stub::new(100, 0));
        let run = || { let mut d = prober(&[&own, &odd], 1); d.keeps(state_file(&dir.join("k"))).unwrap(); d.lines.clear(); d };
        let mut d = run();
        d.kind = 1;
        d.one_kind();
        assert_eq!(d.heard, [&own, &odd].map(|n| format!("{} is measured as {}", n.url, n.address)));
        d.heard.clear();
        d.one_kind();
        assert_eq!(d.heard, [""; 0], "once");
        own.got();
        let other = identity();
        odd.is(|s| s.names = Some(other.clone()));
        let l = next_round(&mut run());
        assert!(l.len() == 1 && l[0].contains(&format!("{} gives the identity {}: everything counts as failed for {}", odd.url, other, odd.address)), "{l:?}");
        let t = own.got();
        assert!(says(&t[0], &odd, "mesaj") == Some(false) && !t[0].to_string().contains(&other));
        // two entries with one identity: that is said
        let twin = Stub::new(100, 0);
        twin.is(|s| s.names = Some(own.address.clone()));
        let mut d = prober(&[&own, &twin], 1);
        d.one_kind();
        assert!(d.heard.iter().any(|l| l.starts_with("WARNING: ") && l.ends_with(&format!("{}, like {}: they count as one node", own.address, own.url))), "{:?}", d.heard);
        std::fs::remove_dir_all(&dir).unwrap();
    }
    /// The list of a prober's nodes may be as long as the rules allow, and an own node whose answer is cut is named with the reason
    #[test]
    fn the_answers_of_an_own_node() {
        let own = Stub::new(100, 0);
        let list: Vec<String> = (0..crate::chain::PROBER_NODES_MOST).map(|_| identity()).collect();
        own.is(|s| s.view = Some(json!({ "height": 100, "compact": true, "mined": 7, "waiting": 0, "nodesMax": 20_000, "nodes": list })));
        let mut d = prober(&[&own], 1);
        assert_eq!(d.view(&own.url).map(|v| (v.mined, v.nodes == list)), Ok((7, true)));
        own.is(|s| s.floods = Some("/status"));
        assert!(next_round(&mut d)[0].contains("no node of --nodes gives a /status"));
        let other = Stub::new(100, 0);
        let l = next_round(&mut prober(&[&own, &other], 1));
        assert!(l[0].contains("no node of its own is up to date") && l[0].contains("its answer is cut (too long, too slow, "), "{l:?}");
        // without records: it does not say the next number
        own.is(|s| (s.floods, s.from) = (Some("/seq/"), 0));
        let l = next_round(&mut prober(&[&own], 1));
        assert!(l.len() == 1 && l[0].contains(&format!("{} does not say the next number: this round is not written", own.url)), "{l:?}");
    }
    #[test]
    fn one_of_many_is_any_of_them() {
        let mut times = [0; 5];
        for _ in 0..5000 { let mut o = OneOf::new(); for i in 0..5 { o.comes(|| i); } times[o.is.unwrap()] += 1; }
        assert!(times.iter().all(|n| (800..1200).contains(n)), "{times:?}");
        assert!(OneOf::<u8>::new().is.is_none());
    }
    /// A cut says nothing as long as it stays rare; from then on it is a failure, but only while the own node in use shows that it can be done
    #[test]
    fn what_goes_on_being_cut_is_a_failure() {
        let (own, odd) = (Stub::new(100, 0), Stub::new(100, 0));
        let mut d = prober(&[&own, &odd], 1);
        let mut n = 0;
        let mut round = |set: &dyn Fn(&mut Said)| {
            odd.is(|s| { (s.floods, s.off, s.bad) = (None, false, vec![]); set(s) });
            own.is(|s| s.mined = n);
            let l = next_round(&mut d);
            let t = own.got();
            n += t.len() as i64;
            let r = if t.is_empty() { [None; 3] } else if t[0]["yeni"].as_str().unwrap().contains(&odd.address) { ["mesaj", "site", "isim"].map(|w| says(&t[0], &odd, w)) } else { [None; 3] };
            (r, l.into_iter().filter(|l| l.contains(&odd.url) && !l.starts_with("not measured")).collect::<Vec<_>>())
        };
        let (yes, no) = (Some(true), Some(false));
        let (good, cut) = (|_: &mut Said| (), |s: &mut Said| s.floods = Some("/envelope"));
        for _ in 0..3 { assert_eq!(round(&cut), ([None, yes, yes], vec![])); }
        // the own node is cut too, or does it wrong: such a round changes nothing
        own.is(|s| s.floods = Some("/envelope"));
        assert_eq!(round(&cut), ([None, yes, yes], vec![]));
        own.is(|s| (s.floods, s.fails) = (None, true));
        assert_eq!(round(&cut).0, [None; 3]);
        assert_eq!(round(&good).0, [None; 3], "what the own node in use does not do, nobody is measured by");
        own.is(|s| s.fails = false);
        // it named no page a round ago
        assert_eq!(round(&cut), ([no, None, yes], vec![format!("WARNING: {} mesaj goes on being cut: from now on that counts as failed", odd.url)]));
        assert_eq!(round(&cut), ([no, yes, yes], vec![]), "said once");
        // a wrong answer is a failure and takes nothing away
        assert_eq!(round(&|s| s.bad = vec!["/envelope"]).0, [no, yes, yes]);
        // silence is a failure and takes nothing away
        assert_eq!(round(&|s| s.off = true), ([no; 3], vec![]));
        assert_eq!(round(&cut), ([no, yes, yes], vec![]));
        for i in 1..=8 { assert_eq!(round(&good), ([yes; 3], if i < 8 { vec![] } else { vec![format!("{} mesaj: an answer that is cut or full, or a name that is gone, counts as not measured again", odd.url)] })); }
        assert_eq!(round(&cut), ([None, yes, yes], vec![]));
        assert_eq!(round(&cut).0, [no, yes, yes]);
        // its word about itself: all kinds
        for i in 0..4 { let (r, l) = round(&|s| s.floods = Some("/status")); assert_eq!((r, l.len()), if i < 3 { ([no, None, None], 0) } else { ([no; 3], 3) }); }
    }
    /// What the own node in use does not do itself, nobody fails for: somebody can have filled every node alike
    #[test]
    fn what_the_own_node_cannot_do_fails_nobody() {
        let own = Stub::new(100, 0);
        let (second, odd) = (Stub::new(100, 0).friend(&own), Stub::new(100, 0).friend(&own));
        let mut d = prober(&[&own, &second, &odd], 2);
        let mut n = 0;
        let mut round = |bad: [bool; 3]| {
            for (s, f) in [&own, &second, &odd].into_iter().zip(bad) { s.is(|s| (s.bad, s.mined) = (if f { vec!["/envelope"] } else { vec![] }, n)); }
            n += 1;
            let l = next_round(&mut d);
            let t = own.got();
            ([&own, &second, &odd].map(|x| if t[0].to_string().contains(&x.address) { says(&t[0], x, "mesaj") } else { None }), l)
        };
        let line = format!("WARNING: its own node {} does not do mesaj itself (it fails): nobody is measured by it in this round", own.url);
        assert_eq!(round([false; 3]), ([Some(true); 3], vec![]));
        assert_eq!(round([true; 3]), ([None; 3], vec![line.clone()]));
        assert_eq!(round([true, false, false]), ([None; 3], vec![line]), "the one in use, and not any");
        assert_eq!(round([false, false, true]), ([Some(true), Some(true), Some(false)], vec![]));
        assert_eq!(round([false, true, false]), ([Some(true), Some(false), Some(true)], vec![]));
        // and a cut in such a round is no debt, also when another own node could do it; a page and a name the same
        for own_cut in [false, true] {
            own.is(|s| (s.bad, s.floods) = (if own_cut { vec![] } else { vec!["/envelope"] }, own_cut.then_some("/envelope")));
            odd.is(|s| (s.bad, s.floods) = (vec![], Some("/envelope")));
            for _ in 0..4 { d.kind += 1; d.one_kind(); }
            assert!(d.cuts.get(&(odd.url.clone(), "mesaj")).map_or(0, |x| x.0) == 0, "{own_cut}");
        }
        odd.is(|s| s.floods = None);
        own.is(|s| s.floods = Some("/site-proof/"));
        odd.is(|s| s.floods = Some("/site-proof/"));
        for _ in 0..4 { d.kind += 1; d.one_kind(); }
        assert!(d.cuts.get(&(odd.url.clone(), "site")).map_or(0, |x| x.0) == 0);
    }
    /// The mail has the same debt, and it is the same on a network without records
    #[test]
    fn cuts_of_the_mail_and_without_records() {
        let own = Stub::new(100, 0);
        let odd = Stub::new(100, 0).friend(&own);
        let mut d = prober(&[&own, &odd], 1);
        (d.mail_wait, d.kind) = (1, 1);
        next_round(&mut d);
        own.got();
        odd.is(|s| s.floods = Some("/mail/"));
        for i in 1..=4 {
            own.is(|s| s.mined = i);
            let l = next_round(&mut d);
            assert_eq!(l.iter().any(|l| l.contains("mail goes on being cut")), i == 4, "{i}: {l:?}");
            assert_eq!(says(&own.got()[0], &odd, "mail"), if i < 4 { None } else { Some(false) }, "{i}");
        }
        for n in [&own, &odd] { n.is(|s| (s.from, s.compact, s.mined, s.floods) = (0, false, 0, None)); }
        odd.is(|s| s.floods = Some("/envelope"));
        let mut d = prober(&[&own, &odd], 1);
        for i in 1..=4 {
            next_round(&mut d);
            let l: Vec<bool> = own.got().iter().filter(|t| t["dugum"] == odd.address.as_str() && t["is"] == "mesaj").map(|t| t["basari"] == true).collect();
            assert_eq!(l, if i < 4 { vec![] } else { vec![false] }, "{i}");
        }
    }
    /// What breaks in the program while it asks one entry is that entry's round, and says nothing about it
    #[test]
    fn one_that_breaks_does_not_end_the_round() {
        assert_eq!(side_by_side(3, 0, |i| i), [Some(0), Some(1), Some(2)], "the system gives no thread: they are done here");
        assert_eq!(side_by_side(3, 2, |i| if i == 1 { panic!("a trial breaks this one") } else { i }), [Some(0), None, Some(2)]);
        let (own, odd, good) = (Stub::new(100, 0), Stub::new(100, 0), Stub::new(100, 0));
        let mut d = prober(&[&own, &odd, &good], 1);
        next_round(&mut d);
        own.got();
        for (i, path_) in ["/status", "/envelope"].into_iter().enumerate() {
            ask::BREAKS.lock().unwrap().push((odd.url.clone(), path_));
            own.is(|s| s.mined = i as i64 + 1);
            assert_eq!(next_round(&mut d), [format!("WARNING: the program itself broke while it asked {}: not measured in this round", odd.url)]);
            let t = own.got();
            assert!(!t[0]["yeni"].as_str().unwrap().contains(&odd.address) && says(&t[0], &good, "mesaj") == Some(true), "{path_}");
            ask::BREAKS.lock().unwrap().retain(|x| x.0 != odd.url);
        }
    }
    /// Nothing can be written about one that was never there. That is said, or its old score would stand still without a word
    #[test]
    fn one_that_never_said_who_it_is_is_named() {
        let (own, odd) = (Stub::new(100, 0), Stub::new(100, 0));
        odd.is(|s| s.off = true);
        let mut d = prober(&[&own, &odd], 1);
        let line = format!("WARNING: no answer, and it is not known who they are: {}. They are not measured, and a score that they have is deleted after some time without results", odd.url);
        let said: Vec<usize> = (0..41).filter(|_| next_round(&mut d).contains(&line)).collect();
        assert_eq!(said, [0, 20, 40]);
        // one that has said it once has results
        odd.is(|s| s.off = false);
        next_round(&mut d);
        odd.is(|s| s.off = true);
        d.kind += 40;
        assert!(!next_round(&mut d).contains(&line));
        // one that answers, but not that: it is not called silent. Without records nothing deletes a score
        for n in [&own, &odd] { n.is(|s| (s.off, s.from, s.compact) = (false, 0, false)); }
        odd.is(|s| s.bad = vec!["/status"]);
        assert_eq!(next_round(&mut prober(&[&own, &odd], 1)), [format!("WARNING: no /status that can be used, and it is not known who they are: {}. They are not measured, and a score that they have stands still", odd.url)]);
    }
    /// What the signed record of the next round says of each of these about each kind. No record: None
    fn recorded(d: &mut Prober, own: &Stub, of: &[&Stub]) -> (Option<Vec<[Option<bool>; 4]>>, Vec<String>) {
        let l = next_round(d);
        let t = own.got();
        assert!(t.len() < 2);
        own.is(|s| s.mined += t.len() as i64);
        (t.first().map(|t| of.iter().map(|n| ["mesaj", "site", "mail", "isim"].map(|w| says_at(t, &n.address, w))).collect()), l)
    }
    /// THE PRINCIPLE: a failure is written only if an own node passed the very same question in the same round
    #[test]
    fn a_failure_needs_an_own_node_that_passed_the_same() {
        const YES: Option<bool> = Some(true);
        for (w, path_, after) in [(0, "/envelope", 0), (1, "/site-proof/", 0), (3, "/name/n", 1)] {
            for how in ["wrong", "silent", "cut", "broken"] {
                if how == "broken" && w == 3 { continue; }         // the owner is asked for at the same path before
                let nodes = [0; 4].map(|_| Stub::new(100, 0));
                let [own, odd, good, dead] = &nodes;
                dead.is(|s| s.off = true);
                // the entry is wrong, silent or cut there, and so is the own node
                for (n, a) in [(own, after), (odd, 0)] {
                    let is_own = std::ptr::eq(n, own);
                    n.is(|s| { s.after = a; match how { "wrong" => s.bad = vec![path_], "silent" => s.hangs = Some(path_), "cut" => s.floods = Some(path_), _ => if !is_own { s.bad = vec![path_] } } });
                }
                if how == "broken" { ask::BREAKS.lock().unwrap().push((own.url.clone(), path_)); }
                let mut d = prober(&[own, odd, good, dead], 1);
                (d.mail_wait, d.kind, d.network) = (1000, 1, Some("box".into()));
                for n in &nodes { d.identity(&n.url, Some(&n.address)); }
                let (r, l) = recorded(&mut d, own, &[own, odd, good, dead]);
                ask::BREAKS.lock().unwrap().retain(|x| x.0 != own.url);
                let mut up = [YES, YES, None, YES];
                up[w] = None;
                // where the program broke, all that this node would have shown is missing
                if how == "broken" { up = [None; 4]; }
                let (r, no) = (r.unwrap(), Some(false));
                // nobody is measured by it, but one that is not there at all did not answer /status, and the own node did
                assert_eq!(r[1..], [up, up, [no, no, None, no]], "{how} {path_}: {l:?}");
                assert_eq!(r[0], up, "{how} {path_}");
                assert!(l.iter().any(|l| l.contains(&format!("{} does not do {} itself (", own.url, ["mesaj", "site", "mail", "isim"][w]))), "{how} {path_}: {l:?}");
                assert!(d.cuts.values().all(|c| c.0 == 0), "{how} {path_}: no debt");
            }
        }
    }
    /// With no own node in use nothing is compared: what passes is written, and no failure
    #[test]
    fn without_an_own_node_nobody_fails() {
        let (own, bad, other, dead, good) = (Stub::new(100, 0), Stub::new(100, 0), Stub::new(100, 0), Stub::new(100, 0), Stub::new(100, 0));
        let mut d = prober(&[&own, &bad, &other, &dead, &good], 1);
        next_round(&mut d);
        own.got();
        own.is(|s| (s.age, s.mined) = (Some(60), 1));
        bad.is(|s| s.bad = vec!["/envelope"]);
        dead.is(|s| s.off = true);
        other.is(|s| s.names = Some(identity()));
        let l = next_round(&mut d);
        assert!(l.iter().any(|l| l.contains("nothing is written in this round for ")) && !l.iter().any(|l| l.contains("counts as failed")), "{l:?}");
        assert!(own.got().is_empty());
        own.is(|s| s.age = Some(0));
        next_round(&mut d);
        let t = own.got();
        assert_eq!([&own, &bad, &other, &dead, &good].map(|n| says_at(&t[0], &n.address, "mesaj")), [Some(true), None, None, None, Some(true)]);
    }
    /// With two own nodes the mail has to come to the other one before anybody fails for it
    #[test]
    fn the_mail_is_shown_by_the_other_own_node() {
        let (own, second, odd) = (Stub::new(100, 0), Stub::new(100, 0), Stub::new(100, 0));
        let mut d = prober(&[&own, &second, &odd], 2);
        (d.mail_wait, d.kind) = (1, 1);
        next_round(&mut d);
        own.got();
        // the own nodes have the same in the chain
        let mined = |n: i64| for x in [&own, &second] { x.is(|s| s.mined = n); };
        mined(1);
        let (r, l) = recorded(&mut d, &own, &[&own, &second, &odd]);
        assert_eq!(r.unwrap().iter().map(|r| r[2]).collect::<Vec<_>>(), [Some(true), None, None]);
        assert_eq!(l, [format!("WARNING: of its own nodes only {} has the mail, where it was left: nobody fails for it in this round", own.url)]);
        // and with it there, whoever has none fails; one that is cut has its debt
        second.is(|s| s.mail = own.said.lock().unwrap().mail.clone());
        mined(2);
        next_round(&mut d);
        own.got();
        mined(3);
        let (r, l) = recorded(&mut d, &own, &[&own, &second, &odd]);
        assert_eq!((r.unwrap().iter().map(|r| r[2]).collect::<Vec<_>>(), l), (vec![Some(true), Some(true), Some(false)], vec![]));
        // it lies at the own node no more: one that is not there at all fails all the same
        odd.is(|s| s.off = true);
        own.is(|s| s.mail.lock().unwrap().clear());
        mined(4);
        let (r, l) = recorded(&mut d, &own, &[&own, &second, &odd]);
        assert_eq!(r.unwrap().iter().map(|r| r[2]).collect::<Vec<_>>(), [None, None, Some(false)]);
        assert!(l[0].contains("none of its own nodes has the mail that was left there: nobody is measured by it"), "{l:?}");
    }
    /// A full store can be somebody else's doing: it counts like a cut, and one that always says so fails in the end
    #[test]
    fn a_full_store_counts_like_a_cut() {
        let (own, odd) = (Stub::new(100, 0), Stub::new(100, 0));
        let mut d = prober(&[&own, &odd], 1);
        d.mail_wait = 1000;
        odd.is(|s| s.full = true);
        for i in 0..5 {
            let (r, l) = recorded(&mut d, &own, &[&odd]);
            assert_eq!(r.unwrap()[0], [if i < 3 { None } else { Some(false) }, Some(true), None, Some(true)], "{i}");
            assert_eq!(l, match i { 0..=2 => vec![format!("not measured, because its store is full: {} mesaj", odd.url)], 3 => vec![format!("WARNING: {} mesaj goes on being full: from now on that counts as failed", odd.url)], _ => vec![] });
        }
    }
    /// A node that has room only for more work is one without room for the usual message; one that names no more than it was given just refuses
    #[test]
    fn a_node_that_asks_for_more_work_counts_like_a_full_one() {
        let (own, odd) = (Stub::new(100, 0), Stub::new(100, 0));
        let mut d = prober(&[&own, &odd], 1);
        d.mail_wait = 1000;
        for (bits, want) in [(STAMPS.0 + 1, None), (STAMPS.0, Some(false)), (0, Some(false))] {
            odd.is(|s| s.wants = Some(bits));
            assert_eq!(recorded(&mut d, &own, &[&odd]).0.unwrap()[0][0], want, "{bits}");
        }
    }
    /// The same step as in the chain (`count_result`), and its bound
    fn step(p: f64, good: bool) -> f64 { p * 0.9 + if good { 0.1 } else { 0.0 } }
    const BOUND: f64 = 0.6;
    /// How many rounds until a score is over the bound, or under it, for an entry that does its work or not
    fn rounds(t: &mut Turns, mut p: f64, good: bool) -> usize {
        for round in 1.. {
            if t.draw(&["a".into()], |_| None)[0] { p = step(p, good); t.note("a", good); }
            if (p >= BOUND) == good { return round; }
        }
        unreachable!()
    }
    #[test]
    fn a_steady_node_that_goes_is_out_after_eight_rounds_and_nobody_waits_longer_to_come_in() {
        let new = || Turns { one_in: 4, good: HashMap::new() };
        assert!((0..STEADY).fold(0.0, |p, _| step(p, true)) >= BOUND && (1..STEADY).fold(0.0, |p, _| step(p, true)) < BOUND, "steady is where every score is over the bound");
        for _ in 0..200 {
            // a new one, one that was away for a day, and one that failed just now
            assert_eq!((rounds(&mut new(), 0.5, true), rounds(&mut new(), 0.0, true)), (3, 9));
            let mut t = new();
            for _ in 0..50 { t.note("a", true); }
            t.note("a", false);
            assert_eq!(rounds(&mut t, 0.0, true), 9);
        }
        // it stops: four rounds on average until it is asked, and then it is asked in each one
        let n = 20_000;
        let all: Vec<usize> = (0..n).map(|_| { let mut t = new(); for _ in 0..STEADY { t.note("a", true); } rounds(&mut t, 1.0, false) }).collect();
        let mean = all.iter().sum::<usize>() as f64 / f64::from(n);
        assert!((7.8..8.2).contains(&mean) && *all.iter().min().unwrap() == 5, "{mean}");
    }
    #[test]
    fn a_steady_entry_is_asked_in_a_quarter_of_the_rounds() {
        let entries = ["a", "b", "twin of b", "new"].map(String::from);
        let mut t = Turns { one_in: 4, good: HashMap::new() };
        for u in &entries[..3] { for _ in 0..STEADY { t.note(u, true); } }
        let same = |u: &str| match u { "a" => Some("1".to_string()), "b" | "twin of b" => Some("2".into()), _ => None };
        let n = 20_000;
        let l: Vec<Vec<bool>> = (0..n).map(|_| t.draw(&entries, same)).collect();
        let part = |i: usize| l.iter().filter(|x| x[i]).count() as f64 / f64::from(n);
        assert!((0.23..0.27).contains(&part(0)) && part(3) == 1.0, "{} {}", part(0), part(3));
        assert!(l.iter().all(|x| x[1] == x[2]), "two entries of one node are asked in the same rounds");
        // one of the two is dead: the good result of the other one has to be there in each round
        t.note("twin of b", false);
        assert!((0..100).all(|_| t.draw(&entries, same)[1]));
    }
    /// An own node is asked in every round, because a failure needs its answer. It gets no result for that which others do not get
    #[test]
    fn an_own_node_has_no_more_results_than_others() {
        let (own, other) = (Stub::new(100, 0), Stub::new(100, 0));
        let mut d = prober(&[&own, &other], 1);
        // never by chance, so what is seen is the rule
        (d.mail_wait, d.turns.one_in) = (1000, usize::MAX);
        let there = |s: &Stub| s.said.lock().unwrap().mail.lock().unwrap().len();
        for i in 1..=STEADY + 3 {
            let before = [there(&own), there(&other)];
            let r = recorded(&mut d, &own, &[&own, &other]).0.unwrap();
            let asked = i <= STEADY;
            assert_eq!([r[0][0], r[1][0]], [asked.then_some(true); 2], "{i}");
            // the probe mail is left at the own node too
            assert_eq!([there(&own) - before[0], there(&other) - before[1]], [2, usize::from(asked)], "{i}");
        }
        assert_eq!(d.unmeasured[0], 0);
        // it does not even say who it is: that fails what is asked in this round, and no more
        other.is(|s| s.bad = vec!["/status"]);
        assert_eq!(recorded(&mut d, &own, &[&other]).0.unwrap()[0][..2], [None, Some(false)]);
        // by chance in each round now: it fails, and from then on it is asked although nothing is drawn
        d.turns.one_in = 1;
        other.is(|s| s.bad = vec!["/envelope"]);
        assert_eq!(recorded(&mut d, &own, &[&other]).0.unwrap()[0][0], Some(false));
        d.turns.one_in = usize::MAX;
        for _ in 0..2 { let r = recorded(&mut d, &own, &[&own, &other]).0.unwrap(); assert_eq!((r[0][0], r[1][0]), (None, Some(false))); }
    }
    /// What the prober itself could not do is no failure of anybody
    #[test]
    fn a_name_that_was_not_looked_up_says_nothing_of_the_entry() {
        let nodes = [0; 4].map(|_| Stub::new(100, 0));
        // how all are named in this round, the own node first; what is written of the others, and the one line
        for (names, want, line) in [
            (["127.0.0.1", "no-place", "right", "127.0.0.1"], [None, Some(true), Some(true)], "WARNING: the prober itself could not look up the names of http://no-place:"),
            (["127.0.0.1", "unknown", "unknown", "127.0.0.1"], [None, None, Some(true)], "WARNING: the names of http://unknown:"),
            // a name of the own network needs no name server, and shows nothing: neither the own node's nor another one's
            (["right", "unknown", "unknown", "127.0.0.1"], [None, None, Some(true)], "WARNING: the names of http://unknown:"),
            (["right", "unknown", "right", "127.0.0.1"], [None, Some(true), Some(true)], "WARNING: the names of http://unknown:"),
            (["127.0.0.1", "gone", "right", "127.0.0.1"], [None, Some(true), Some(true)], "not measured, because its name leads nowhere: http://gone:"),
        ] {
            nodes[0].is(|s| s.mined = 0);
            let mut d = prober(&nodes.iter().collect::<Vec<_>>(), 1);
            (d.asks.look, d.kind, d.network) = (look, 1, Some("box".into()));
            for (i, name) in names.iter().enumerate() { d.nodes[i] = nodes[i].url.replace("127.0.0.1", name); }
            for (n, u) in nodes.iter().zip(d.nodes.clone()) { d.identity(&u, Some(&n.address)); }
            let (r, l) = recorded(&mut d, &nodes[0], &[&nodes[1], &nodes[2], &nodes[3]]);
            let r = r.unwrap();
            assert_eq!(r.iter().map(|r| r[0]).collect::<Vec<_>>(), want, "{names:?}: {l:?}");
            assert!(r.iter().zip(want).all(|(r, w)| r[1] == w && r[3] == w), "{names:?}");
            assert!(l.len() == 1 && l[0].starts_with(line), "{names:?}: {l:?}");
        }
    }
    /// names for the trials: what the system says of them
    fn look(s: &str, _: Duration) -> ask::Looked {
        let (name, port) = s.split_once(':').unwrap();
        let to = match name { "no-place" => return None, "gone" => Err(No::NoName), "unknown" => Err(No::Unknown), "outside" => "192.0.2.1:9".parse().map_err(|_| No::Bad), _ => format!("127.0.0.1:{port}").parse().map_err(|_| No::Bad) };
        Some((Instant::now(), to))
    }
    /// A name that is gone counts like a cut: it fails from the fourth round on, also if it is the only one. A lookup without an answer is no debt, however often it comes; where the system
    /// does not tell the two apart, it is one as soon as another entry shows that names can be looked up
    #[test]
    fn a_name_that_is_gone_fails_in_the_end() {
        for (name, tells, other, fails) in [("gone", true, false, true), ("unknown", true, true, false), ("unknown", false, false, false), ("unknown", false, true, true)] {
            let (own, odd, out) = (Stub::new(100, 0), Stub::new(100, 0), identity());
            let mut d = prober(&[&own, &odd], 1);
            (d.asks.look, d.asks.tells, d.network, d.mail_wait) = (look, tells, Some("box".into()), 1000);
            d.nodes[1] = odd.url.replace("127.0.0.1", name);
            // an address outside, where nobody answers: its name was found all the same
            if other { d.nodes.push("http://outside:9".into()); }
            for (u, a) in d.nodes.clone().iter().zip([&own.address, &odd.address, &out]) { d.identity(u, Some(a)); }
            for i in 0..5 {
                let (r, l) = recorded(&mut d, &own, &[&odd]);
                let no = (fails && i > 2).then_some(false);
                assert_eq!(r.unwrap()[0], [no, no, None, no], "{name} {tells} {other} {i}: {l:?}");
                assert_eq!(l.iter().any(|l| l.contains("mesaj goes on being without a name")), fails && i == 3, "{l:?}");
            }
            if !fails { assert!(!d.cuts.iter().any(|(k, c)| k.0 == d.nodes[1] && c.0 > 0), "no debt"); }
        }
    }
    /// An own node that is not in use is measured by the same question as all others. That its whole answer is cut, or that the program broke there, only means that it is not up to date
    #[test]
    fn an_own_node_is_measured_like_any_other() {
        let own = Stub::new(100, 0);
        let second = Stub::new(100, 0).friend(&own);
        second.is(|s| s.long_tail = true);
        let mut d = prober(&[&own, &second], 2);
        let (r, l) = recorded(&mut d, &own, &[&second]);
        assert_eq!(r.unwrap()[0], [Some(true), Some(true), None, Some(true)], "{l:?}");
        assert!(d.cuts.values().all(|c| c.0 == 0) && !d.fit.contains(&second.url));
        // the one that would be used
        let (own, other) = (Stub::new(100, 0), Stub::new(100, 0));
        for (what, says) in [("tail", "its answer is cut"), ("breaks", "the program itself broke while it asked it")] {
            own.is(|s| s.long_tail = what == "tail");
            if what == "breaks" { ask::BREAKS.lock().unwrap().push((own.url.clone(), "/status")); }
            let l = next_round(&mut prober(&[&own, &other], 1));
            ask::BREAKS.lock().unwrap().retain(|x| x.0 != own.url);
            assert!(l.iter().any(|l| l.contains("no node of its own is up to date") && l.contains(says) && !l.contains("does not answer")), "{what}: {l:?}");
        }
    }
    /// A cut at /status is a debt of a kind only in a round in which the own node passed that kind
    #[test]
    fn a_cut_status_is_a_debt_of_what_the_own_node_passed() {
        let (own, odd) = (Stub::new(100, 0), Stub::new(100, 0));
        let mut d = prober(&[&own, &odd], 1);
        (d.network, d.mail_wait) = (Some("box".into()), 1000);
        for n in [&own, &odd] { d.identity(&n.url, Some(&n.address)); }
        own.is(|s| s.bad = vec!["/envelope"]);
        odd.is(|s| s.floods = Some("/status"));
        for i in 0..5 {
            let (r, l) = recorded(&mut d, &own, &[&odd]);
            let no = (i > 2).then_some(false);
            assert_eq!(r.map_or([None; 4], |r| r[0]), [None, no, None, no], "{i}: {l:?}");
        }
        own.is(|s| s.bad = vec![]);
        assert_eq!(recorded(&mut d, &own, &[&odd]).0.unwrap()[0], [None, Some(false), None, Some(false)], "the first cut of this kind");
    }
    /// A page is asked for only if the own node named it a round ago: a new one has had no time to reach the others
    #[test]
    fn a_new_page_has_a_round_to_arrive() {
        let (own, late) = (Stub::new(100, 0), Stub::new(100, 0));
        let mut d = Prober::new(account_from_seed([1; 32]), vec![own.url.clone(), late.url.clone()], 1, 1000);
        let mut round = || { let (r, l) = recorded(&mut d, &own, &[&own, &late]); (r.unwrap().iter().map(|r| r[1]).collect::<Vec<_>>(), l) };
        assert_eq!(round(), (vec![None, None], vec![]), "none has been drawn yet");
        assert_eq!(round().0, [Some(true); 2]);
        own.is(|s| s.page = "a new page");
        let (r, l) = round();
        assert!(r == [None, None] && l.len() == 1 && l[0].contains("does not name the page any more that was drawn a round ago"), "{r:?} {l:?}");
        late.is(|s| s.page = "a new page");
        assert_eq!(round(), (vec![Some(true); 2], vec![]));
        // one that never gets it fails then
        own.is(|s| s.page = "the third");
        round();
        assert_eq!(round().0, [Some(true), Some(false)]);
    }
    /// What the own node does not take or give is said, and rounds without a kind are counted
    #[test]
    fn what_is_not_asked_is_said() {
        let (own, odd) = (Stub::new(100, 0), Stub::new(100, 0));
        // the lines before the others are asked, and those after it for the next round
        let own_line = |l: &[String]| l.iter().filter(|l| l.starts_with(&format!("WARNING: its own node {}: ", own.url))).cloned().collect::<Vec<_>>();
        own.is(|s| (s.full_mail, s.bad) = (true, vec!["/site", "/name-list"]));
        let l = own_line(&next_round(&mut prober(&[&own, &odd], 1)));
        assert_eq!(l.len(), 3, "one line for all, and two for the next round: {l:?}");
        assert!(l[1].contains("it does not take the probe page (it says no: without a reason), so in the next round a page") && l[2].contains("it does not name its pages (/sites: it gives no answer that can be used), so in the next round no page"), "{l:?}");
        for x in ["it does not name its pages (/sites: it gives no answer that can be used), so no page is asked for", "it does not take the probe mail (it says no: full), so 4 rounds from now", "it does not name the names (/name-list: it gives no answer"] { assert!(l[0].contains(x), "{x}: {l:?}"); }
        own.is(|s| s.bad = vec!["/envelope"]);
        let mut d = prober(&[&own, &odd], 1);
        let loud = |l: &[String]| l.iter().filter(|l| l.contains("has not been measured for")).cloned().collect::<Vec<_>>();
        let line = |w: &str, n: usize| format!("WARNING: {w} has not been measured for {n} rounds: scores of nodes that are up stand still");
        for i in 1..=16 {
            let l = next_round(&mut d);
            assert_eq!(own_line(&l).len(), 1, "{i}");
            // the first mail would have been due in round 4
            assert_eq!(loud(&l), match i { 0..=11 => vec![], 12..=14 => vec![line("mesaj", i)], _ => vec![line("mesaj", i), line("mail", i - 3)] }, "{i}");
        }
        own.is(|s| s.bad = vec![]);
        assert_eq!(loud(&next_round(&mut d)), [line("mail", 14)]);
        assert_eq!(d.unmeasured, [0, 0, 14, 0]);
    }
    /// the round's record, and every line of it
    fn recorded_raw(d: &mut Prober, own: &Stub) -> (Option<Value>, Vec<String>) { d.kind += 1; d.one_kind(); (own.got().pop(), std::mem::take(&mut d.heard)) }
    /// A round without a single result writes no record, and does not say that all is well
    #[test]
    fn a_round_without_a_result_writes_nothing() {
        let (own, odd) = (Stub::new(100, 0), Stub::new(100, 0));
        own.is(|s| s.bad = vec!["/envelope", "/site", "/name-list"]);
        let mut d = prober(&[&own, &odd], 1);
        d.mail_wait = 1000;
        for kind in [18, 19] {
            d.kind = kind;
            let (r, l) = recorded_raw(&mut d, &own);
            assert!(r.is_none() && !l.iter().any(|l| l.contains("probes ok")) && l.contains(&"WARNING: nothing was measured in this round: nothing is written".to_string()), "{l:?}");
        }
        own.is(|s| s.bad = vec![]);
        d.kind = 39;
        let (r, l) = recorded_raw(&mut d, &own);
        assert!(r.is_some() && !l.iter().any(|l| l.contains("nothing was measured")) && l.iter().any(|l| l.ends_with("probes ok (2 nodes)")), "{l:?}");
    }
    /// The number stands also when another own node takes over, and two entries with one identity have one each and one result together
    #[test]
    fn the_cuts_of_an_entry_are_its_own() {
        let (a, b, odd, twin) = (Stub::new(100, 0), Stub::new(100, 0), Stub::new(100, 0), Stub::new(100, 0));
        twin.is(|s| s.names = Some(odd.address.clone()));
        odd.is(|s| s.floods = Some("/envelope"));
        let mut d = prober(&[&a, &b, &odd, &twin], 2);
        for _ in 0..3 { next_round(&mut d); for n in [&a, &b] { n.is(|s| s.mined += 1); } }
        assert!(a.got().iter().all(|t| says(t, &odd, "mesaj") == Some(true)));
        a.is(|s| s.off = true);
        let l = next_round(&mut d);
        assert!(l.iter().any(|l| l.contains(&format!("{} mesaj goes on being cut", odd.url))) && !l.iter().any(|l| l.contains(&twin.url)), "{l:?}");
        assert_eq!(says(&b.got()[0], &odd, "mesaj"), Some(true), "the other entry of this node did it");
        for n in [&a, &b] { n.is(|s| s.mined += 1); }
        twin.is(|s| s.floods = Some("/envelope"));
        let l = next_round(&mut d);
        assert!(l.iter().any(|l| l.starts_with("not measured") && l.contains(&format!("{} mesaj", twin.url))), "the first cut of this one: {l:?}");
        assert_eq!(says(&b.got()[0], &odd, "mesaj"), Some(false));
    }
    /// What the chain makes of it: who serves a part and lets the rest be cut loses the kind, and who is cut now and then loses nothing
    #[test]
    fn cuts_in_the_score_of_the_chain() {
        let own = Stub::new(1, 0);
        let [part, half, honest] = [0; 3].map(|_| Stub::new(1, 0).friend(&own));
        let mut d = prober(&[&own, &part, &half, &honest], 1);
        let (mut z, mut txs, mut most) = (chain_for(&d.k), Vec::new(), [0f64; 2]);
        for round in 1..=44 {
            part.is(|s| s.floods = (round % 4 != 0).then_some("/envelope"));
            // it has every second page, and lets the others be cut
            half.is(|s| s.floods = (round % 2 != 0).then_some("/site-proof/"));
            honest.is(|s| s.floods = (round % 20 == 10).then_some("/status"));
            own.is(|s| (s.view, s.height) = (Some(z.probe_view(&d.k.address).json()), (z.height_at(&z.tip) + 1).max(2)));
            next_round(&mut d);
            let mut got = own.got();
            assert_eq!((got.len(), z.admit_tx(&got[0], 5000, 25)), (1, None), "round {round}");
            let (mut b, w) = z.candidate(&d.k.address, 100, 0);
            crate::chain::find_work(&mut b, w, 1, 0, u64::MAX).unwrap();
            z.add_block(&b, i64::MAX).unwrap();
            txs.append(&mut got);
            let score = |work: &str, n: &Stub| crate::chain::scores(z.state(), &z.config, work).get(&n.address).copied().unwrap_or(0.5);
            if round > 20 { most = [most[0].max(score("mesaj", &part)), most[1].max(score("site", &half))]; }
            if round == 44 { assert!(probes::WORKS.iter().all(|w| score(w, &honest) > 0.9) && score("isim", &part) > 0.9); }
        }
        println!("highest scores: {most:?}");
        assert!(most.iter().all(|x| *x < crate::chain::THRESHOLD), "{most:?}");
        assert!(written(&txs, &honest.address).iter().all(|l| l.len() >= 38 && !l.contains(&false)));
    }
    /// An own node that gives another identity than the one that is kept is not used, and the reason is said
    #[test]
    fn an_own_node_with_another_identity_is_not_used() {
        let (a, b, other) = (Stub::new(100, 0), Stub::new(100, 0), Stub::new(100, 0));
        for own in [2, 1] {
            let mut d = prober(&[&a, &b, &other], own);
            a.is(|s| s.names = None);
            next_round(&mut d);
            assert_eq!((a.got().len(), b.got().len()), (1, 0));
            for n in [&a, &b] { n.is(|s| s.mined += 1); }
            a.is(|s| s.names = Some(identity()));
            let l = next_round(&mut d);
            let why = format!("; {}: it does not give the identity as which it is measured", a.url);
            assert!(l.iter().any(|l| l.contains(&why) && l.contains(if own == 2 { "the rounds go to" } else { "no node of its own is up to date" })), "{l:?}");
            assert_eq!((a.got().len(), b.got().len(), d.outbox.rounds()), if own == 2 { (0, 1, 1) } else { (0, 0, 2) }, "{own}");
            for n in [&a, &b] { n.is(|s| s.mined = 0); }
        }
    }
    /// The same at a start, where the identity is that of the file. Taking out the line of the entry, as docs/PROBERS.md says it, lets it change
    #[test]
    fn an_own_node_with_another_identity_at_the_start() {
        let dir = std::env::temp_dir().join(format!("jj-prober-own-identity-{}", std::process::id()));
        std::fs::create_dir_all(&dir).unwrap();
        let file = dir.join("k.state");
        let (a, b, other) = (Stub::new(100, 0), Stub::new(100, 0), Stub::new(100, 0));
        let run = || { let mut d = prober(&[&a, &b, &other], 2); d.keeps(file.clone()).unwrap(); d.lines.clear(); d };
        next_round(&mut run());
        for n in [&a, &b] { n.got(); n.is(|s| s.mined = 1); }
        a.is(|s| s.names = Some(identity()));
        let l = next_round(&mut run());
        assert!(l.iter().any(|l| l.contains("the rounds go to") && l.contains(&format!("; {}: it does not give the identity as which it is measured", a.url))), "{l:?}");
        assert_eq!((a.got().len(), b.got().len()), (0, 1));
        for n in [&a, &b] { n.is(|s| s.mined = 2); }
        // whichever stands last, no line but its own changes
        let text = std::fs::read_to_string(&file).unwrap();
        let lines: Vec<&str> = text.lines().filter(|l| !l.contains(&a.url)).collect();
        assert_eq!(lines.len() + 1, text.lines().count());
        std::fs::write(&file, lines.join("\n").replace(",\n      }", "\n      }")).unwrap();
        next_round(&mut run());
        assert_eq!((a.got().len(), b.got().len()), (1, 0));
        std::fs::remove_dir_all(&dir).unwrap();
    }
    /// A run has one network: that of the first own node that can be used
    #[test]
    fn a_run_stays_on_one_network() {
        let (a, b) = (Stub::new(100, 60), Stub::new(100, 60));
        a.is(|s| s.network = "other");
        let mut d = prober(&[&a, &b], 2);
        // nobody can be used yet: the round waits under the name that the first one says
        next_round(&mut d);
        assert_eq!((d.network.as_deref(), d.outbox.rounds(), d.kept.get("other").map(|k| k.next)), (Some("other"), 1, Some(0)));
        b.is(|s| (s.age, s.mined) = (Some(0), 7));
        let l = next_round(&mut d);
        assert!(l.iter().any(|l| l.contains("the network is \"box\" and not \"other\"") && l.contains("the 1 rounds that wait are dropped")), "{l:?}");
        let t = b.got();
        assert_eq!((t.len(), t[0]["ag"].as_str(), t[0]["sira"].as_i64(), d.outbox.rounds()), (1, Some("box"), Some(7), 1));
        // from now on the other one is not used, also when it is up to date and stands first, and also between two rounds
        a.is(|s| s.age = Some(0));
        let l = next_round(&mut d);
        assert!(!l.iter().any(|l| l.contains("dropped")) && a.got().is_empty() && d.kept["box"].next == 7, "{l:?}");
        b.is(|s| s.off = true);
        for _ in 0..3 { d.hand_over(); }
        let l = [heard(&mut d), next_round(&mut d)].concat();
        assert!(l.iter().any(|l| l.contains("no node of its own is up to date") && l.contains(&format!("{}: its rules name another network than the one that this run is on", a.url))), "{l:?}");
        assert!(a.got().is_empty() && d.kept["box"].next == 7 && d.kept["other"].next == 0);
        // between two rounds the network is fixed too
        b.got();
        let mut d = prober(&[&a, &b], 2);
        a.is(|s| s.age = Some(60));
        next_round(&mut d);
        b.is(|s| s.off = false);
        d.hand_over();
        assert!(heard(&mut d).iter().any(|l| l.contains("dropped")) && d.outbox.is_empty() && b.got().is_empty() && a.got().is_empty());
    }
    /// A stamp goes with every envelope: whether a node wants one is not taken from the word of another one
    #[test]
    fn an_envelope_has_its_stamp_always() {
        let (own, strict) = (Stub::new(100, 0), Stub::new(100, 0));
        strict.is(|s| s.strict = true);
        next_round(&mut prober(&[&own, &strict], 1));
        assert_eq!(says(&own.got()[0], &strict, "mesaj"), Some(true));
        // each entry has one of its own: another one could have got it from a node that passes it on
        let [a, b] = [&own, &strict].map(|n| n.said.lock().unwrap().mail.lock().unwrap().iter().filter(|x| x.1.get("gecici").is_none()).map(|x| x.0.clone()).collect::<Vec<_>>());
        assert!(a.len() == 1 && b.len() == 1 && a != b, "{a:?} {b:?}");
    }
    /// The page comes from an own node, and nobody else is asked for it
    #[test]
    fn only_own_nodes_give_the_page() {
        let (a, b, other) = (Stub::new(100, 0), Stub::new(100, 0), Stub::new(100, 0));
        for n in [&a, &b] { n.is(|s| s.no_file = true); }
        let mut d = prober(&[&a, &b, &other], 2);
        let l = next_round(&mut d);
        assert!(l.len() == 1 && l[0].contains("none of its own nodes gives the file"), "{l:?}");
        let files = || [&a, &b, &other].map(|n| n.said.lock().unwrap().files);
        assert_eq!((says(&a.got()[0], &other, "site"), files()), (None, [1, 1, 0]));
        b.is(|s| s.no_file = false);
        a.is(|s| s.mined = 1);
        assert_eq!(next_round(&mut d), [""; 0]);
        assert_eq!((says(&a.got()[0], &other, "site"), files()), (Some(true), [2, 2, 0]));
    }
    /// The rules are those of the node that is used, not of one that stands still because its rules file is old
    #[test]
    fn the_rules_come_from_the_node_that_is_used() {
        let (a, b) = (Stub::new(50, 60), Stub::new(100, 0));
        a.is(|s| (s.from, s.compact) = (0, false));
        let mut d = prober(&[&a, &b], 2);
        let l = next_round(&mut d);
        assert!(l.len() == 2 && l[0].contains(&format!("the rules of {} are others", a.url)) && l[1].contains(&format!("go to {} now", b.url)), "{l:?}");
        assert!(a.got().is_empty() && b.got()[0]["tur"] == "denemeler");
        // the first one again, with its old rules: its word about the form is measured by them, and the other one is not asked by them
        a.is(|s| (s.off, s.age) = (true, Some(0)));
        next_round(&mut d);
        assert_eq!(b.got()[0]["tur"], "denemeler");
        // it is there when a round begins and has the job, and is gone when what waits is handed over: the other one's form follows from its own rules
        a.is(|s| s.off = false);
        assert!(next_round(&mut d).iter().any(|l| l.contains(&format!("go to {} now", a.url))));
        a.is(|s| s.off = true);
        d.hand_over();
        let l = heard(&mut d);
        assert!(l.len() == 1 && l[0].contains(&format!("go to {} now", b.url)), "{l:?}");
    }
    #[test]
    fn own_nodes_that_have_not_the_same_in_the_chain_are_named() {
        let (a, b, c) = (Stub::new(100, 0), Stub::new(100, 0), Stub::new(100, 0));
        a.is(|s| s.mined = 40);
        for n in [&b, &c] { n.is(|s| s.mined = 100); }
        let mut d = prober(&[&a, &b, &c], 3);
        assert_eq!(next_round(&mut d), [""; 0], "it can be a block that is under way");
        let l = next_round(&mut d);
        assert!(l.len() == 1 && l[0].contains(&format!("the next number in the chain is 100, and {} says 40 now", a.url)), "{l:?}");
        d.hand_over();
        assert_eq!(heard(&mut d), [""; 0], "once in a round");
        // the one that said it is named, also when another one has the job now
        a.is(|s| s.mined = 200);
        next_round(&mut d);
        a.is(|s| s.age = Some(60));
        let l = next_round(&mut d);
        assert!(l.iter().filter(|l| l.contains(&format!("{} said a round ago that the next number in the chain is 200", a.url))).count() == 2, "{l:?}");
    }
    /// One that has lost blocks and is still young enough: the next own node has the right number, and gets the round
    #[test]
    fn an_own_node_that_is_below_comes_last() {
        let (a, b) = (Stub::new(100, 0), Stub::new(100, 0));
        for n in [&a, &b] { n.is(|s| s.mined = 7); }
        let mut d = prober(&[&a, &b], 2);
        next_round(&mut d);
        assert_eq!(a.got()[0]["sira"], 7);
        a.is(|s| (s.height, s.mined) = (95, 5));
        b.is(|s| s.mined = 8);
        let l = next_round(&mut d);
        assert!(l[0].contains(&format!("go to {} now; {}: its height or the next number at it is below", b.url, a.url)), "{l:?}");
        assert_eq!((a.got().len(), b.got()[0]["sira"].as_i64()), (0, Some(8)));
        // alone it is asked, and waits until it is believed
        b.is(|s| s.off = true);
        next_round(&mut d);
        assert_eq!(a.got().len(), 0);
        for _ in 0..60 { d.hand_over(); }
        assert_eq!(a.got()[0]["sira"], 5);
    }
    #[test]
    fn the_next_number_outlasts_a_restart() {
        let dir = std::env::temp_dir().join(format!("jj-prober-number-{}", std::process::id()));
        std::fs::create_dir_all(&dir).unwrap();
        let file = state_file(&dir.join("key.json"));
        assert_eq!(file, dir.join("key.json.state"));
        let a = Stub::new(100, 0);
        a.is(|s| s.mined = 40);
        let run = || { let mut d = prober(&[&a], 1); d.keeps(file.clone()).unwrap(); d.lines.clear(); d };
        let mut d = run();
        assert_eq!((next_round(&mut d), a.got().len()), (vec![], 1));
        let me = account_from_seed([1; 32]).address;
        let text = |l: &[(&str, i64)]| format!("{:#}", json!({ "prober": me, "networks": l.iter().map(|(name, n)| (name.to_string(), json!({ "next": n, "entries": { a.url.clone(): a.address } }))).collect::<serde_json::Map<_, _>>() })) + "\n";
        let kept = |n: i64| std::fs::read_to_string(&file).unwrap() == text(&[("box", n)]);
        assert!(kept(40));
        // the same node on a shorter branch: a new run does not take its number at once
        a.is(|s| s.mined = 30);
        let mut d = run();
        let line = |left: usize| [format!("WARNING: the rounds wait: {} names 30 as the next number in the chain, and 40 was believed before. It is believed after {} more looks", a.url, left)];
        d.kind = -1;
        assert_eq!(next_round(&mut d), line(60), "in each round, and nothing about a number in the chain");
        assert_eq!(next_round(&mut d), line(59));
        for _ in 0..58 { d.hand_over(); }
        assert!(heard(&mut d).is_empty() && a.got().is_empty() && kept(40));
        d.hand_over();
        assert!(a.got()[0]["sira"] == 30 && kept(30));
        // a number of another network does not count, there is no wait, and it stays where it is
        std::fs::write(&file, text(&[("other", 40)])).unwrap();
        assert_eq!((next_round(&mut run()), a.got().len()), (vec![], 1));
        assert_eq!(std::fs::read_to_string(&file).unwrap(), text(&[("box", 30), ("other", 40)]));
        a.is(|s| (s.network, s.mined) = ("other", 35));
        next_round(&mut run());
        assert!(a.got().is_empty() && std::fs::read_to_string(&file).unwrap() == text(&[("box", 30), ("other", 40)]));
        // the start says what was kept
        let mut d = prober(&[&a], 1);
        d.keeps(file.clone()).unwrap();
        assert_eq!(d.lines, ["box", "other"].iter().zip([30, 40]).flat_map(|(n, x)| [format!("kept from before, network \"{n}\": {x} is the next number in the chain"), format!("kept from before, network \"{n}\": {} is measured as {}", a.url, a.address)]).collect::<Vec<_>>());
        // what is no state of this prober stops the start, with the file's name, and stays as it is
        let good = text(&[("box", 30)]);
        for (none, why) in [("-1".into(), "not the state"), (String::new(), "not the state"), (good.replace("30", "-1"), "not the state"), (good.replace("30", "9007199254740992"), "not the state"), (good.replace(&a.address, "x"), "not the state"), (good.replace("next", "nxt"), "not the state"), (good.replace(&me, &a.address), "belongs to the prober")] {
            std::fs::write(&file, &none).unwrap();
            let e = prober(&[&a], 1).keeps(file.clone()).unwrap_err();
            assert!(e.contains(why) && e.contains(&file.display().to_string()) && std::fs::read_to_string(&file).unwrap() == none, "{none}: {e}");
        }
        std::fs::remove_file(&file).unwrap();
        std::fs::create_dir(&file).unwrap();
        assert!(prober(&[&a], 1).keeps(file.clone()).unwrap_err().contains("cannot be read"));
        a.is(|s| (s.network, s.mined) = ("box", 30));
        let mut d = prober(&[&a], 1);
        d.keeps(dir.join("nowhere").join("x")).unwrap();
        let l = next_round(&mut d);
        assert!(l.len() == 1 && l[0].contains("cannot write") && a.got().len() == 1, "{l:?}");
        a.is(|s| s.mined = 31);
        assert_eq!(next_round(&mut d).len(), 1, "in each round");
        // nothing has changed since, and there is a place for it now
        std::fs::create_dir(dir.join("nowhere")).unwrap();
        d.hand_over();
        assert!(heard(&mut d).is_empty() && dir.join("nowhere").join("x").is_file());
        std::fs::remove_dir_all(&dir).unwrap();
    }
    #[test]
    fn the_numbers_are_said_also_when_something_failed() {
        let (a, off) = (Stub::new(100, 0), Stub::new(100, 0));
        let mut d = prober(&[&a, &off], 1);
        next_round(&mut d);
        off.is(|s| s.fails = true);
        a.is(|s| s.mined = 3);
        d.kind = 19;
        assert_eq!(next_round(&mut d), ["the next number in the chain is 3, and 1 rounds wait"]);
        // and once when they begin to pile up
        a.is(|s| s.refuses = Some("queue-full"));
        let l: Vec<_> = (0..6).flat_map(|_| { let l = next_round(&mut d); d.hand_over(); assert_eq!(heard(&mut d), [""; 0], "once in a round"); l }).collect();
        assert_eq!(l.iter().filter(|l| !l.contains("queue-full")).collect::<Vec<_>>(), ["the next number in the chain is 3, and 5 rounds wait"]);
        assert!(l.len() == 7 && l.iter().filter(|l| l.contains("a round was refused: queue-full; it is tried again")).count() == 6, "{l:?}");
        a.is(|s| s.floods = Some("/tx"));
        for _ in 0..9 { d.hand_over(); }
        assert_eq!(heard(&mut d), [""; 0], "it can be lost now and then");
        assert!(next_round(&mut d).iter().any(|l| l.contains("a round was sent 10 times and not answered")));
    }
    #[test]
    fn how_many_are_its_own() {
        let n = |x: &str| own_count(Some(&x.to_string()), 3).ok();
        assert_eq!((own_count(None, 3), n("1"), n("3")), (Ok(1), Some(1), Some(3)));
        assert!(own_count(None, 0).unwrap_err().contains("usage: "));
        for x in ["0", "4", "", "-1", "2.0", "true", "two"] { assert_eq!(n(x), None, "{x}"); }
    }
}
