// A small network for every test that needs a chain. Its rules are those of a network that this program makes. Only the numbers are small.
// Use: `#[path = "common/net.rs"] mod net;`
#![allow(dead_code)]
use jj_core::chain::{find_work, payouts_sorted, root_hash, sha, tx_fee, work_ok, Chain, Config, State, BIND_BITS};
use jj_core::finality::RECORDS_FIELD;
use jj_core::probes::{self, Outcome, View};
use jj_core::wallet::{add_network, Account};
use serde_json::{json, Map, Value};

pub const NET: &str = "tests";
/// the root of this network: the parent of its first block, and what the votes of its members name
pub fn root() -> String { root_hash(NET) }

/// The rules, with `more` on top. A block may come 1 ms after its parent and that is also the block time: so the required work stays 16, every
/// block weighs the same, and "heavier" means "longer".
pub fn rules(more: Value) -> Value {
    let mut r = json!({ "network": NET, "blockTime": 1, "initialWork": 16 });
    for (k, v) in more.as_object().expect("rules are an object") { r[k] = v.clone(); }
    r
}
/// the same as the program reads them, not checked: for rules that the check has to refuse
pub fn unchecked(more: Value) -> Config { Config::from_rules(&rules(more), 1) }
/// the same; they must pass the check that a node makes when it starts
pub fn config(more: Value) -> Config {
    let c = unchecked(more);
    assert_eq!(c.check_params(), Ok(()));
    c
}
pub fn chain(more: Value) -> Chain { Chain::new_(config(more)) }
/// A block on `parent` with exactly these txs (in this order, valid or not), the right payouts and its proof of work
pub fn block_on(z: &Chain, parent: &str, miner: &str, txs: Vec<Value>) -> Value { block_with(z, parent, miner, txs, None) }
/// the same with finality records; the fields stand in the order in which `Chain::candidate` writes them
pub fn block_with(z: &Chain, parent: &str, miner: &str, txs: Vec<Value>, records: Option<Vec<Value>>) -> Value {
    let height = z.height_at(parent) + 1;
    let fees: i64 = txs.iter().map(tx_fee).sum();
    let payouts: Map<String, Value> = payouts_sorted(&z.states[parent], &z.config, height, miner, fees).into_iter().map(|(k, v)| (k, json!(v))).collect();
    let mut b = json!({ "yukseklik": height, "onceki": parent, "kazan": miner, "zorluk": z.config.difficulty, "txler": txs, "odeme": payouts, "nonce": 0 });
    if let Some(r) = records { b[RECORDS_FIELD] = Value::Array(r); }
    b["zaman"] = json!(z.next_time(parent, 0));
    b["is"] = json!(z.next_work(parent) as i64);
    seal(&mut b);
    b
}
/// searches the proof of work (again), after a test changed the block
pub fn seal(b: &mut Value) {
    b.as_object_mut().unwrap().remove("hash");
    let (work, difficulty) = (b["is"].as_i64(), b["zorluk"].as_i64().unwrap_or(1));
    find_work(b, work, difficulty, 0, u64::MAX).expect("work");
}
/// signs these fields for this network
pub fn signed(a: &Account, fields: Vec<(&str, Value)>) -> Value { a.signed(add_network(fields, NET)) }
/// signs them for the network of these rules
pub fn signed_for(c: &Config, a: &Account, fields: Vec<(&str, Value)>) -> Value { a.signed(add_network(fields, &c.network)) }
/// The record of a prober for the block after `parent`, as a node would have it written there. The results: node, kind of work, good or not
pub fn record(z: &Chain, parent: &str, prober: &Account, results: &[(&str, &'static str, bool)]) -> Value {
    record_in(&z.states[parent], &z.config, prober, results)
}
/// the same on a state, for the block above it
pub fn record_in(d: &State, c: &Config, prober: &Account, results: &[(&str, &'static str, bool)]) -> Value {
    let view = View { height: d.height + 1, mined: d.seq.get(&prober.address).copied().unwrap_or(0), waiting: 0, nodes_max: c.param("proberNodesMax", d.height + 1),
        nodes: d.probe_lists.get(prober.address.as_str()).map(|l| l.nodes.iter().map(|x| x.node.to_string()).collect()).unwrap_or_default() };
    let round: Vec<Outcome> = results.iter().map(|(node, work, success)| Outcome { address: node.to_string(), work, success: *success }).collect();
    let (t, late, full) = probes::write(prober, &view, &round, view.mined, &c.network);
    assert!(late.is_empty() && full.is_empty(), "all results fit into one record");
    t.expect("a record")
}
/// So many good results bring a node that nobody knew from 0.5 to 0.6355, where it counts (THRESHOLD is 0.6). A prober can write one record into a block, so that is so many blocks
pub const TO_COUNT: i64 = 3;
/// the record that says of all these nodes that they pass messages on
pub fn good(z: &Chain, parent: &str, prober: &Account, nodes: &[Account]) -> Value {
    record(z, parent, prober, &nodes.iter().map(|a| (a.address.as_str(), "mesaj", true)).collect::<Vec<_>>())
}
/// what the prober writes into each of the first `TO_COUNT` blocks, on every branch, so that these nodes count from then on; nothing above
pub fn first_records(z: &Chain, parent: &str, prober: &Account, nodes: &[Account]) -> Vec<Value> {
    if z.height_at(parent) < TO_COUNT && !nodes.is_empty() { vec![good(z, parent, prober, nodes)] } else { vec![] }
}
/// the binding of a reward address, with its work stamp (about a million hashes)
pub fn bind(a: &Account, reward: &str, seq: i64) -> Value { bind_with(a, reward, seq, stamp_of(a, reward, seq)) }
/// the same with a stamp that is known, right or wrong
pub fn bind_with(a: &Account, reward: &str, seq: i64, stamp: u64) -> Value { a.signed(bind_fields(a, reward, seq, stamp)) }
fn bind_fields(a: &Account, reward: &str, seq: i64, stamp: u64) -> Vec<(&'static str, Value)> {
    let mut fields = add_network(vec![("tur", json!("bag")), ("gon", json!(a.address)), ("odul", json!(reward)), ("sira", json!(seq))], NET);
    fields.push(("damga", json!(stamp)));          // the last field, as the node writes it
    fields
}
/// the least stamp that has the work
pub fn stamp_of(a: &Account, reward: &str, seq: i64) -> u64 {
    let body: Map<String, Value> = bind_fields(a, reward, seq, 0).into_iter().map(|(k, v)| (k.to_string(), v)).collect();
    let body = Value::Object(body).to_string();
    (0u64..).find(|n| work_ok(&sha(&format!("{}{}}}", &body[..body.len() - 2], n)), BIND_BITS as i64)).unwrap()
}
