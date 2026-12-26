//! A message session (`msg-room`; PROTOCOL.md, "A session"): messages are read and sent for an hour without the password being asked again. Two processes, so that the one that stays
//! never had a key that pays.
//!
//! The opener is a short run of the wallet program. It unlocks the keystore, lets the account sign the permission for a new random key, starts the room process, hands it that key and the
//! two mailbox secrets through a pipe of their own, and ends. The room process reads its lines from the input of the opener and answers on the output of the opener. It is given no
//! password, no words, no seed and no account key, and it does not know where the keystore is.
//!
//! It ends when the input closes, after 15 minutes without use, and after an hour at the latest.
use super::post::{published, reading_lines, Names, Web, READ_AT_MOST};
use super::*;
use crate::services::random32;
use crate::messages::{copy, deliver, longest_text, read, Missing, Permission, Put, Reader, Relay, Signer, To};
use std::cell::Cell;
use std::sync::atomic::{AtomicU8, Ordering};
use std::sync::{Condvar, Mutex, MutexGuard};
use std::time::{Duration, Instant};
use x25519_dalek::StaticSecret;
use zeroize::{Zeroize, Zeroizing};

/// The room process: `<ROOM> <number of its pipe>`. Only the opener starts it
pub(super) const ROOM: &str = "msg-room-process";
/// Without `burada` or `gonder` for so long the session ends
const IDLE: i64 = 15 * 60_000;
/// The opener gives up after this. With the start of the room process the first answer is there within 75 seconds, or none comes
const OPEN: Duration = Duration::from_secs(60);
/// A line is no longer than this: the longest text, written in JSON as long as that can be, and the rest
const LINE: usize = 100_000;
/// How long what is under way may still take when the input has closed
const LAST: Duration = Duration::from_secs(3);
/// What a program that asks waits for an answer is 90 seconds. Ten are for the question which network it is, and ten for the mailbox of a recipient or for the clock. The rest: the reading
/// and its names, or the posting of a message and the looks whether it is held
const READING: Duration = Duration::from_secs(60);
const NAMES: Duration = Duration::from_secs(5);
const POSTING: Duration = Duration::from_secs(25);
const LOOKS: Duration = Duration::from_secs(40);

// ---------------------------------------------------------------- the opener
/// Whoever starts something first: 1 the opener its room process, 2 the watch its answer that nothing came
static FIRST: AtomicU8 = AtomicU8::new(0);
/// The opener has an end of its own: a node that answers slowly must not keep the caller waiting
pub(super) fn watch() {
    std::thread::spawn(|| {
        std::thread::sleep(OPEN);
        if FIRST.compare_exchange(0, 2, Ordering::SeqCst, Ordering::SeqCst).is_ok() { println!("{}", json!({ "tamam": false, "hata": "dugum" })); std::process::exit(1); }
    });
}
/// Err: the code and the text
pub(super) fn open(node_: &str, network: &str, t: &[u8; 64], h: &Account) -> Result<(), (&'static str, String)> {
    let post::Own { state, incomplete, .. } = post::open_mailbox(node_, t, h);
    let now = now_();
    let epoch = epoch_of(now, EPOCH_MS);
    let own = Zeroizing::new(random32());
    let key = account_from_seed(*own);
    let permission = Permission::give(h, &key, network, now);
    // four lines: what is no secret, the key, and the mailbox secrets of this epoch and of the one before
    let mut record = Zeroizing::new(String::with_capacity(4_096));
    record.push_str(&json!({ "dugum": node_, "ag": network, "adres": h.address, "izin": permission.record(), "donem": epoch, "kutu": state, "eksik": incomplete }).to_string());
    for secret in [&own, &Zeroizing::new(derive_epoch_mailbox(t, h.no, epoch).0.to_bytes()), &Zeroizing::new(derive_epoch_mailbox(t, h.no, epoch - 1).0.to_bytes())] {
        record.push('\n');
        record.push_str(&Zeroizing::new(hex::encode(&secret[..])));
    }
    if FIRST.compare_exchange(0, 1, Ordering::SeqCst, Ordering::SeqCst).is_err() { loop { std::thread::park(); } }
    start(record.as_bytes()).map_err(|e| ("surec", format!("the room process could not be started: {}", e)))
}
fn start(record: &[u8]) -> std::io::Result<()> {
    use std::process::{Command, Stdio};
    let (read_end, mut write_end) = std::io::pipe()?;
    let number = pass_on(&read_end)?;
    let mut c = Command::new(std::env::current_exe()?);
    c.arg(ROOM).arg(number.to_string()).stderr(Stdio::null()).env_clear();
    // Windows needs it for the network and for random numbers; nothing else is handed on
    if let Some(v) = std::env::var_os("SystemRoot") { c.env("SystemRoot", v); }
    #[cfg(windows)]
    std::os::windows::process::CommandExt::creation_flags(&mut c, 0x0800_0000);        // CREATE_NO_WINDOW
    c.spawn()?;
    drop(read_end);
    write_end.write_all(record)
}
/// Lets the next program that is started have this end of the pipe; the other end stays here. Its number is what the program is told
#[cfg(windows)]
fn pass_on(end: &std::io::PipeReader) -> std::io::Result<usize> {
    #[link(name = "kernel32")] extern "system" { fn SetHandleInformation(handle: *mut std::ffi::c_void, mask: u32, flags: u32) -> i32; }
    let handle = std::os::windows::io::AsRawHandle::as_raw_handle(end);
    if unsafe { SetHandleInformation(handle, 1, 1) } == 0 { return Err(std::io::Error::last_os_error()); }         // HANDLE_FLAG_INHERIT
    Ok(handle as usize)
}
#[cfg(unix)]
fn pass_on(end: &std::io::PipeReader) -> std::io::Result<usize> {
    let number = std::os::fd::AsRawFd::as_raw_fd(end);
    if unsafe { libc::fcntl(number, libc::F_SETFD, 0) } != 0 { return Err(std::io::Error::last_os_error()); }
    Ok(number as usize)
}

