// A branch that is taken as a whole (`Chain::attach`, after a deep resync) and the same blocks one by one: does the chain end on the same tip? And does the chain
// file that a node keeps then give that tip after a restart?
// E = 8. Run: cargo test --release --test whole_branch
use jj_core::chain::{Branch, Chain};
use jj_core::wallet::{account_from_seed, Account};
use serde_json::{json, Value};
#[path = "common/net.rs"]
mod net;

fn acct(n: u8) -> Account { account_from_seed([n; 32]) }
fn id(b: &Value) -> &str { b["hash"].as_str().unwrap() }
fn chain() -> Chain { net::chain(json!({ "blockTime": 1000, "initialWork": 1000, "window": 4, "stateDepth": 7, "finalityV2Height": 1, "params": [{ "height": 0, "values": { "finalityEpochBlocks": 8, "finalityInactivityBlocks": 16 } }] })) }
/// `n` blocks on `parent`, each `gap` ms after the one before it: a short gap makes the next ones heavier
fn grow(z: &mut Chain, parent: &str, n: usize, gap: i64, who: u8) -> Vec<Value> {
    let (mut l, mut on) = (vec![], parent.to_string());
    for _ in 0..n {
        let mut b = net::block_on(z, &on, &acct(who).address, vec![]);
        b["zaman"] = json!(z.next_time(&on, 0) - 1 + gap);
        net::seal(&mut b);
        z.add_block(&b, i64::MAX).unwrap();
        on = id(&b).to_string();
        l.push(b);
    }
    l
}
fn loaded(blocks: &[&[Value]], checkpoint: &Option<String>) -> Chain {
    let mut z = chain();
    z.checkpoint = checkpoint.clone();
    for b in blocks.iter().copied().flatten() { let _ = z.add_block(b, i64::MAX); }
    z
}
/// The tips after `side` came: as a whole, block by block, and after a restart of the node that took it as a whole. `below`: the blocks up to the fork
fn tips(before: &[&[Value]], below: &[Value], side: &[Value], checkpoint: Option<String>) -> [(i64, String); 3] {
    let (mut whole, y) = (loaded(before, &checkpoint), loaded(&[below, side], &None));
    let states = side.iter().filter_map(|b| Some((id(b).to_string(), y.states.get(id(b))?.clone()))).collect();
    whole.attach(Branch { blocks: side.to_vec(), states }).unwrap();
    let mut single = loaded(before, &checkpoint);
    for b in side { let _ = single.add_block(b, i64::MAX); }
    // what `Node::adopt` leaves in the chain file: the new chain alone if it is followed, else nothing of it
    let again = if whole.tip == id(side.last().unwrap()) { loaded(&[below, side], &checkpoint) } else { loaded(before, &checkpoint) };
    [whole, single, again].map(|z| (z.height_at(&z.tip), z.tip[..8].to_string()))
}
#[test]
fn at_every_length_the_branch_ends_on_the_same_tip() {
    let mut z = chain();
    let own = grow(&mut z, &net::root(), 30, 1000, 1);
    let mut y = loaded(&[&own[..24]], &None);
    let side = grow(&mut y, id(&own[23]), 12, 1, 2);
    let mut heights = vec![];
    for k in 1..=side.len() {
        let [whole, single, again] = tips(&[&own], &own[..24], &side[..k], None);
        assert!(whole == single && whole == again, "{k} blocks: {whole:?} as a whole, {single:?} one by one, {again:?} after a restart");
        heights.push(whole.0);
    }
    // three blocks are too light. The fourth outweighs ours, though it is two blocks lower
    assert_eq!(heights, [30, 30, 30, 28, 29, 30, 31, 32, 33, 34, 35, 36]);
}
/// The operator named a block of ours above the fork (`--finality-checkpoint`), and nothing is final: a branch that can never hold that block is not followed, however
/// heavy it is, also not up to a block below the height of the named one
#[test]
fn a_checkpoint_of_the_operator_keeps_the_node_on_its_chain() {
    let mut z = chain();
    let own = grow(&mut z, &net::root(), 30, 1000, 1);
    let mut y = loaded(&[&own[..24]], &None);
    let side = grow(&mut y, id(&own[23]), 12, 1, 2);
    let (named, ours) = (Some(id(&own[29]).to_string()), (30, id(&own[29])[..8].to_string()));
    for k in 1..=side.len() {
        for (how, tip) in ["as a whole", "one by one", "after a restart"].iter().zip(tips(&[&own], &own[..24], &side[..k], named.clone())) { assert_eq!(tip, ours, "{k} blocks {how}"); }
        // the branch came first, and the named block after it: the node goes over to that block's chain as soon as it has it, and not before. (After a longer branch
        // the state at the fork is gone: that is a case for a deep resync)
        if k > 7 { continue; }
        let mut z = loaded(&[&own[..24], &side[..k]], &named);
        for b in &own[24..29] { z.add_block(b, i64::MAX).unwrap(); }
        if k > 3 { assert_eq!(z.tip, id(&side[k - 1]), "{k} blocks: without the named block nothing is decided"); }
        z.add_block(&own[29], i64::MAX).unwrap();
        assert_eq!(z.tip, id(&own[29]), "{k} blocks, and then the named one");
    }
}
