//! The work stamp of a mail and of a message, when the node asks for more than usual. PROTOCOL.md, "Work-stamp inputs".
use super::*;
use std::cell::Cell;
use std::time::{Duration, Instant};

/// So long this program works for one stamp by itself. For more it wants the user's word: `--work-minutes`
pub(super) const ALONE: Duration = Duration::from_secs(60);
const DAY: u64 = 24 * 60;
/// A search ends by chance: 19 of 20 end within this many times the expected time
const LUCK: u32 = 3;
/// Below this no computer needs a minute, and nothing is measured
const EASY: i64 = 22;

/// How long the work may take, from what the user said
pub(super) fn limit(pick: &HashMap<String, String>) -> Outcome<Duration> {
    let Some(m) = pick.get("work-minutes") else { return Ok(ALONE) };
    match m.parse::<u64>() { Ok(n) if (1..=DAY).contains(&n) => Ok(Duration::from_secs(60 * n)), _ => Err(format!("--work-minutes is a number of minutes from 1 to {}. Nothing was sent.", DAY)) }
}
/// The zero bits that a node says it takes this record with now
pub(super) fn named(v: &Value) -> Option<i64> { if v["hata"] == "stamp" { full(v.get("bits")).filter(|b| (1..=256).contains(b)) } else { None } }

/// The work was not done, or not enough: nothing of this record is at the node. `needs`: how long it is expected to take
#[derive(Debug, PartialEq, Eq)]
pub(super) struct Busy { needs: Duration, limit: Duration }
impl std::fmt::Display for Busy {
    fn fmt(&self, f: &mut std::fmt::Formatter<'_>) -> std::fmt::Result {
        let minutes = |d: Duration| d.as_secs().div_ceil(60).max(1);
        let long = |m: u64| match m { 1 => "1 minute".to_string(), m if m < 120 => format!("{} minutes", m), m if m <= 2 * DAY => format!("{} hours", m.div_ceil(60)), m => format!("{} days", m.div_ceil(DAY)) };
        let (needs, most) = (minutes(self.needs), minutes(self.needs.saturating_mul(LUCK)));
        write!(f, "THE NETWORK IS BUSY: the node asks for more work than usual with each message now. ")?;
        if self.needs.saturating_mul(LUCK) <= self.limit { return write!(f, "It asked for more again while this was done. Nothing was sent. Try again in a while."); }
        write!(f, "This computer needs about {} for it, or up to {}, and it was to work for {} at most. Nothing was sent. ", long(needs), long(most), long(minutes(self.limit)))?;
        if most <= DAY { write!(f, "Try again in a while, or let it work for longer: --work-minutes {}", most) } else { write!(f, "Try again in a while.") }
    }
}

/// Hashes in a second on this computer, now
fn speed() -> f64 {
    let (begin, mut n) = (Instant::now(), 0u32);
    while begin.elapsed() < Duration::from_millis(50) { n += 1; stamp_within(&format!("speed|{}", n), 257, 20_000, None); }
    f64::from(n) * 20_000.0 / begin.elapsed().as_secs_f64()
}
fn time_for(bits: i64, speed: f64) -> Duration { Duration::try_from_secs_f64(2f64.powi(bits as i32) / speed.max(1.0)).unwrap_or(Duration::MAX) }