// ---------------------------------------------------------------- the room process
/// What the opener handed over
struct Given { node_: String, network: String, address: String, permission: Permission, key: Account, epochs: Vec<(i64, StaticSecret)>, state: String, incomplete: bool }
fn given(number: &str) -> Option<Given> {
    let number: usize = number.parse().ok().filter(|n| *n > 2)?;
    // this process was started with it, and nothing else in here uses that number
    #[cfg(windows)]
    let pipe: std::fs::File = unsafe { std::os::windows::io::FromRawHandle::from_raw_handle(number as *mut std::ffi::c_void) };
    #[cfg(unix)]
    let pipe: std::fs::File = unsafe { std::os::fd::FromRawFd::from_raw_fd(number as i32) };
    let mut record = Zeroizing::new(String::with_capacity(8_192));
    pipe.take(8_000).read_to_string(&mut record).ok()?;
    let mut lines = record.lines();
    let g = crate::strict::json(lines.next()?.as_bytes())?;
    let mut secret = || -> Option<Zeroizing<[u8; 32]>> { let mut b = Zeroizing::new([0u8; 32]); hex::decode_to_slice(lines.next()?, &mut b[..]).ok()?; Some(b) };
    let (key, this, last) = (secret()?, secret()?, secret()?);
    let text = |k: &str| g[k].as_str().map(String::from);
    let epoch = full(g.get("donem"))?;
    Some(Given { node_: text("dugum")?, network: text("ag")?, address: text("adres")?, permission: Permission::read(&g["izin"])?, key: account_from_seed(*key), state: text("kutu")?, incomplete: g["eksik"] == true,
        epochs: vec![(epoch, StaticSecret::from(*this)), (epoch - 1, StaticSecret::from(*last))] })
}

/// When a session ends by itself. Two clocks: the one on the wall may be set, and the other may stand still while the computer sleeps. Whichever is first counts.
/// `ran`: how long the session has lasted by the other one
struct Times { from: i64, until: i64, used: i64, used_ran: i64 }
impl Times {
    fn over(&self, wall: i64, ran: i64) -> Option<&'static str> {
        // the clock was set back: what is signed now would bear a time that was before
        if wall + 60_000 < self.from + ran { return Some("saat"); }
        if wall >= self.until || ran >= self.until - self.from { return Some("sure"); }
        (wall - self.used >= IDLE || ran - self.used_ran >= IDLE).then_some("bos")
    }
}
/// `posting`: a message is on its way, and nothing has been said of it yet. `ending`: why the session is about to end
struct State { times: Times, posting: bool, ending: Option<&'static str> }
struct Shared { state: Mutex<State>, said: Condvar, start: Instant }
impl Shared {
    fn state(&self) -> MutexGuard<'_, State> { self.state.lock().unwrap_or_else(|e| e.into_inner()) }
    fn ran(&self) -> i64 { self.start.elapsed().as_millis() as i64 }
    /// One answer. Nobody ends the session while it is written
    fn say(&self, lines: &[String]) {
        let _state = self.state();
        print(lines);
    }
    /// The first answer to a message: from here on the session may end
    fn say_sent(&self, line: Value) {
        let mut state = self.state();
        print(&[line.to_string()]);
        state.posting = false;
        self.said.notify_all();
    }
    /// A message may go out, unless the session is about to end
    fn begin(&self) -> bool { let mut state = self.state(); state.posting = state.ending.is_none(); state.posting }
    /// What was posted gets its answer first, for as long as a line may take
    fn end(&self, why: &'static str) -> ! {
        let (mut state, limit) = (self.state(), Instant::now() + Duration::from_secs(90));
        state.ending.get_or_insert(why);
        while let Some(left) = limit.checked_duration_since(Instant::now()).filter(|_| state.posting) { state = self.said.wait_timeout(state, left).unwrap_or_else(|e| e.into_inner()).0; }
        print(&[json!({ "bitti": state.ending }).to_string()]);
        std::process::exit(0)
    }
}
/// Whoever does not read any more is gone
fn print(lines: &[String]) {
    let mut out = std::io::stdout().lock();
    for l in lines { if writeln!(out, "{}", l).is_err() { std::process::exit(1); } }
    if out.flush().is_err() { std::process::exit(1); }
}
/// The node, for one message: it is posted only while the session lasts
struct Gate<'a> { web: Web<'a>, shared: &'a Shared, late: Cell<bool> }
impl Relay for Gate<'_> {
    fn envelopes(&self, tag: &str) -> Result<Vec<Value>, Missing> { self.web.envelopes(tag) }
    fn put(&self, tag: &str, envelope: &Value) -> Put { if self.shared.begin() { self.web.put(tag, envelope) } else { self.late.set(true); Put::NotSent } }
    fn clocks(&self) -> Vec<i64> { self.web.clocks() }
    fn within(&self, time: Duration) { self.web.within(time.min(LOOKS)) }
}

