//! JJ wallet (Rust). Uses the same keystore file, the same addresses and the same node endpoints as the original JavaScript wallet.
//! Commands: create · restore [--file <path>] · mnemonic · address [no] [--internal 1] · balance · send <recipient> <JJ>
//!           name-register <name> [--deposit <JJ>] [--finish] [--new-deposit] · names · names-unfinished [--as json] · name-transfer <name> <to> · mailbox-open · msg-send <recipient> "<message>" · msg-read · msg-room (for a program)
//!           mail-send <recipient> "<subject>" "<text>" · mail-read · site-publish <folder or html> · page-write "<title>" "<text>" · mine
//!           history [--blocks n] (what came in and went out) · raise [<sequence no>] (a higher fee for a waiting transaction) · resolve <name or jj1...> (the full address)
//!           bond --identity <kimlik.json> · unbond --identity <kimlik.json>   (finality membership of a node, rules `bondHeight`)
//!           send-again [<id>]: payments that were handed over and are in no block for good (`handed-over.json` next to the keystore); with an id, that one goes to the node again
//!           swap-ask <JJ> <NIM-test or XRP-test> <amount> · swap-lock "<request>" · swap-pay "<answer>" · swaps [--watch 1]   (a swap with another chain; PROTOCOL.md, "Agreeing on a swap")
//!           offers [<coin>] · offer-post sell|buy <JJ> <coin> <amount> [--least <JJ>] [--hours 24] [--slot 0] · offer-cancel [--slot 0]   (the offer board; PROTOCOL.md, "Offers")
//!           offer-take <maker> [<JJ>] [--slot 0]   (PROTOCOL.md, "Taking an offer"; the maker answers in `swaps --watch 1`)
//!           [--nimiq <url,url>] [--xrp <url,url>]: the nodes of the other chain to ask. The files in the folder `takas` belong to open swaps: do not delete them.
//!           The seller's secret is in none of them; it is made from the 24 words when it is needed
//!           For programs, through a pipe (PROTOCOL.md): words · swap-room · gateway-job · msg-room
//! `--identity <file>`: sign with a node's identity key instead of a keystore account (bond, unbond, send). The bond is taken from and
//! returns to the identity's own balance: send JJ to its address first, and send what comes back on with `send --identity`.
//! Options: --keystore <file> (default %USERPROFILE%\JJ\cuzdan.json, or under JJ_DATA) · --node <address> · --port <port> · --account <no>
//!          --fee <JJ>: the fee of a command that pays one (send, raise, name-register with a commitment, name-transfer, bond, unbond, a gateway payment).
//!          The node names the minimum. Above 0.01 JJ (FEE_CAP) the wallet asks first; without a terminal it refuses unless --fee covers it.
//!          --fee-exact <JJ>: the same, but never raised. If the node asks for more, nothing is sent.
//!          --second-payment: `send` and a gateway payment, although the same payment (recipient and amount) is in no block yet: one more.
//!          --instead <id>: `send`, a new payment in the place of that kept one, which the node does not have: only one of the two can be paid.
//!          --expect-network <name>: nothing is done unless the node and the keystore are of this network; UNNAMED stands for the chain without a name.
//! Recipient: jj1... address, .jj name (alice or alice.jj) or another network's name bound to JJ (example.eth).
//! SECRET RULE: the password and the words are never written on the command line; the password is asked (hidden in the terminal) or piped in.
use net::Net;
use crate::client::{get_json, request, Lost};
use crate::hidden_input::HiddenInput;
use crate::offers::{Offer, Posted};
use crate::deal::{Ask, Counterpart, Deal, Kept};
use crate::swap_run::{self, Jj, Said, World};
use crate::wallet::*;
use crate::services::{is_address, read_address, write_address, base64_encode, mail_stamp_text, message_stamp_text, FILE_LIMIT, MAILBOX_BITS, MAIL_BITS, MESSAGE_BITS, SITE_FILE_COUNT, SITE_LIMIT};
use crate::chain::{full, name_price, min_name_deposit, replacement_fee, sha, signed_by_sender, tx_fee, Config, UNIT, MIN_FEE};
use serde_json::{json, Value};
use std::collections::HashMap;
use std::io::{IsTerminal, Read, Write};
use std::path::{Path, PathBuf};
use std::time::{SystemTime, UNIX_EPOCH};

mod handed;
pub(crate) use handed::CHANGED;
mod names;
mod net;
mod post;
mod shown;
mod room;
mod session;
mod takes;

type Outcome<T> = Result<T, String>;
/// A reason a node gives is a short code (`balance`, `queue-full`). Anything else is not repeated: whoever wrote it could speak in the wallet's name
fn plain_reasons(mut v: Value) -> Value {
    for k in ["sonuc", "hata"] {
        let bad = match v.get(k) { None | Some(Value::Null) => false, Some(x) => x.as_str().map_or(true, |s| s.is_empty() || s.len() > 40 || !s.bytes().all(|c| c.is_ascii_lowercase() || c.is_ascii_digit() || c == b'-')) };
        if bad { v[k] = json!("unreadable-reason"); }
    }
    v
}
fn send_to(url: &str, body: &Value) -> Option<Value> { crate::client::send_to(url, body).filter(|v| v.is_object()).map(plain_reasons) }
/// Hands over what must not go out twice. If the answer is lost nobody may say that nothing was sent
fn give(node_: &str, path_: &str, body: &Value) -> Outcome<Value> {
    match crate::client::hand_over(&format!("{}{}", node_, path_), body) {
        // an answer that does not say what became of a transaction (a node that still opens gives a reason only) is no yes
        Ok((_, mut v)) if v.is_object() => { if path_ == "/tx" && v.get("sonuc").is_none() { v["sonuc"] = v.get("hata").cloned().unwrap_or(json!("")); } Ok(plain_reasons(v)) }
        Err(Lost::NotSent) => Err(format!("cannot reach node: {}", node_)),
        _ => Err(NOT_KNOWN.into()),
    }
}
const NOT_KNOWN: &str = "NOT KNOWN: the node did not answer after it was given this. It may have been sent: look at the history before you try again.";
/// The reasons of the chain and of its queue for a transaction of a name (chain.rs: `apply_tx`, `name_reveal`, `admit_tx`)
const REFUSALS: [&str; 20] = ["network", "sig", "seq", "kind", "format", "amount", "fee", "balance", "name-format", "name-taken", "name-owner", "name-commit", "commit-exists", "too-many-commits", "deposit-low",
    "queue-full", "queue-per-sender", "replace-terms", "replace-fee", "replace-balance"];
enum Given { Taken, Refused(String), NotSent, NotKnown }
/// Hands over a transaction of a name. Refused is only what the node says with one of the reasons above; an error page, a time-out of something in between or
/// a word that no chain says is no refusal
fn give_name(node_: &str, tx: Value) -> Given {
    match crate::client::hand_over(&format!("{}/tx", node_), &json!({ "tx": tx })) {
        Ok((200, v)) => match v.get("sonuc") { Some(Value::Null) => Given::Taken, Some(Value::String(r)) if REFUSALS.contains(&r.as_str()) => Given::Refused(r.clone()), _ => Given::NotKnown },
        Err(Lost::NotSent) => Given::NotSent,
        _ => Given::NotKnown,
    }
}
fn used(g: &Given) -> bool { matches!(g, Given::Refused(r) if r == "seq") }
fn now_() -> i64 { SystemTime::now().duration_since(UNIX_EPOCH).map(|d| d.as_millis() as i64).unwrap_or(0) }
fn today() -> i64 { now_() / 86_400_000 }
/// JJ amount in Turkish notation: 1.234,50
pub(crate) fn jj(unit: i64) -> String {
    let (full, fraction) = (unit.abs() / UNIT, unit.abs() % UNIT);
    let mut k = format!("{:08}", fraction);
    while k.len() > 2 && k.ends_with('0') { k.pop(); }
    let t = full.to_string();
    let grouped: Vec<String> = t.as_bytes().rchunks(3).rev().map(|c| String::from_utf8_lossy(c).to_string()).collect();
    format!("{}{},{}", if unit < 0 { "-" } else { "" }, grouped.join("."), k)
}
/// the computer's time zone: local time = UTC + this many minutes (None if unknown)
fn local_diff() -> Option<i64> {
    #[cfg(windows)]
    {
        #[repr(C)]
        struct Slice32 { diff: i32, name1: [u16; 32], date1: [u16; 8], diff1: i32, name2: [u16; 32], date2: [u16; 8], diff2: i32 }
        extern "system" { fn GetTimeZoneInformation(d: *mut Slice32) -> u32; }
        let mut d: Slice32 = unsafe { std::mem::zeroed() };
        return match unsafe { GetTimeZoneInformation(&mut d) } { 0 => Some(-(d.diff as i64)), 1 => Some(-((d.diff + d.diff1) as i64)), 2 => Some(-((d.diff + d.diff2) as i64)), _ => None };
    }
    #[cfg(not(windows))]
    None
}
/// time (ms) -> "15.11.2026 21:04" in local time; if the time zone is unknown, " UTC" is appended (calendar math: year, month, day from the day count)
pub(crate) fn date_text(ms: i64) -> String {
    let diff = local_diff();
    let ms = ms + diff.unwrap_or(0) * 60_000;
    let (day, secs) = (ms.div_euclid(86_400_000), ms.rem_euclid(86_400_000) / 1000);
    let z = day + 719_468;
    let (epoch_, epoch_day) = (z.div_euclid(146_097), z.rem_euclid(146_097));
    let epoch_year = (epoch_day - epoch_day / 1460 + epoch_day / 36_524 - epoch_day / 146_096) / 365;
    let year_day = epoch_day - (365 * epoch_year + epoch_year / 4 - epoch_year / 100);
    let month_index = (5 * year_day + 2) / 153;
    let (g, month) = (year_day - (153 * month_index + 2) / 5 + 1, if month_index < 10 { month_index + 3 } else { month_index - 9 });
    let year = epoch_year + epoch_ * 400 + if month <= 2 { 1 } else { 0 };
    format!("{:02}.{:02}.{} {:02}:{:02}{}", g, month, year, secs / 3600, secs % 3600 / 60, if diff.is_some() { "" } else { " UTC" })
}
fn short(inner: &str) -> String {
    match write_address(inner) { Some(a) => format!("{}…{}", &a[..10], &a[a.len() - 6..]), None => "(no valid address)".into() }
}
fn is_name(s: &str) -> bool {
    let b = s.as_bytes();
    let h = |c: u8| c.is_ascii_lowercase() || c.is_ascii_digit();
    !b.is_empty() && b.len() <= 32 && h(b[0]) && h(b[b.len() - 1]) && b.iter().all(|&c| h(c) || c == b'-')
}
/// is it another network's name: same rule as on the node
fn is_bridge_name(s: &str) -> bool { crate::bridge::is_bridge_name(s) }
use crate::bridge::{closed_why, is_closed_name};

// ---------------------------------------------------------------- input: the password is asked without echo in the terminal; piped input is read line by line
/// `quiet`: whoever reads the answers wants data only, no questions. `room`: what comes in after the record (`swap-room`)
fn typed_line() -> zeroize::Zeroizing<String> {
    // room enough that a line of secrets is not moved while it is read: what is left behind by a move is not wiped
    let mut s = zeroize::Zeroizing::new(String::with_capacity(1024));
    let _ = std::io::stdin().read_line(&mut s);
    let end = s.trim_end_matches(['\r', '\n']).len();
    s.truncate(end);
    s
}
struct Input { lines_: Option<Vec<zeroize::Zeroizing<String>>>, terminal: bool, quiet: bool, room: Option<std::sync::mpsc::Receiver<String>> }
impl Input {
    /// The answer wipes itself: it may be a password or the 24 words
    fn ask(&mut self, question: &str, secret: bool) -> zeroize::Zeroizing<String> {
        if self.lines_.is_some() || !std::io::stdin().is_terminal() {
            if !self.quiet { println!("{}", question); }      // nothing on stdout but data (`quiet`)
            if let Some(l) = &mut self.lines_ { return l.pop().unwrap_or_default(); }
            return typed_line();
        }
        // typed at a terminal: the echo is off before the question is shown, and on again when `hidden` is dropped
        let hidden = if secret { HiddenInput::start() } else { None };
        if secret && hidden.is_none() { eprintln!("WARNING: this terminal cannot hide what you type; it will be visible on the screen."); }
        // stdout goes elsewhere: the question is shown on stderr too, and only there if a program reads stdout
        if self.quiet { eprint!("{}", question); } else if self.terminal { print!("{}", question); } else { println!("{}", question); eprint!("{}", question); }
        let _ = std::io::stdout().flush();
        let s = typed_line();
        if hidden.is_some() { if self.terminal && !self.quiet { println!(); } else { eprintln!(); } }
        s
    }
    /// What is typed from now on, without waiting for it. `ask` must not be used after this. None: everything was piped in as one record
    fn lines(&self) -> Option<std::sync::mpsc::Receiver<String>> {
        if self.lines_.is_some() { return None; }
        let (tx, rx) = std::sync::mpsc::channel();
        std::thread::spawn(move || loop { let mut s = String::new(); match std::io::stdin().read_line(&mut s) { Ok(n) if n > 0 => if tx.send(s).is_err() { return; }, _ => return } });
        Some(rx)
    }
}

/// The record of a program that calls the wallet (`JJ_INPUT=json`), and what came after its first line. Read past the buffer of `std::io::stdin`, which keeps
/// what went through it and cannot be wiped. Every buffer here is, and so is what a record held that is refused (`strict::json`).
fn record() -> Outcome<(Value, Option<std::sync::mpsc::Receiver<String>>)> {
    use crate::strict::wipe;
    use zeroize::Zeroizing;
    #[cfg(windows)]
    let handle = std::os::windows::io::AsHandle::as_handle(&std::io::stdin()).try_clone_to_owned();
    #[cfg(unix)]
    let handle = std::os::fd::AsFd::as_fd(&std::io::stdin()).try_clone_to_owned();
    let mut pipe = std::fs::File::from(handle.map_err(|e| e.to_string())?);
    let (mut all, mut part) = (Zeroizing::new(Vec::with_capacity(1 << 16)), Zeroizing::new([0u8; 8192]));
    loop {
        // `swap-room` goes on talking after the record, which is its first line; for everything else the record is all there is
        if let Some(end) = all.iter().position(|b| *b == b'\n') {
            let mut g = crate::strict::json(&all[..end]).unwrap_or_default();
            let command = g["kalan"][0].as_str().unwrap_or("").to_string();
            if command == "swap-room" {
                let after = all[end + 1..].to_vec();
                return Ok((g, Some(room::listen(std::io::Read::chain(std::io::Cursor::new(after), pipe)))));
            }
            // what comes later is for the process that `msg-room` starts, and is not looked at here
            if command == "msg-room" && all.len() == end + 1 { return Ok((g, None)); }
            wipe(&mut g);
            if command == "msg-room" { return Err("msg-room: nothing may follow the record before the first answer".into()); }
            // it would wait here for the end of an input that stays open
            if command.is_empty() && all[..end].windows(10).any(|w| w == b"\"msg-room\"") { return Err("msg-room: the record is not JSON in one line, or a key stands in it twice".into()); }
            break;
        }
        match pipe.read(&mut part[..]).map_err(|e| e.to_string())? { 0 => break, n => all.extend_from_slice(&part[..n]) }
    }
    loop { match pipe.read(&mut part[..]).map_err(|e| e.to_string())? { 0 => break, n => all.extend_from_slice(&part[..n]) } }
    let mut g = crate::strict::json(&all).unwrap_or_default();
    if g["kalan"].is_array() { return Ok((g, None)); }
    wipe(&mut g);
    Err("input is not JSON, or a key stands in it twice".into())
}

// ---------------------------------------------------------------- the network fee
/// The highest fee the wallet pays on a node's word alone: 10 times the standard minimum fee (MIN_FEE, 0.001 JJ), so 0.01 JJ.
/// `minFee` comes from the node's /rules, and neither the node nor plain HTTP proves it. Ten times the standard leaves room for a network
/// with a higher minimum. It is also all that a false answer can take per transaction: 1% of the cheapest name (1 JJ). Above it the
/// user decides, at the question or with --fee.
pub const FEE_CAP: i64 = 10 * MIN_FEE;
/// The fee to sign. `minimum`: what the node asks for; `chosen`: --fee; `confirm`: puts a question to the user, None if nobody can answer.
/// A chosen fee that covers the minimum is paid as it is. A lower one, or none, becomes the minimum: up to FEE_CAP without a question.
fn settle_fee(minimum: i64, chosen: Option<i64>, confirm: Option<&mut dyn FnMut(&str) -> String>) -> Outcome<i64> {
    let minimum = minimum.max(0);
    if let Some(c) = chosen.filter(|c| *c >= minimum) { return Ok(c); }
    if minimum <= FEE_CAP {
        if let Some(c) = chosen { eprintln!("note: the fee you chose ({} JJ) is below the network's minimum; paying the minimum, {} JJ.", jj(c), jj(minimum)); }
        return Ok(minimum);
    }
    let asked = format!("the node asks for a network fee of {} JJ, {}; this wallet pays at most {} JJ without asking", jj(minimum), chosen.map(|c| format!("you chose {} JJ", jj(c))).unwrap_or_else(|| format!("the standard minimum is {} JJ", jj(MIN_FEE))), jj(FEE_CAP));
    match confirm {
        Some(ask) => if ask(&format!("WARNING: {}.\nType yes to pay a fee of {} JJ: ", asked, jj(minimum))).trim().eq_ignore_ascii_case("yes") { Ok(minimum) } else { Err("the fee was not accepted. Nothing was sent.".into()) },
        None => Err(format!("{}. Nothing was sent. If you accept this fee, add --fee {}", asked, plain_jj(minimum))),
    }
}
/// JJ amount as the options take it: 1234.5
fn plain_jj(unit: i64) -> String {
    format!("{}.{:08}", unit / UNIT, unit % UNIT).trim_end_matches('0').trim_end_matches('.').to_string()
}
/// --fee-exact: the fee a user has already agreed to, in a window that showed it. It is paid as it is, never more: if the node now asks for more, nothing is sent.
fn agreed_fee(text: &str, minimum: i64) -> Outcome<i64> {
    let agreed = if text.trim().bytes().all(|c| b"0.,".contains(&c)) && text.contains('0') { 0 } else { units(text, UNIT).ok_or("--fee-exact must be a JJ amount (example: 0.005). Nothing was sent.")? };
    if minimum > agreed { return Err(format!("the fee changed: the node now asks for {} JJ, you agreed to {} JJ. Nothing was sent.", jj(minimum), jj(agreed))); }
    Ok(agreed)
}
/// The fee for a transaction, for every command that pays one. `minimum`: the node's answer (`rules_fee`).
fn network_fee(input: &mut Input, pick: &HashMap<String, String>, minimum: i64) -> Outcome<i64> {
    if let Some(x) = pick.get("fee-exact") { return agreed_fee(x, minimum); }
    let chosen = match pick.get("fee") {
        None => None,
        Some(x) => Some(units(x, UNIT).or_else(|| x.trim().bytes().all(|c| c == b'0').then_some(0).filter(|_| !x.trim().is_empty())).ok_or("--fee must be a JJ amount (example: 0.005). Nothing was sent.")?),
    };
    if input.terminal { settle_fee(minimum, chosen, Some(&mut |question| input.ask(question, false).to_string())) } else { settle_fee(minimum, chosen, None) }
}
/// the minimum fee the node announces
fn rules_fee(rules: &Value) -> i64 { rules["minFee"].as_i64().unwrap_or(MIN_FEE) }
/// the same for a payment, which is free on a network without the fee rule
fn rules_transfer_fee(rules: &Value) -> i64 { if rules["feeHeight"].as_i64().unwrap_or(0) != 0 { rules_fee(rules) } else { 0 } }
/// A warning if the node is reached over plain HTTP on another machine. Any name but `localhost` counts as another machine.
fn plain_http_warning(node_: &str) -> Option<String> {
    let server = node_.strip_prefix("http://")?.split('/').next().unwrap_or("");
    let host = match server.strip_prefix('[') { Some(r) => r.split(']').next().unwrap_or(""), None => server.rsplit_once(':').map(|(h, _)| h).unwrap_or(server) };
    if host.eq_ignore_ascii_case("localhost") || host.parse::<std::net::IpAddr>().map(|a| a.is_loopback()).unwrap_or(false) { return None; }
    Some(format!("WARNING: {} is another machine, reached over plain HTTP: its answers, including the fee, names and balances, can be read and changed on the way. Use a node on this computer, or an encrypted tunnel to that one.", node_))
}

