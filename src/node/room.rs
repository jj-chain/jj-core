//! Who gets the room for mail and messages on this node. PROTOCOL.md, "Room for mail and messages".
//! The rule looks at the record and at the set that is there, not at the moment or at who hands it over: every part of a set that is allowed is allowed too, in
//! whatever order it comes. So two nodes come to the same set, except where both sets together would be over a bound.
use serde_json::Value;
use std::collections::HashSet;
use std::time::{Duration, Instant};

/// So many bits beyond what its size asks count for a record; more is the same
pub const MOST: usize = 10;
const CLASSES: usize = MOST + 1;

/// What is there, by the extra bits of its stamps, and the most that may be there
#[derive(Clone, Debug, PartialEq, Eq)]
pub struct Room { bytes: [usize; CLASSES], pieces: [usize; CLASSES], most_bytes: usize, most_pieces: usize }
impl Room {
    pub fn new(most_bytes: usize, most_pieces: usize) -> Room { Room { bytes: [0; CLASSES], pieces: [0; CLASSES], most_bytes, most_pieces } }
    pub fn add(&mut self, bytes: usize, extra: usize) { let k = extra.min(MOST); self.bytes[k] += bytes; self.pieces[k] += 1; }
    pub fn remove(&mut self, bytes: usize, extra: usize) { let k = extra.min(MOST); self.bytes[k] -= bytes; self.pieces[k] -= 1; }
    pub fn empty(&mut self) { *self = Room::new(self.most_bytes, self.most_pieces); }
    #[cfg(test)]
    pub fn bytes(&self) -> usize { self.bytes.iter().sum() }
    /// The fewest extra bits with which a record of this size has room now; None: it has none. All records with at most k extra bits together may fill half of the
    /// room and k twentieths, and a new one must keep every such bound from its own on
    pub fn least(&self, bytes: usize) -> Option<usize> {
        let share = |most: usize, k: usize| most as u128 * (10 + k as u128) / 20;
        let (mut b, mut p) = (self.bytes.iter().sum::<usize>(), self.pieces.iter().sum::<usize>());
        let mut least = None;
        for k in (0..CLASSES).rev() {
            if (b + bytes) as u128 > share(self.most_bytes, k) || (p + 1) as u128 > share(self.most_pieces, k) { break; }
            least = Some(k);
            b -= self.bytes[k];
            p -= self.pieces[k];
        }
        least
    }
}

/// Why a record is not taken; with the zero bits with which it would be, if only its stamp is missing some
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct No(pub &'static str, pub Option<i64>);
impl From<&'static str> for No { fn from(why: &'static str) -> No { No(why, None) } }

