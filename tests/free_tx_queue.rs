// Pending-queue policy for fee-free records (issue #24, CONSENSUS-FIXES.md section 6). Relay policy only, not a consensus rule:
// free `bag` binds are capped at FREE_PER_SENDER per sender and FREE_TOTAL in all (oldest leaves first), a paying tx replaces the
// oldest free record when the queue is full, and the probers' records (`denemeler`) keep their old treatment.
// Run: cargo test --release --test free_tx_queue
use jj_core::chain::{apply_tx, Chain, State, FREE_PER_SENDER, FREE_TOTAL, MIN_FEE};
use jj_core::wallet::{account_from_seed, transfer_tx_, Account};
use serde_json::{json, Value};
use std::collections::HashMap;
use std::sync::OnceLock;
#[path = "common/net.rs"]
mod net;
use net::{bind, block_on, chain, config, NET};

// ---------------------------------------------------------------- helpers (each integration test file is its own crate)
const PER_SENDER: usize = 100;      // node.rs QUEUE_PER_SENDER
const BIG: usize = 5000;            // node.rs default QUEUE_LIMIT

fn acct(n: u8) -> Account { account_from_seed([n; 32]) }
/// many distinct accounts (seeds never equal to `acct`'s)
fn sender(n: u16) -> Account {
    let mut s = [0xA5u8; 32];
    s[0] = (n >> 8) as u8;
    s[1] = n as u8;
    account_from_seed(s)
}
fn mine(z: &mut Chain, miner: &str) {
    let tip = z.tip.clone();
    let b = block_on(z, &tip, miner, vec![]);
    z.add_block(&b, i64::MAX).expect("block must be accepted");
}
fn bag(a: &Account, seq: i64) -> Value { bind(a, &acct(200).address, seq) }
/// The binds that fill the queue, 500 and some more. Their stamps cost about 500 million hashes, so they stand in a file:
/// JJ_WRITE_VECTORS=1 cargo test --release --test free_tx_queue the_stamps_in_the_file
fn stored() -> Vec<(u16, i64)> { (0..FREE_TOTAL as u16).map(|n| (n, 0)).chain([(0, 1), (9000, 0), (9001, 0)]).collect() }
const FILE: &str = concat!(env!("CARGO_MANIFEST_DIR"), "/tests/vectors/bind-stamps.json");
fn stamps() -> &'static HashMap<(u16, i64), u64> {
    static ALL: OnceLock<HashMap<(u16, i64), u64>> = OnceLock::new();
    ALL.get_or_init(|| {
        let l: Value = serde_json::from_str(&std::fs::read_to_string(FILE).expect("tests/vectors/bind-stamps.json (see `stored`)")).unwrap();
        stored().into_iter().zip(l["stamps"].as_array().unwrap()).map(|(k, v)| (k, v.as_u64().unwrap())).collect()
    })
}
fn bag_stored(n: u16, seq: i64) -> Value { net::bind_with(&sender(n), &acct(200).address, seq, stamps()[&(n, seq)]) }
#[test]
fn the_stamps_in_the_file() {
    if std::env::var("JJ_WRITE_VECTORS").is_ok() {
        let (all, next) = (stored(), std::sync::atomic::AtomicUsize::new(0));
        let found = std::sync::Mutex::new(vec![0u64; all.len()]);
        std::thread::scope(|t| for _ in 0..std::thread::available_parallelism().map_or(4, |n| n.get()) { t.spawn(|| while let Some((n, seq)) = all.get(next.fetch_add(1, std::sync::atomic::Ordering::Relaxed)) {
            let stamp = net::stamp_of(&sender(*n), &acct(200).address, *seq);
            found.lock().unwrap()[all.iter().position(|x| x == &(*n, *seq)).unwrap()] = stamp;
        }); });
        std::fs::write(FILE, format!("{}\n", json!({ "about": "Work stamps of the binds in tests/free_tx_queue.rs, in the order of `stored`.", "stamps": found.into_inner().unwrap() }))).unwrap();
    }
    let c = config(json!({}));
    for (n, seq) in stored() {
        let mut d = State::empty();
        (d.height, _) = (1, d.seq.insert(sender(n).address, seq));
        assert_eq!(apply_tx(&mut d, &bag_stored(n, seq), &c), None, "tests/vectors/bind-stamps.json is of other binds than those of this test: make it again (see `stored`)");
    }
}
/// three probers, and a record of each for the next block (of one prober a block takes only one)
fn probers() -> [Account; 3] { [acct(9), acct(10), acct(11)] }
fn watched() -> Chain { chain(json!({ "probers": probers().map(|p| p.address) })) }
fn records(z: &Chain) -> Vec<Value> { probers().iter().map(|p| net::good(z, &z.tip, p, &[acct(201)])).collect() }
/// `fees`: how many times the least fee
fn pay(a: &Account, fees: i64, seq: i64) -> Value { transfer_tx_(a, &acct(202).address, 1000, fees * MIN_FEE, seq, NET) }
fn queued(z: &Chain, t: &Value) -> bool { z.pending.iter().any(|x| x["imza"] == t["imza"]) }
fn free_count(z: &Chain) -> usize { z.pending.iter().filter(|x| x["tur"] == "bag").count() }