// ---------------------------------------------------------------- queries to the node
/// to: jj1... address, .jj name or another network's name bound to JJ -> on-chain address
fn find_address(text: &str, node_: &str) -> Outcome<String> {
    let m = text.trim().to_lowercase();
    if m.starts_with("jj1") { return read_address(&m).ok_or_else(|| "invalid recipient address (a character is wrong or missing). Nothing was sent.".to_string()); }
    // not left to the node, which can be of an earlier version (bridge.rs, `is_closed_name`)
    if closed_why(&m) == Some("sub-name") { return Err(format!("{} cannot be used here: only the registered name itself can, not a name below it. Ask for the jj1 address. Nothing was sent.", m)); }
    if is_closed_name(&m) { return Err(format!("{} cannot be used here: of the names of other networks only those that end in .eth can. Ask for the jj1 address. Nothing was sent.", m)); }
    if is_bridge_name(&m) {
        let (code_, body) = request("GET", &format!("{}/bind/{}", node_, m), None, 5000).ok_or_else(|| format!("cannot reach node: {}", node_))?;
        let b: Value = serde_json::from_slice(&body).unwrap_or(Value::Null);
        // suspended: the node kept the binding but could not read who holds the name for several checks in a row, or that is not settled there; nothing is sent
        if b["durum"] == "askida" { return Err(format!("{} is bound to JJ but the binding is suspended: this node cannot tell at present who holds the name on its own network. Nothing was sent; try again later.", m)); }
        // unchecked: the node has it from its disk and has not read the owner since it started. An earlier version of the node answers "dogrulanamiyor" without a time
        if b["durum"] == "denetlenmedi" || b["durum"] == "dogrulanamiyor" && b["dogrulama"].as_i64().is_none() { return Err(format!("this name's binding could not be checked now: the node has not read the owner of {} on its own network since it started (a node just started does so within a minute, one without an endpoint for that network never does). Nothing was sent.", m)); }
        if code_ == 200 && b["durum"] == "dogrulanamiyor" {
            let last = b["dogrulama"].as_i64().map(|t| format!("last verified {} min ago", (now_() - t).max(0) / 60_000)).unwrap_or_default();
            println!("note: {} could not be re-verified on its network just now ({}); sending to the JJ address it is bound to.", m, last);
        }
        return match b["adres"].as_str().filter(|a| code_ == 200 && is_address(a)) { Some(a) => Ok(a.to_string()), None => Err(format!("{} is not bound to JJ (its owner has not bound it to a JJ address, or the bridge is off on this node). Nothing was sent.", m)) };
    }
    let name_ = m.strip_suffix(".jj").unwrap_or(&m);
    if !is_name(name_) { return Err("invalid recipient: give a name or an address starting with jj1. Nothing was sent.".into()); }
    let k = get_json(&format!("{}/name/{}", node_, name_)).ok_or_else(|| format!("cannot reach node: {}", node_))?;
    k["sahip"].as_str().filter(|a| is_address(a)).map(String::from).ok_or_else(|| format!("no name {}.jj is registered. Nothing was sent.", name_))
}
/// An equal payment that is in no block yet, or of which that is not known: is this one meant, or was the first one taken for lost? What can come of two is said as the numbers have it, with first
/// words of its own for each case. Without a terminal the yes is a word of the command, and there are two, because two things can be meant: `--instead <id>`, a new one in the place of that one,
/// and `--second-payment`, one more. -> what the user said yes to
fn second_payment(input: &mut Input, pick: &HashMap<String, String>, kept: &[handed::Seen], from: &str, to: &str, amount: i64, rules: &Value) -> Outcome<handed::Meant> {
    use handed::State;
    let l = handed::Handed::equal(kept, from, to, amount);
    let instead = pick.get("instead");
    let in_place = |x: &handed::Seen| x.s == State::Away && x.next == Some(x.e.number());
    // of several the one that says most about what a new one would do
    let most = l.iter().max_by_key(|x| match x.s { _ if instead == Some(&x.e.id()) => 9, State::Away if in_place(x) => 6, State::Away => 5, State::May(_) | State::Rival => 4, State::Lost => 3, State::Unknown => 2, _ => 1 });
    let Some(x) = most.filter(|x| instead.map_or(true, |i| *i == x.e.id() && in_place(x))) else {
        return match instead {
            // it was so when the word was named, and is not any more
            Some(i) if l.iter().any(|x| x.e.id() == *i) => Err(CHANGED.into()),
            // paid meanwhile: nobody is told to pay again
            Some(i) => Err(match handed::Handed::in_block(kept, i, from, to, amount) {
                Some((x, h)) if !x.there && x.s == State::Block(h) => format!("SEEN EARLIER: {}: was seen in block {} earlier, and this node does not show that block now. It is still kept. Nothing was sent.", x.e.what(), h),
                Some((x, h)) => format!("ALREADY PAID: {} is in block {}. Nothing was sent.", x.e.what(), h),
                None => format!("NOTHING TO REPLACE: no payment {} with this recipient and this amount is kept that can still go. Nothing was sent. What is kept: send-again. To make a new payment: the same command without --instead", i),
            }),
            None => Ok(Default::default()),
        };
    };
    let (ids, id, what) = (l.iter().map(|x| x.e.id()).collect(), x.e.id(), x.e.what());
    let again = "To pay a second time all the same: add --second-payment";
    let (told, todo) = match x.s {
        State::Away if in_place(x) => (format!("you have made the same payment before, and it has not gone: {}. The node does not have it now. A new one takes its number, so only one of the two can be paid", what),
            format!("To hand over the first one: send-again {}. To make a new one in its place: add --instead {}", id, id)),
        State::Away => {
            let earlier = kept.iter().find(|y| y.e.from() == from && y.s == State::Away && x.next == Some(y.e.number()));
            (format!("the same payment waits behind an earlier one: {}. The node does not have it now. An earlier transaction of this account is missing there: {}. The payment can go once that number is used. A new one would use it, and then BOTH can be paid", what, earlier.map_or("one that this wallet does not keep".into(), |y| y.e.what())),
                format!("{}{}", earlier.map_or(String::new(), |y| format!("To hand over the earlier one: send-again {}. ", y.e.id())), again))
        }
        State::May(h) => (format!("the same payment may not go: {}. Block {} has another transaction of this account with its number, and that block can still be left. Then the payment can go after all, and BOTH can be paid", what, h), format!("Wait until that block stays: the history says then that the payment did not go. {}", again)),
        State::Rival => (format!("another transaction waits in place of the same payment: {}. It has the same number, and is in no block yet. If it does not enter one, the payment can still go, and BOTH can be paid", what), format!("Wait until that one is in a block that stays: the history says then that the payment did not go. {}", again)),
        State::Lost => (format!("the same payment may have been paid: {}. Its number was used, and this node does not show by what. A new one could be paid as well", what), format!("Look for it with another node: history --blocks {} --node <address>. This node does not show it. {}", x.e.far(rules, now_(), x.tip), again)),
        State::Waits => (format!("the same payment waits already: {}. It is in no block yet. A second one is paid as well", what), "It does not have to be sent again. If you want to pay a second time, add --second-payment".into()),
        _ => (format!("not known what became of the same payment: {}. This node does not say it now. BOTH can be paid", what), "Look at the history. If you want to pay a second time, add --second-payment".into()),
    };
    // who gives one of the two words hears all the same what is so in this run, which can be another one than the run that named the word
    if instead.is_some() { eprintln!("WARNING: {}.", told); return Ok(handed::Meant { ids, instead: Some(id) }); }
    if pick.contains_key("second-payment") {
        if in_place(x) { return Err(format!("{}. One more is not possible now. Nothing was sent now. To pay twice, hand over the first one and then pay a second time: send-again {}. To make a new one in its place: --instead {}", told, id, id)); }
        eprintln!("WARNING: {}.", told);
        return Ok(handed::Meant { ids, instead: None });
    }
    if !input.terminal { return Err(format!("{}. Nothing was sent now. {}", told, todo)); }
    let instead = in_place(x).then_some(id);
    if input.ask(&format!("WARNING: {}.\nType yes to {}: ", told, if instead.is_some() { "make a new one" } else { "pay a second time" }), false).trim().eq_ignore_ascii_case("yes") { Ok(handed::Meant { ids, instead }) } else { Err("no second payment was made. Nothing was sent now.".into()) }
}
const NO_SENDER: &str = "(invalid sender)";
const MINUTE: std::time::Duration = std::time::Duration::from_secs(60);
/// A name is not worth a long wait
/// Five seconds for one question, and never longer than `until`
fn ask_name(url: &str, until: Option<std::time::Instant>) -> Option<Value> {
    let most = std::time::Duration::from_secs(5);
    let time = until.map_or(Some(most), |u| u.checked_duration_since(std::time::Instant::now()).filter(|d| !d.is_zero()).map(|d| d.min(most)))?;
    crate::client::get_within(url, time, time, 1_000_000).ok()
}
/// The first .jj name of an address. The node is not believed: what is no name is not shown as one, and could hold a line of its own
fn first_name(node_: &str, address: &str) -> Option<String> {
    ask_name(&format!("{}/names/{}", node_, address), None).and_then(|l| l.as_array().and_then(|l| l.first().and_then(|x| x.as_str().filter(|n| is_name(n)).map(String::from))))
}
/// The .jj name of an address, else another network's name bound to it. The node is not believed: what is no name is not shown as one
fn known_name(node_: &str, address: &str, until: std::time::Instant) -> Option<String> {
    let first_ = |path_: &str| ask_name(&format!("{}/{}/{}", node_, path_, address), Some(until)).and_then(|v| v.as_array().and_then(|l| l.first().and_then(|x| x.as_str().map(String::from))));
    first_("names").filter(|n| is_name(n)).map(|n| format!("{}.jj", n)).or_else(|| first_("binds-by-address").filter(|d| is_bridge_name(d) && !is_closed_name(d)))
}
/// sender's display name: the .jj name if any, else another network's name bound to JJ, else the short address
fn sender_name(address: &str, names: &mut post::Names) -> String {
    if !is_address(address) { return NO_SENDER.into(); }      // written by whoever sent it, so never printed: it could look like a line of the wallet
    match names.of(address) { Some(n) => format!("{} ({})", n, short(address)), None => short(address) }
}
/// the recipient's mailbox as its signed manifest announces it (key and capabilities)
fn recipient_mailbox(node_: &str, recipient: &str) -> Outcome<RecipientBox> {
    post::published(node_, recipient)?.map(|p| p.to)
        .ok_or_else(|| "the recipient has no mailbox yet (registering a name or reading mail / messages once is enough)".to_string())
}
/// A mail or message as data: for the site gateway, and for a program that asks with `as: json`
fn letter_data(m: &MailItem, names: &mut post::Names) -> Value {
    json!({ "kimden": m.sender, "kimdenJj": write_address(&m.sender), "kimdenAd": sender_name(&m.sender, names), "konu": m.subject, "metin": m.text, "zaman": m.time_, "imzaTamam": m.sig_ok })
}
/// A mail or message for people. Incoming text must not be able to fake a header line: name and subject are folded into one line, every text line starts with two
/// spaces, and a header line ("time  from name") never starts with a space. The full address stands there too: answers go to it, a name may have changed hands since
fn letter_text(time_: i64, way: &str, name: &str, address: &str, sig_ok: bool, subject: Option<&str>, text: &str) {
    let single = |s: &str| s.replace('\r', "").replace('\n', " ");
    let full = write_address(address).map(|a| format!("  address {}", a)).unwrap_or_default();
    println!("{}  {} {}{}{}", date_text(time_), way, single(name), full, if sig_ok { "" } else { "  (SIGNATURE INVALID)" });
    if let Some(s) = subject { println!("  subject: {}", single(s)); }
    println!("  {}\n", text.replace('\r', "").replace('\n', "\n  "));
}
/// Every mail for this account: the daily and constant tags of each held epoch key, and the constant tag of the old mailbox key.
fn read_mail(node_: &str, ring: &EpochKeyring, old: &(x25519_dalek::StaticSecret, String)) -> Outcome<Vec<MailItem>> {
    let mut opened = Vec::new();
    let mut tags: Vec<(String, x25519_dalek::StaticSecret)> = ring.tags_to_read(now_(), 30).into_iter().filter_map(|(tag, e)| ring.secret(e).map(|s| (tag, s))).collect();
    tags.push((mail_tag(&old.1), old.0.clone()));
    for (tag, secret) in tags {
        for x in get_json(&format!("{}/mail/{}", node_, tag)).ok_or_else(|| format!("cannot reach the node: {}", node_))?.as_array().cloned().unwrap_or_default() { if let Some(m) = open_mail(&x["zarf"], &secret) { opened.push(m); } }
    }
    Ok(opened)
}

/// shows the 24 words in four columns
fn show_mnemonic(k24: &[&str]) {
    println!("\n  Your 24 words (write them on paper; do not photograph them, do not save them to a file):\n");
    for line_ in 0..6 { println!("  {}", sheet_line(k24, line_)); }
}
fn sheet_line(k24: &[&str], line_: usize) -> String { (0..4).map(|column| { let n = column * 6 + line_; format!("{:>2}. {:<12}", n + 1, k24[n]) }).collect::<Vec<_>>().join("") }
/// The words in small letters with one space between them
fn plain_words(text: &str) -> zeroize::Zeroizing<String> {
    let mut k = zeroize::Zeroizing::new(String::with_capacity(4 * text.len() + 1));
    for w in text.split_whitespace() { if !k.is_empty() { k.push(' '); } k.extend(w.chars().flat_map(char::to_lowercase)); }
    k
}
const TOO_FEW: &str = "the file holds fewer than 24 words. All 24 words of the wallet must be in it";
const TOO_MANY: &str = "the file holds more than 24 words. Leave only the 24 words of one wallet in it; a title made of words of the list counts too";
const NUMBER_ALL: &str = "some words in the file have a number before them and others do not. Write its number before each word (1 is the first word the wallet showed)";
const NOT_PLAIN: &str = "several words stand on several lines, so the order of the words in the file is not plain. Write one word on each line, in the order in which the wallet showed them, or write its number before each word (1 is the first word the wallet showed)";
const NOT_TOGETHER: &str = "the 24 words in the file do not belong together: one word is wrong, two are swapped, or the order is another one. If they were copied from columns, the wallet's order may run down the columns or along the rows. Do not guess: look at the sheet the wallet showed";
const NOT_TEXT: &str = "the file is not plain text in UTF-8. A document of a word processor is not a text file: save the words as plain text";
/// The signs people put around numbers and words. They say nothing about the order
const SIGNS: &str = ".,;:()[]-#|\"\u{2013}\u{2014}\u{2022}";
/// Reads the 24 words from a file. It never tries an order to see whether it fits: a wrong one fits once in 256 times, and that is another wallet.
///
/// The file holds nothing but the words and their numbers. Nothing is left out in silence, because what is left out may be a misspelled word or half of another
/// wallet: anything else is refused, with its line and never its text (a misspelled word is still part of the secret).
/// With a number anywhere, the numbers alone decide, wherever the words stand: each word has one before it, and each of 1 to 24 has its word.
/// Without numbers: all words on one line, or one on each line. Words side by side on several lines can be meant along the lines or down the columns.
///
/// What remains is what the 24 words allow themselves: with one left out and another word of the list in the file, or written or numbered in a wrong order, the
/// checksum still fits once in 256 times. The program guesses nothing there, and cannot see it; that is what the line about comparing the address is for.
fn mnemonic_from_file(text: &str) -> Outcome<String> {
    enum Part<'a> { Number(usize), Word(&'a str) }
    let (text, list) = (zeroize::Zeroizing::new(text.to_lowercase()), word_list());
    // each number and word with its line; between them only blanks and the signs people put around numbers
    let mut parts: Vec<(usize, Part)> = Vec::new();
    let (mut i, mut after_cr) = (0, false);
    for line in text.trim_start_matches('\u{feff}').split_inclusive(['\n', '\r', '\u{b}', '\u{c}', '\u{85}', '\u{2028}', '\u{2029}']) {
        // \r\n is one line end
        if !(after_cr && line == "\n") { i += 1; }
        after_cr = line.ends_with('\r');
        let mut rest = line;
        while let Some(c) = rest.chars().next() {
            let run = &rest[..rest.find(|x: char| x.is_alphanumeric() != c.is_alphanumeric() || x.is_numeric() != c.is_numeric()).unwrap_or(rest.len())];
            rest = &rest[run.len()..];
            let part = if c.is_numeric() { run.parse().ok().filter(|n| (1..=24).contains(n)).map(Part::Number) }
                else if c.is_alphabetic() { list.contains(&run).then_some(Part::Word(run)) }
                else if run.chars().all(|x| x.is_whitespace() || SIGNS.contains(x)) { continue }
                else { None };
            parts.push((i, part.ok_or_else(|| format!("line {} of the file holds something that is neither a word of the list nor a number from 1 to 24. Take out titles, remarks and other signs (one may be invisible: type the line again), and look for a misspelled word", i))?));
        }
    }
    let words: Vec<(usize, &str)> = parts.iter().filter_map(|(i, p)| if let Part::Word(w) = p { Some((*i, *w)) } else { None }).collect();
    let mut order: Vec<&str> = Vec::with_capacity(24);
    if parts.len() > words.len() {
        let mut at: [Option<&str>; 24] = [None; 24];
        for pair in parts.chunks(2) {
            let (n, w) = match pair {
                [(_, Part::Number(n)), (_, Part::Word(w))] => (n, w),
                [(_, Part::Number(n)), ..] => return Err(format!("no word stands behind the number {} in the file. Each number stands before its word, and no other number is in the file", n)),
                _ => return Err(NUMBER_ALL.into()),
            };
            if at[n - 1].map_or(false, |x| x != *w) { return Err(format!("the number {} stands before two different words in the file. Leave only the 24 words of one wallet in it", n)); }
            at[n - 1] = Some(w);
        }
        for (i, w) in at.iter().enumerate() { order.push(w.ok_or_else(|| format!("no word in the file has the number {}. Each of the numbers 1 to 24 needs its word", i + 1))?); }
    } else {
        if words.len() < 24 { return Err(TOO_FEW.into()); }
        if words.len() > 24 { return Err(TOO_MANY.into()); }
        if words[0].0 != words[23].0 && words.windows(2).any(|w| w[0].0 == w[1].0) { return Err(NOT_PLAIN.into()); }
        order.extend(words.iter().map(|w| w.1));
    }
    let k = zeroize::Zeroizing::new(order.join(" "));
    if to_bytes_(&k).is_err() { return Err(NOT_TOGETHER.into()); }
    Ok(k.to_string())
}
/// files in a folder (path, content); names starting with a dot and node_modules are skipped
fn read_dir_(root: &Path) -> Outcome<Vec<(String, Vec<u8>)>> {
    fn walk(dir: &Path, prefix_: &str, o: &mut Vec<(String, Vec<u8>)>) -> std::io::Result<()> {
        let mut inputs: Vec<_> = std::fs::read_dir(dir)?.filter_map(|g| g.ok()).collect();
        inputs.sort_by_key(|g| g.file_name());
        for g in inputs {
            let name = g.file_name().to_string_lossy().to_string();
            if name.starts_with('.') || name == "node_modules" { continue; }
            if g.file_type()?.is_dir() { walk(&g.path(), &format!("{}{}/", prefix_, name), o)?; } else { o.push((format!("{}{}", prefix_, name), std::fs::read(g.path())?)); }
        }
        Ok(())
    }
    let mut o = Vec::new();
    walk(root, "", &mut o).map_err(|e| e.to_string())?;
    Ok(o)
}
/// publishes a site: first the files one by one, then the list signed by the owner. -> (file count, total bytes)
fn send_site(node_: &str, h: &Account, mut files: Vec<(String, Vec<u8>)>) -> Outcome<(usize, usize)> {
    if !files.iter().any(|(y, _)| y == "index.html") { return Err("no index.html in the folder (the start page of a site must have this name)".into()); }
    if files.len() > SITE_FILE_COUNT { return Err(format!("a site can have at most {} files (this folder has {})", SITE_FILE_COUNT, files.len())); }
    if let Some((path_, _)) = files.iter().find(|(_, inner)| inner.len() > FILE_LIMIT) { return Err(format!("{}: a file can be at most {} MB", path_, FILE_LIMIT / 1_048_576)); }
    files.retain(|(_, inner)| !inner.is_empty());
    let total: usize = files.iter().map(|(_, inner)| inner.len()).sum();
    if total > SITE_LIMIT { return Err(format!("a site can be at most {} MB (this one is {:.1} MB)", SITE_LIMIT / 1_048_576, total as f64 / 1_048_576.0)); }
    let manifest = site_manifest(h, &files, now_());      // the signed list goes with every file: the node keeps the file in a separate (signed) pool, so a pool full of junk cannot block publishing
    // when the signed pool is full the node may drop the oldest pending files: if the list gets "missing-file", the files are uploaded again (at most 3 rounds)
    for kind in 0.. {
        for (path_, inner) in &files {
            match send_to(&format!("{}/file", node_), &json!({ "icerik": base64_encode(inner), "beyan": manifest })) { Some(v) if v["ozet"].is_string() => {} Some(v) => return Err(file_refused(files.len(), path_, &v["hata"])), None => return Err(format!("cannot reach node: {}", node_)) }
        }
        match send_to(&format!("{}/site", node_), &json!({ "beyan": manifest })) {
            Some(v) if v["tamam"] == true => return Ok((files.len(), total)),
            Some(v) if v["hata"] == "missing-file" && kind < 2 => continue,
            Some(v) => return Err(format!("node rejected the site: {}", v["hata"])),
            None => return Err(format!("cannot reach node: {}", node_)),
        }
    }
    unreachable!()
}
/// what is said when a node does not take a file of a site: which one it is, if there are several
fn file_refused(count: usize, path_: &str, why: &Value) -> String {
    if count == 1 { format!("node rejected the file: {}", why) } else { format!("node rejected the file {}: {}", path_, why) }
}
/// what is said about a site that is published: a single file was given as a page, and a folder is a site however few files are in it
fn site_live(page: bool, count: usize, total: usize, address: &str) -> String {
    if page { return format!("Your page is live. Address: {}", address); }
    format!("Your site is live ({} file{}, {} KB). Address: {}", count, if count == 1 { "" } else { "s" }, total.div_ceil(1024), address)
}
/// the site's address: http://<name>.jj.localhost:<port>/  (the jj1 address if there is no name)
fn site_address(node_: &str, address: &str) -> String {
    let gateway = get_json(&format!("{}/status", node_)).and_then(|d| d["kapi"].as_i64()).unwrap_or(7811);
    let name_ = first_name(node_, address).map(|i| format!("{}.jj", i));
    format!("http://{}.localhost:{}/", name_.unwrap_or_else(|| write_address(address).unwrap_or_default()), gateway)
}
/// names of the keystore's accounts and their remaining days: (name, account, days)
fn name_terms(k: &Value, node_: &str, net: &Net) -> Outcome<Vec<(String, usize, Option<i64>)>> {
    let tip = get_json(&format!("{}/tip", node_)).ok_or_else(|| format!("cannot reach node: {}", node_))?;
    let duration = net.rules()?["blockTime"].as_f64().filter(|x| *x > 0.0).unwrap_or(60000.0);
    let day_blocks = (86_400_000.0 / duration).round() as i64;
    let mut o = Vec::new();
    for (i, address) in k["adresler"].as_array().cloned().unwrap_or_default().iter().enumerate() {
        // a node that does not say is not a node that knows no name
        let l = get_json(&format!("{}/names/{}", node_, address.as_str().unwrap_or(""))).and_then(|l| l.as_array().cloned()).ok_or_else(|| format!("cannot reach node: {}", node_))?;
        for name in l {
            // a name that is none could hold a line break and look like another line of the wallet
            let Some(name) = name.as_str().filter(|n| is_name(n)).map(String::from) else { continue };
            let day = get_json(&format!("{}/name/{}", node_, name)).and_then(|x| x["bitis"].as_i64()).map(|b| ((b - crate::chain::height_of(&tip).unwrap_or(0)) / day_blocks.max(1)).max(0));
            o.push((name, i, day));
        }
    }
    Ok(o)
}
/// The balances of these addresses, in the form of the lists in /status and /confirmed: ({ yukseklik, bakiye }, { yukseklik, bakiye }; the second
/// `bakiye` is null when the node has no final state). Asks GET /balance/<address>; a node without it (404, or 403 on the public port of an
/// older one) is asked for its lists. None: the node cannot be reached.
fn read_balances(node_: &str, addresses: &[&str]) -> Option<(Value, Option<Value>)> {
    let ask = || -> Option<Result<Vec<Value>, ()>> {
        let mut l: Vec<Value> = Vec::new();
        for a in addresses {
            let (code_, body) = request("GET", &format!("{}/balance/{}", node_, a), None, 5000)?;
            match serde_json::from_slice::<Value>(&body) { Ok(v) if code_ == 200 && v["bakiye"].is_i64() => l.push(v), _ => return Some(Err(())) }
        }
        Some(Ok(l))
    };
    // a block that arrives between two answers may move JJ from one account to another: then all are read again
    let mut all = ask()?;
    for _ in 0..3 { match &all { Ok(l) if l.iter().any(|v| v["yukseklik"] != l[0]["yukseklik"] || v["kilitYuksekligi"] != l[0]["kilitYuksekligi"]) => all = ask()?, _ => break } }
    match all {
        Ok(l) if !l.is_empty() => {
            let list = |field: &str| Value::Object(addresses.iter().zip(&l).map(|(a, v)| (a.to_string(), v[field].clone())).collect());
            let last = if l.iter().all(|v| v["kesin"].is_i64()) { list("kesin") } else { Value::Null };
            let newest = &l[l.len() - 1];
            Some((json!({ "yukseklik": newest["yukseklik"], "bakiye": list("bakiye") }), Some(json!({ "yukseklik": newest["kilitYuksekligi"], "bakiye": last }))))
        }
        _ => Some((get_json(&format!("{}/status", node_))?, get_json(&format!("{}/confirmed", node_)))),
    }
}
// ---------------------------------------------------------------- name commit-reveal (rules `nameCommitHeight`)
/// A line about work that is under way. Whoever started this program and read its lines may be gone; `println!` would end the work there, between the two steps of a name
macro_rules! say { ($($x:tt)*) => {{ use std::io::Write; let _ = writeln!(std::io::stdout(), $($x)*); }} }
/// The addresses of a keystore, account 0 first
fn accounts_of(k: &Value) -> Vec<&str> { k["adresler"].as_array().map(|l| l.iter().filter_map(|a| a.as_str()).collect()).unwrap_or_default() }
// ---------------------------------------------------------------- swaps
/// The own node for `swap_run`
struct NodeAt<'a>(&'a str);
impl Jj for NodeAt<'_> {
    fn get(&self, path: &str) -> Option<Value> { get_json(&format!("{}{}", self.0, path)) }
    fn send(&self, tx: &Value) -> Option<Value> { send_to(&format!("{}/tx", self.0), &json!({ "tx": tx })) }
}
/// Only coins of test networks for now: PROTOCOL.md, "Locked swaps", says what has to be true before coins of value may be swapped.
fn open_coin(coin: &str) -> Outcome<&'static Counterpart> {
    let c = crate::deal::counterpart(coin).ok_or("this wallet can swap against NIM-test and XRP-test only (coins of the test networks of Nimiq and of the XRP Ledger)")?;
    if !c.test { return Err(format!("swaps against {} are not open yet: first the JJ network needs final blocks with independent members, and several independent miners, and the wallet needs a node of your own on the other chain, or several independent ones that agree. Nothing was done.", c.coin)); }
    Ok(c)
}
/// An amount as it is typed, to smallest units; exact, without a double in between. None: not a number, zero, or more places than the coin has
fn units(text: &str, unit: i64) -> Option<i64> {
    let places = unit.ilog10() as usize;
    let t = text.trim().replace(',', ".");
    let (whole, part) = t.split_once('.').unwrap_or((&t, ""));
    if whole.is_empty() || whole.len() > 12 || part.len() > places || !whole.bytes().chain(part.bytes()).all(|c| c.is_ascii_digit()) { return None; }
    let n = whole.parse::<i64>().ok()?.checked_mul(unit)?.checked_add(format!("{:0<1$}", part, places).parse::<i64>().ok()?)?;
    (n > 0).then_some(n)
}
fn amount_text(n: i64, unit: i64) -> String {
    let t = format!("{}.{:0>2$}", n / unit, n % unit, unit.ilog10() as usize);
    t.trim_end_matches('0').trim_end_matches('.').replace('.', ",")
}
/// The other chain of this coin. `who`: the wallet's seed and the account; without them only for looking (`swap_run::waits_for`), with a key of nobody.
fn other_chain(pick: &HashMap<String, String>, coin: &str, who: Option<(&[u8; 64], u32)>) -> Outcome<Box<dyn crate::other::Other>> {
    // the program ends soon after: what the chain borrows lives as long as the program
    let nodes = |option: &str, test: Option<&str>| -> Outcome<&'static [String]> {
        let l: Vec<String> = pick.get(option).map(|x| x.split(',').map(|u| u.trim().to_string()).filter(|u| !u.is_empty()).collect()).unwrap_or_default();
        let l = if !l.is_empty() { l } else { vec![test.ok_or_else(|| format!("name the nodes: --{} <url,url,url>", option))?.to_string()] };
        Ok(Box::leak(l.into_boxed_slice()))
    };
    if let Some(net) = crate::nimiq::net(coin) {
        let key = match who { Some((seed, n)) => crate::nimiq::Nimiq::key(seed, n)?, None => ed25519_dalek::SigningKey::from_bytes(&[0; 32]) };
        return Ok(Box::new(crate::nimiq::Nimiq { key, net, nodes: nodes("nimiq", (net == crate::nimiq::TEST).then_some("https://rpc.testnet.nimiqwatch.com/"))?, ask: &crate::nimiq::ask_node }));
    }
    if let Some(net) = crate::xrp::net(coin) {
        let key = match who { Some((seed, n)) => crate::xrp::Xrp::key(seed, n, net)?, None => ed25519_dalek::SigningKey::from_bytes(&[0; 32]) };
        return Ok(Box::new(crate::xrp::Xrp { key, net, nodes: nodes("xrp", (net == crate::xrp::TEST).then_some("https://s.altnet.rippletest.net:51234/"))?, ask: &crate::xrp::ask_node }));
    }
    Err(format!("this wallet cannot swap against {}", coin))
}
/// What the other chain takes for each transaction of the swap; part of the terms
fn other_fee(c: &crate::deal::Counterpart) -> String { format!("Each transaction on the other chain costs up to {} {} more.", amount_text(c.fee, c.unit), c.coin) }
fn chosen_fee(pick: &HashMap<String, String>) -> Outcome<Option<i64>> { match pick.get("fee") { None => Ok(None), Some(x) => units(x, UNIT).map(Some).ok_or_else(|| "--fee must be a JJ amount (example: 0.005). Nothing was sent.".into()) } }
fn swaps_folder(keystore: &Path) -> PathBuf { keystore.parent().unwrap_or(Path::new(".")).join("takas") }
/// Two accounts of one wallet can swap with each other: each side has its own file
fn swap_file(keystore: &Path, k: &Kept) -> PathBuf { swaps_folder(keystore).join(format!("{}{}.json", k.ask.id(), if k.salt.is_some() { "-seller" } else { "" })) }
/// On the disk before the step that it describes
fn keep_swap(keystore: &Path, k: &Kept) -> Outcome<()> {
    let (d, p) = (swaps_folder(keystore), swap_file(keystore, k));
    std::fs::create_dir_all(&d).map_err(|e| format!("cannot write {}: {}", d.display(), e))?;
    crate::chain_file::replace_private(&p, serde_json::to_string_pretty(&k.json()).unwrap().as_bytes()).map_err(|e| format!("cannot write {}: {}. Nothing was sent.", p.display(), e))
}
/// A swap that has ended either way. The seller's file goes; the buyer's stays as a record.
fn end_swap(keystore: &Path, k: &mut Kept, text: &str) -> Outcome<()> {
    if k.salt.is_some() { let p = swap_file(keystore, k); return crate::chain_file::remove_private(&p).map_err(|e| format!("cannot remove {}: {}. It is not needed any more.", p.display(), e)); }
    k.notes.insert("over".into(), json!(text));
    keep_swap(keystore, k)
}
/// Every swap of this wallet, the oldest first. A file that cannot be read is an error: a swap may be open in it.
fn read_swaps(keystore: &Path) -> Outcome<Vec<Kept>> {
    let d = swaps_folder(keystore);
    let Ok(l) = std::fs::read_dir(&d) else { return Ok(Vec::new()) };
    let mut all = Vec::new();
    for p in l.flatten().map(|e| e.path()).filter(|p| p.extension().map_or(false, |x| x == "json")) {
        let k = std::fs::read(&p).ok().and_then(|b| serde_json::from_slice::<Value>(&b).ok()).and_then(|v| Kept::read(&v)).ok_or_else(|| format!("the swap file {} cannot be read. Do not delete it: a swap may be open.", p.display()))?;
        all.push(k);
    }
    all.sort_by_key(|k| (k.ask.until, k.ask.id()));
    Ok(all)
}
fn tip_height(node_: &str) -> Outcome<i64> {
    get_json(&format!("{}/tip", node_)).and_then(|t| crate::chain::height_of(&t)).filter(|h| *h >= 0).ok_or_else(|| format!("cannot reach node: {}", node_))
}
/// The node says nothing about what it was asked. `Silent`: no connection, no answer in time, or no room for the question at the moment (429 from a node whose public port is full, 502 and 504 from what stands before one). `Opening`: it says that it is still reading its chain (node.rs)
#[derive(Clone, Copy, Debug, PartialEq)]
enum Mute { Silent, Opening }
/// What the node has under this path; None: it answers, and this is not there. An answer that is wrong is an answer
fn answered(node_: &str, path: &str) -> Result<Option<Value>, Mute> {
    let (code, body) = request("GET", &format!("{}{}", node_, path), None, 5000).ok_or(Mute::Silent)?;
    if matches!(code, 429 | 502 | 504) { return Err(Mute::Silent); }
    let v = serde_json::from_slice::<Value>(&body).ok();
    if code == 503 && v.as_ref().map_or(false, |v| v["hata"] == "opening") { return Err(Mute::Opening); }
    Ok(v.filter(|_| (200..300).contains(&code)))
}
fn height_said(node_: &str) -> Result<Option<i64>, Mute> { Ok(answered(node_, "/tip")?.and_then(|t| crate::chain::height_of(&t)).filter(|h| *h >= 0)) }
fn in_pending(node_: &str, is: &dyn Fn(&Value) -> bool) -> Result<bool, Mute> {
    Ok(answered(node_, "/pending")?.and_then(|l| l.as_array().map(|l| l.iter().any(is))).unwrap_or(false))
}
/// height of the block holding this tx, searching back from the tip at most `depth` blocks
fn mined_height(node_: &str, is: &dyn Fn(&Value) -> bool, depth: usize) -> Result<Option<i64>, Mute> {
    let Some(mut h) = answered(node_, "/tip")?.and_then(|t| t["tepe"].as_str().map(String::from)) else { return Ok(None) };
    for _ in 0..depth {
        let Some(b) = answered(node_, &format!("/block/{}", h))? else { return Ok(None) };
        if b["txler"].as_array().map(|l| l.iter().any(is)).unwrap_or(false) { return Ok(crate::chain::height_of(&b).filter(|h| *h >= 0)); }
        let Some(before) = b["onceki"].as_str() else { return Ok(None) };
        h = before.to_string();
    }
    Ok(None)
}
/// Between the two steps of a purchase a node that says nothing for a moment (it starts anew, the line is down) does not end the run: it is asked again.
/// One for a whole run: `silent` and `opening` count from the last answer, `all` counts every time together
struct Patience { pause: std::time::Duration, silent: std::time::Duration, opening: std::time::Duration, all: std::time::Duration,
    /// a node that was away may have lost its queue, and gets it back from the others in the first half minute: so long nothing is lost
    refill: std::time::Duration,
    since: Option<(Mute, std::time::Instant)>, from: std::time::Instant, used: std::time::Duration,
    /// when it answered again the last time
    back: Option<std::time::Instant> }
