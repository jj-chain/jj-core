// A small network with a name, for every test that is not about an old form of blocks or transactions. Its rules are those of a network that
// this program makes today: a name, times, the strict block form and the fee rule, all from block 1. Only the numbers are small.
// Use: `#[path = "common/net.rs"] mod net;`
#![allow(dead_code)]
use jj_core::chain::{find_work, payouts_sorted, root_hash, sha, tx_fee, work_ok, Chain, Config, BIND_BITS};
use jj_core::finality::RECORDS_FIELD;
use jj_core::wallet::{add_network, Account};
use serde_json::{json, Map, Value};

pub const NAME: &str = "tests";
/// what the makers of transactions in `wallet` take as their last argument
pub const NET: Option<&str> = Some(NAME);
/// the root of this network: the parent of its first block, and what the votes of its members name
pub fn root() -> String { root_hash(NAME) }

/// The rules, with `more` on top. A block may come 1 ms after its parent and that is also the block time: so the required work stays 16, every
/// block weighs the same, and "heavier" means "longer".
pub fn rules(more: Value) -> Value {
    let mut r = json!({ "network": NAME, "networkSigHeight": 1, "timedHeight": 1, "blockTime": 1, "initialWork": 16, "strictBlockHeight": 1, "feeHeight": 1 });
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
/// Exactly these rules, with the name: only for what a test says about the old forms of blocks and transactions, or about a height at which they end.
/// `check_params` refuses them for these forms and for nothing else.
pub fn old(rules: Value) -> Config {
    let mut today = rules.clone();
    for (k, v) in [("network", json!(NAME)), ("timedHeight", json!(1)), ("strictBlockHeight", json!(1)), ("feeHeight", json!(1))] { today[k] = v; }
    assert_eq!(Config::from_rules(&today, 1).check_params(), Ok(()));
    let c = Config { network: NAME.into(), ..Config::from_rules(&rules, 1) };
    if let Err(e) = c.check_params() { assert!(e.starts_with("a network needs "), "{e}"); }
    c
}

/// A block on `parent` with exactly these txs (in this order, valid or not), the right payouts and its proof of work. On the chain of a test
/// about the old forms, which has no times yet, it is an old block.
pub fn block_on(z: &Chain, parent: &str, miner: &str, txs: Vec<Value>) -> Value { block_with(z, parent, miner, txs, None) }
/// the same with finality records; the fields stand in the order in which `Chain::candidate` writes them
pub fn block_with(z: &Chain, parent: &str, miner: &str, txs: Vec<Value>, records: Option<Vec<Value>>) -> Value {
    let height = z.height_at(parent) + 1;
    let fees: i64 = txs.iter().map(tx_fee).sum();
    let payouts: Map<String, Value> = payouts_sorted(&z.states[parent], &z.config, height, miner, fees).into_iter().map(|(k, v)| (k, json!(v))).collect();
    let mut b = json!({ "yukseklik": height, "onceki": parent, "kazan": miner, "zorluk": z.config.difficulty, "txler": txs, "odeme": payouts, "nonce": 0 });
    if let Some(r) = records { b[RECORDS_FIELD] = Value::Array(r); }
    if z.config.timed_height.map_or(false, |t| height >= t) {
        b["zaman"] = json!(z.next_time(parent, 0));
        b["is"] = json!(z.next_work(parent) as i64);
    }
    seal(&mut b);
    b
}
/// searches the proof of work (again), after a test changed the block
pub fn seal(b: &mut Value) {
    b.as_object_mut().unwrap().remove("hash");
    let (work, difficulty) = (b["is"].as_i64(), b["zorluk"].as_i64().unwrap_or(1));
    find_work(b, work, difficulty, 0, u64::MAX).expect("work");
}
/// `add_block`; the first block at the start checkpoint's height is made the one the rules name (a real network knows it beforehand)
pub fn put(z: &mut Chain, b: &Value) -> Result<(), &'static str> {
    if let Some(s) = z.config.finality_v2_start.as_mut().filter(|s| s.1 == "0".repeat(64) && b["yukseklik"] == s.0) { s.1 = b["hash"].as_str().unwrap().into(); }
    z.add_block(b, i64::MAX)
}
/// signs these fields for this network
pub fn signed(a: &Account, fields: Vec<(&str, Value)>) -> Value { a.signed(add_network(fields, NET)) }
/// signs them for the network of these rules
pub fn signed_for(c: &Config, a: &Account, fields: Vec<(&str, Value)>) -> Value { a.signed(add_network(fields, Some(&c.network))) }
/// what a prober says about a node
pub fn probe(prober: &Account, node: &str, kind: &str, good: bool, seq: i64) -> Value {
    signed(prober, vec![("tur", json!("deneme")), ("gon", json!(prober.address)), ("dugum", json!(node)), ("is", json!(kind)), ("basari", json!(good)), ("sira", json!(seq))])
}
/// the binding of a reward address, with the work stamp that the fee rule asks for (about a million hashes)
pub fn bind(a: &Account, reward: &str, seq: i64) -> Value {
    let mut fields = add_network(vec![("tur", json!("bag")), ("gon", json!(a.address)), ("odul", json!(reward)), ("sira", json!(seq))], NET);
    let mut body: Map<String, Value> = fields.iter().map(|(k, v)| (k.to_string(), v.clone())).collect();
    body.insert("damga".into(), json!(0));
    let body = Value::Object(body).to_string();
    let stamp = (0u64..).find(|n| work_ok(&sha(&format!("{}{}}}", &body[..body.len() - 2], n)), BIND_BITS as i64)).unwrap();
    fields.push(("damga", json!(stamp)));          // the last field, as the node writes it
    a.signed(fields)
}