// ---------------------------------------------------------------- 1. per sender
#[test]
fn third_free_record_from_one_sender_is_refused() {
    assert_eq!(FREE_PER_SENDER, 2);
    let mut z = chain(json!({}));
    mine(&mut z, &acct(1).address);
    let s = sender(1);
    assert_eq!(z.admit_tx(&bag(&s, 0), BIG, PER_SENDER), None);
    assert_eq!(z.admit_tx(&bag(&s, 1), BIG, PER_SENDER), None);
    assert_eq!(z.admit_tx(&bag(&s, 2), BIG, PER_SENDER), Some("free-limit"));
    assert_eq!(z.pending.len(), 2, "the refused record does not enter and nothing leaves");
    // another sender is not affected
    assert_eq!(z.admit_tx(&bag(&sender(2), 0), BIG, PER_SENDER), None);
    // an invalid free record is still rejected by the tx rules (validity is unchanged)
    assert_eq!(z.admit_tx(&bag(&sender(3), 5), BIG, PER_SENDER), Some("seq"));
}

// ---------------------------------------------------------------- 2. total, oldest leaves
#[test]
fn free_total_is_capped_and_the_oldest_leaves() {
    assert_eq!(FREE_TOTAL, 500);
    let mut z = chain(json!({}));
    mine(&mut z, &acct(1).address);
    let first: Vec<Value> = (0..FREE_TOTAL as u16).map(|n| bag_stored(n, 0)).collect();
    for t in &first { assert_eq!(z.admit_tx(t, BIG, PER_SENDER), None); }
    assert_eq!(free_count(&z), FREE_TOTAL);

    let late = bag_stored(9000, 0);
    assert_eq!(z.admit_tx(&late, BIG, PER_SENDER), None, "a new free record is admitted by evicting the oldest");
    assert_eq!(free_count(&z), FREE_TOTAL);
    assert!(!queued(&z, &first[0]), "the oldest free record left");
    assert!(queued(&z, &first[1]) && queued(&z, &late));

    let later = bag_stored(9001, 0);
    assert_eq!(z.admit_tx(&later, BIG, PER_SENDER), None);
    assert!(!queued(&z, &first[1]), "then the next oldest");
    assert_eq!(free_count(&z), FREE_TOTAL);
}

#[test]
fn eviction_only_takes_a_senders_last_tx() {
    let mut z = chain(json!({}));
    mine(&mut z, &acct(1).address);
    // sender 0 queues two binds first: only its second one (its last pending tx) may leave, so the rest of its sequence stays valid
    let (s0a, s0b) = (bag_stored(0, 0), bag_stored(0, 1));
    assert_eq!(z.admit_tx(&s0a, BIG, PER_SENDER), None);
    assert_eq!(z.admit_tx(&s0b, BIG, PER_SENDER), None);
    for n in 1..(FREE_TOTAL as u16 - 1) { assert_eq!(z.admit_tx(&bag_stored(n, 0), BIG, PER_SENDER), None); }
    assert_eq!(free_count(&z), FREE_TOTAL);
    assert_eq!(z.admit_tx(&bag_stored(9000, 0), BIG, PER_SENDER), None);
    assert!(queued(&z, &s0a), "a free record followed by a later tx of its sender stays");
    assert!(!queued(&z, &s0b), "the oldest removable free record left");
    // the queue stays applicable in order: one more valid tx still enters and nothing is silently dropped
    let before = z.pending.len();
    assert_eq!(z.admit_tx(&bag_stored(9001, 0), BIG, PER_SENDER), None);
    assert_eq!(z.pending.len(), before);
}

// ---------------------------------------------------------------- 3. a paying tx is never locked out by free records
#[test]
fn paying_tx_replaces_oldest_free_record_in_a_full_queue() {
    let limit = 10;
    let a = acct(1);
    let mut z = chain(json!({}));
    mine(&mut z, &a.address);
    let binds: Vec<Value> = (0..limit as u16).map(|n| bag(&sender(n), 0)).collect();
    for t in &binds { assert_eq!(z.admit_tx(t, limit, PER_SENDER), None); }
    assert_eq!(z.pending.len(), limit);

    // a free record cannot push anything out of a full queue
    assert_eq!(z.admit_tx(&bag(&sender(500), 0), limit, PER_SENDER), Some("queue-full"));
    // a paying tx (even the lowest fee) takes the oldest free record's place
    let p0 = pay(&a, 1, 0);
    assert_eq!(z.admit_tx(&p0, limit, PER_SENDER), None);
    assert_eq!(z.pending.len(), limit);
    assert!(queued(&z, &p0) && !queued(&z, &binds[0]) && queued(&z, &binds[1]));
    // every following paying tx gets in until no free record is left
    for s in 1..limit as i64 { assert_eq!(z.admit_tx(&pay(&a, 1, s), limit, PER_SENDER), None, "paying tx {}", s); }
    assert_eq!(free_count(&z), 0);
    assert_eq!(z.pending.len(), limit);
    // with no free record left the old rule applies: it must pay more than the cheapest
    let b = acct(2);
    mine(&mut z, &b.address);
    assert_eq!(z.pending.len(), limit, "nothing of the queue was mined (empty block)");
    assert_eq!(z.admit_tx(&pay(&b, 1, 0), limit, PER_SENDER), Some("queue-full"));
}