impl Patience {
    fn new() -> Patience {
        let s = std::time::Duration::from_secs;
        Patience { pause: s(3), silent: s(30), opening: s(300), all: s(600), refill: s(45), since: None, from: std::time::Instant::now(), used: s(0), back: None }
    }
    /// It said nothing. Waits, and says whether to ask again
    fn again(&mut self, why: Mute) -> bool {
        self.used += self.from.elapsed();
        self.from = std::time::Instant::now();
        if self.since.map_or(true, |s| s.0 != why) {
            self.since = Some((why, self.from));
            post::note(&match why { Mute::Silent => format!("the node does not answer; it is asked again for {} seconds", self.silent.as_secs()), Mute::Opening => format!("the node is opening; it is asked again for {} minutes", self.opening.as_secs() / 60) });
        }
        let most = match why { Mute::Silent => self.silent, Mute::Opening => self.opening };
        if self.used >= self.all || self.since.map_or(false, |s| s.1.elapsed() >= most) { return false; }
        std::thread::sleep(self.pause);
        self.used += self.pause;
        self.from = std::time::Instant::now();
        true
    }
    /// It answered, or it is asked only now
    fn fresh(&mut self) { self.from = std::time::Instant::now(); if self.since.take().is_some() { self.back = Some(self.from); } }
    /// whether it was away at any time of this run
    fn needed(&self) -> bool { self.used > std::time::Duration::ZERO }
    /// It was away until just now: it answers from the chain that it had before, and gets the blocks that it missed from the others
    fn just_back(&self) -> bool { self.back.map_or(false, |b| b.elapsed() < self.refill) }
    /// Waits until the chain of a node that was away has moved, or until it has had the time for that. Err: it says nothing any more
    fn settle(&mut self, node_: &str) -> Result<(), ()> {
        let mut first = None;
        self.fresh();
        while self.just_back() {
            match height_said(node_) {
                Ok(Some(t)) => if *first.get_or_insert(t) != t { break },
                Ok(None) => break,          // an answer that is wrong: what is asked next will say so
                Err(m) => { if self.again(m) { continue } else { return Err(()) } }
            }
            self.fresh();
            std::thread::sleep(self.pause);
            self.fresh();
        }
        Ok(())
    }
    /// why a run ends whose node says nothing any more
    fn over(&self, node_: &str) -> String { match self.since { Some((Mute::Opening, _)) => format!("the node is still opening: {}. Try again later", node_), _ => format!("cannot reach node: {}", node_) } }
}
/// The command that goes on with a name, for this account and with the keystore and the node that this run was given
fn name_command(pick: &HashMap<String, String>, name: &str, account: usize, finish: bool) -> String {
    let given = |k: &str| pick.get(k).map(|v| if v.contains(char::is_whitespace) { format!(" --{} \"{}\"", k, v) } else { format!(" --{} {}", k, v) }).unwrap_or_default();
    format!("name-register {} --account {}{}{}{}{}{}", name, account, given("keystore"), given("node"), given("port"), given("expect-network"), if finish { " --finish" } else { "" })
}
/// Waits until this commitment is mined and deep enough for a reveal in the next block. `seen`: hears each time in which block it is. Error if it is lost.
/// `rules`: the node's rule set (the minimum commitment age is read at the height of the next block).
/// Lost means: found nowhere three times in a row. Once proves nothing, because a block can take the commitment between the look into the chain
/// and the look into the queue. A look that the node did not answer counts for nothing, and the count starts anew after it; from then on it takes `refill` as well, and so does one that was seen before: the node can have started anew between two looks.
fn wait_for_commit(node_: &str, is: &dyn Fn(&Value) -> bool, seen: &dyn Fn(i64), rules: &Config, patience: &mut Patience) -> Outcome<()> {
    let (mut last, mut missing, mut there) = (None, None, false);                 // missing: how often in a row, and since when; there: a look has seen it
    patience.fresh();
    loop {
        let tip = match height_said(node_) {
            Ok(Some(t)) => t,
            Ok(None) => return Err(format!("cannot reach node: {}", node_)),
            Err(m) => { missing = None; if patience.again(m) { continue } else { return Err(patience.over(node_)) } }
        };
        let min_age = rules.param("nameCommitMinAge", tip + 1);
        let mined = mined_height(node_, is, 64.min(rules.param("nameCommitMaxAge", tip + 1).max(1) as usize));          // one that is too old to be used is not the one that is waited for
        let (mined, waits) = match mined {
            Ok(Some(y)) => (Some(y), false),
            // that it waits is enough to know, whatever became of the look into the chain
            of => match (of, in_pending(node_, is)) {
                (_, Ok(true)) => (None, true),
                (Ok(_), Ok(false)) => (None, false),
                (Err(m), _) | (_, Err(m)) => { missing = None; if patience.again(m) { continue } else { return Err(patience.over(node_)) } }
            },
        };
        if let Some(y) = mined { seen(y); }
        there |= mined.is_some() || waits;
        missing = if mined.is_some() || waits { None } else { Some(missing.map_or((1, std::time::Instant::now()), |(n, since)| (n + 1, since))) };
        match mined {
            Some(y) if tip + 1 - y >= min_age => { say!("commitment is {} blocks deep (block {})", tip + 1 - y, y); return Ok(()); }
            Some(y) => if last != Some(tip) { say!("commitment mined in block {}; waiting for {} more block(s)...", y, min_age - (tip + 1 - y)); last = Some(tip); },
            None if waits => if last != Some(tip) { say!("waiting for the commitment to be mined (chain height {})...", tip); last = Some(tip); },
            None if missing.map_or(true, |(n, since)| n < 3 || (there || patience.needed()) && since.elapsed() < patience.refill) => {}
            None => return Err("the commitment is neither pending nor in a recent block of this node; what became of it is not known".into()),
        }
        std::thread::sleep(patience.pause);
        patience.fresh();
    }
}
fn html_escape(m: &str) -> String {
    m.replace('&', "&amp;").replace('<', "&lt;").replace('>', "&gt;").replace('"', "&quot;")
}