/// So long a record that had no room here is not asked for again
const LATER: Duration = Duration::from_secs(3600);
/// The records of the peers that this node was given and does not hold
#[derive(Default)]
pub struct Refused { never: HashSet<String>, later: HashSet<String>, since: Option<Instant> }
impl Refused {
    pub fn holds(&self, id: &str) -> bool { self.never.contains(id) || self.later.contains(id) }
    /// `answer`: what this node said to it. What is wrong with the record itself stays so; for everything else there may be room later
    pub fn note(&mut self, id: String, answer: &Value, now: Instant) {
        if self.never.len() + self.later.len() > 200_000 { *self = Refused::default(); }
        if matches!(answer["hata"].as_str(), Some("invalid" | "expired")) || answer["hata"] == "stamp" && answer["bits"].is_null() { self.never.insert(id); return; }
        self.since.get_or_insert(now);
        self.later.insert(id);
    }
    /// Once in a while those that had no room are asked for again, all together. True: now
    pub fn again(&mut self, now: Instant) -> bool {
        if self.since.is_none_or(|s| now.saturating_duration_since(s) < LATER) { return false; }
        (self.since, self.later) = (None, HashSet::new());
        true
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use serde_json::json;
    /// Takes what has room, in this order; the others
    fn fill(room: &mut Room, records: &[(usize, usize)]) -> Vec<(usize, usize)> {
        records.iter().copied().filter(|(bytes, extra)| { let ok = room.least(*bytes).is_some_and(|k| *extra >= k); if ok { room.add(*bytes, *extra); } !ok }).collect()
    }
    /// numbers that are the same in each run
    fn next(x: &mut u64) -> usize { *x ^= *x << 13; *x ^= *x >> 7; *x ^= *x << 17; (*x >> 20) as usize }
    fn shuffled<T: Clone>(l: &[T], x: &mut u64) -> Vec<T> { let mut l = l.to_vec(); for i in (1..l.len()).rev() { l.swap(i, next(x) % (i + 1)); } l }
    fn many(x: &mut u64, n: usize) -> Vec<(usize, usize)> { (0..n).map(|_| (1 + next(x) % 900, (next(x) as u32).trailing_zeros().min(12) as usize)).collect() }

    #[test]
    fn half_is_for_all_and_each_twentieth_above_asks_one_bit_more() {
        let mut r = Room::new(2000, 1000);
        assert_eq!((r.least(1000), r.least(1001), r.least(1100), r.least(1101), r.least(2000), r.least(2001)), (Some(0), Some(1), Some(1), Some(2), Some(10), None));
        r.add(1000, 0);
        assert_eq!((r.least(1), r.least(100), r.least(101), r.least(1000), r.least(1001)), (Some(1), Some(1), Some(2), Some(10), None));
        // what has much work leaves the first half to the others, as long as all the bounds hold
        let mut r = Room::new(2000, 1000);
        r.add(900, 10);
        assert_eq!((r.least(1000), r.least(1100), r.least(1101)), (Some(0), Some(1), None));
        r.remove(900, 10);
        assert_eq!(r, Room::new(2000, 1000));
    }
    #[test]
    fn pieces_count_like_bytes() {
        let mut r = Room::new(1_000_000, 20);
        for _ in 0..10 { assert_eq!(r.least(1), Some(0)); r.add(1, 0); }
        assert_eq!(r.least(1), Some(1));
        for k in 1..=MOST { assert_eq!(r.least(1), Some(k)); r.add(1, k); }
        assert_eq!(r.least(1), None);
    }
    /// A weak record adds to every bound above its own too: looking at its own alone would let the order decide
    #[test]
    fn a_set_near_the_top_fits_an_empty_node_in_any_order() {
        let mut x = 88_172_645_463_325_252;
        for _ in 0..20 {
            let (records, mut first) = (many(&mut x, 3000), Room::new(400_000, 1000));
            let left = fill(&mut first, &records);
            assert!(!left.is_empty() && first.least(900).is_none_or(|k| k > 0), "the set is near the top");
            let mut there = records.clone();
            for l in &left { there.remove(there.iter().position(|r| r == l).unwrap()); }
            // the strong ones first, the weak ones first, and by chance
            let mut orders = vec![there.clone(), there.clone()];
            orders[0].sort_by_key(|r| r.1); orders[1].sort_by_key(|r| std::cmp::Reverse(r.1));
            for _ in 0..5 { orders.push(shuffled(&there, &mut x)); }
            for o in orders { let mut r = Room::new(400_000, 1000); assert_eq!(fill(&mut r, &o), vec![]); assert_eq!(r, first); }
        }
    }
    #[test]
    fn a_record_without_room_is_asked_for_again_after_an_hour_and_a_bad_one_never() {
        let (mut r, t) = (Refused::default(), Instant::now());
        let hour = Duration::from_secs(3600);
        for (id, answer) in [("bad", json!({ "hata": "stamp" })), ("old", json!({ "hata": "expired" })), ("form", json!({ "hata": "invalid" })), ("busy", json!({ "hata": "stamp", "bits": 21 })), ("full", json!({ "hata": "full" })), ("box", json!({ "hata": "mailbox-full" })), ("dropped", json!({ "tamam": true })), ("silent", Value::Null)] { r.note(id.into(), &answer, t); }
        assert!(!r.again(t) && !r.again(t + hour - Duration::from_secs(1)) && ["bad", "old", "form", "busy", "full", "box", "dropped", "silent"].iter().all(|i| r.holds(i)));
        assert!(r.again(t + hour) && !r.again(t + hour));
        assert!(["bad", "old", "form"].iter().all(|i| r.holds(i)) && !["busy", "full", "box", "dropped", "silent"].iter().any(|i| r.holds(i)));
        // the next hour begins with the next refusal
        r.note("busy".into(), &json!({ "hata": "full" }), t + hour * 3);
        assert!(!r.again(t + hour * 3) && r.again(t + hour * 4));
    }
}