/// Makes the stamp for `what` and hands it over with `hand`, which gives back what it got and the bits that the node named (`named`). The first stamp has the `usual` bits. If the node
/// names more, one more than that is made: a node that is a little fuller takes it too. That is done twice; after that, or when all of it takes longer than `limit`, it is `Busy`
pub(super) fn with_stamp<T>(what: &str, usual: i64, limit: Duration, hand: impl FnMut(u64) -> (T, Option<i64>)) -> Result<T, Busy> { with_speed(what, usual, limit, &speed, hand) }
fn with_speed<T>(what: &str, usual: i64, limit: Duration, speed: &dyn Fn() -> f64, mut hand: impl FnMut(u64) -> (T, Option<i64>)) -> Result<T, Busy> {
    let (mut bits, mut worked) = (usual, Duration::ZERO);
    let known = Cell::new(None);
    let needs = |bits: i64| time_for(bits, known.get().unwrap_or_else(|| { let s = speed(); known.set(Some(s)); s }));
    for turn in 0.. {
        let left = limit.saturating_sub(worked);
        if bits > EASY && needs(bits).saturating_mul(LUCK) > left { return Err(Busy { needs: needs(bits), limit }); }
        let begin = Instant::now();
        // bad luck: more than the limit was needed, so more is named than was to be expected
        let Some(n) = stamp_within(what, bits, u64::MAX, Some(begin + left)) else { return Err(Busy { needs: needs(bits).max(limit), limit }) };
        worked += begin.elapsed();
        let (got, asks) = hand(n);
        // a node that names what it was given, or less, has another reason
        let Some(more) = asks.filter(|b| *b > bits) else { return Ok(got) };
        if turn == 2 { return Err(Busy { needs: needs(more + 1), limit }); }
        bits = more + 1;
    }
    unreachable!()
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::services::stamp_ok;
    const FAST: f64 = 1e7;
    /// what the node was given, and how it ended. `asks`: what it names, one after the other; after that it takes everything
    fn run(asks: &[i64], limit: Duration, speed: f64) -> (Vec<u64>, Result<&'static str, Busy>) {
        let mut given = vec![];
        let r = with_speed("x", 4, limit, &|| speed, |n| { given.push(n); match asks.get(given.len() - 1) { Some(b) => ("no", Some(*b)), None => ("yes", None) } });
        (given, r)
    }
    fn has(n: u64, bits: i64) -> bool { stamp_ok("x", Some(&json!(n)), bits) }
    #[test]
    fn a_node_that_asks_for_more_gets_one_bit_above_it_twice() {
        let (given, r) = run(&[], ALONE, FAST);
        assert!(r == Ok("yes") && given.len() == 1 && has(given[0], 4));
        let (given, r) = run(&[7], ALONE, FAST);
        assert!(r == Ok("yes") && given.len() == 2 && has(given[1], 8), "{given:?}");
        let (given, r) = run(&[7, 10], ALONE, FAST);
        assert!(r == Ok("yes") && given.len() == 3 && has(given[2], 11), "{given:?}");
        let (given, r) = run(&[7, 10, 13, 16], ALONE, FAST);
        assert_eq!(given.len(), 3);
        let says = r.unwrap_err().to_string();
        assert!(says.starts_with("THE NETWORK IS BUSY: ") && says.contains("Nothing was sent. Try again in a while.") && !says.contains("--work-minutes"), "{says}");
        // it names no more than it was given: its answer stands
        assert_eq!(run(&[4], ALONE, FAST).1, Ok("no"));
    }
    #[test]
    fn long_work_is_not_begun_without_a_word() {
        // 2^31 hashes at 10 million a second: 215 seconds
        let begin = Instant::now();
        let (given, r) = run(&[30], ALONE, FAST);
        assert!(given.len() == 1 && begin.elapsed() < ALONE / 2, "nothing was begun for the second time");
        let says = r.unwrap_err().to_string();
        assert!(says.starts_with("THE NETWORK IS BUSY: ") && says.contains("about 4 minutes") && says.contains("up to 11 minutes") && says.contains("for 1 minute at most") && says.ends_with("--work-minutes 11"), "{says}");
        // a number without sense does not become an option
        for bits in [60, 256] { let says = run(&[bits], ALONE, FAST).1.unwrap_err().to_string(); assert!(says.contains("days") && says.ends_with("Nothing was sent. Try again in a while."), "{says}"); }
    }
    #[test]
    fn the_work_ends_with_its_time() {
        // the speed was thought too high: the search itself ends
        let begin = Instant::now();
        let (given, r) = run(&[60], Duration::from_millis(300), 1e30);
        assert!(given.len() == 1 && begin.elapsed() < Duration::from_secs(20));
        assert!(r.unwrap_err().to_string().starts_with("THE NETWORK IS BUSY: "));
    }
    #[test]
    fn minutes_are_said_as_a_number() {
        let pick = |v: &str| limit(&HashMap::from([("work-minutes".to_string(), v.to_string())]));
        assert_eq!((limit(&HashMap::new()), pick("12"), pick("1440")), (Ok(ALONE), Ok(Duration::from_secs(720)), Ok(Duration::from_secs(86_400))));
        for bad in ["", "0", "1441", "-1", "1,5", "ten"] { assert!(pick(bad).unwrap_err().ends_with("Nothing was sent."), "{bad}"); }
    }
    #[test]
    fn only_a_refusal_for_the_stamp_names_bits() {
        assert_eq!(named(&json!({ "hata": "stamp", "bits": 21 })), Some(21));
        for v in [json!({ "hata": "stamp" }), json!({ "hata": "full", "bits": 21 }), json!({ "hata": "stamp", "bits": 0 }), json!({ "hata": "stamp", "bits": 257 }), json!({ "hata": "stamp", "bits": "21" }), json!({ "bits": 21 })] { assert_eq!(named(&v), None, "{v}"); }
    }
}
