// Why the votes of a node do not count (src/votelog.rs, no_count_reason): every answer an operator can read in /status, as a whole text.
// Run: cargo test --release --test no_count_reason
use jj_core::votelog::no_count_reason;

const CANDIDATE: &str = "this node is a candidate, not in the epoch set: its votes are activity records and do not count yet";
const NEITHER: &str = "this node does not vote: it is neither in the epoch set nor a candidate (probe score below 0.6, no locked bond once bonds are required, or excluded)";
const SMALL: &str = "finality cannot advance: the epoch set has 3 members, finalityMinMembers is 4; it changes only at an epoch's start (the first set is the candidates at the start block)";
const MIN: usize = 4;

#[test]
fn a_set_that_is_large_enough() {
    for set in [4, 5] {
        assert_eq!(no_count_reason(true, true, set, MIN), None, "size {}", set);
        assert_eq!(no_count_reason(true, false, set, MIN), None, "size {}", set);
        assert_eq!(no_count_reason(false, true, set, MIN).as_deref(), Some(CANDIDATE), "size {}", set);
        assert_eq!(no_count_reason(false, false, set, MIN).as_deref(), Some(NEITHER), "size {}", set);
    }
}

#[test]
fn a_set_that_is_too_small() {
    assert_eq!(no_count_reason(true, true, 3, MIN).as_deref(), Some(SMALL));
    assert_eq!(no_count_reason(true, false, 3, MIN).as_deref(), Some(SMALL));
    assert_eq!(no_count_reason(false, true, 3, MIN), Some(format!("{}; {}", SMALL, CANDIDATE)));
    assert_eq!(no_count_reason(false, false, 3, MIN), Some(format!("{}; {}", SMALL, NEITHER)));
}
