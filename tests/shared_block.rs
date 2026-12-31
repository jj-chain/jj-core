// Do two chains share their block at a height (`finality::share_block_at`)? On a small tree that is made here.
// Run: cargo test --release --test shared_block
use jj_core::finality::{share_block_at, BlockTree, Checkpoint};

/// a1 - a2 - a3 - a4, and b3 - b4 on a2
struct Tree;
impl BlockTree for Tree {
    fn parent(&self, hash: &str) -> Option<String> {
        [("a2", "a1"), ("a3", "a2"), ("a4", "a3"), ("b3", "a2"), ("b4", "b3")].iter().find(|(block, _)| *block == hash).map(|(_, parent)| parent.to_string())
    }
    fn height(&self, hash: &str) -> Option<i64> { hash[1..].parse().ok() }
    fn ancestor_at(&self, hash: &str, height: i64) -> Option<String> {
        let mut at = hash.to_string();
        while self.height(&at)? > height { at = self.parent(&at)?; }
        (self.height(&at) == Some(height)).then_some(at)
    }
}
fn shared(a: &str, b: &str, height: i64) -> bool {
    let block = |hash: &str| Checkpoint::new(Tree.height(hash).unwrap(), hash);
    share_block_at(&Tree, &block(a), &block(b), height)
}

#[test]
fn two_chains_share_what_lies_below_their_fork() {
    assert_eq!([1, 2, 3, 4].map(|h| shared("a4", "b4", h)), [true, true, false, false]);
}

#[test]
fn a_height_below_the_first_block_is_shared() {
    assert_eq!([-5, 0].map(|h| shared("a4", "b4", h)), [true, true]);
}

#[test]
fn a_height_above_one_of_the_blocks_is_not_shared() {
    assert_eq!([2, 3, 5].map(|h| shared("a4", "a2", h)), [true, false, false]);
}