pub(super) fn room(number: &str) -> ! {
    let Some(g) = given(number) else { std::process::exit(1) };
    let (now, until) = (now_(), g.permission.until);
    let shared: &'static Shared = Box::leak(Box::new(Shared { state: Mutex::new(State { times: Times { from: now, until, used: now, used_ran: 0 }, posting: false, ending: None }), said: Condvar::new(), start: Instant::now() }));
    let lines = listen(shared);
    std::thread::spawn(move || loop {
        std::thread::sleep(Duration::from_secs(1));
        let over = { let state = shared.state(); state.times.over(now_(), shared.ran()) };
        if let Some(why) = over { shared.end(why); }
    });
    // whoever does not read the answers holds up the rest of this process, but not this
    std::thread::spawn(move || loop {
        std::thread::sleep(Duration::from_secs(1));
        if now_() > until + 120_000 || shared.ran() > until - now + 120_000 { std::process::exit(1); }
    });
    shared.say(&[json!({ "tamam": true, "biter": until, "bosluk": IDLE, "enCok": longest_text(), "kutu": g.state, "adres": g.address }).to_string()]);
    for mut line in lines {
        let v = crate::strict::json(line.as_bytes()).filter(|v| full(v.get("nr")).is_some());
        line.zeroize();
        let Some(v) = v else { shared.say(&[json!({ "to": null, "hata": "kayit" }).to_string()]); continue };
        let to = &v["nr"];
        let failed = |code: &str| shared.say(&[json!({ "to": to, "hata": code }).to_string()]);
        match v["is"].as_str() {
            Some("burada") => shared.say(&[json!({ "to": to, "tamam": true }).to_string()]),
            Some("bitir") => shared.end("istek"),
            // the node may be another one by now, behind the same address
            Some("oku" | "gonder") => match Net::new(&g.node_, Some(&if g.network.is_empty() { net::UNNAMED.into() } else { g.network.clone() })).and_then(|n| n.name().map(|_| ())) {
                Err(e) if e.starts_with("OTHER NETWORK") => shared.end("ag"),
                Err(_) => failed("dugum"),
                Ok(()) if v["is"] == "oku" => {
                    let web = Web::new(&g.node_);
                    let now = now_();
                    let clock_off = crate::messages::clock_is_off(&web, now);
                    match read(&web, &Reader { address: &g.address, epochs: &g.epochs, others: &[], copies: true, network: &g.network }, now, READ_AT_MOST, READING) {
                        // the keys that the published manifest names are not known here, or the days are the wrong ones
                        Some(mut r) => { if g.incomplete || clock_off { r.cut_short(); } shared.say(&reading_lines(r, &g.address, &g.state, Some(to), Names::new(&g.node_, NAMES))) }
                        None => failed("dugum"),
                    }
                }
                Ok(()) => if let Err(code) = send(&g, shared, to, v["kime"].as_str().unwrap_or(""), v["metin"].as_str().unwrap_or("")) {
                    let mut o = json!({ "to": to, "hata": code });
                    if code == "uzun" { o["enCok"] = json!(longest_text()); }
                    shared.say_sent(o);
                },
            },
            _ => failed("kayit"),
        }
    }
    std::process::exit(0)
}
/// Two answers: that the node holds the message, and what became of the copy
fn send(g: &Given, shared: &Shared, nr: &Value, whom: &str, text: &str) -> Result<(), &'static str> {
    if !is_address(whom) || text.is_empty() { return Err("adres"); }
    let own = &g.epochs[0].1;
    let to = if whom == g.address { RecipientBox { mailbox: mailbox_public_of(own), caps: OWN_CAPS.map(String::from).to_vec() } } else {
        match published(&g.node_, whom) { Ok(Some(p)) => p.to, Err(e) if e.starts_with("cannot reach") => return Err("dugum"), _ => return Err("kutu-yok") }
    };
    let (by, to) = (Signer { address: &g.address, key: &g.key, permission: Some(&g.permission), network: &g.network }, To { address: whom, mailbox: &to.mailbox, pads: to.pads(), permits: to.permits() });
    let gate = Gate { web: Web::new(&g.node_), shared, late: Cell::new(false) };
    gate.within(POSTING);
    let sent = deliver(&gate, &by, &to, text, &now_).map_err(|c| if gate.late.get() { "bitti" } else { c })?;
    shared.say_sent(json!({ "to": nr, "tamam": true, "alici": whom, "zaman": sent.time }));
    let sent = copy(&gate.web, &by, own, &to, text, sent, &now_);
    shared.say(&[json!({ "to": nr, "kopya": sent.copy, "id": sent.id }).to_string()]);
    Ok(())
}
/// Takes each line from the pipe at once: when it comes counts, not when its turn is. When the input closes this process ends, also if it waits for a node just then
fn listen(shared: &'static Shared) -> std::sync::mpsc::Receiver<String> {
    let (tx, rx) = std::sync::mpsc::channel();
    std::thread::spawn(move || {
        let mut input = std::io::BufReader::new(std::io::stdin());
        loop {
            let mut s = String::new();
            match std::io::BufRead::read_line(&mut std::io::Read::take(&mut input, LINE as u64), &mut s) { Ok(n) if n > 0 && s.ends_with('\n') => {} _ => break }
            if crate::strict::json(s.as_bytes()).map_or(false, |v| v["is"] == "burada" || v["is"] == "gonder") { let ran = shared.ran(); let mut state = shared.state(); (state.times.used, state.times.used_ran) = (now_(), ran); }
            let _ = tx.send(s);
        }
        drop(tx);
        std::thread::sleep(LAST);
        std::process::exit(0);
    });
    rx
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn whichever_clock_is_first_ends_it() {
        let (hour, from) = (3_600_000, 1_800_000_000_000);
        let t = |used: i64| Times { from, until: from + hour, used: from + used, used_ran: used };
        for (used, wall, ran, why) in [
            (0, 0, 0, None), (0, IDLE - 1, IDLE - 1, None), (0, IDLE, IDLE - 1, Some("bos")), (0, IDLE - 1, IDLE, Some("bos")), (IDLE, IDLE + 5, IDLE + 5, None),
            (hour - 9, hour - 1, hour - 1, None), (hour - 9, hour, hour - 1, Some("sure")), (hour - 9, hour - 1, hour, Some("sure")),
            // the computer slept: the clock on the wall went on
            (0, 9 * hour, 5, Some("sure")),
            (5, 0, 60_000, None), (5, 0, 60_001, Some("saat")), (5, -hour, 5, Some("saat")),
        ] { assert_eq!(t(used).over(from + wall, ran), why, "{used} {wall} {ran}"); }
    }
    #[test]
    fn nothing_goes_out_when_the_session_is_about_to_end() {
        let s = Shared { state: Mutex::new(State { times: Times { from: 0, until: 1, used: 0, used_ran: 0 }, posting: false, ending: None }), said: Condvar::new(), start: Instant::now() };
        assert!(s.begin() && s.state().posting);
        s.state().ending = Some("sure");
        assert!(!s.begin() && !s.state().posting);
        let gate = Gate { web: Web::new("http://127.0.0.1:1"), shared: &s, late: Cell::new(false) };
        assert!(gate.put("", &Value::Null) == Put::NotSent && gate.late.get());
    }
    /// The room process gets the end that is read from, and only that
    #[cfg(windows)]
    #[test]
    fn one_end_of_the_pipe_is_passed_on() {
        #[link(name = "kernel32")] extern "system" { fn GetHandleInformation(handle: *mut std::ffi::c_void, flags: *mut u32) -> i32; }
        let passes = |h: &dyn std::os::windows::io::AsRawHandle| { let mut f = 9; assert!(unsafe { GetHandleInformation(h.as_raw_handle(), &mut f) } != 0); f & 1 };
        let (r, w) = std::io::pipe().unwrap();
        assert_eq!((passes(&r), passes(&w)), (0, 0));
        pass_on(&r).unwrap();
        assert_eq!((passes(&r), passes(&w)), (1, 0));
    }
}