/// Runs a wallet command. `a`: the command line (after the program name).
pub fn run(a: Vec<String>) -> Outcome<()> {
    let data = post::Data::default();
    let r = run_for(a, &data);
    if let Err(e) = &r { data.failed(e); }
    r
}
/// `as_data`: whether the caller is a program that wants an answer it can read, also when it goes wrong
fn run_for(a: Vec<String>, as_data: &post::Data) -> Outcome<()> {
    // before anything else: this one is not a wallet, and has nothing to do with a keystore
    if let [first, number] = &a[..] { if first == session::ROOM { session::room(number); } }
    // options: --name value; the rest in order. With JJ_INPUT=json everything (password included) is piped in as one record (the desktop app calls it this way)
    let (mut pick, mut remaining): (HashMap<String, String>, Vec<String>) = (HashMap::new(), Vec::new());
    let mut bare: Option<String> = None;            // an option without its value: it has taken the next option for it
    let mut words: Option<zeroize::Zeroizing<String>> = None;          // the 24 words of `create`, from the piped record only: never an option on the command line
    let mut input = Input { lines_: None, terminal: std::io::stdin().is_terminal() && std::io::stdout().is_terminal(), quiet: false, room: None };
    if std::env::var("JJ_INPUT").as_deref() == Ok("json") {
        let (mut g, room) = record().map_err(|e| as_data.unread(e))?;
        let text_ = |v: &Value| v.as_str().map(String::from).unwrap_or_else(|| v.to_string());
        remaining = g["kalan"].as_array().map(|l| l.iter().map(text_).collect()).unwrap_or_default();
        if let Some(o) = g["sec"].as_object() { for (k, v) in o { pick.insert(k.clone(), text_(v)); } }
        let mut secret = |k: &str| match g.get_mut(k).map(Value::take) { Some(Value::String(s)) => Some(zeroize::Zeroizing::new(s)), _ => None };
        let password = secret("parola").unwrap_or_default();
        words = secret("words");
        input = Input { lines_: Some(vec![password.clone(), password]), terminal: false, quiet: room.is_some(), room };
    } else {
        let mut i = 0;
        while i < a.len() { if let Some(flag) = ["finish", "new-deposit", "second-payment"].into_iter().find(|f| a[i].strip_prefix("--") == Some(f)) { pick.insert(flag.into(), "1".into()); } else if let Some(name) = a[i].strip_prefix("--") { if a.get(i + 1).map_or(true, |x| x.starts_with("--")) { bare = Some(name.to_string()); } pick.insert(name.to_string(), a.get(i + 1).cloned().unwrap_or_default()); i += 1; } else { remaining.push(a[i].clone()); } i += 1; }
    }
    let command = remaining.first().cloned().unwrap_or_default();
    if as_data.expect(&command, pick.get("as").map(|x| x.as_str())) { input.quiet = true; }
    match pick.get("second-payment").map(|x| x.as_str()) { None | Some("1" | "true") => {} Some("0" | "false") => { pick.remove("second-payment"); } Some(_) => return Err("--second-payment is said or not said, and has no other value. Nothing was sent.".into()) }
    if let Some(id) = pick.get_mut("instead") { id.make_ascii_lowercase(); }
    if let Some(id) = pick.get("instead") {
        if id.len() != 8 || !id.bytes().all(|b| b.is_ascii_hexdigit()) { return Err("--instead needs the number of a kept payment (send-again shows them). Nothing was sent.".into()); }
        if pick.contains_key("second-payment") { return Err("--instead makes a new payment in the place of a kept one, --second-payment makes one more: only one of the two can be meant. Nothing was sent.".into()); }
        if !["send", "gateway-job"].contains(&command.as_str()) { return Err("--instead belongs to send. Nothing was sent.".into()); }
    }
    // it says which key signs, and with it which file of kept payments is looked at
    if pick.contains_key("identity") && !["send", "raise", "send-again", "bond", "unbond"].contains(&command.as_str()) { return Err("--identity belongs to send, raise, send-again, bond and unbond. Nothing was sent.".into()); }
    // A purchase pays, so nothing is guessed: a lost value could have taken `--finish` with it, and only a true value is a yes
    if command == "name-register" {
        // an option that is not known could have been meant to keep this command from paying
        if let Some(x) = pick.keys().find(|k| !["keystore", "node", "port", "expect-network", "account", "deposit", "fee", "fee-exact", "finish", "new-deposit"].contains(&k.as_str())) { return Err(format!("name-register has no option --{}. Nothing was sent.", x)); }
        if let Some(x) = bare { return Err(format!("--{} needs a value. Nothing was sent.", x)); }
        if pick.get("account").map_or(false, |x| x.parse::<u32>().is_err()) { return Err("--account must be a number. Nothing was sent.".into()); }
        for k in ["finish", "new-deposit"] { match pick.get(k).map(|x| x.as_str()) {
            None | Some("1" | "true") => {}
            Some("0" | "false") => { pick.remove(k); }
            Some(_) => return Err(format!("--{} is said or not said, and has no other value. Nothing was sent.", k)),
        } }
    }
    let data = std::env::var("JJ_DATA").map(PathBuf::from).unwrap_or_else(|_| PathBuf::from(std::env::var("USERPROFILE").or_else(|_| std::env::var("HOME")).unwrap_or_else(|_| ".".into())).join("JJ"));
    let keystore_path = pick.get("keystore").map(PathBuf::from).unwrap_or_else(|| data.join("cuzdan.json"));
    let node_ = pick.get("node").cloned().unwrap_or_else(|| format!("http://127.0.0.1:{}", pick.get("port").cloned().unwrap_or_else(|| "7801".into())));
    // `mine` runs its own node; the others listed here do not talk to one
    let offline = ["", "create", "restore", "words", "mnemonic", "address", "mine"].contains(&command.as_str());
    if !offline { if let Some(w) = plain_http_warning(&node_) { eprintln!("{}", w); } }
    let no: u32 = pick.get("account").and_then(|x| x.parse().ok()).unwrap_or(0);
    // before the first question to the node
    if command == "msg-room" && input.lines_.is_some() { session::watch(); }
    let net = Net::new(&node_, pick.get("expect-network"))?;
    if !offline && pick.contains_key("expect-network") { net.name()?; }
    // a keystore that does not belong to the node's network is refused here, before the password is asked
    let read_keystore = || -> Outcome<Value> {
        if !keystore_path.exists() { return Err(format!("no keystore: {}  (first run: create --network <name of the network>)", keystore_path.display())); }
        let k: Value = serde_json::from_str(&std::fs::read_to_string(&keystore_path).map_err(|e| e.to_string())?).map_err(|_| "keystore file is broken".to_string())?;
        if offline { net.offline(&k)? } else { net.keystore(&k)? }
        Ok(k)
    };
    let unreachable_ = || format!("cannot reach node: {}", node_);
    // opens the keystore with the password: (seed, account). The derived address must match the one in the keystore.
    let unlock = |input: &mut Input| -> Outcome<(zeroize::Zeroizing<[u8; 64]>, Account)> {
        let k = read_keystore()?;
        let password = input.ask("Keystore password: ", true);
        let mnemonic = zeroize::Zeroizing::new(open_keystore(&k, &password).map_err(String::from)?);
        let t = zeroize::Zeroizing::new(seed(&mnemonic, ""));
        let h = account(&t[..], no);
        if k["adresler"][no as usize].as_str() != Some(h.address.as_str()) { return Err("the derived address does not match the keystore (no such account in the keystore, or the keystore is broken)".into()); }
        Ok((t, h))
    };
    // --identity <file>: a node's identity key (`kimlik.json` in its data directory). A missing file is an error, never a new identity.
    let node_identity = || -> Outcome<Account> {
        let p = pick.get("identity").filter(|p| !p.is_empty()).map(PathBuf::from).ok_or("--identity <the node's kimlik.json> is needed: the bond belongs to the identity that votes")?;
        if !p.exists() { return Err(format!("no identity file: {}", p.display())); }
        if !pick.contains_key("expect-network") { return Err("--identity needs --expect-network <the network's name>: an identity key names no network, and the node alone must not say what is signed. Nothing was sent.".into()); }
        net.identity()?;
        Ok(account_from_seed(crate::services::Identity::from_file(&p)?.seed()))
    };
    // payments that were handed over and are in no block for good (`handed.rs`), beside the key that signed them. Before anything else a command that sends hands over what is
    // kept, so that a new transaction does not take the number of one that the node has lost
    let handed = handed::Handed::beside(pick.get("identity").filter(|p| !p.is_empty()).map(PathBuf::from).as_ref().unwrap_or(&keystore_path));
    let hand_over_kept = |chosen: Option<&str>| -> Outcome<Vec<handed::Seen>> {
        let own = if pick.contains_key("identity") { vec![node_identity()?.address] } else { accounts_of(&read_keystore()?).into_iter().map(String::from).collect() };
        handed.go_on(&node_, net.rules()?, net.name()?.unwrap_or(""), &own.iter().map(|a| a.as_str()).collect::<Vec<_>>(), true, chosen)
    };
    // and it does not begin with a node that would give out a number again which is in a block already
    let hand_over_first = || -> Outcome<Vec<handed::Seen>> {
        let kept = hand_over_kept(None)?;
        let from = if pick.contains_key("identity") { node_identity()?.address } else { read_keystore()?["adresler"][no as usize].as_str().unwrap_or("").to_string() };
        handed::Handed::not_behind(&kept, &from)?;
        Ok(kept)
    };
    // the same for a command that only shows: whatever is wrong with the file is said, and the command goes on
    let hand_over_and_show = |k: &Value| {
        let r = net.rules().and_then(|r| handed.go_on(&node_, r, net.name()?.unwrap_or(""), &accounts_of(k), false, None));
        r.unwrap_or_else(|e| { eprintln!("WARNING: {}", e); Vec::new() })
    };
    // the same for the commands that go on with an open swap: a swap has an end by the clock, so nothing here holds it up. Without the file they go on, with a line
    let first_ = |then: &str| {
        let r = read_keystore().and_then(|k| handed.go_on(&node_, net.rules()?, net.name()?.unwrap_or(""), &accounts_of(&k), false, None));
        if let Err(e) = r { handed.once(format!("WARNING: {e}{then}")); }
    };
    let first = || first_(" The swaps go on without it.");
    // to begin a swap is to send: nothing is locked yet, and no time runs
    let begin = || hand_over_first().map(|_| ());
    // the same right before something is signed that is not kept: its number, which nobody else takes as long as this is held
    let number_of = |from: &str, kept: &[handed::Seen]| handed.number(&node_, net.name()?.unwrap_or(""), from, kept);
    let number = || { let kept = hand_over_first()?; let k = read_keystore()?; number_of(k["adresler"][no as usize].as_str().unwrap_or(""), &kept) };
    // a step that cannot wait is about to take this number
    let takes = |from: &str, n: i64| handed.takes(net.name().ok().flatten().unwrap_or(""), from, n);
    // announces our current epoch mailbox if the network does not have it yet, and gives the keys to read with
    let prepare_mailbox = |t: &[u8], h: &Account| post::open_mailbox(&node_, t, h);

    match command.as_str() {
        // 24 new words for a window that shows them, has some typed back and then makes the keystore (`create` with these words). They belong to no
        // keystore yet; the words of an existing one are never given out this way (see `mnemonic`)
        "words" => {
            if input.lines_.is_none() || std::io::stdout().is_terminal() { return Err("words: only for a program that reads them through a pipe (JJ_INPUT=json); in a terminal use create".into()); }
            println!("{}", *zeroize::Zeroizing::new(new_mnemonic()));
        }
        "create" | "restore" => {
            let network = pick.get("network").filter(|n| !n.is_empty());
            if let Some(n) = network { if !crate::join::name_ok(n) { return Err(format!("--network {}: not a network name (a-z, 0-9 and -, at most 32)", n)); } }
            if keystore_path.exists() { return Err(format!("this computer already has a JJ keystore: {}  (it is never overwritten)", keystore_path.display())); }
            let mut ready: Option<zeroize::Zeroizing<String>> = None;
            if command == "restore" {
                let mnemonic = match pick.get("file") {
                    // the words are read from a file: never written to the screen, the command line or a log
                    Some(d) => {
                        let bytes = zeroize::Zeroizing::new(std::fs::read(d).map_err(|_| format!("file not found: {}", d))?);
                        zeroize::Zeroizing::new(mnemonic_from_file(std::str::from_utf8(&bytes).map_err(|_| NOT_TEXT)?)?)
                    }
                    None => { let k = plain_words(&input.ask("Type your 24 words separated by spaces (hidden on screen): ", true)); to_bytes_(&k).map_err(String::from)?; k }
                };
                // if an old keystore with a forgotten password was set aside: no new keystore is created unless the words give its address
                let old = pick.get("compare").map(PathBuf::from).unwrap_or_else(|| keystore_path.parent().map(|p| p.join("cuzdan-parola-unutuldu.json")).unwrap_or_default());
                if old.exists() {
                    let e: Value = serde_json::from_str(&std::fs::read_to_string(&old).map_err(|e| e.to_string())?).map_err(|_| "old keystore file is broken".to_string())?;
                    if e["adresler"][0].as_str() != Some(account(&seed(&mnemonic, ""), 0).address.as_str()) { return Err("these words do not give the address in the old keystore; no keystore was created".into()); }
                    println!("The words give the address of the old keystore: same wallet.");
                }
                ready = Some(mnemonic);
            } else if let Some(k) = &words {
                let k = plain_words(k);
                if to_bytes_(&k).map_err(String::from)?.len() != 32 { return Err("wrong number of words".into()); }
                ready = Some(k);
            }
            let p1 = input.ask("Keystore password (at least 8 characters; hidden on screen): ", true);
            if p1.chars().count() < 8 { return Err("the password must be at least 8 characters".into()); }
            if input.ask("Type the password again: ", true) != p1 { return Err("the two passwords do not match".into()); }
            let mnemonic = ready.unwrap_or_else(|| zeroize::Zeroizing::new(new_mnemonic()));
            let mut k = write_keystore(&mnemonic, &p1, 5).map_err(String::from)?;
            if let Some(n) = network { k["network"] = json!(n); }
            if let Some(parent_) = keystore_path.parent() { std::fs::create_dir_all(parent_).map_err(|e| e.to_string())?; }
            crate::chain_file::create(&keystore_path, serde_json::to_string_pretty(&k).unwrap().as_bytes()).map_err(|e| e.to_string())?;       // NEVER overwrites an existing keystore
            if command == "restore" || words.is_some() {
            } else if input.terminal {
                let k24: Vec<&str> = mnemonic.split(' ').collect();
                loop {
                    show_mnemonic(&k24);
                    input.ask("\n  When you have written them down, press Enter (the screen will be cleared): ", false);
                    print!("\x1b[2J\x1b[3J\x1b[H");
                    let r = crate::services::random32();
                    let (i, j) = ((r[0] % 24) as usize, ((r[0] % 24) as usize + 1 + (r[1] % 23) as usize) % 24);
                    if input.ask(&format!("  Check: word {}? ", i + 1), false).trim().to_lowercase() == k24[i] && input.ask(&format!("  word {}? ", j + 1), false).trim().to_lowercase() == k24[j] { break; }
                    println!("  Wrong. Showing the words again.");
                }
            } else { println!("The words are not shown here (not a real terminal). To see them, run in a terminal: mnemonic"); }
            println!("Keystore ready: {}\nYour JJ address (account 0): {}", keystore_path.display(), write_address(k["adresler"][0].as_str().unwrap_or("")).unwrap_or_default());
            if command == "restore" && pick.contains_key("file") { println!("Compare it with your address if you know it: other words, or another order, make another wallet."); }
        }
        "address" => {
            let k = read_keystore()?;
            let n: usize = remaining.get(1).and_then(|x| x.parse().ok()).unwrap_or(0);
            let a = k["adresler"][n].as_str().ok_or("no such account in the keystore")?;
            println!("{}", if pick.contains_key("internal") { a.to_string() } else { write_address(a).unwrap_or_default() });
        }
        // the address a payment to this recipient would go to, in full: a window shows it before the user agrees
        "resolve" => println!("{}", write_address(&find_address(remaining.get(1).ok_or("usage: resolve <name or jj1... address>")?, &node_)?).ok_or("the node gave an address that is none. Nothing was sent.")?),
        "balance" => {
            let k = read_keystore()?;
            let addresses: Vec<&str> = k["adresler"].as_array().map(|l| l.iter().filter_map(|a| a.as_str()).collect()).unwrap_or_default();
            let _ = hand_over_and_show(&k);
            let (d, final_r) = read_balances(&node_, &addresses).ok_or_else(unreachable_)?;
            let final_known = final_r.as_ref().map(|x| x["bakiye"].is_object()).unwrap_or(false);
            for (i, name) in k["adresler"].as_array().cloned().unwrap_or_default().iter().enumerate() {
                let name = name.as_str().unwrap_or("");
                let t = d["bakiye"][name].as_i64().unwrap_or(0);
                let extra = if final_known { let confirmed = t.min(final_r.as_ref().unwrap()["bakiye"][name].as_i64().unwrap_or(0)); format!("  (confirmed {} · pending {})", jj(confirmed), jj(t - confirmed)) } else { String::new() };
                println!("account {}  {}  {} JJ{}", i, short(name), jj(t), extra);
            }
            let warnings_ = name_terms(&k, &node_, &net).unwrap_or_default();
            let finalized_height = final_r.as_ref().and_then(crate::chain::height_of).unwrap_or(0);
            println!("chain height {}{}", crate::chain::height_of(&d).unwrap_or(0), if final_known { format!(" · finalized block {}", finalized_height) } else if finalized_height > 0 { format!(" · finality is behind (finalized block {}): balances are not final yet", finalized_height) } else { " · no block finality on this network: no balance is final".into() });
            for (name, account_no, day) in warnings_ { if let Some(g) = day.filter(|g| *g < 30) { println!("WARNING: the name {}.jj expires in {} days (account {}); register it again to extend it.", name, g, account_no); } }
        }
        "history" => {
            const SHOWN: usize = 100;
            let k = read_keystore()?;
            let addresses: Vec<&str> = k["adresler"].as_array().map(|l| l.iter().filter_map(|a| a.as_str()).collect()).unwrap_or_default();
            let most: usize = pick.get("blocks").map_or(Ok(3000), |x| x.parse()).ok().filter(|n| *n > 0).ok_or("--blocks must be a number of blocks (example: 3000)")?;
            let kept = hand_over_and_show(&k);
            let tip = get_json(&format!("{}/tip", node_)).ok_or_else(unreachable_)?;
            let (mut blocks, mut at) = (Vec::<Value>::new(), tip["tepe"].as_str().unwrap_or("").to_string());
            while blocks.len() < most && at.len() == 64 && at.bytes().all(|c| c.is_ascii_hexdigit()) {
                let l = get_json(&format!("{}/blocks/{}", node_, at)).and_then(|v| v.as_array().cloned()).ok_or_else(unreachable_)?;
                let Some(last) = l.last() else { break };
                if crate::chain::height_of(last).map_or(true, |h| h <= 1) { at.clear(); } else { at = last["onceki"].as_str().unwrap_or("").to_string(); }
                blocks.extend(l);
            }
            blocks.truncate(most);
            let waiting = get_json(&format!("{}/pending", node_)).and_then(|v| v.as_array().cloned()).unwrap_or_default();
            let last_final = get_json(&format!("{}/confirmed", node_)).as_ref().and_then(crate::chain::height_of).unwrap_or(0);
            let l = crate::history::entries(&blocks, &waiting, &addresses, |t| date_text(t)[..10].to_string(), is_name);
            let mut l: Vec<(crate::history::Entry, Option<&str>)> = l.into_iter().map(|e| (e, None)).collect();
            // payments of this wallet that cannot go any more, or may not: in no block, so not among the entries. They stand where they were signed. What did not go has a kind of its own: no JJ moved
            for x in &kept {
                let (h, state) = match x.s { handed::State::Closed(h) => (h, "did not go"), handed::State::May(h) => (h, "may not go"), _ => continue };
                let (time, kind, amount, fee, other) = x.e.row();
                let (kind, amount, fee) = if state == "did not go" { ("did-not-go", amount, 0) } else { (kind, -amount, fee) };
                let at = l.iter().position(|(y, _)| y.height.is_some() && y.time <= time).unwrap_or(l.len());
                l.insert(at, (crate::history::Entry { height: Some(h), time, account: addresses.iter().position(|a| *a == x.e.from()).unwrap_or(0), kind, amount: Some(amount), fee, other, blocks: (0, 0) }, Some(state)));
            }
            for (e, state) in l.iter().take(SHOWN) {
                let when = match e.height { None => "waiting".to_string(), Some(_) if e.kind == "earned" => date_text(e.time)[..10].to_string(), Some(_) => date_text(e.time) };
                let amount = e.amount.map_or("?".to_string(), |x| format!("{}{} JJ", if x > 0 && e.kind != "did-not-go" { "+" } else { "" }, jj(x)));
                let detail = if e.kind == "earned" { format!("{} blocks, {} found", e.blocks.0, e.blocks.1) } else if e.other.is_empty() { "-".to_string() } else { e.other.clone() };
                let state = match e.height { _ if state.is_some() => state.unwrap_or(""), None => "in no block yet", Some(h) if h <= last_final => "final", Some(_) => "not final" };
                println!("{}  {}  {}  {}  fee {} JJ  account {}  {}", when, e.kind, amount, detail, jj(e.fee), e.account, state);
            }
            let from = blocks.last().and_then(crate::chain::height_of).unwrap_or(0);
            println!("blocks {} to {}{}", from, crate::chain::height_of(&tip).unwrap_or(0), if l.len() > SHOWN { format!(" · the newest {} of {} entries", SHOWN, l.len()) } else { String::new() });
            if from > 1 { println!("older ones: --blocks <number>"); }
        }
        "send" => {
            let amount = remaining.get(2).and_then(|x| units(x, UNIT)).unwrap_or(0);
            if remaining.get(1).is_none() || amount <= 0 { return Err("usage: send <name or jj1... address> <JJ amount> [--account 0]".into()); }
            let recipient = find_address(&remaining[1], &node_)?;
            let kept = hand_over_first()?;
            let from = if pick.contains_key("identity") { node_identity()?.address } else { read_keystore()?["adresler"][no as usize].as_str().unwrap_or("").to_string() };
            let meant = second_payment(&mut input, &pick, &kept, &from, &recipient, amount, net.rules()?)?;
            let h = if pick.contains_key("identity") { node_identity()? } else { unlock(&mut input)?.1 };
            let rules_r = net.rules()?;
            // on a network with the fee rule every transfer pays a small fee (it goes to the block's miner); --fee <JJ> pays more, to get ahead when the network is busy
            let fee = network_fee(&mut input, &pick, rules_transfer_fee(rules_r))?;
            let network = net.signs()?;
            let r = handed.send(&node_, network.unwrap_or(""), &h.address, &kept, &meant, |seq| transfer_tx_(&h, &recipient, amount, fee, seq, network))?;
            if !r["sonuc"].is_null() { return Err(format!("node rejected the transaction: {}", if r["sonuc"] == "balance" { format!("insufficient balance (amount + {} JJ fee needed)", jj(fee)) } else { r["sonuc"].to_string() })); }
            println!("sent: {} JJ -> {}{}  (processed in the next block)", jj(amount), short(&recipient), if fee != 0 { format!("  (fee {} JJ)", jj(fee)) } else { String::new() });
        }
        "raise" => {
            let wanted = match remaining.get(1) { None => None, Some(x) => Some(x.parse::<i64>().map_err(|_| "usage: raise [sequence number] [--fee <JJ>] [--account 0]")?) };
            hand_over_first()?;
            let h = if pick.contains_key("identity") { node_identity()? } else { unlock(&mut input)?.1 };
            let list = get_json(&format!("{}/pending", node_)).ok_or_else(unreachable_)?;
            let network = net.signs()?;         // one of another network, signed with the same words there, is not signed again here
            // the node only shows what waits. It is signed again only if this account signed it before: a node that lies about the recipient or the amount gets nothing
            let own = |t: &&Value| t["gon"] == h.address.as_str() && tx_fee(t) > 0 && wanted.map_or(true, |s| t["sira"] == s) && signed_by_sender(t) && t.get("ag").map(|a| a.as_str().unwrap_or("?")) == network;
            let Some(old) = list.as_array().and_then(|l| l.iter().filter(own).min_by_key(|t| full(t.get("sira")))) else {
                return Err("no waiting transaction of this account with a fee was found. It may be in a block already (see: balance). Nothing was sent.".into());
            };
            let rules_r = net.rules()?;
            let fee = network_fee(&mut input, &pick, replacement_fee(tx_fee(old), rules_fee(rules_r)))?;
            let r = handed.raise(&node_, network.unwrap_or(""), old, h.with_fee(old, fee))?;
            if !r["sonuc"].is_null() {
                return Err(match r["sonuc"].as_str().unwrap_or("") {
                    "replace-balance" => format!("the balance does not cover the new fee ({} JJ) together with everything else this account has waiting. The old transaction still waits.", jj(fee)),
                    "replace-fee" => "the fee of this transaction was raised in the meantime; try again. The old transaction still waits.".into(),
                    "seq" => "the number of this transaction is used now, by it or by another transaction of this account (see: history). Nothing was raised.".into(),
                    other => format!("node rejected the new fee: {}. The old transaction still waits.", other),
                });
            }
            println!("raised: transaction {} now pays {} JJ instead of {} JJ; everything else in it is unchanged", old["sira"], jj(fee), jj(tx_fee(old)));
        }
        // shows what is kept, or hands one of them over although it is more than a day old. No password: it is signed already
        "send-again" => {
            let kept = hand_over_kept(remaining.get(1).map(|x| x.to_ascii_lowercase()).as_deref())?;
            let state = |s: handed::State, there: bool| match s {
                handed::State::Block(h) if !there => format!("was seen in block {} earlier, and this node does not show that block now", h),
                handed::State::May(h) if !there => format!("another transaction of this account with its number was seen in block {} earlier, and this node does not show that block now", h),
                handed::State::Paid(h) => format!("in block {}, and it stays there", h), handed::State::Rival => "another transaction of this account with its number waits at the node".into(), handed::State::Waits => "waits at the node".to_string(), handed::State::Block(h) => format!("in block {}, kept until that block stays", h), handed::State::Away => "NOT at the node".into(), handed::State::Unknown => "this node does not show what became of it".into(), handed::State::Closed(h) => format!("DID NOT GO, and cannot go any more: block {} has another transaction of this account with its number", h),
                handed::State::May(h) => format!("may not go: block {} has another transaction of this account with its number, and can still be left", h), handed::State::Lost => "not known what became of it: its number was used, and this node does not show by what".into() };
            if let Some(id) = remaining.get(1) {
                let id = id.to_ascii_lowercase();
                let (e, s, there) = kept.iter().find(|x| x.e.id() == id).map(|x| (&x.e, x.s, x.there)).ok_or_else(|| format!("NOT KEPT: this wallet knows no payment {}. There was none, or it has been over for more than seven days: look at the history before you send anything anew. Nothing was sent.", id))?;
                // for a program: the first words say what came of it
                let what = e.what();
                let state = |s| state(s, there);
                match s {
                    handed::State::Block(_) | handed::State::May(_) if !there => return Err(format!("SEEN EARLIER: {}: {}. It is still kept. Nothing was sent.", what, state(s))),
                    handed::State::Waits => println!("AT THE NODE: {}. It waits there for the next block.", what),
                    handed::State::Block(_) => println!("IN A BLOCK: {}: {}.", what, state(s)),
                    handed::State::Paid(_) => println!("DONE: {}: {}.", what, state(s)),
                    handed::State::Away => return Err(format!("NOT TAKEN: {}. The node does not take it now ({}). It is still kept.", what, handed.refused.borrow())),
                    handed::State::Unknown => return Err(format!("NO CLEAR ANSWER: {}. This node does not say what became of it. It is still kept, and can be paid only once.", what)),
                    handed::State::Rival => return Err(format!("ANOTHER ONE WAITS IN PLACE OF: {}: {}. Nothing was sent.", what, state(s))),
                    handed::State::May(_) => return Err(format!("MAY NOT GO: {}: {}. Nothing was sent.", what, state(s))),
                    handed::State::Closed(_) => return Err(format!("DID NOT GO: {}: {}. Nothing was sent.", what, state(s))),
                    handed::State::Lost => return Err(format!("NOT KNOWN WHAT BECAME OF: {}: {}. It may have been paid. Nothing was sent.", what, state(s))),
                }
            } else {
                let kept: Vec<_> = kept.iter().filter(|x| !matches!(x.s, handed::State::Paid(_))).collect();
                for x in &kept { println!("{}  {}: {}", x.e.id(), x.e.what(), state(x.s, x.there)); }
                if kept.is_empty() { println!("no payment is kept: none was made, or all of them are in blocks that stay"); }
            }
        }
        // ---- swaps with another chain (`swap_run`). Each swap has a file in the folder `takas` next to the keystore; the seller's holds the secret.
        "swap-ask" => {
            let usage = "usage: swap-ask <JJ amount> <NIM-test or XRP-test> <its amount> [--hours 6] [--account 0]";
            let part = |i: usize, unit: i64| remaining.get(i).and_then(|x| units(x, unit)).ok_or(usage);
            let coin = open_coin(remaining.get(2).map(|x| x.as_str()).unwrap_or(""))?;
            let (amount, other) = (part(1, UNIT)?, part(3, coin.unit)?);
            read_keystore()?;
            net.for_swaps()?;
            let hours = pick.get("hours").and_then(|x| x.parse::<i64>().ok()).filter(|h| (1..=72).contains(h)).unwrap_or(6);
            let (t, h) = unlock(&mut input)?;
            let keys = swap_run::Keys::from_seed(&t, h);
            let chain = other_chain(&pick, coin.coin, Some((&t, no)))?;
            let kept = swap_run::ask(&keys, &*chain, net.signs()?.unwrap_or(""), amount, other, now_() + hours * 3_600_000);
            keep_swap(&keystore_path, &kept)?;
            println!("You want {} JJ and will pay {} {}. Your {} address for this: {}", jj(amount), amount_text(other, coin.unit), coin.coin, coin.coin, kept.ask.pays_from);
            println!("Put the {} there before you pay. Send this text to the seller (valid until {}):\n\n{}", coin.coin, date_text(kept.ask.until), kept.ask.text(&keys.jj));
        }
        // ---- the offer board (`offers`)
        "offers" if pick.contains_key("data") => println!("{}", room::board_data(&node_, &net)?),
        "offers" => {
            let v = takes::ask_board(&node_)?;
            let (network, want) = (net.name()?.unwrap_or(""), remaining.get(1).map(|x| x.as_str()));
            // a node is not believed: signature, work and end are checked here again
            let mut l: Vec<Offer> = v["offers"].as_array().ok_or("the node's answer cannot be read")?.iter().filter_map(|x| Posted::read(x).ok()).map(|p| p.offer).filter(|o| !o.cancels() && o.network == network && o.until > now_() && want.map_or(true, |c| c == o.coin)).collect();
            l.sort_by(crate::offers::best_first);
            if l.is_empty() {
                println!("There are no offers{} at the moment.", want.map(|c| format!(" against {}", c)).unwrap_or_default());
                if let Some((_, text)) = takes::alone(&v) { println!("{text}"); }
                return Ok(());
            }
            for sells in [true, false] {
                let part: Vec<&Offer> = l.iter().filter(|o| o.sells == sells).collect();
                if part.is_empty() { continue; }
                println!("{}", if sells { "JJ FOR SALE (you pay the other coin)" } else { "JJ WANTED (you get the other coin; nobody has checked whether the buyer has it)" });
                for o in part {
                    let coin = crate::deal::counterpart(&o.coin).ok_or("unknown coin")?;
                    let parts = if o.least == o.jj { "only as a whole".into() } else { format!("{} JJ or more", jj(o.least)) };
                    println!("  {} JJ for {} {} ({} for 1 JJ), {}, until {}\n    {}", jj(o.jj), amount_text(o.other, coin.unit), o.coin, amount_text((i128::from(o.other) * i128::from(UNIT) / i128::from(o.jj)) as i64, coin.unit), parts, date_text(o.until), write_address(&o.maker).unwrap_or_default());
                }
            }
            println!("An offer binds nobody. Your money is protected only by the swap itself (swap-ask, swap-lock, swap-pay): never send coins ahead.");
        }
        "offer-post" | "offer-cancel" => {
            let usage = "usage: offer-post sell|buy <JJ amount> <NIM-test or XRP-test> <its amount for all of it> [--least <JJ>] [--hours 24] [--slot 0]";
            let slot = match pick.get("slot") { None => 0, Some(x) => x.parse::<i64>().ok().filter(|n| (0..crate::offers::SLOTS).contains(n)).ok_or("--slot must be a number from 0 to 9")? };
            let made = now_();
            let mut o = Offer { network: net.name()?.unwrap_or("").into(), maker: String::new(), slot, sells: false, jj: 0, least: 0, coin: "NIM-test".into(), other: 0, made, until: made + crate::offers::LIFE_MS };
            if command == "offer-post" {
                o.sells = match remaining.get(1).map(|x| x.as_str()) { Some("sell") => true, Some("buy") => false, _ => return Err(usage.into()) };
                let part = |i: usize, unit: i64| remaining.get(i).and_then(|x| units(x, unit)).ok_or(usage);
                let coin = open_coin(remaining.get(3).map(|x| x.as_str()).unwrap_or(""))?;
                (o.jj, o.coin, o.other) = (part(2, UNIT)?, coin.coin.into(), part(4, coin.unit)?);
                o.least = match pick.get("least") { None => o.jj, Some(x) => units(x, UNIT).ok_or(usage)? };
                if o.least < crate::offers::LEAST || o.for_part(o.least).is_none() { return Err(format!("the smallest part has to be at least {} JJ and not more than the whole offer. Nothing was posted.", jj(crate::offers::LEAST))); }
                let hours = match pick.get("hours") { None => 24, Some(x) => x.parse::<i64>().ok().filter(|h| (1..=24).contains(h)).ok_or("--hours must be a number from 1 to 24")? };
                o.until = made + hours * 3_600_000;
                read_keystore()?;
                net.for_swaps()?;
                // before the password, and before the offer that stood in this place stops counting
                let v = takes::ask_board(&node_).map_err(|e| format!("{e}. Nothing was posted."))?;
                if let Some((_, text)) = takes::alone(&v) { println!("{text} While that is so, only people who ask this node see your offer."); }
            } else if matches!(takes::ask_board(&node_), Err(e) if e == takes::NO_OFFERS) {
                // the cancellation cannot go out here. What this wallet can do by itself it does: the offer counts no more for it, whoever takes it elsewhere
                o.maker = read_keystore()?["adresler"][no as usize].as_str().ok_or("no such account in the keystore")?.into();
                o.network = net.signs()?.unwrap_or("").into();
                takes::remember(&keystore_path, &o)?;
                return Err(format!("this node carries no offers, so the cancellation did not go out. Other nodes may show the offer in place {slot} until its end; to take it off there, cancel it through a node that carries offers (--node). This wallet does not agree to it any more."));
            }
            let (_, h) = unlock(&mut input)?;
            o.maker = h.address.clone();
            o.network = net.signs()?.unwrap_or("").into();
            let p = o.post(&h, crate::offers::OFFER_BITS);
            takes::remember(&keystore_path, &p.offer)?;
            takes::post_offer(&node_, &p)?;
            if command == "offer-cancel" { println!("The offer in place {} is cancelled. A node that has not heard of it yet may show it a little longer.", slot); }
            else { println!("Posted until {}, in place {}. It binds nobody and locks nothing. To change it, post again; to take it back: offer-cancel --slot {}\nLeave this on, to see who takes it and to answer: swaps --watch 1", date_text(p.offer.until), slot, slot); }
        }
        "offer-take" => {
            let usage = "usage: offer-take <address of the maker> [<JJ amount>] [--slot 0] [--account 0]   (what there is: offers)";
            let who = remaining.get(1).ok_or(usage)?;
            let network = net.for_swaps()?;
            let maker = find_address(who, &node_)?;
            let v = takes::ask_board(&node_)?;
            hand_over_first()?;
            let l: Vec<Posted> = v["offers"].as_array().ok_or("the node's answer cannot be read")?.iter().filter_map(|x| Posted::read(x).ok()).filter(|p| p.offer.maker == maker && !p.offer.cancels() && p.offer.network == network && p.offer.until > now_()).collect();
            let slot = match pick.get("slot") { None if l.len() > 1 => return Err(format!("this address has several offers. Say which one: {}", l.iter().map(|p| format!("--slot {} ({} {} JJ for {})", p.offer.slot, if p.offer.sells { "sells" } else { "wants" }, jj(p.offer.jj), p.offer.coin)).collect::<Vec<_>>().join(", "))), None => l.first().map_or(0, |p| p.offer.slot), Some(x) => x.parse().map_err(|_| usage)? };
            let p = l.into_iter().find(|p| p.offer.slot == slot).ok_or("there is no such offer on the board (any more). See what stands there: offers")?;
            let o = &p.offer;
            let coin = open_coin(&o.coin)?;
            let amount = match remaining.get(2) { None => o.jj, Some(x) => units(x, UNIT).ok_or(usage)? };
            let other = o.for_part(amount).ok_or_else(|| format!("this offer is for {} to {} JJ. Nothing was sent.", jj(o.least), jj(o.jj)))?;
            let (a, b) = (format!("{} JJ", jj(amount)), format!("{} {}", amount_text(other, coin.unit), o.coin));
            println!("The offer of {}:\n    You give:  {}\n    You get:   {}\nTaking it locks nothing. The maker has twenty minutes to answer. {}", write_address(&o.maker).unwrap_or_default(), if o.sells { &b } else { &a }, if o.sells { &a } else { &b },
                if o.sells { "Then the JJ are locked for you first, and you are asked before you pay." } else { "Then you are asked before your JJ are locked; they are locked first, and the other coins after them." });
            let (t, h) = unlock(&mut input)?;
            if h.address == maker { return Err("this is your own offer.".into()); }
            let keys = swap_run::Keys::from_seed(&t, h);
            let desk = takes::Desk { keystore: &keystore_path, node_: &node_, net: &net, pick: &pick, seed: &t, no, keys: &keys, first: &first, begin: &begin, number: &number, takes: &takes, data: false };
            desk.take(&mut input, p.clone(), amount)?;
            desk.watch(&mut input, true)?;
        }
        "swap-lock" => {
            let a = Ask::from_text(&remaining[1..].concat()).ok_or("that is not a complete request of a buyer (it begins with jj-takas-istek). Nothing was done.")?;
            let coin = open_coin(&a.coin)?;
            read_keystore()?;
            net.for_swaps()?;
            hand_over_first()?;
            let fee = swap_run::fee_now(&NodeAt(&node_), net.signs()?.unwrap_or(""), chosen_fee(&pick)?)?;
            println!("You give:  {} JJ, to {}\nYou pay:   {} JJ network fee\nYou get:   {} {}", jj(a.jj), write_address(&a.buyer).unwrap_or_default(), jj(fee), amount_text(a.other, coin.unit), a.coin);
            if coin.fee > 0 { println!("{}", other_fee(coin)); }
            println!("Your JJ are locked first, for about {} hours. If the other person does nothing, they return by themselves. Leave the program on (command: swaps --watch 1).", crate::deal::JJ_LOCK_MS / 3_600_000);
            let (t, h) = unlock(&mut input)?;
            let keys = swap_run::Keys::from_seed(&t, h);
            if !input.ask("Type yes to lock the JJ: ", false).trim().eq_ignore_ascii_case("yes") { return Err("nothing was locked.".into()); }
            let chain = other_chain(&pick, &a.coin, Some((&t, no)))?;
            // held until the lock has gone
            let number = number()?;
            let kept = swap_run::lock(&a, &keys, &World { jj: &NodeAt(&node_), network: net.signs()?.unwrap_or(""), other: &*chain, now: now_(), save: &|k| keep_swap(&keystore_path, k) }, Some(fee), Some(number.next))?;
            println!("The JJ are being locked. They come back by themselves if the swap does not happen. Send this answer to the buyer:\n\n{}", kept.deal.as_ref().unwrap().text(&keys.jj));
        }
        "swap-pay" => {
            let d = Deal::from_text(&remaining[1..].concat()).ok_or("that is not a complete answer of a seller (it begins with jj-takas-soz). Nothing was done.")?;
            let coin = open_coin(&d.ask.coin)?;
            net.for_swaps()?;
            first();
            let mut kept = read_swaps(&keystore_path)?.into_iter().find(|k| k.ask == d.ask && k.salt.is_none()).ok_or("this answer does not belong to a request of this wallet, or something in it was changed. Nothing was done.")?;
            let most = swap_run::claim_most(chosen_fee(&pick)?, d.ask.jj);
            println!("You give:  {} {}, to {}\nYou get:   {} JJ, less a network fee when you take them: normally up to {} JJ; if the network's fee has risen since, more, at most half of what you receive ({} JJ)", amount_text(d.ask.other, coin.unit), d.ask.coin, d.receives_at, jj(d.ask.jj), jj(most), jj(swap_run::claim_limit(d.ask.jj)));
            if coin.fee > 0 { println!("{}", other_fee(coin)); }
            println!("Your {} are locked for about {} hours. If the seller does nothing, this program takes them back. After the seller has taken them, this program has to be on once within the next {} hours to take your JJ.", d.ask.coin, crate::deal::OTHER_LOCK_MS / 3_600_000, crate::deal::GAP_MS / 3_600_000);
            let (t, h) = unlock(&mut input)?;
            let keys = swap_run::Keys::from_seed(&t, h);
            if !input.ask(&format!("Type yes to lock the {}: ", d.ask.coin), false).trim().eq_ignore_ascii_case("yes") { return Err("nothing was paid.".into()); }
            let chain = other_chain(&pick, &d.ask.coin, Some((&t, no)))?;
            swap_run::pay(&mut kept, d, &keys, &World { jj: &NodeAt(&node_), network: net.signs()?.unwrap_or(""), other: &*chain, now: now_(), save: &|k| keep_swap(&keystore_path, k) }, most)?;
            println!("The coins are being locked. Now leave this running until the swap is complete: swaps --watch 1");
        }
        "swaps" if pick.contains_key("data") => println!("{}", room::open_swaps(&keystore_path, &node_, &pick)?),
        // the swaps for a program with a window: PROTOCOL.md, "Swaps for a program"
        "swap-room" => {
            let Some(lines) = input.room.take() else { return Err("swap-room: only for a program that talks to it through a pipe (JJ_INPUT=json); in a terminal use swaps --watch 1".into()); };
            let unlocked = unlock(&mut input);
            // the password is not needed again
            for l in input.lines_.iter_mut().flatten() { zeroize::Zeroize::zeroize(l); }
            let (mut t, h) = unlocked?;
            let keys = swap_run::Keys::from_seed(&t, h);
            let r = room::run(takes::Desk { keystore: &keystore_path, node_: &node_, net: &net, pick: &pick, seed: &t, no, keys: &keys, first: &first, begin: &begin, number: &number, takes: &takes, data: true }, lines);
            zeroize::Zeroize::zeroize(&mut t);
            drop(keys);
            r?;
        }
        "swaps" => {
            let watch = pick.contains_key("watch");
            // before the password is asked: what is open, and until when. Whoever does not have the password at hand learns here what that means
            let mut locked = false;
            for k in read_swaps(&keystore_path)? {
                let unit = open_coin(&k.ask.coin)?.unit;
                let chain = other_chain(&pick, &k.ask.coin, None)?;
                let w = World { jj: &NodeAt(&node_), network: &k.ask.network, other: &*chain, now: now_(), save: &|_| Ok(()) };
                if let Some(text) = swap_run::waits_for(&k, &w) { if !locked { println!("Open swaps that wait for your password:"); } locked = true; println!("  {} JJ against {} {}: {}", jj(k.ask.jj), amount_text(k.ask.other, unit), k.ask.coin, text); }
            }
            let (t, h) = unlock(&mut input)?;
            let keys = swap_run::Keys::from_seed(&t, h);
            takes::Desk { keystore: &keystore_path, node_: &node_, net: &net, pick: &pick, seed: &t, no, keys: &keys, first: &first, begin: &begin, number: &number, takes: &takes, data: false }.watch(&mut input, watch)?;
        }
        "name-register" => {
            let raw_ = remaining.get(1).map(|x| x.trim().to_lowercase()).unwrap_or_default();
            let name_ = raw_.strip_suffix(".jj").unwrap_or(&raw_).to_string();
            // `--new-deposit 5` is no amount
            if remaining.len() > 2 { return Err("name-register takes one name; an amount stands behind --deposit. Nothing was sent.".into()); }
            if pick.contains_key("finish") && ["new-deposit", "deposit"].iter().any(|k| pick.contains_key(*k)) { return Err("--finish locks no deposit. Nothing was sent.".into()); }
            read_keystore()?;
            if !is_name(&name_) { return Err("a name has lowercase letters, digits and hyphens; at most 32 characters (example: name-register alice)".into()); }
            // The second step of a purchase has an end by the chain, so where one was begun nothing stops it here: what can stop is asked right before a new number is taken
            let network = net.signs()?;
            let path = names::path(&keystore_path);
            let was_begun = pick.contains_key("finish") || names::of(&path, read_keystore()?["adresler"][no as usize].as_str().unwrap_or(""), network).is_ok_and(|l| l.iter().any(|b| b.name == name_));
            let looked = if was_begun { first_(""); None } else { Some(hand_over_first()?) };
            let kept_payments = || match &looked { Some(l) => Ok(l.clone()), None => hand_over_first() };
            let state_of = || get_json(&format!("{}/name/{}", node_, name_)).ok_or_else(unreachable_);
            let before = state_of()?;
            let (t, h) = unlock(&mut input)?;
            // one run at a time for this name and account, to the end of this command. What another one did meanwhile is seen now
            let _held = names::hold(&path, &h.address, &name_, network)?;
            let k = state_of()?;
            let action = name_register_action(&k, &h.address);
            // --finish: only what was begun is brought to its end. No new deposit, no renewal
            let finish = pick.contains_key("finish");
            if finish && action == NameAction::Renew { return Err(format!("{}.jj is yours already. Nothing was sent.", name_)); }
            if action == NameAction::Renew && name_register_action(&before, &h.address) != action { return Err(format!("{}.jj has become yours just now. Nothing was sent.", name_)); }
            let rejected = |r: &str| format!("node rejected it: {}", if r == "balance" { format!("insufficient balance ({} JJ needed)", jj(name_price(&name_))) } else { json!(r).to_string() });
            let again = |finish: bool| name_command(&pick, &name_, no as usize, finish);
            let kept_in = || format!("(the commitment is kept in {}; run {} again)", path.display(), again(true));
            let rules_r = net.rules()?;
            let commit_height = rules_r["nameCommitHeight"].as_i64().unwrap_or(0);
            let renewal = action == NameAction::Renew;
            let waits = names::already_sent(&node_, &h.address, &name_)?;
            let sent_already = || format!("the registration of {}.jj is sent already and waits for the next block. Nothing was sent.", name_);
            if waits == Some(true) { return Err(sent_already()); }
            // what was begun, and what this node says about it. Nothing leaves the file: what is finished is marked
            use names::{State, Why};
            let mut known = if renewal { Vec::new() } else {
                let all = names::of(&path, &h.address, network)?;
                let looks = if all.is_empty() { Vec::new() } else { names::look(&node_, rules_r, &all)?.1 };
                names::choose(&name_, all.into_iter().zip(looks).collect())
            };
            // the chain is asked about each of which this look cannot tell; if it takes none of them, the first one is what is gone on with
            let others: Vec<names::Begun> = known.iter().skip(1).filter(|x| x.1.ask).map(|x| x.0.clone()).collect();
            let begun = (!known.is_empty()).then(|| known.swap_remove(0));
            let state = begun.as_ref().map(|x| x.1.state);
            if state == Some(State::Sent { block: None }) { return Err(sent_already()); }
            if finish && begun.is_none() { return Err(format!("no unfinished purchase of {}.jj by account {} is kept here. Nothing was sent.", name_, no)); }
            let ask = commit_height != 0 && begun.as_ref().map_or(false, |x| x.1.ask);
            let belongs = |owner: &str, expiry: i64, free_from: i64| if free_from - 1 > expiry {
                format!("{}.jj belongs to {}: it expires at block {}, stays in grace (only its owner can renew it) until block {}, and is free from block {}", name_, short(owner), expiry, free_from - 1, free_from)
            } else {
                format!("{}.jj belongs to {} until block {}; it is free from block {}", name_, short(owner), expiry, free_from)
            };
            // a name someone else holds (live or in grace) gets no commitment: its deposit would be burned, not refunded. A purchase that was begun before that is
            // finished if its deposit then comes back, and also if only the chain itself can tell that
            if let NameAction::Taken { owner, expiry, free_from } = &action {
                if state != Some(State::Taken { back: true }) && !ask {
                    let mine = match &begun {
                        Some((_, l)) => match l.state {
                            State::Taken { .. } => format!("the deposit of {} JJ of your purchase of {}.jj does not come back", jj(l.deposit), name_),
                            State::Unknown(why) => format!("what became of your own purchase of {}.jj is {} {}", name_, why, kept_in()),
                            _ => String::new(),
                        },
                        None => String::new(),
                    };
                    if !mine.is_empty() { say!("{}", mine); }             // a line of its own: the picture knows the other one by its end
                    return Err(belongs(owner, *expiry, *free_from));
                }
            }
            if commit_height != 0 && !renewal && tip_height(&node_)? + 1 >= commit_height {
                if matches!(state, Some(State::Sent { .. })) { return Err(format!("the registration of {}.jj is in a block already. Nothing was sent.", name_)); }
                // The second step. It has no fee and locks nothing. false: the chain has no commitment that it opens now. That it was handed
                // over is noted; the entry stays: a reveal is the first to leave a full queue, and then it is sent again from there. If a note cannot be written the
                // salt is still there, and the next run asks the chain
                let hand = |b: &names::Begun, patience: &mut Patience| -> Outcome<bool> {
                    patience.fresh();
                    // until it has left this computer nothing can go wrong with asking again. A node counts what can no longer be paid in the next number until something is handed in: after `seq`
                    // the number is read once more, and if it is another one, that one is tried
                    let mut refused = None;
                    let (tip, given) = loop {
                        // minutes have gone since the start. This step has an end by the chain, so nothing stops it
                        first_(" The purchase goes on without it.");
                        let said = height_said(&node_).and_then(|tip| Ok((tip, answered(&node_, &format!("/seq/{}", h.address))?.and_then(|s| full(s.get("sira"))))));
                        let mute = match said {
                            Ok((Some(tip), Some(seq))) if refused == Some(seq) => break (tip, Given::Refused("seq".into())),
                            Ok((Some(tip), Some(seq))) => match { takes(&h.address, seq); give_name(&node_, name_reveal_tx(&h, &name_, &b.salt, seq, network)) } {
                                Given::NotSent => Mute::Silent,
                                g if used(&g) && refused.is_none() => { refused = Some(seq); continue }
                                g => break (tip, g),
                            },
                            Ok(_) => return Err(format!("{} {}", unreachable_(), kept_in())),
                            Err(m) => m,
                        };
                        if !patience.again(mute) { return Err(format!("{} {}", patience.over(&node_), kept_in())); }
                    };
                    patience.fresh();
                    let handed = || { let _ = names::mark(&path, &b.key, |b| b.sent = b.sent.max(Some(tip))); };
                    match given {
                        Given::Taken => { handed(); Ok(true) }
                        Given::Refused(r) if r == "name-commit" => Ok(false),
                        Given::Refused(r) => Err(format!("{} {}", rejected(&r), kept_in())),
                        Given::NotSent | Given::NotKnown => { handed(); Err(format!("{} {}", NOT_KNOWN, kept_in())) }
                    }
                };
                // commit-reveal: 1) a commitment carrying only a hash of name + salt; 2) once it is nameCommitMinAge blocks deep, the name with the salt
                let mut patience = Patience::new();
                // Who has the name now, and if it is somebody else, what the chain does with this commitment. Err: the node says nothing any more; None: it answers, and not with that
                let who = |b: Option<&names::Begun>, patience: &mut Patience| -> Result<Option<(NameAction, Option<State>)>, ()> {
                    patience.fresh();
                    let mut second = false;
                    let r = loop {
                        let mute = match answered(&node_, &format!("/name/{}", name_)) {
                            Ok(x) => {
                                // free, somebody's, or said to be nobody's
                                let Some(x) = x.filter(|x| x["bos"] == true || x.get("sahip").map_or(false, |o| o.is_null() || o.as_str().map_or(false, is_address))) else { break None };
                                let action = name_register_action(&x, &h.address);
                                let Some(b) = b.filter(|_| matches!(action, NameAction::Taken { .. })) else { break Some((action, None)) };
                                match names::look(&node_, rules_r, std::slice::from_ref(b)) {
                                    Ok(l) => break Some((action, l.1.into_iter().next().map(|l| l.state))),
                                    Err(_) => match ["/tip", "/pending"].iter().find_map(|p| answered(&node_, p).err()) {
                                        Some(m) => m,
                                        // it answers again: one more look
                                        None if !std::mem::replace(&mut second, true) => continue,
                                        None => break Some((action, None)),
                                    },
                                }
                            }
                            Err(m) => m,
                        };
                        if !patience.again(mute) { return Err(()); }
                    };
                    patience.fresh();
                    Ok(r)
                };
                let mut now = None;                         // what the look said that was the last one
                let mut taken = Some(action);
                let mut ours = None;
                let mut gone = None;                        // the chain takes no second step for what is kept
                if let Some((b, l)) = begun.as_ref().filter(|_| ask) {
                    say!("asking the chain for the earlier commitment for {}.jj", name_);
                    let mut opened = hand(b, &mut patience)?;
                    for b in &others { if opened { break; } opened = hand(b, &mut patience)?; }
                    if !opened {
                        let what = match l.state {
                            State::Burned => format!("the deposit of {} JJ of the earlier purchase of {}.jj is burned: its commitment in block {} is too old", jj(l.deposit), name_, l.height.unwrap_or(0)),
                            State::Past => format!("the second step of the earlier purchase of {}.jj was sent, and what became of it is too far back to be seen; if it never got into a block, its deposit of {} JJ is burned", name_, jj(l.deposit)),
                            _ => format!("the chain has no commitment for {}.jj that can be finished now; if an older block had it, its deposit of {} JJ is burned", name_, jj(l.deposit)),
                        };
                        if let Some(NameAction::Taken { owner, expiry, free_from }) = &taken { say!("{}", what); return Err(belongs(owner, *expiry, *free_from)); }
                        if let (true, State::Unknown(why @ (Why::Behind { .. } | Why::Queue))) = (finish, l.state) { return Err(format!("what became of the earlier purchase of {}.jj is {}. No new deposit was locked. Try again later, or with another node", name_, why)); }
                        if finish { return Err(format!("{}. No new deposit was locked. A new purchase: {}", what, again(false))); }
                        gone = Some(what);           // `ask` stands only where the first deposit may be burned
                    }
                }
                if !ask || gone.is_some() {
                    // the height at which it was sent is what a node stated; the block in which it is seen is better, and a height that was too high does not stay. Written once, not at every look
                    let noted = std::cell::Cell::new(i64::MAX);
                    let mined_in = |b: &names::Begun, y: i64| if y < noted.get().min(b.made.unwrap_or(i64::MAX)) { noted.set(y); let _ = names::mark(&path, &b.key, |b| b.made = Some(b.made.map_or(y, |m| m.min(y)))); };
                    let kept = match begun {
                        // it is in a block or on its way to one
                        Some((b, l)) if matches!(l.state, State::Ready | State::Waiting | State::Taken { .. }) => {
                            say!("resuming the earlier commitment for {}.jj", name_);
                            if let Some(y) = l.height { mined_in(&b, y); }
                            (b, l.wait == Some(0))
                        }
                        // a commitment locks a deposit: `--finish` sends none
                        Some((_, l)) if finish => return Err(match l.state {
                            State::Refused => format!("a node said that it did not take the commitment of the earlier purchase of {}.jj, and this one has it neither waiting nor in a block. Nothing was sent. A new purchase: {}", name_, again(false)),
                            State::Unsent => format!("the commitment of the earlier purchase of {}.jj never left this computer, so no deposit is locked. Nothing was sent. A new purchase: {}", name_, again(false)),
                            State::Unknown(Why::Nowhere) => format!("what became of the earlier purchase of {}.jj is {}. Nothing was sent. To send the same commitment again, with its deposit: {}", name_, Why::Nowhere, again(false)),
                            State::Unknown(why) => format!("what became of the earlier purchase of {}.jj is {}. Nothing was sent. Try again later, or with another node", name_, why),
                            _ => format!("the earlier purchase of {}.jj cannot be finished. Nothing was sent.", name_),
                        }),
                        begun => {
                            // Deposit: locked with the commitment, counted toward the price at the reveal, any excess refunded; burned if never revealed.
                            // Default: the full price (at least 1 JJ). The deposit is public, so it hints at the price class (name length);
                            // --deposit <JJ> can pay more to hide it (the excess comes back). It must be at least nameDepositBps / 10000 of the price (10% by default).
                            let price = name_price(&name_);
                            let rules_c = Config::from_rules(rules_r, 0);
                            let tip = tip_height(&node_)?;
                            let next = tip + 1;
                            let least = min_name_deposit(price, rules_c.param("nameDepositBps", next));
                            if let (None, Some((b, _))) = (pick.get("deposit"), &begun) { if b.odd.is_some() { return Err(format!("the deposit that is kept for {}.jj is more than an amount on this chain can be. Nothing was sent. Say another one with --deposit: {}", name_, again(false))); } }
                            let deposit = match (pick.get("deposit"), &begun) { (Some(x), _) => units(x, UNIT).ok_or("--deposit must be a JJ amount")?, (None, Some((b, _))) => b.deposit.max(least), (None, None) => price.max(UNIT) };
                            if deposit < least { return Err(format!("the deposit must be at least {} JJ for the {} JJ price", jj(least), jj(price))); }
                            if full(Some(&json!(deposit))).is_none() { return Err(format!("a deposit of {} JJ is more than an amount on this chain can be. Nothing was sent.", jj(deposit))); }
                            // The first deposit may be burned, and this one is new: only whoever runs this says yes to that
                            if let Some(what) = &gone {
                                if !pick.contains_key("new-deposit") {
                                    if !input.terminal { return Err(format!("{}. No new deposit was locked. To lock a new one and buy the name: {} --new-deposit", what, again(false))); }
                                    if input.ask(&format!("{}. Lock a new deposit of {} JJ? (yes/no) ", what, jj(deposit)), false).trim().to_lowercase() != "yes" { return Err("No new deposit was locked.".into()); }
                                } else { say!("{}", what); }
                            }
                            let fee = network_fee(&mut input, &pick, rules_fee(rules_r))?;
                            // the kept salt again, so that it is the same commitment: if the first one is still somewhere, the chain takes only one of the two
                            let salt = begun.as_ref().map_or_else(|| zeroize::Zeroizing::new(new_name_salt()), |(b, _)| b.salt.clone());
                            let number = number_of(&h.address, &kept_payments()?)?;
                            let sign = |seq| name_commit_tx(&h, &name_, &salt, deposit, fee, seq, network);
                            let tx = sign(number.next);
                            // no commitment of this entry has left this computer yet
                            let first = begun.as_ref().map_or(true, |(b, _)| b.unsent.is_some());
                            let b = match begun { Some((b, _)) => b, None => names::keep(&path, &h.address, &name_, network, &salt, tx["imza"].as_str().unwrap_or(""), deposit, tip)? };             // a new salt is written before it is used
                            // from here on it may have left, also if this run ends before the answer
                            if b.unsent.is_some() { names::mark(&path, &b.key, |b| { b.unsent = None; b.made = Some(tip); (b.deposit, b.odd) = (deposit, None); })?; }
                            let given = number.hand(|seq| give_name(&node_, sign(seq)), used);
                            drop(number);
                            // sent again, or perhaps. A node that is behind does not make it older than it is
                            if !first && matches!(given, Given::Taken | Given::NotKnown) { let _ = names::mark(&path, &b.key, |b| { b.made = b.made.max(Some(tip)); (b.deposit, b.odd) = (deposit, None); b.refused = None; }); }
                            match given {
                                Given::Taken => {
                                    if first { say!("step 1/2: commitment for {}.jj sent (fee {} JJ, deposit {} JJ locked); the name stays hidden until it is {} blocks deep", name_, jj(fee), jj(deposit), rules_c.param("nameCommitMinAge", next)); }
                                    else { say!("step 1/2: the commitment for {}.jj was found nowhere; the same one is sent again (fee {} JJ, deposit {} JJ), and the chain takes it only once", name_, jj(fee), jj(deposit)); }
                                }
                                Given::Refused(r) if r == "commit-exists" => {
                                    let _ = names::mark(&path, &b.key, |b| b.refused = None);
                                    if gone.is_some() { return Err(format!("the chain has the earlier commitment for {}.jj, but does not take its second step now: it is too young, or its time has just ended. No new deposit was locked. Try again after the next blocks: {}", name_, again(false))); }
                                    say!("resuming the earlier commitment for {}.jj: the chain has it", name_);
                                }
                                Given::Refused(r) => {
                                    if first { let _ = names::mark(&path, &b.key, |b| b.refused = Some(tip)); }
                                    return Err(format!("node rejected the commitment: {}", if r == "balance" { format!("insufficient balance ({} JJ deposit + {} JJ fee needed)", jj(deposit), jj(fee)) } else { json!(r).to_string() }));
                                }
                                Given::NotSent => { if first { let _ = names::mark(&path, &b.key, |b| b.unsent = Some(tip)); } return Err(unreachable_()); }
                                Given::NotKnown => return Err(format!("{} {}", NOT_KNOWN, kept_in())),
                            }
                            (b, false)
                        }
                    };
                    let (kept, deep) = kept;
                    if !deep { wait_for_commit(&node_, &|t| names::is_commitment(t, &kept), &|y| mined_in(&kept, y), &Config::from_rules(rules_r, 0), &mut patience).map_err(|e| format!("{} {}", e, kept_in()))?; }
                    // Somebody registered it meanwhile: the reveal is still sent: it has no fee, and it is what brings the deposit back if that came after our commitment
                    (taken, now) = who(Some(&kept), &mut patience).map_err(|_| format!("{} {}", patience.over(&node_), kept_in()))?.map_or((None, None), |(a, l)| (Some(a), l));
                    if !hand(&kept, &mut patience)? { return Err(format!("{} {}", rejected("name-commit"), kept_in())); }
                    ours = Some(kept);
                }
                // While the node said nothing, somebody else can have got the name. That somebody has it does not change by asking again
                if taken.is_none() || patience.just_back() && !matches!(taken, Some(NameAction::Taken { .. })) {
                    let Ok(Some((a, l))) = patience.settle(&node_).and_then(|_| who(ours.as_ref(), &mut patience)) else {
                        return Err(format!("the second step of your purchase of {}.jj is sent, and it is not known who has the name now: the node does not say it. Look later with names-unfinished", name_));
                    };
                    (taken, now) = (Some(a), l);
                }
                if let Some(NameAction::Taken { owner, expiry, free_from }) = taken {
                    return Err(match now {
                        Some(State::Taken { back: true }) => format!("{}.jj was registered first by {}; your deposit is refunded in the next block, since it was registered after your commitment (only the commitment fee is lost)", name_, short(&owner)),
                        Some(State::Taken { back: false }) => { say!("{}.jj was registered before your commitment, so your deposit does not come back", name_); belongs(&owner, expiry, free_from) }
                        _ => { say!("the second step of your purchase of {}.jj is sent: your deposit comes back in the next block if the other registration came after your commitment", name_); belongs(&owner, expiry, free_from) }
                    });
                }
                let own = prepare_mailbox(&t[..], &h);
                say!("step 2/2: {}.jj revealed ({} JJ burned, processed in the next block; if another reveal for it enters a block first, your deposit comes back instead, as long as that registration came after your commitment). Your page: {}/s/{}", name_, jj(name_price(&name_)), node_, name_);
                post::mailbox_note(&own);
                return Ok(());
            }
            if finish { return Err("this chain takes no second step for names now. Nothing was sent.".into()); }
            // a renewal is paid each time it is sent
            if waits.is_none() { return Err(format!("not known whether a registration of {}.jj waits already: more transactions wait than this node shows. Nothing was sent. Try again later.", name_)); }
            let number = number_of(&h.address, &kept_payments()?)?;
            let given = number.hand(|seq| give_name(&node_, name_tx(&h, &name_, seq, network)), used);
            drop(number);
            match given {
                Given::Taken => {}
                Given::Refused(r) => return Err(rejected(&r)),
                Given::NotSent => return Err(unreachable_()),
                Given::NotKnown => return Err(NOT_KNOWN.into()),
            }
            let own = prepare_mailbox(&t[..], &h);                       // so the name owner can receive mail and messages right away
            say!("{}.jj {} ({} JJ burned; processed in the next block). Your page: {}/s/{}", name_, if k["sahip"].is_string() { "extended by one year" } else { "is yours" }, jj(name_price(&name_)), node_, name_);
            post::mailbox_note(&own);
        }
        "mailbox-open" => { let (t, h) = unlock(&mut input)?; let own = prepare_mailbox(&t[..], &h); match own.state { "yeni" => {} _ if own.clock_off => return Err(format!("{}: your mailbox was not announced. Set the clock and try again.", post::CLOCK)), "bilinmiyor" => return Err(format!("{}. Try again later.", post::NOT_SAID)), _ => return Err(format!("{}: it is not open. Try again later.", post::NOT_OPEN)) } println!("your mailbox is open. Your mail address: {}", write_address(&h.address).unwrap_or_default()); }
        "msg-send" => {
            let (whom, text) = (remaining.get(1).map(|x| x.trim()).unwrap_or(""), remaining.get(2..).map(|l| l.join(" ")).unwrap_or_default());
            if whom.is_empty() || text.is_empty() { return Err(as_data.code("adres", "usage: msg-send <name or jj1... address> \"<message>\"".into())); }
            if !crate::messages::fits(&text) { return Err(as_data.code("uzun", post::send_error("uzun", &node_, ""))); }
            let own_address = read_keystore()?["adresler"][no as usize].as_str().map(String::from);
            let recipient = if input.quiet {        // a program has shown the address to its user: a name could be another one's by now
                read_address(&whom.to_lowercase()).or_else(|| Some(whom.to_string()).filter(|a| is_address(a))).ok_or_else(|| as_data.code("adres", "the recipient must be a full address here. Nothing was sent.".into()))?
            } else {
                let a = find_address(whom, &node_)?;
                // a name is only what the node says it is: the address is shown in full before the password
                if !whom.to_lowercase().starts_with("jj1") { println!("{} is {}", whom.to_lowercase(), write_address(&a).ok_or("the node gave an address that is none. Nothing was sent.")?); }
                a
            };
            // the own mailbox is opened below, if there is none yet
            let to = if own_address.as_deref() == Some(&recipient) { None } else { Some(recipient_mailbox(&node_, &recipient).map_err(|e| if e.starts_with("cannot reach") { e } else { as_data.code("kutu-yok", e) })?) };
            let (t, h) = unlock(&mut input)?;
            // the copy is sealed to the own mailbox, and whoever writes can be answered
            let own = prepare_mailbox(&t[..], &h);
            let (_, secret, public) = own.ring.current(now_()).ok_or_else(|| as_data.code("saat", post::send_error("saat", &node_, "")))?;
            drop(t);
            let to = to.unwrap_or_else(|| RecipientBox { mailbox: public, caps: OWN_CAPS.map(String::from).to_vec() });
            // padding: always when the recipient announces "pad1"; otherwise off (older wallets cannot open it), --pad 1 turns it on
            let pads = to.pads() || PADDING_DEFAULT_ON || matches!(pick.get("pad").map(|v| v.as_str()), Some("1") | Some("on"));
            let web = post::Web::new(&node_);
            let sent = crate::messages::send(&web, &crate::messages::Signer::account(&h), &secret, &crate::messages::To { address: &recipient, mailbox: &to.mailbox, pads, permits: to.permits() }, &text, &now_).map_err(|c| as_data.code(c, post::send_error(c, &node_, &web.refused.borrow())))?;
            if input.quiet { println!("{}", post::sent_data(&recipient, &sent, own.state)); return Ok(()); }
            say!("message sent -> {}", short(&recipient));
            if !sent.copy && recipient != h.address { post::note(if sent.id.is_some() { "note: the node did not say whether it keeps your copy: msg-read may not show this message" } else { "note: no copy could be kept for you: msg-read will not show this message" }); }
            post::mailbox_note(&own);
        }
        // messages without the password being asked again, for a program with a window: PROTOCOL.md, "A session"
        "msg-room" => {
            if input.lines_.is_none() { return Err("msg-room: only for a program that talks to it through a pipe (JJ_INPUT=json)".into()); }
            let unlocked = unlock(&mut input);
            for l in input.lines_.iter_mut().flatten() { zeroize::Zeroize::zeroize(l); }
            let (t, h) = unlocked?;
            session::open(&node_, net.signs()?.unwrap_or(""), t, h).map_err(|(code, e)| as_data.code(code, e))?;
        }
        "msg-read" => {
            let (t, h) = unlock(&mut input)?;
            let own = prepare_mailbox(&t[..], &h);
            drop(t);
            let web = post::Web::new(&node_);
            let old_form = pick.get("as").map(String::as_str) == Some("json");       // one line with what came in, for the window of today; `lines` has all
            let mut r = crate::messages::read(&web, &crate::messages::Reader { address: &h.address, epochs: &own.ring.secrets(), others: std::slice::from_ref(&own.old.0), copies: !old_form, network: net.name()?.unwrap_or("") }, now_(), post::READ_AT_MOST, crate::messages::TIME).ok_or_else(unreachable_)?;
            // The window of today takes a list for all there is, and marks everything as read. So what broke off is none; only the limits in size and count are a note
            if old_form && (r.unanswered || own.incomplete) { return Err(unreachable_()); }
            if old_form && own.clock_off { return Err(format!("{}: messages would be missing. Set the clock and try again.", post::CLOCK)); }
            // what lies under the keys that the published manifest names, or under the right days, was not asked for
            if own.incomplete || own.clock_off { r.cut_short(); }
            if input.quiet { for l in post::reading_lines(r, &h.address, own.state, None, post::Names::new(&node_, MINUTE)) { println!("{}", l); } return Ok(()); }
            post::mailbox_note(&own);
            let mut names = post::Names::new(&node_, MINUTE);
            if old_form {
                let (list, cut) = post::one_list(&r, &mut names);
                if r.more || cut { eprintln!("note: there may be more messages than are given"); }
                println!("{}", list);
                return Ok(());
            }
            if r.copies_missing { eprintln!("note: not all of the messages that you sent could be asked for: some or all of them are missing here"); }
            if r.more { println!("(there may be more messages than are shown)"); }
            if r.messages.is_empty() { println!("no messages"); }
            for m in r.messages.iter().rev() { letter_text(m.time, if m.copy { "to" } else { "from" }, &sender_name(&m.who, &mut names), &m.who, m.valid, None, &m.whole_text()); }
        }
        "mail-send" => {
            let (subject, text) = (remaining.get(2).cloned().unwrap_or_default(), remaining.get(3..).map(|l| l.join(" ")).unwrap_or_default());
            if remaining.get(1).is_none() || text.is_empty() { return Err("usage: mail-send <name or jj1... address> \"<subject>\" \"<text>\"".into()); }
            read_keystore()?;
            let recipient = find_address(&remaining[1], &node_)?;
            // a name is only what the node says it is: the address is shown in full before the password
            if !input.quiet && !remaining[1].trim().to_lowercase().starts_with("jj1") { println!("{} is {}", remaining[1].trim().to_lowercase(), write_address(&recipient).ok_or("the node gave an address that is none. Nothing was sent.")?); }
            let to = recipient_mailbox(&node_, &recipient)?;
            let (_, h) = unlock(&mut input)?;
            // padding: always when the recipient announces "pad1"; otherwise off by default until the clients are migrated (older
            // wallets cannot open it), --pad 1 turns it on
            let padding = to.padding(Padding::mail(), PADDING_DEFAULT_ON || matches!(pick.get("pad").map(|v| v.as_str()), Some("1") | Some("on")));
            let envelope = write_mail_padded(&h, &to.mailbox, &subject, &text, now_(), padding.as_ref()).ok_or("the recipient's mailbox is broken")?;
            let tag = to.mail_tag(today());
            // work stamp: a short computation against spam
            match give(&node_, "/mail", &json!({ "etiket": tag, "zarf": envelope, "damga": prepare_stamp(&mail_stamp_text(&tag, &envelope), MAIL_BITS) }))? { v if v["tamam"] == true => println!("mail delivered -> {}", short(&recipient)), v => return Err(format!("node rejected the mail: {}", v["hata"])) }
        }
        "mail-read" => {
            let (t, h) = unlock(&mut input)?;
            let own = prepare_mailbox(&t[..], &h);
            drop(t);
            let mut opened = read_mail(&node_, &own.ring, &own.old)?;
            opened.sort_by_key(|m| m.time_);
            let mut names = post::Names::new(&node_, MINUTE);
            post::mailbox_note(&own);
            if pick.get("as").map(String::as_str) == Some("json") {      // one line, for a program: nothing in a text can be taken for something else
                println!("{}", Value::Array(opened.iter().map(|m| letter_data(m, &mut names)).collect()));
                return Ok(());
            }
            if opened.is_empty() { println!("no mail in the mailbox"); }
            for m in opened { letter_text(m.time_, "from", &sender_name(&m.sender, &mut names), &m.sender, m.sig_ok, Some(&m.subject), &m.text); }
        }
        // SITE JOB: a job a site requests through the wallet gateway. The wallet window (desktop app) calls this after the user approves:
        // remaining[1] = request (JSON text), password piped in as usual. Output: one line of JSON. The key never leaves this program.
        "gateway-job" => {
            let work = crate::strict::json(remaining.get(1).map(|s| s.as_bytes()).unwrap_or(b"")).ok_or("the request is not JSON, or a key stands in it twice. Nothing was done.")?;
            let kind = work["is"].as_str().unwrap_or("");
            // exactly the fields this kind has, each a text: what is done is what the window showed, and a field nobody showed is refused
            let fields: &[&str] = match kind { "kimlik" | "mail-oku" => &[], "mail-gonder" => &["kime", "konu", "metin"], "ode" => &["kime", "miktar"], "imzala" => &["metin"], _ => return Err("unknown job".into()) };
            if !work.as_object().map_or(false, |o| o.len() == fields.len() + 1 && fields.iter().all(|f| o.get(*f).map_or(false, |v| v.is_string()))) {
                return Err(format!("a request of this kind has exactly these fields, all of them texts: is{}. Nothing was done.", fields.iter().map(|f| format!(", {}", f)).collect::<String>()));
            }
            // the site stands in what is signed: a name with a line break in it would put words of its own there
            if !remaining.get(2).map_or(kind != "imzala", |s| crate::chain::is_site(s)) { return Err("this is not the name of a site. Nothing was done.".into()); }
            // what the window cannot show exactly as it is must not be signed or sent
            if !fields.iter().all(|f| shown::exactly(work[*f].as_str().unwrap_or(""), *f == "metin")) { return Err("a text of this request holds characters that cannot be shown. Nothing was done.".into()); }
            let text_ = |name: &str| work[name].as_str().unwrap_or("").to_string();
            let result = match kind {
                "kimlik" => {               // no password needed: the address is stored in clear in the keystore
                    let k = read_keystore()?;
                    let address = k["adresler"][no as usize].as_str().ok_or("no such account in the keystore")?.to_string();
                    let name_ = first_name(&node_, &address);
                    json!({ "adres": address, "jj": write_address(&address), "isim": name_ })
                }
                "mail-oku" => {
                    let (t, h) = unlock(&mut input)?;
                    let own = prepare_mailbox(&t[..], &h);
                    post::mailbox_note(&own);
                    let mut opened: Vec<MailItem> = read_mail(&node_, &own.ring, &own.old)?;
                    opened.sort_by_key(|m| -m.time_);
                    let mut names = post::Names::new(&node_, MINUTE);
                    let list: Vec<Value> = opened.iter().map(|m| letter_data(m, &mut names)).collect();
                    json!({ "adres": h.address, "mailler": list })
                }
                "mail-gonder" => {
                    let (to, subject, text) = (text_("kime"), text_("konu"), text_("metin"));
                    if to.is_empty() || text.is_empty() { return Err("recipient and text required".into()); }
                    read_keystore()?;
                    let recipient = find_address(&to, &node_)?;
                    let to = recipient_mailbox(&node_, &recipient)?;
                    let (_, h) = unlock(&mut input)?;
                    let padding = to.padding(Padding::mail(), PADDING_DEFAULT_ON);
                    let envelope = write_mail_padded(&h, &to.mailbox, &subject, &text, now_(), padding.as_ref()).ok_or("the recipient's mailbox is broken")?;
                    let tag = to.mail_tag(today());
                    let stamp = prepare_stamp(&mail_stamp_text(&tag, &envelope), MAIL_BITS);
                    match give(&node_, "/mail", &json!({ "etiket": tag, "zarf": envelope, "damga": stamp }))? { v if v["tamam"] == true => json!({ "tamam": true, "alici": recipient }), v => return Err(format!("node rejected the mail: {}", v["hata"])) }
                }
                "ode" => {                  // payment: recipient, amount and fee as the window showed them to the user
                    if pick.get("fee-exact").map_or(true, |f| f.trim().is_empty()) { return Err("a payment for a site needs the fee the user agreed to (fee-exact). Nothing was sent.".into()); }
                    let to = text_("kime");
                    let amount = units(&text_("miktar"), UNIT).unwrap_or(0);
                    if to.is_empty() || amount <= 0 { return Err("recipient and amount required".into()); }
                    read_keystore()?;
                    let recipient = find_address(&to, &node_)?;
                    // what is said here of other payments goes to stderr only: the line of the result is given to the site
                    let kept = hand_over_first()?;
                    let meant = second_payment(&mut input, &pick, &kept, read_keystore()?["adresler"][no as usize].as_str().unwrap_or(""), &recipient, amount, net.rules()?)?;
                    let (_, h) = unlock(&mut input)?;
                    if recipient == h.address { return Err("the recipient is your own account".into()); }
                    let rules_r = net.rules()?;
                    let fee = network_fee(&mut input, &pick, rules_transfer_fee(rules_r))?;
                    let network = net.signs()?;
                    let r = handed.send(&node_, network.unwrap_or(""), &h.address, &kept, &meant, |seq| transfer_tx_(&h, &recipient, amount, fee, seq, network))?;
                    if !r["sonuc"].is_null() { return Err(if r["sonuc"] == "balance" { format!("insufficient balance (amount + {} JJ fee needed)", jj(fee)) } else { format!("node rejected the payment: {}", r["sonuc"]) }); }
                    json!({ "tamam": true, "alici": recipient, "aliciJj": write_address(&recipient), "miktar": amount, "ucret": fee })
                }
                "imzala" => {               // signs the text the site gives with the account key (sign-in, signed text). Moves no money; the signature is bound to the site (remaining[2] = site).
                    let (text, site) = (text_("metin"), remaining.get(2).cloned().unwrap_or_default());
                    if text.is_empty() || site.is_empty() { return Err("text to sign and site required".into()); }
                    let (_, h) = unlock(&mut input)?;
                    json!({ "adres": h.address, "jj": write_address(&h.address), "site": site, "metin": text, "imza": h.sign_(crate::chain::site_sig_message(&site, &text).as_bytes()) })
                }
                _ => unreachable!(),
            };
            println!("{}", result);
        }
        "mnemonic" => {
            read_keystore()?;
            if !input.terminal { return Err("the words are shown only in a real terminal".into()); }
            let mnemonic = zeroize::Zeroizing::new(open_keystore(&read_keystore()?, &input.ask("Keystore password: ", true)).map_err(String::from)?);
            show_mnemonic(&mnemonic.split(' ').collect::<Vec<_>>());
            input.ask("\n  When done, press Enter (the screen will be cleared): ", false);
            print!("\x1b[2J\x1b[3J\x1b[H");
        }
        // no password: what is asked for is in the file next to the keystore and on the chain
        "names-unfinished" => {
            let k = read_keystore()?;
            names::list(&keystore_path, &k, &node_, net.rules()?, net.signs()?, pick.get("as").map(String::as_str) == Some("json"), &|name, account, finish| name_command(&pick, name, account, finish))?;
        }
        "names" => {
            let l = name_terms(&read_keystore()?, &node_, &net)?;
            for (name, account_no, day) in &l {
                println!("{}.jj  (account {}){}{}", name, account_no, day.map(|g| format!("  {} days left", g)).unwrap_or_default(), if day.map(|g| g < 30).unwrap_or(false) { "  RENEW: about to expire; registering the name again extends it by one year" } else { "" });
            }
            if l.is_empty() { println!("You have no name yet. Type a name, enter your password, register it."); }
        }
        "bond" | "unbond" => {           // finality membership of a node: lock the network's bond for its identity, or ask for it back
            let h = node_identity()?;
            let kept = hand_over_first()?;
            let rules_r = net.rules()?;
            let next = tip_height(&node_)? + 1;
            let b = match crate::bond::BondRules::at(&Config::from_rules(rules_r, 0), next) {
                Some(b) => b,
                None => return Err(match rules_r["bondHeight"].as_i64().filter(|x| *x != 0) { Some(x) => format!("bonds start at height {} (next block: {})", x, next), None => "this network has no bonds".into() }),
            };
            let fee = network_fee(&mut input, &pick, rules_fee(rules_r))?;
            let network = net.signs()?;
            let number = number_of(&h.address, &kept)?;
            let sign = |seq| if command == "bond" { bond_tx(&h, fee, seq, network) } else { unbond_tx(&h, fee, seq, network) };
            let r = number.hand(|seq| give(&node_, "/tx", &json!({ "tx": sign(seq) })), |r| r.as_ref().is_ok_and(|v| v["sonuc"] == "seq"))?;
            drop(number);
            if !r["sonuc"].is_null() {
                return Err(format!("node rejected it: {}", match r["sonuc"].as_str().unwrap_or("") {
                    "balance" => format!("the identity {} needs {} JJ", write_address(&h.address).unwrap_or_default(), jj(fee + if command == "bond" { b.amount } else { 0 })),
                    "bond-exists" => "this identity already has a bond (locked or unbonding)".into(),
                    "bond-excluded" => "this identity was excluded by evidence of a voting offence; it can never bond".into(),
                    "no-bond" => "this identity has no bond".into(),
                    "bond-unbonding" => "this identity is already unbonding".into(),
                    _ => r["sonuc"].to_string(),
                }));
            }
            let me = write_address(&h.address).unwrap_or_default();
            if command == "bond" { println!("bond sent: {} JJ locked for {}  (fee {} JJ; in the next block). The node joins the members when its score is high enough.", jj(b.amount), me, jj(fee)); }
            else { println!("unbonding sent for {}  (fee {} JJ; in the next block). The bond returns to this address {} blocks later. Keep the node running and its vote log safe until then: evidence still slashes the bond.", me, jj(fee), b.unbond_blocks); }
        }
        "name-transfer" => {             // transfer a name to someone else: the expiry stays, a small fee is paid; site, mail and message address move to the new owner
            let raw_ = remaining.get(1).map(|x| x.trim().to_lowercase()).unwrap_or_default();
            let name_ = raw_.strip_suffix(".jj").unwrap_or(&raw_).to_string();
            read_keystore()?;
            if !is_name(&name_) || remaining.get(2).is_none() { return Err("usage: name-transfer <name> <to: name or jj1... address> [--account 0]".into()); }
            let k = get_json(&format!("{}/name/{}", node_, name_)).ok_or_else(unreachable_)?;
            let owner = k["sahip"].as_str().filter(|a| is_address(a)).ok_or_else(|| format!("{}.jj is not registered", name_))?.to_string();
            let rules_r = net.rules()?;
            if rules_r["transferHeight"].as_i64().unwrap_or(0) == 0 { return Err("this network has no name-transfer rule".into()); }
            let recipient = find_address(&remaining[2], &node_)?;
            let kept = hand_over_first()?;
            let (_, h) = unlock(&mut input)?;
            if owner != h.address { return Err(format!("{}.jj does not belong to this account (account {}); owner: {}", name_, no, short(&owner))); }
            if recipient == h.address { return Err("the name is already on this account".into()); }
            let fee = network_fee(&mut input, &pick, rules_fee(rules_r))?;
            let network = net.signs()?;
            let r = handed.send(&node_, network.unwrap_or(""), &h.address, &kept, &Default::default(), |seq| transfer_tx(&h, &name_, &recipient, fee, seq, network))?;
            if !r["sonuc"].is_null() { return Err(format!("node rejected it: {}", if r["sonuc"] == "kind" { format!("the name-transfer rule is not active yet (height {})", rules_r["transferHeight"].as_i64().unwrap_or(0)) } else { r["sonuc"].to_string() })); }
            println!("{}.jj transferred -> {}  (fee {} JJ; processed in the next block)", name_, short(&recipient), jj(fee));
        }
        "site-publish" => {         // publishes a folder (index.html + images, styles, code) or a single html file, signed by the wallet
            let path_ = remaining.get(1).map(PathBuf::from).filter(|y| y.exists()).ok_or("usage: site-publish <folder or html file>")?;
            read_keystore()?;
            let files = if path_.is_dir() { read_dir_(&path_)? } else { vec![("index.html".to_string(), std::fs::read(&path_).map_err(|e| e.to_string())?)] };
            let (_, h) = unlock(&mut input)?;
            let (number, total) = send_site(&node_, &h, files)?;
            println!("{}", site_live(!path_.is_dir(), number, total, &site_address(&node_, &h.address)));
        }
        "page-write" => {            // a page without knowing html: give a title and text, the wallet builds and publishes the page
            let (header, text_) = (remaining.get(1).cloned().unwrap_or_default(), remaining.get(2..).map(|l| l.join(" ")).unwrap_or_default());
            if header.is_empty() || text_.is_empty() { return Err("usage: page-write \"<title>\" \"<text>\"".into()); }
            let k = read_keystore()?;
            let address = k["adresler"][no as usize].as_str().unwrap_or("").to_string();
            let name = first_name(&node_, &address).map(|i| format!("{}.jj", i)).unwrap_or_else(|| short(&address));
            let paragraphs = text_.lines().map(|x| x.trim()).filter(|x| !x.is_empty()).map(|x| format!("  <p>{}</p>", html_escape(x))).collect::<Vec<_>>().join("\n");
            let html = format!("<!doctype html>\n<html lang=\"en\">\n<meta charset=\"utf-8\">\n<meta name=\"viewport\" content=\"width=device-width,initial-scale=1\">\n<title>{b}</title>\n<style>\n  html, body {{ margin: 0; min-height: 100%; background: #1A0D2E; color: #e9e4f5; font: 18px/1.7 system-ui, \"Segoe UI\", sans-serif; }}\n  main {{ max-width: 44rem; margin: 0 auto; padding: 14vh 1.5rem 4rem; }}\n  h1 {{ font-weight: 300; font-size: clamp(2rem, 5vw, 3.2rem); line-height: 1.15; margin: 0 0 1.4rem; }}\n  p {{ margin: 0 0 1.1rem; color: #d7d0e6; }}\n  .stripe {{ display: grid; grid-template-columns: repeat(4, 1fr); margin: 0 0 2.2rem; }}\n  .stripe i {{ height: 2px; }}\n  footer {{ margin-top: 3rem; color: #8d86a0; font-size: .85rem; }}\n</style>\n<main>\n  <div class=\"stripe\"><i style=\"background:#D97706\"></i><i style=\"background:#0D9488\"></i><i style=\"background:#16A34A\"></i><i style=\"background:#7C3AED\"></i></div>\n  <h1>{b}</h1>\n{p}\n  <footer>{a} · this page is not on a server; it lives on the nodes of the JJ network</footer>\n</main>\n</html>\n", b = html_escape(&header), p = paragraphs, a = html_escape(&name));
            let (_, h) = unlock(&mut input)?;
            send_site(&node_, &h, vec![("index.html".to_string(), html.into_bytes())])?;
            println!("Your page is live. Address: {}", site_address(&node_, &h.address));
        }
        "mine" => {                  // miner: starts a node inside this program; mined JJ goes to the keystore's address. No password needed.
            let k = read_keystore()?;
            let reward = k["adresler"][no as usize].as_str().ok_or("no such account in the keystore")?.to_string();
            let data_dir = pick.get("data").cloned().unwrap_or_else(|| keystore_path.parent().map(|p| p.join("zincir")).unwrap_or_default().to_string_lossy().to_string());
            println!("Mining starts. Reward address (account {}): {}\nChain data: {}\nPress Ctrl+C to stop.\n", no, write_address(&reward).unwrap_or_default(), data_dir);
            let mut o: HashMap<String, String> = pick.iter().filter(|(name, _)| !["keystore", "account", "node", "expect-network"].contains(&name.as_str())).map(|(a, d)| (a.clone(), d.clone())).collect();
            for (name, value) in [("port", "7801"), ("name", "miner")] { o.entry(name.into()).or_insert_with(|| value.into()); }
            // without peers it makes its own chain; with peers it joins theirs, and --block-time would make another one (rules.rs)
            if !o.contains_key("peers") && !o.contains_key("rules-hash") { for (name, value) in [("block-time", "60"), ("fee-height", "1")] { o.entry(name.into()).or_insert_with(|| value.into()); } }
            o.entry("mine".into()).or_insert_with(|| "1".into());          // also in a directory whose join.json says that the node does not mine
            o.insert("reward".into(), reward);
            o.insert("data".into(), data_dir);
            crate::node::run(o);
        }
        _ => return Err("commands: create · restore · mnemonic · address · resolve · balance · history · send · raise · send-again · swap-ask · swap-lock · swap-pay · swaps · offers · offer-post · offer-cancel · offer-take · name-register · names · names-unfinished · name-transfer · bond · unbond · mailbox-open · msg-send · msg-read · mail-send · mail-read · site-publish · page-write · mine".into()),
    }
    Ok(())
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn what_is_said_about_a_site() {
        assert_eq!(site_live(false, 1, 2049, "http://a.jj/"), "Your site is live (1 file, 3 KB). Address: http://a.jj/");
        assert_eq!(site_live(false, 2, 1024, "http://a.jj/"), "Your site is live (2 files, 1 KB). Address: http://a.jj/");
        assert_eq!(site_live(true, 1, 1024, "http://a.jj/"), "Your page is live. Address: http://a.jj/");
        assert_eq!(file_refused(1, "index.html", &json!("size")), "node rejected the file: \"size\"");
        assert_eq!(file_refused(3, "img/a.png", &json!("size")), "node rejected the file img/a.png: \"size\"");
    }
    /// 24 words, and the same words row by row as a sheet with four columns has them; taken as they stand in rows they are no valid words
    /// the words in rows of `n`, written down the columns
    fn columns(w: &[&str], n: usize) -> Vec<Vec<String>> { let rows = 24 / n; (0..rows).map(|r| (0..n).map(|c| w[c * rows + r].to_string()).collect()).collect() }
    fn text_of(rows: &[Vec<String>]) -> String { rows.iter().map(|r| r.join("   ")).collect::<Vec<_>>().join("\n") }
    fn fits(text: &str) -> bool { to_bytes_(&plain_words(text)).is_ok() }
    /// new words for which `good` holds
    fn words_where(good: impl Fn(&[&str]) -> bool) -> String { loop { let k = new_mnemonic(); if good(&k.split(' ').collect::<Vec<_>>()) { return k; } } }
    fn numbered(w: &[&str], form: impl Fn(usize, &str) -> String) -> String { w.iter().enumerate().map(|(i, x)| form(i + 1, x)).collect::<Vec<_>>().join("\n") }
    #[test]
    fn numbers_decide_alone() {
        // as the program shows them; read along the lines they fit as well
        let k = words_where(|w| fits(&text_of(&columns(w, 4))));
        let w: Vec<&str> = k.split(' ').collect();
        let sheet = |w: &[&str]| format!("\n{}\n", (0..6).map(|i| format!("  {}", sheet_line(w, i))).collect::<Vec<_>>().join("\n"));
        assert_eq!(mnemonic_from_file(&sheet(&w)), Ok(k.clone()));
        // by number they do not fit, along the lines they do: refused
        let along = words_where(|w| fits(&w.join(" ")) && !fits(&columns_back(w).join(" ")));
        let wrong: Vec<String> = columns_back(&along.split(' ').collect::<Vec<_>>());
        let wrong: Vec<&str> = wrong.iter().map(|x| x.as_str()).collect();
        assert!(fits(&text_of(&columns(&wrong, 4))));
        assert_eq!(mnemonic_from_file(&sheet(&wrong)), Err(NOT_TOGETHER.into()));
        // the usual ways to write a number, and in any order of the lines
        let forms: [fn(usize, &str) -> String; 9] = [|n, x| format!("{n}. {x}"), |n, x| format!("{n}) {x}"), |n, x| format!("{n}: {x}"), |n, x| format!("{n}- {x}"), |n, x| format!("#{n} {x}"), |n, x| format!("{n} {x}"), |n, x| format!("{n:02}.) {x}"), |n, x| format!("{n}\n{x}"), |n, x| format!("{n}\t{}\r", x.to_uppercase())];
        for f in forms {
            assert_eq!(mnemonic_from_file(&numbered(&w, f)), Ok(k.clone()), "{}", f(1, "word"));
            let turned: Vec<String> = (0..24).rev().map(|i| f(i + 1, w[i])).collect();
            assert_eq!(mnemonic_from_file(&turned.join("\n")), Ok(k.clone()), "{}", f(1, "word"));
        }
        let list = numbered(&w, |n, x| format!("{n}. {x}"));
        assert_eq!(mnemonic_from_file(&format!("{list}\n{list}\n")), Ok(k.clone()), "the same twice");
        assert_eq!(SIGNS.chars().count(), 15, "each has its trial here");
        for c in ".,;:()[]-#|\"\u{2013}\u{2014}\u{2022}".chars() {
            for file in [numbered(&w, |n, x| format!("{n} {c} {x}")), numbered(&w, |n, x| format!("{c}{n}{c}{x}{c}")), w.iter().map(|x| format!("{c} {x}")).collect::<Vec<_>>().join("\n")] { assert_eq!(mnemonic_from_file(&file), Ok(k.clone()), "{c:?}"); }
        }
        for c in ['*', '\u{200b}', '\u{ad}', '\u{2212}', '/', '1', 'x'] { assert_eq!(strange(&list.replace("\n7. ", &format!("\n7. {c}{c}{c}"))), 7, "{c:?}"); }
        // one number, two words
        let other = if w[6] == "zoo" { "zone" } else { "zoo" };
        for more in [format!("7. {other}"), numbered(&new_mnemonic().split(' ').collect::<Vec<_>>(), |n, x| format!("{n}. {x}"))] {
            assert!(mnemonic_from_file(&format!("{list}\n{more}")).unwrap_err().contains("before two different words"));
        }
        assert!(mnemonic_from_file(&format!("{list}\n7. {other}")).unwrap_err().contains("the number 7 "));
        // not all words have one, or a number stands elsewhere: behind its word, in a row above the words, in a block below them
        let numbers = |by: &str| (1..=24).map(|n| n.to_string()).collect::<Vec<_>>().join(by);
        for (file, n) in [(format!("{}\n{k}", numbers(" ")), 1), (list.replace(&format!("\n12. {}\n", w[11]), "\n12.\n"), 12), (format!("{list}\n24."), 24), (list.replace("\n7. ", "\n6-7 "), 6)] { assert!(mnemonic_from_file(&file).unwrap_err().starts_with(&format!("no word stands behind the number {n} in the file.")), "{n}"); }
        for file in [list.replace("\n7. ", "\n"), format!("{list}\nzoo"), numbered(&w, |n, x| format!("{x} {n}")), format!("{}\n{}", w.join("\n"), numbers("\n")), format!("1\n{k}")] { assert_eq!(mnemonic_from_file(&file), Err(NUMBER_ALL.into()), "{} lines", file.lines().count()); }
        assert!(mnemonic_from_file(&list.replace(&format!("\n7. {}\n", w[6]), "\n")).unwrap_err().contains("has the number 7."));
        // a misspelled word 12, and a line that would take its place
        let twelve = format!("\n12. {}\n", w[11]);
        for (file, line) in [(format!("{list}\n25. zoo"), 25), (list.replace(&twelve, "\n12. abandn\n") + "\n12 march", 12), (list.replace("\n7. ", "\n\u{2466} "), 7), (format!("12. March 2024\n{list}"), 1), (format!("{list}\n0. zoo"), 25)] { assert_eq!(strange(&file), line); }
    }
    /// the line of the file that is refused
    fn strange(file: &str) -> usize {
        let e = mnemonic_from_file(file).unwrap_err();
        assert!(!e.contains("abandn") && !e.contains("wallet:"), "the text is not shown");
        e.strip_prefix("line ").and_then(|e| e.strip_suffix(" of the file holds something that is neither a word of the list nor a number from 1 to 24. Take out titles, remarks and other signs (one may be invisible: type the line again), and look for a misspelled word")).unwrap_or_else(|| panic!("{e}")).parse().unwrap()
    }
    /// the words that give `w` when their sheet with four columns is read along the lines
    fn columns_back(w: &[&str]) -> Vec<String> { (0..24).map(|n| w[n % 6 * 4 + n / 6].to_string()).collect() }
    #[test]
    fn without_numbers_only_a_plain_order_is_taken() {
        let k = new_mnemonic();
        let w: Vec<&str> = k.split(' ').collect();
        let below = w.join("\n");
        for file in [k.clone(), below.clone(), format!("\u{feff}{}\r\n", w.join("\r\n\r\n")), k.to_uppercase(), w.join("\r"), w.join("\u{2028}"), w.join(", ")] { assert_eq!(mnemonic_from_file(&file), Ok(k.clone()), "{} lines", file.lines().count()); }
        // several words on several lines: refused, whichever order would fit
        for n in [2, 3, 4, 6, 8, 12] {
            let along: Vec<Vec<String>> = w.chunks(n).map(|c| c.iter().map(|x| x.to_string()).collect()).collect();
            for rows in [along, columns(&w, n)] { for end in ["\n", "\r\n", "\r", "\u{b}", "\u{c}", "\u{85}", "\u{2028}", "\u{2029}"] { assert_eq!(mnemonic_from_file(&text_of(&rows).replace('\n', end)), Err(NOT_PLAIN.into()), "{n} {end:?}"); } }
        }
        // it is not plain which are the 24
        let two = new_mnemonic();
        for file in [format!("secret\n{below}"), format!("{k}\n{two}"), format!("{k} {two}"), format!("{below}\n{}", two.replace(' ', "\n"))] { assert_eq!(mnemonic_from_file(&file), Err(TOO_MANY.into()), "{} lines", file.lines().count()); }
        for file in [String::new(), " \n".into(), w[1..].join("\n")] { assert_eq!(mnemonic_from_file(&file), Err(TOO_FEW.into()), "{} lines", file.lines().count()); }
        // nothing is left out in silence: a title, a label or a misspelled word on the line of the first of two phrases
        for (file, line) in [(format!("My wallet:\n{k}"), 1), (format!("words: {k}"), 1), (format!("JJ: {k}\n{two}"), 1), (format!("{}\n{two}", k.replacen(w[3], "abandn", 1)), 1), (format!("{k}\n{} abandn", two), 2), (format!("{}\r\n\r\nabandn", w.join("\r\n")), 26), (format!("{}\r\rabandn", w.join("\r")), 26), (format!("{k} *"), 1)] { assert_eq!(strange(&file), line); }
        // a misspelled word at one end and a word of the list at the other: 24 lines that fit, moved by one
        let moved = words_where(|w| w[0] == "secret" || w[23] == "phrase");
        let m: Vec<&str> = moved.split(' ').collect();
        let file = if m[0] == "secret" { format!("{}\nabandn", m.join("\n")) } else { format!("abandn\n{}", m.join("\n")) };
        assert_eq!(strange(&file), if m[0] == "secret" { 25 } else { 1 });
        let wrong = words_where(|w| w[0] != w[1] && !fits(&[&[w[1], w[0]], &w[2..]].concat().join(" ")));
        let w: Vec<&str> = wrong.split(' ').collect();
        assert_eq!(mnemonic_from_file(&[&[w[1], w[0]], &w[2..]].concat().join("\n")), Err(NOT_TOGETHER.into()));
    }
    /// settle_fee with a user who gives this answer: the result and the question that was put
    fn at_terminal(minimum: i64, chosen: Option<i64>, answer: &str) -> (Outcome<i64>, Option<String>) {
        let mut question = None;
        let r = settle_fee(minimum, chosen, Some(&mut |q| { question = Some(q.to_string()); answer.to_string() }));
        (r, question)
    }
    #[test]
    fn above_the_cap_only_a_typed_yes_pays() {
        for answer in ["", "y", "no", "yes please"] { assert!(at_terminal(FEE_CAP + 1, None, answer).0.is_err(), "{answer:?}"); }
        let (r, question) = at_terminal(2 * UNIT, None, "yes");
        assert_eq!(r, Ok(2 * UNIT));
        assert!(question.unwrap().contains("a fee of 2,00 JJ"), "the question names the fee");
        let (r, question) = at_terminal(2 * UNIT, Some(UNIT), "yes");
        assert_eq!(r, Ok(2 * UNIT));
        assert!(question.unwrap().contains("you chose 1,00 JJ"));
    }
    #[test]
    fn no_question_up_to_the_cap_or_for_a_chosen_fee_that_covers_the_minimum() {
        for (minimum, chosen, fee) in [(0, None, 0), (-5, None, 0), (FEE_CAP, None, FEE_CAP), (FEE_CAP, Some(1), FEE_CAP), (UNIT, Some(UNIT), UNIT), (UNIT, Some(3 * UNIT), 3 * UNIT)] {
            assert_eq!(at_terminal(minimum, chosen, "no"), (Ok(fee), None));
            assert_eq!(settle_fee(minimum, chosen, None), Ok(fee));
        }
    }
    #[test]
    fn an_agreed_fee_is_never_raised() {
        for (text, minimum, fee) in [("0.001", MIN_FEE, MIN_FEE), ("0,001", 0, MIN_FEE), ("0", 0, 0), ("0.00", 0, 0), ("2", UNIT, 2 * UNIT)] { assert_eq!(agreed_fee(text, minimum), Ok(fee), "{text}"); }
        for (text, minimum) in [("0.001", MIN_FEE + 1), ("0", 1), ("0.00", MIN_FEE)] { assert!(agreed_fee(text, minimum).unwrap_err().starts_with("the fee changed: "), "{text}"); }
        for text in ["", ".", "-1", "1e3", "0.000000001", "x"] { assert!(agreed_fee(text, 0).unwrap_err().starts_with("--fee-exact must be"), "{text}"); }
        let pick = HashMap::from([("fee".to_string(), "5".to_string()), ("fee-exact".to_string(), "0.001".to_string())]);
        assert!(network_fee(&mut Input { lines_: Some(vec![String::from("yes").into()]), terminal: true, quiet: false, room: None }, &pick, FEE_CAP).is_err(), "no question, no higher --fee");
    }
    #[test]
    fn the_amount_in_the_refusal_can_be_used_as_the_option() {
        for (unit, text) in [(50 * UNIT, "50"), (1234 * UNIT + UNIT / 2, "1234.5"), (FEE_CAP + 1, "0.01000001"), (0, "0")] { assert_eq!(plain_jj(unit), text); }
    }
    /// a node that answers from `at(number of /tip requests so far)`: (tip, commitment in the queue?); block "b" holds the commitment
    fn fake_node(at: fn(usize) -> (&'static str, bool)) -> String {
        use std::io::{Read, Write};
        let l = std::net::TcpListener::bind("127.0.0.1:0").unwrap();
        let address = format!("http://{}", l.local_addr().unwrap());
        std::thread::spawn(move || {
            let mut tips = 0;
            for c in l.incoming() {
                let mut c = c.unwrap();
                let (mut q, mut part) = (Vec::new(), [0u8; 2048]);
                while !q.windows(4).any(|w| w == b"\r\n\r\n") { match c.read(&mut part) { Ok(n) if n > 0 => q.extend_from_slice(&part[..n]), _ => break } }
                let path = String::from_utf8_lossy(&q).split(' ').nth(1).unwrap_or("").to_string();
                if path == "/tip" { tips += 1; }
                let (tip, queued) = at(tips);
                if tip == "silent" || tip == "tip only" && path != "/tip" || tip == "no block" && path.starts_with("/block/") || tip == "no queue" && path == "/pending" { continue; }
                if tip == "busy" { let _ = write!(c, "HTTP/1.1 429 Status\r\nConnection: close\r\n\r\n"); continue; }
                if tip == "opening" { let _ = write!(c, "HTTP/1.1 503 Status\r\nConnection: close\r\n\r\n{}", json!({ "hata": "opening" })); continue; }
                let height = match tip { "b" => 11, "c" => 12, "below" => -7, _ => 10 };
                let tip = if tip == "no queue" { "a" } else { tip };
                let body = match path.as_str() {
                    "/tip" if tip == "error" => Value::Null,
                    "/tip" => json!({ "tepe": tip, "yukseklik": height }),
                    "/pending" => if queued { json!([{ "imza": "mine" }]) } else { json!([]) },
                    "/block/c" => json!({ "yukseklik": 12, "onceki": "b", "txler": [] }),
                    "/block/b" => json!({ "yukseklik": 11, "onceki": "a", "txler": [{ "imza": "mine" }] }),
                    "/block/a" => json!({ "yukseklik": 10, "onceki": "0", "txler": [] }),
                    _ => Value::Null,
                }.to_string();
                let _ = write!(c, "HTTP/1.1 {}\r\nContent-Type: application/json\r\nContent-Length: {}\r\nConnection: close\r\n\r\n{}", if body == "null" { "404 Not Found" } else { "200 OK" }, body.len(), body);
            }
        });
        address
    }
    /// The end of the wait, with `at` as the node; one that has no end fails here, and not when the runner gives up
    fn waited(at: fn(usize) -> (&'static str, bool), patience: Patience) -> Outcome<()> { waited_for(1, at, patience) }
    fn waited_for(age: i64, at: fn(usize) -> (&'static str, bool), mut patience: Patience) -> Outcome<()> {
        let (done, end) = std::sync::mpsc::channel();
        std::thread::spawn(move || {
            let rules = Config::from_rules(&json!({ "params": [{ "height": 0, "values": { "nameCommitMinAge": age } }] }), 1);
            let _ = done.send(wait_for_commit(&fake_node(at), &|t| t["imza"] == "mine", &|_| {}, &rules, &mut patience));
        });
        end.recv_timeout(std::time::Duration::from_secs(60)).expect("the wait has no end")
    }
    /// A node of an earlier version still has names that are not in use: nothing goes to one, and none is shown as a name
    #[test]
    fn a_name_not_in_use_is_not_taken_from_the_node() {
        use std::io::{Read, Write};
        let l = std::net::TcpListener::bind("127.0.0.1:0").unwrap();
        let node_ = format!("http://{}", l.local_addr().unwrap());
        let (to, other) = (crate::services::Identity::new_().address, crate::services::Identity::new_().address);
        let (there, second) = (to.clone(), format!("/binds-by-address/{}", other));
        std::thread::spawn(move || for mut c in l.incoming().flatten() {
            let mut b = [0u8; 4096];
            let n = c.read(&mut b).unwrap_or(0);
            let path = String::from_utf8_lossy(&b[..n]).split(' ').nth(1).unwrap_or("").to_string();
            let v = match path.as_str() {
                p if p.starts_with("/bind/") => json!({ "adres": there, "durum": "dogrulandi", "dogrulama": 1 }),
                p if p.starts_with(&second) => json!(["ayse.eth"]),
                p if p.starts_with("/binds-by-address/") => json!(["ayse.sol"]),
                _ => json!([]),
            }.to_string();
            let _ = c.write_all(format!("HTTP/1.0 200 OK\r\nContent-Length: {}\r\n\r\n{}", v.len(), v).as_bytes());
        });
        assert_eq!(find_address("ayse.eth", &node_), Ok(to.clone()));
        for name in ["ayse.sol", " Ayse.SOL ", "ayse.kaia", "ayse.polygon", "ayse.x", "pay.ayse.eth", "pay.ayse.base.eth"] { let e = find_address(name, &node_).unwrap_err(); assert!(e.contains(&name.trim().to_lowercase()) && e.contains("Nothing was sent") && e.contains("not a name below it") == name.starts_with("pay."), "{e}"); }
        let until = std::time::Instant::now() + std::time::Duration::from_secs(20);
        assert_eq!(known_name(&node_, &other, until).as_deref(), Some("ayse.eth"));
        assert_eq!(known_name(&node_, &to, until), None);
    }
    /// no pause, and no time that a slow computer could reach
    fn patient() -> Patience { let long = std::time::Duration::from_secs(3600); Patience { pause: std::time::Duration::from_millis(1), silent: long, opening: long, all: long, refill: long, ..Patience::new() } }
    const LOST: &str = "neither pending nor in a recent block";
    #[test]
    fn a_commitment_mined_between_two_looks_is_not_lost() {
        // each round asks /tip twice. Round 1: the chain does not have it yet, the queue no longer; from round 2 on it is in a block
        assert_eq!(waited(|tips| if tips <= 2 { ("a", false) } else { ("b", false) }, patient()), Ok(()));
        // the rounds without it count only in a row: missing, missing, queued, missing, missing, mined
        assert_eq!(waited(|tips| match (tips + 1) / 2 { 3 => ("a", true), 0..=5 => ("a", false), _ => ("b", false) }, patient()), Ok(()));
        // a node that was never away: three looks are enough
        assert!(waited(|_| ("a", false), patient()).unwrap_err().contains(LOST));
    }
    #[test]
    fn a_node_that_says_nothing_between_the_two_steps_is_asked_again() {
        let ms = std::time::Duration::from_millis;
        // Looks without an answer count for nothing, also half answered ones, and the count starts anew: missing, missing, away, missing, missing, mined
        for away in [|tips| match tips { 1..=4 | 11..=14 => ("a", false), 5..=10 => ("silent", false), _ => ("b", false) }, |tips| match tips { 1..=4 | 11..=14 => ("a", false), 5..=10 => ("opening", false), _ => ("b", false) },
            |tips| match tips { 1..=4 | 11..=14 => ("a", false), 5..=10 => ("busy", false), _ => ("b", false) },
            |tips| match tips { 1..=4 | 15..=18 => ("a", false), 5..=14 => ("no block", false), _ => ("b", false) }, |tips| match tips { 1..=4 | 15..=18 => ("a", false), 5..=14 => ("no queue", false), _ => ("b", false) },
            |tips| match tips { 1..=4 | 15..=18 => ("a", false), 5..=14 => ("tip only", false), _ => ("b", false) }] {
            assert_eq!(waited(away, Patience { refill: ms(0), ..patient() }), Ok(()));
        }
        // that it waits is known although the chain says nothing
        assert_eq!(waited(|tips| if tips <= 20 { ("no block", true) } else { ("b", false) }, Patience { silent: ms(0), ..patient() }), Ok(()));
        // after it was away three looks are not enough: its queue may still be filling
        let back = |tips| match tips { 1 => ("silent", false), 2..=60 => ("a", false), _ => ("b", false) };
        assert_eq!(waited(back, patient()), Ok(()));
        assert!(waited(|tips| if tips == 1 { ("opening", false) } else { ("a", false) }, Patience { refill: ms(50), ..patient() }).unwrap_err().contains(LOST));
        // nor for one that was seen before, waiting or in a block: it can have started anew between two looks
        for at in [|tips| match tips { 1..=2 => ("a", true), 3..=60 => ("a", false), _ => ("c", false) }, |tips| match tips { 1..=2 => ("b", false), 3..=60 => ("a", false), _ => ("c", false) }] {
            assert_eq!(waited_for(2, at, patient()), Ok(()));
            assert!(waited_for(2, at, Patience { refill: ms(0), ..patient() }).unwrap_err().contains(LOST));
        }
        // Each kind has its own end, and is not taken for a node that has nothing
        for at in [|_| ("silent", false), |_| ("busy", false), |_| ("tip only", false), |_| ("no block", false), |_| ("no queue", false)] { let e = waited(at, Patience { silent: ms(20), ..patient() }).unwrap_err(); assert!(e.starts_with("cannot reach node"), "{e}"); }
        let e = waited(|_| ("opening", false), Patience { opening: ms(20), ..patient() }).unwrap_err();
        assert!(e.starts_with("the node is still opening"), "{e}");
        assert_eq!(waited(|tips| if tips < 20 { ("opening", false) } else { ("b", false) }, Patience { silent: ms(0), ..patient() }), Ok(()));
        // it answers in between, and so for ever: all the times together have an end
        for at in [|tips| if tips % 3 == 0 { ("silent", false) } else { ("a", true) }, |tips| if tips % 3 == 0 { ("opening", false) } else { ("a", true) }, |tips| if tips % 2 == 0 { ("silent", false) } else { ("opening", false) }] {
            assert!(!waited(at, Patience { all: ms(50), ..patient() }).unwrap_err().contains(LOST));
        }
        // an answer starts the time anew: this one was silent for longer than it may be, answers, and is silent once more
        let long_ago = std::time::Instant::now().checked_sub(ms(5000)).expect("this computer runs for longer than that");
        let old = || Patience { silent: ms(4000), opening: ms(4000), since: Some((Mute::Silent, long_ago)), ..patient() };
        assert!(!old().again(Mute::Silent) && old().again(Mute::Opening));
        let mut p = old();
        p.fresh();
        assert!(p.again(Mute::Silent) && p.needed());
        // the same in the wait: silent once, an answer that takes longer than the silence may last, and silent once more
        assert_eq!(waited(|tips| match tips { 1 | 4 => ("silent", false), 2..=3 => { std::thread::sleep(std::time::Duration::from_millis(300)); ("a", true) } _ => ("b", false) }, Patience { silent: ms(500), ..patient() }), Ok(()));
        // an answer that is wrong is an answer
        for at in [|_| ("error", false), |_| ("below", false)] { let e = waited(at, patient()).unwrap_err(); assert!(e.starts_with("cannot reach node"), "{e}"); }
        let p = Patience::new();
        assert_eq!([p.pause, p.silent, p.opening, p.all, p.refill].map(|d| d.as_secs()), [3, 30, 300, 600, 45], "README.md, \"Names that were begun\"");
    }
    /// The chain of a node that was away is the one of before for a while
    #[test]
    fn a_node_that_is_back_gets_the_time_to_move_on() {
        let ms = std::time::Duration::from_millis;
        let settled = |at: fn(usize) -> (&'static str, bool), mut p: Patience| {
            let (done, end) = std::sync::mpsc::channel();
            std::thread::spawn(move || { let t = std::time::Instant::now(); let r = p.settle(&fake_node(at)); let _ = done.send((r, t.elapsed())); });
            end.recv_timeout(std::time::Duration::from_secs(60)).expect("it has no end")
        };
        let back = || Patience { back: Some(std::time::Instant::now()), ..patient() };
        // until the chain has moved once, or its time is over
        assert_eq!(settled(|tips| if tips <= 20 { ("a", false) } else { ("b", false) }, back()).0, Ok(()));
        let (r, t) = settled(|_| ("a", false), Patience { refill: ms(400), ..back() });
        assert!(r.is_ok() && t >= ms(300), "{t:?}");
        // away once more: its time begins anew. For good: said so. Wrong: not waited for
        assert_eq!(settled(|tips| match tips { 1..=3 => ("a", false), 4..=6 => ("silent", false), 7..=20 => ("a", false), _ => ("b", false) }, back()).0, Ok(()));
        assert_eq!(settled(|_| ("silent", false), Patience { silent: ms(20), ..back() }).0, Err(()));
        assert_eq!(settled(|_| ("error", false), back()).0, Ok(()));
        // one that was not away, or is back for long, is not waited for
        assert_eq!(settled(|_| ("a", false), patient()).0, Ok(()));
        let mut p = patient();
        assert!(!p.just_back() && p.again(Mute::Silent) && !p.just_back());
        p.fresh();
        assert!(p.just_back());
        p.refill = ms(0);
        assert!(!p.just_back());
    }
    #[test]
    fn only_this_machine_gets_no_plain_http_warning() {
        for node in ["http://127.0.0.1:7801", "http://127.0.0.2:7801/", "http://localhost:7801", "http://LOCALHOST", "http://[::1]:7801"] { assert_eq!(plain_http_warning(node), None, "{node}"); }
        for node in ["http://192.168.1.5:7801", "http://node.example:7801", "http://127.0.0.1.example:7801", "http://localhost.example:7801", "http://127.0.0.1@node.example:7801", "http://[2001:db8::1]:7801", "http://0.0.0.0:7801"] { assert!(plain_http_warning(node).is_some(), "{node}"); }
    }
}