#[test]
fn invalid_paying_tx_pushes_no_free_record_out() {
    let limit = 3;
    let a = acct(1);
    let mut z = chain(json!({}));
    mine(&mut z, &a.address);
    let binds: Vec<Value> = (0..limit as u16).map(|n| bag(&sender(n), 0)).collect();
    for t in &binds { assert_eq!(z.admit_tx(t, limit, PER_SENDER), None); }
    assert_eq!(z.admit_tx(&pay(&a, 1, 7), limit, PER_SENDER), Some("seq"));
    assert!(binds.iter().all(|t| queued(&z, t)));
}

// ---------------------------------------------------------------- 4. the probers' records keep their treatment
#[test]
fn records_are_not_counted_and_never_evicted() {
    let a = acct(1);
    let mut z = watched();
    mine(&mut z, &a.address);
    // they are not free records in the sense of the queue: its limits do not apply to them
    let records = records(&z);
    for t in &records { assert_eq!(z.admit_tx(t, 5, PER_SENDER), None); }
    let b0 = bag(&sender(0), 0);
    assert_eq!(z.admit_tx(&b0, 5, PER_SENDER), None);
    let p0 = pay(&a, 1, 0);
    assert_eq!(z.admit_tx(&p0, 5, PER_SENDER), None);
    assert_eq!(z.pending.len(), 5);
    // full: a paying tx evicts the bind, not a record
    let p1 = pay(&a, 1, 1);
    assert_eq!(z.admit_tx(&p1, 5, PER_SENDER), None);
    assert!(!queued(&z, &b0));
    assert!(records.iter().all(|t| queued(&z, t)));
    // full, no bind left: the old rule, the records still untouched
    let b = acct(2);
    mine(&mut z, &b.address);
    assert_eq!(z.admit_tx(&pay(&b, 1, 0), 5, PER_SENDER), Some("queue-full"), "must pay more than the cheapest paying tx");
    let q = pay(&b, 2, 0);
    assert_eq!(z.admit_tx(&q, 5, PER_SENDER), None);
    assert!(queued(&z, &q) && !queued(&z, &p1), "the cheapest paying tx left");
    assert!(records.iter().all(|t| queued(&z, t)));
}

#[test]
fn queue_of_records_only_stays_closed_to_free_and_cheap_txs() {
    let a = acct(1);
    let mut z = watched();
    mine(&mut z, &a.address);
    let records = records(&z);
    for t in &records { assert_eq!(z.admit_tx(t, 3, PER_SENDER), None); }
    assert_eq!(z.admit_tx(&bag(&sender(0), 0), 3, PER_SENDER), Some("queue-full"));
    assert_eq!(z.admit_tx(&pay(&a, 100, 0), 3, PER_SENDER), Some("queue-full"), "records are never evicted (unchanged)");
    assert!(records.iter().all(|t| queued(&z, t)));
}

// ---------------------------------------------------------------- 5. paying txs: the old eviction order is unchanged
#[test]
fn paying_eviction_order_unchanged() {
    let (a, b, c, d) = (acct(1), acct(2), acct(3), acct(4));
    let mut z = chain(json!({}));
    for m in [&a, &b, &c, &d] { mine(&mut z, &m.address); }
    let (ta, tb, tc) = (pay(&a, 5, 0), pay(&b, 2, 0), pay(&c, 7, 0));
    for t in [&ta, &tb, &tc] { assert_eq!(z.admit_tx(t, 3, PER_SENDER), None); }
    // must pay MORE than the cheapest (2)
    assert_eq!(z.admit_tx(&pay(&d, 2, 0), 3, PER_SENDER), Some("queue-full"));
    let td = pay(&d, 3, 0);
    assert_eq!(z.admit_tx(&td, 3, PER_SENDER), None);
    assert!(!queued(&z, &tb), "the cheapest left");
    assert!(queued(&z, &ta) && queued(&z, &tc) && queued(&z, &td));
    // only a sender's last tx can leave: d's fee-3 tx is followed by d's fee-9 tx, so a's fee-5 tx is the cheapest removable
    let td1 = pay(&d, 9, 1);
    assert_eq!(z.admit_tx(&td1, 4, PER_SENDER), None);
    let tb1 = pay(&b, 6, 0);
    assert_eq!(z.admit_tx(&tb1, 4, PER_SENDER), None);
    assert!(!queued(&z, &ta) && queued(&z, &td) && queued(&z, &td1) && queued(&z, &tc) && queued(&z, &tb1));
    // per-sender limit unchanged
    assert_eq!(z.admit_tx(&pay(&d, 9, 2), 100, 2), Some("queue-per-sender"), "d already has two queued txs");
}
