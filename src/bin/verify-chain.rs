//! Verifies a chain file (zincir.jsonl) from start to end and writes the resulting state as JSON.
//! Usage: verify-chain <chain.jsonl> <rules.json> <output.json> [difficulty]
//! difficulty: only for rules without the key `difficulty` (16 if neither says it).
//! `finality` in the output: the first members, and the highest justified and final block of the chain that won.
use jj_core::chain::{Config, Chain};
use serde_json::{json, Value};
use std::collections::BTreeMap;
use std::time::Instant;

fn main() {
    let a: Vec<String> = std::env::args().collect();
    if a.len() < 4 { eprintln!("usage: verify-chain <chain.jsonl> <rules.json> <output.json> [difficulty]"); std::process::exit(2); }
    let rules: Value = serde_json::from_str(&std::fs::read_to_string(&a[2]).expect("could not read rules")).expect("rules are broken");
    let difficulty = Config::start_difficulty(&rules, a.get(4).and_then(|x| x.parse().ok())).unwrap_or_else(|e| { eprintln!("rules invalid: {}", e); std::process::exit(2) });
    let mut config = Config::from_rules(&rules, difficulty);
    if let Err(e) = config.check_params() { eprintln!("rules invalid: {}", e); std::process::exit(2); }
    config.state_depth = Some(1_000_000_000);       // states are never pruned, so forks get verified too; each costs what its block changed
    let mut z = Chain::new_(config);
    let file_ = std::fs::read_to_string(&a[1]).expect("could not read chain");
    let t0 = Instant::now();
    let (mut accept, mut ret): (u64, BTreeMap<String, u64>) = (0, BTreeMap::new());
    for line_ in file_.lines() {
        if line_.is_empty() { continue; }
        let b: Value = match serde_json::from_str(line_) { Ok(b) => b, Err(_) => { *ret.entry("bad-line".into()).or_insert(0) += 1; continue; } };
        match z.add_block(&b, i64::MAX) { Ok(()) => accept += 1, Err(n) => *ret.entry(n.to_string()).or_insert(0) += 1 }
    }
    let ms = t0.elapsed().as_millis();
    let d = z.state();
    let finality = z.finality_v2_tip().map(|f| json!({
        "firstMembers": f.sets.init.0.iter().collect::<Vec<_>>(), "justified": f.branch.highest_justified().height, "final": f.branch.highest_final().height,
    }));
    let output = json!({
        "tepe": z.tip, "yukseklik": z.height_at(&z.tip), "toplamIs": z.work_at(&z.tip), "kabul": accept, "ret": ret,
        "arz": d.supply, "bakiye": d.balance.json(), "sira": d.seq.json(), "odulAdres": d.reward_address.json(), "puan": jj_core::chain::all_scores(d, &z.config),
        "isimler": d.names.iter().map(|(k, v)| (k, json!({ "sahip": v.owner, "bitis": v.expiry }))).collect::<BTreeMap<_, _>>(),
        "finality": finality,
    });
    let mut output = output;
    if z.config.bond_height.is_some() { output["bonds"] = d.bonds.0.iter().map(|(a, b)| (a, json!({ "amount": b.amount, "since": b.since, "until": b.until }))).collect::<BTreeMap<_, _>>().into_iter().collect(); }
    if z.config.swap_height.is_some() { output["swaps"] = d.swaps.iter().map(|(id, l)| (id.to_string(), json!({ "from": l.from, "to": l.to, "amount": l.amount, "hash": l.hash, "height": l.height, "time": l.time, "returns": l.returns }))).collect(); }
    std::fs::write(&a[3], serde_json::to_string(&output).unwrap()).expect("could not write output");
    println!("rust: {} blocks accepted, rejected {:?}, height {}, {} ms", accept, ret, z.height_at(&z.tip), ms);
}
