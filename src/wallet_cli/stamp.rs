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

/// Work that can take longer than `ALONE` begins only with this: the account's key and what is left of the input, with the password, are out of the memory. Only `keys_gone` makes one
pub(super) struct KeysGone(());
pub(super) fn keys_gone(h: Account, input: &mut Input) -> KeysGone {
    drop(h);        // the signing key overwrites itself
    for l in input.lines_.iter_mut().flatten() { zeroize::Zeroize::zeroize(l); }
    KeysGone(())
}

/// How long the work may take, from what the user said
pub(super) fn limit(pick: &HashMap<String, String>) -> Outcome<Duration> {
    let Some(m) = pick.get("work-minutes") else { return Ok(ALONE) };
    match m.parse::<u64>() { Ok(n) if (1..=DAY).contains(&n) => Ok(Duration::from_secs(60 * n)), _ => Err(format!("--work-minutes is a number of minutes from 1 to {}. Nothing was sent.", DAY)) }
}
/// The zero bits that a node says it takes this record with now
pub(super) fn named(v: &Value) -> Option<i64> { if v["hata"] == "stamp" { full(v.get("bits")).filter(|b| (1..=256).contains(b)) } else { None } }

#[derive(Debug, PartialEq, Eq, Clone, Copy)]
enum Why { /// the size of the record alone is the reason: no node named anything
    Size, /// the node named more than is usual
    Asked, /// it did that for the third time
    Again }
/// The work was not done, or not enough: nothing of this record is at the node. `needs`: how long the next stamp is expected to take. `spent`: what was gone of the `limit` before it
#[derive(Debug, PartialEq, Eq)]
pub(super) struct Busy { why: Why, needs: Duration, spent: Duration, limit: Duration }
impl Busy {
    /// The minutes that do for the next run, which measures its speed anew and can find it a fifth lower
    fn enough(&self) -> u64 { minutes(self.spent.saturating_add(self.needs.saturating_mul(LUCK)).saturating_mul(5) / 4) }
}
fn minutes(d: Duration) -> u64 { d.as_millis().div_ceil(60_000).max(1).try_into().unwrap_or(u64::MAX) }
impl std::fmt::Display for Busy {
    fn fmt(&self, f: &mut std::fmt::Formatter<'_>) -> std::fmt::Result {
        let long = |m: u64| match m { 1 => "1 minute".to_string(), m if m < 120 => format!("{} minutes", m), m if m <= 2 * DAY => format!("{} hours", m.div_ceil(60)), m => format!("{} days", m.div_ceil(DAY)) };
        write!(f, "{}", if self.why == Why::Size { "THIS NEEDS LONGER WORK: the work for a mail or message grows with its size. " } else { "THE NETWORK IS BUSY: the node asks for more work than usual with each message now. " })?;
        if self.why == Why::Again { return write!(f, "It asked for more again while this was done. Nothing was sent. Try again in a while."); }
        write!(f, "This computer needs about {} for it, or up to {}, and it was to work for {} at most. Nothing was sent.", long(minutes(self.needs)), long(minutes(self.needs.saturating_mul(LUCK))), long(minutes(self.limit)))?;
        match (self.why, self.enough()) {
            (Why::Size, m) if m <= DAY => write!(f, " Let it work for longer: --work-minutes {}", m),
            (Why::Size, _) => Ok(()),
            (_, m) if m <= DAY => write!(f, " Try again in a while, or let it work for longer: --work-minutes {}", m),
            _ => write!(f, " Try again in a while."),
        }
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
/// names more, one more than that is made: a node that is a little fuller takes it too. That is done twice; after that, or when all of it takes longer than `limit`, it is `Busy`.
/// `limit` is for all of it: every stamp, and the answers between them
pub(super) fn with_stamp<T>(what: &str, usual: i64, limit: Duration, hand: impl FnMut(u64) -> (T, Option<i64>)) -> Result<T, Busy> { with_speed(what, usual, limit, (EASY, &speed), hand) }
fn with_speed<T>(what: &str, usual: i64, limit: Duration, (easy, speed): (i64, &dyn Fn() -> f64), mut hand: impl FnMut(u64) -> (T, Option<i64>)) -> Result<T, Busy> {
    let (mut bits, mut why, begin) = (usual, Why::Size, Instant::now());
    let known = Cell::new(None);
    let needs = |bits: i64| time_for(bits, known.get().unwrap_or_else(|| { let s = speed(); known.set(Some(s)); s }));
    for turn in 0.. {
        let spent = begin.elapsed();
        let left = limit.saturating_sub(spent);
        if bits > easy && needs(bits).saturating_mul(LUCK) > left { return Err(Busy { why, needs: needs(bits), spent, limit }); }
        // bad luck: more than the limit was needed, so more is named than was to be expected
        let Some(n) = stamp_within(what, bits, u64::MAX, Some(begin + limit)) else { return Err(Busy { why, needs: needs(bits).max(limit), spent, limit }) };
        let (got, asks) = hand(n);
        // a node that names what it was given, or less, has another reason
        let Some(more) = asks.filter(|b| *b > bits) else { return Ok(got) };
        if turn == 2 { return Err(Busy { why: Why::Again, needs: needs(more + 1), spent, limit }); }
        (bits, why) = (more + 1, Why::Asked);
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
        let r = with_speed("x", 4, limit, (EASY, &|| speed), |n| { given.push(n); match asks.get(given.len() - 1) { Some(b) => ("no", Some(*b)), None => ("yes", None) } });
        (given, r)
    }
    #[test]
    fn the_password_is_out_of_the_input_before_the_work() {
        let mut input = Input { lines_: Some(vec![String::from("secret").into(), String::from("secret").into()]), terminal: false, quiet: true, room: None };
        keys_gone(crate::wallet::account_from_seed([7; 32]), &mut input);
        assert!(input.lines_.unwrap().iter().all(|l| l.is_empty()));
    }
    fn has(n: u64, bits: i64) -> bool { stamp_ok("x", Some(&json!(n)), bits) }
    #[test]
    fn a_node_that_asks_for_more_gets_one_bit_above_it_twice() {
        let (given, r) = run(&[], ALONE, FAST);
        assert!(r == Ok("yes") && given.len() == 1 && has(given[0], 4));
        // the first stamp of `x` with 8 bits has no 9th, and that with 13 no 14th
        let (given, r) = run(&[8], ALONE, FAST);
        assert!(r == Ok("yes") && given.len() == 2 && has(given[1], 9), "{given:?}");
        let (given, r) = run(&[8, 13], ALONE, FAST);
        assert!(r == Ok("yes") && given.len() == 3 && has(given[2], 14), "{given:?}");
        for (bits, one_less) in [(9, 8), (14, 13)] { assert!(!has(stamp_within("x", one_less, u64::MAX, None).unwrap(), bits), "the case tells nothing"); }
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
        assert!(says.starts_with("THE NETWORK IS BUSY: ") && says.contains("about 4 minutes") && says.contains("up to 11 minutes") && says.contains("for 1 minute at most") && says.ends_with("--work-minutes 14"), "{says}");
        // a number without sense does not become an option
        for bits in [60, 256] { let says = run(&[bits], ALONE, FAST).1.unwrap_err().to_string(); assert!(says.contains("days") && says.ends_with("Nothing was sent. Try again in a while."), "{says}"); }
    }
    /// A stamp of `usual` bits on a computer that is said to make `speed` hashes in a second, for a node that names `asks`
    fn slow(usual: i64, asks: &[i64], limit: Duration, speed: f64, answer: Duration) -> Result<(), String> {
        let mut asks = asks.iter();
        with_speed("x", usual, limit, (0, &|| speed), |_| { std::thread::sleep(answer); ((), asks.next().copied()) }).map_err(|b| b.to_string())
    }
    #[test]
    fn a_large_mail_is_not_the_fault_of_the_node() {
        // 2^26 hashes at a million a second: 67 seconds
        let says = with_speed("x", 26, ALONE, (EASY, &|| 1e6), |_| -> ((), Option<i64>) { panic!("nothing was made") }).unwrap_err().to_string();
        assert!(says.starts_with("THIS NEEDS LONGER WORK: ") && says.contains("about 2 minutes") && says.contains("Nothing was sent.") && says.ends_with("--work-minutes 5") && !says.contains("the node"), "{says}");
    }
    #[test]
    fn the_minutes_that_are_named_are_enough() {
        for (usual, asks) in [(12, &[][..]), (4, &[11])] {
            // 2^12 hashes at 20 a second: 205 seconds
            let says = slow(usual, asks, ALONE, 20.0, Duration::ZERO).unwrap_err();
            let named: u64 = says.rsplit(' ').next().unwrap().parse().unwrap();
            // the next run finds the computer a little slower
            for speed in [20.0, 16.5] { assert_eq!(slow(usual, asks, Duration::from_secs(60 * named), speed, Duration::ZERO), Ok(()), "{says}"); }
        }
    }
    #[test]
    fn the_time_is_for_all_of_it() {
        // 2^10 hashes at 1,024 a second: a second, up to three. Before that the node takes two for its answer
        let run = |seconds: u64, answer: u64| slow(4, &[9], Duration::from_secs(seconds), 1024.0, Duration::from_secs(answer));
        assert!(run(4, 2).unwrap_err().starts_with("THE NETWORK IS BUSY: "));
        assert_eq!(run(300, 2), Ok(()));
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
        assert_eq!((limit(&HashMap::new()), pick("1"), pick("12"), pick("1440")), (Ok(ALONE), Ok(Duration::from_secs(60)), Ok(Duration::from_secs(720)), Ok(Duration::from_secs(86_400))));
        for bad in ["", "0", "1441", "-1", "1,5", "ten"] { assert!(pick(bad).unwrap_err().ends_with("Nothing was sent."), "{bad}"); }
    }
    #[test]
    fn only_a_refusal_for_the_stamp_names_bits() {
        assert_eq!(named(&json!({ "hata": "stamp", "bits": 21 })), Some(21));
        for v in [json!({ "hata": "stamp" }), json!({ "hata": "full", "bits": 21 }), json!({ "hata": "stamp", "bits": 0 }), json!({ "hata": "stamp", "bits": 257 }), json!({ "hata": "stamp", "bits": "21" }), json!({ "bits": 21 })] { assert_eq!(named(&v), None, "{v}"); }
    }
}
