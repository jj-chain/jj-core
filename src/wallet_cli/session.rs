//! A message session (`msg-room`; PROTOCOL.md, "A session"): messages are read and sent for an hour without the password being asked again. Two processes, so that the one that stays
//! never had a key that pays.
//!
//! The opener is a short run of the wallet program. It unlocks the keystore, lets the account sign the permission for a new random key, starts the room process, hands it that key and the
//! two mailbox secrets through a pipe of their own, and ends. The room process reads its lines from the input of the opener and answers on the output of the opener. It is given no
//! password, no words, no seed and no account key, and it does not know where the keystore is.
//!
//! It ends when the input closes, after 15 minutes without use, and after an hour at the latest.
use super::post::{out_of_reach, published, reading_lines, Names, Web, READ_AT_MOST};
use super::*;
use crate::services::random32;
use crate::messages::{clock_is_off, copy, deliver, fits, longest_text, read, Missing, Permission, Put, Reader, Relay, Signer, To};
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
/// A line that is longer than this is not looked at. No text that can be sent makes one as long, and a caller may send 256 KB
const LINE: usize = 300_000;
/// How long what is under way may still take when the input has closed
const LAST: Duration = Duration::from_secs(3);
/// What a program that asks waits for an answer is 90 seconds. Ten each are for the question which network it is, for the clock, and for a mailbox: the one of a recipient, or before a reading
/// the own one. The rest: the reading and its names, or the posting of a message and the looks whether it is held
const READING: Duration = Duration::from_secs(50);
const NAMES: Duration = Duration::from_secs(5);
const POSTING: Duration = Duration::from_secs(25);
const LOOKS: Duration = Duration::from_secs(35);
/// A session that ends waits so long for the answer to a message that was posted, and then so long for whoever reads its output
const POSTED: Duration = Duration::from_secs(90);
const UNREAD: Duration = Duration::from_secs(30);

// ---------------------------------------------------------------- the opener
/// Whoever starts something first: 1 the opener its room process, 2 the watch its answer that nothing came
static FIRST: AtomicU8 = AtomicU8::new(0);
/// The opener has an end of its own: a node that answers slowly must not keep the caller waiting, and nothing keeps a process that has the seed
pub(super) fn watch() {
    std::thread::spawn(|| {
        std::thread::sleep(OPEN);
        // whoever would have read it may be gone, and then the process ends all the same: `println!` would end only this thread
        if FIRST.compare_exchange(0, 2, Ordering::SeqCst, Ordering::SeqCst).is_ok() { let _ = writeln!(std::io::stdout(), "{}", json!({ "tamam": false, "hata": "dugum" })); std::process::exit(1); }
        // the start of the room process has its time too
        std::thread::sleep(START);
        std::process::exit(1);
    });
}
const START: Duration = Duration::from_secs(12);
/// Err: the code and the text. The seed and the account key are let go before anything is started. Where they were moved from they may still be in memory: this process ends within seconds
pub(super) fn open(node_: &str, network: &str, t: Zeroizing<[u8; 64]>, h: Account) -> Result<(), (&'static str, String)> {
    let own = post::open_mailbox(node_, &t[..], &h);
    let now = now_();
    // The hour of the permission would be another one, perhaps one that is still to come. Asked here, since nobody has if the node did not say which mailbox it has
    if own.clock_off || clock_is_off(&Web::new(node_), now) { return Err(("saat", post::send_error("saat", node_, ""))); }
    let record = record(node_, network, &t, &h, &own, &Zeroizing::new(random32()), now);
    drop((t, h, own));
    if FIRST.compare_exchange(0, 1, Ordering::SeqCst, Ordering::SeqCst).is_err() { std::thread::sleep(Duration::from_secs(5)); std::process::exit(1); }
    start(record.as_bytes()).map_err(|e| ("surec", format!("the room process could not be started: {}", e)))
}
/// All that the process that stays is given, four lines: what is no secret, the new key, and the mailbox secrets of this epoch and of the one before
fn record(node_: &str, network: &str, t: &[u8; 64], h: &Account, own: &post::Own, key: &Zeroizing<[u8; 32]>, now: i64) -> Zeroizing<String> {
    let (permission, epoch) = (Permission::give(h, &account_from_seed(**key), network, now), epoch_of(now, EPOCH_MS));
    let mut record = Zeroizing::new(String::with_capacity(4_096));
    record.push_str(&json!({ "dugum": node_, "ag": network, "adres": h.address, "izin": permission.record(), "donem": epoch, "kutu": own.state, "eksik": own.incomplete, "eskiAnahtar": own.older }).to_string());
    for secret in [key, &Zeroizing::new(derive_epoch_mailbox(t, h.no, epoch).0.to_bytes()), &Zeroizing::new(derive_epoch_mailbox(t, h.no, epoch - 1).0.to_bytes())] {
        record.push('\n');
        record.push_str(&Zeroizing::new(hex::encode(&secret[..])));
    }
    record
}
fn start(record: &[u8]) -> std::io::Result<()> {
    let (read_end, mut write_end) = std::io::pipe()?;
    let number = pass_on(&read_end)?;
    keep_own();
    command(number)?.spawn()?;
    drop(read_end);
    write_end.write_all(record)
}
fn command(number: usize) -> std::io::Result<std::process::Command> {
    let mut c = std::process::Command::new(std::env::current_exe()?);
    c.arg(ROOM).arg(number.to_string()).stderr(std::process::Stdio::null()).env_clear();
    // Windows needs it for the network and for random numbers; nothing else is handed on
    if let Some(v) = std::env::var_os("SystemRoot") { c.env("SystemRoot", v); }
    #[cfg(windows)]
    std::os::windows::process::CommandExt::creation_flags(&mut c, 0x0800_0000);        // CREATE_NO_WINDOW
    Ok(c)
}
/// What this process was given as input, output and error output stays here: the next one gets copies of the first two, and would have the originals beside them for as long as it lasts
#[cfg(windows)]
fn keep_own() {
    use std::os::windows::io::AsRawHandle;
    #[link(name = "kernel32")] extern "system" { fn SetHandleInformation(handle: *mut std::ffi::c_void, mask: u32, flags: u32) -> i32; }
    for h in [std::io::stdin().as_raw_handle(), std::io::stdout().as_raw_handle(), std::io::stderr().as_raw_handle()] { if !h.is_null() { unsafe { SetHandleInformation(h, 1, 0) }; } }
}
/// The room process does it itself (`close_others`)
#[cfg(unix)]
fn keep_own() {}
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
struct Given { node_: String, network: String, address: String, permission: Permission, key: Account, epochs: Vec<(i64, StaticSecret)>, state: &'static str, incomplete: bool, older: bool }
/// The descriptors that whoever called the opener left open. One of them could be the other end of the own input, and then this process would never see that it closes
#[cfg(unix)]
fn close_others(but: i32) {
    let open: Vec<i32> = std::fs::read_dir("/dev/fd").map(|l| l.flatten().filter_map(|e| e.file_name().to_str()?.parse().ok()).collect()).unwrap_or_else(|_| (3..1_024).collect());
    for n in open { if n > 2 && n != but { unsafe { libc::close(n) }; } }
}
fn given(number: &str) -> Option<Given> {
    let number: usize = number.parse().ok().filter(|n| *n > 2)?;
    #[cfg(unix)]
    close_others(number as i32);
    // this process was started with it, and nothing else in here uses that number
    #[cfg(windows)]
    let pipe: std::fs::File = unsafe { std::os::windows::io::FromRawHandle::from_raw_handle(number as *mut std::ffi::c_void) };
    #[cfg(unix)]
    let pipe: std::fs::File = unsafe { std::os::fd::FromRawFd::from_raw_fd(number as i32) };
    let mut record = Zeroizing::new(String::with_capacity(8_192));
    pipe.take(8_000).read_to_string(&mut record).ok()?;
    taken(&record)
}
/// The other side of `record`. None: anything is missing, or there is anything more
fn taken(record: &str) -> Option<Given> {
    const KEYS: [&str; 8] = ["dugum", "ag", "adres", "izin", "donem", "kutu", "eksik", "eskiAnahtar"];
    let mut lines = record.split('\n');
    let g = crate::strict::json(lines.next()?.as_bytes())?;
    if !g.as_object()?.keys().eq(KEYS) { return None; }
    let mut secret = || -> Option<Zeroizing<[u8; 32]>> { let mut b = Zeroizing::new([0u8; 32]); hex::decode_to_slice(lines.next()?, &mut b[..]).ok()?; Some(b) };
    let (key, this, last) = (secret()?, secret()?, secret()?);
    if lines.next().is_some() { return None; }
    let text = |k: &str| g[k].as_str().map(String::from);
    let epoch = full(g.get("donem"))?;
    Some(Given { node_: text("dugum")?, network: text("ag")?, address: text("adres")?, permission: Permission::read(&g["izin"])?, key: account_from_seed(*key), state: ["yeni", "eski", "yok", "bilinmiyor"].into_iter().find(|s| g["kutu"] == *s)?,
        incomplete: g["eksik"].as_bool()?, older: g["eskiAnahtar"].as_bool()?, epochs: vec![(epoch, StaticSecret::from(*this)), (epoch - 1, StaticSecret::from(*last))] })
}
impl Given {
    /// The own mailbox is public, so what the opener could not see, or what has changed since, can be looked at without another key
    fn look(&mut self) {
        let Ok(there) = published(&self.node_, &self.address) else { return };
        self.incomplete = false;
        let Some(p) = there else { self.state = "yok"; return };
        let at = self.epochs.iter().position(|(_, s)| mailbox_public_of(s) == p.to.mailbox);
        self.state = if at == Some(0) { "yeni" } else { "eski" };
        let now = now_();
        self.older |= out_of_reach(at.map(|i| self.epochs[i].0), &p, epoch_of(now, EPOCH_MS), now);
    }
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
/// `posting`: the number of a message that is on its way, and nothing has been said of it yet. `ending`: why the session is about to end
struct State { posting: Option<Value>, ending: Option<&'static str> }
/// `out`: whoever writes holds it. A caller that does not read holds up whoever writes, but neither the clock nor the end of the input: `times` and `state` are held for a moment only.
/// Whoever needs both takes `out` first
struct Shared { times: Mutex<Times>, state: Mutex<State>, out: Mutex<()>, said: Condvar, start: Instant }
fn held<T>(m: &Mutex<T>) -> MutexGuard<'_, T> { m.lock().unwrap_or_else(|e| e.into_inner()) }
impl Shared {
    fn new(from: i64, until: i64) -> Shared { Shared { times: Mutex::new(Times { from, until, used: from, used_ran: 0 }), state: Mutex::new(State { posting: None, ending: None }), out: Mutex::new(()), said: Condvar::new(), start: Instant::now() } }
    fn ran(&self) -> i64 { self.start.elapsed().as_millis() as i64 }
    /// A line has come, at this time by both clocks
    fn came(&self, line: &[u8], wall: i64, ran: i64) {
        if question(line).map_or(false, |v| shows_use(&v)) { let mut t = held(&self.times); (t.used, t.used_ran) = (wall, ran); }
    }
    /// One answer. Nobody ends the session while it is written
    fn say(&self, lines: &[String]) {
        let _out = held(&self.out);
        print(lines);
    }
    /// The first answer to a message: from here on the session may end
    fn say_sent(&self, line: Value) {
        let _out = held(&self.out);
        print(&[line.to_string()]);
        held(&self.state).posting = None;
        self.said.notify_all();
    }
    /// A message may go out, unless the session is about to end
    fn begin(&self, nr: &Value) -> bool { let mut state = held(&self.state); if state.ending.is_none() { state.posting = Some(nr.clone()); } state.ending.is_none() }
    /// What was posted gets its answer first
    fn end(&self, why: &'static str) -> ! {
        let (mut state, limit) = (held(&self.state), Instant::now() + POSTED);
        state.ending.get_or_insert(why);
        while let Some(left) = limit.checked_duration_since(Instant::now()).filter(|_| state.posting.is_some()) { state = self.said.wait_timeout(state, left).unwrap_or_else(|e| e.into_inner()).0; }
        drop(state);
        std::thread::spawn(|| { std::thread::sleep(UNREAD); std::process::exit(1) });
        let _out = held(&self.out);
        print(&held(&self.state).last_words());
        std::process::exit(0)
    }
}
impl State {
    /// A message that was posted and has no answer yet may have gone out. Every other one that has none did not
    fn last_words(&self) -> Vec<String> {
        self.posting.iter().map(|nr| json!({ "to": nr, "hata": "bilinmiyor" })).chain([json!({ "bitti": self.ending })]).map(|v| v.to_string()).collect()
    }
}
/// Whoever does not read any more is gone
fn print(lines: &[String]) {
    let mut out = std::io::stdout().lock();
    for l in lines { if writeln!(out, "{}", l).is_err() { std::process::exit(1); } }
    if out.flush().is_err() { std::process::exit(1); }
}
/// The node, for one message: it is posted only while the session lasts
struct Gate<'a> { web: Web<'a>, shared: &'a Shared, nr: &'a Value, late: Cell<bool> }
impl Relay for Gate<'_> {
    fn envelopes(&self, tag: &str) -> Result<Vec<Value>, Missing> { self.web.envelopes(tag) }
    fn put(&self, tag: &str, envelope: &Value) -> Put { if self.shared.begin(self.nr) { self.web.put(tag, envelope) } else { self.late.set(true); Put::NotSent } }
    fn clocks(&self) -> Vec<i64> { self.web.clocks() }
    fn within(&self, time: Duration) { self.web.within(time.min(LOOKS)) }
}

pub(super) fn room(number: &str) -> ! {
    let Some(mut g) = given(number) else { std::process::exit(1) };
    let until = g.permission.until;
    let shared: &'static Shared = Box::leak(Box::new(Shared::new(now_(), until)));
    let lines = listen(shared);
    std::thread::spawn(move || loop {
        std::thread::sleep(Duration::from_secs(1));
        let over = held(&shared.times).over(now_(), shared.ran());
        if let Some(why) = over { shared.end(why); }
    });
    shared.say(&[json!({ "tamam": true, "biter": until, "bosluk": IDLE, "enCok": longest_text(), "kutu": g.state, "adres": g.address, "eskiAnahtar": g.older }).to_string()]);
    for line in lines {
        let Some(mut line) = line else { shared.say(&[json!({ "to": null, "hata": "uzun", "enCok": longest_text() }).to_string()]); continue };
        let v = question(&line);
        line.zeroize();
        let Some(v) = v else { shared.say(&[json!({ "to": null, "hata": "kayit" }).to_string()]); continue };
        let to = &v["nr"];
        let failed = |code: &str| shared.say(&[json!({ "to": to, "hata": code }).to_string()]);
        match v["is"].as_str() {
            Some("burada") => shared.say(&[json!({ "to": to, "tamam": true }).to_string()]),
            Some("bitir") => shared.end("istek"),
            // the node may be another one by now, behind the same address
            Some("oku" | "gonder") => match Net::new(&g.node_, Some(&g.network)).and_then(|n| n.name().map(|_| ())) {
                Err(e) if e.starts_with("OTHER NETWORK") => shared.end("ag"),
                Err(_) => failed("dugum"),
                Ok(()) if v["is"] == "oku" => {
                    if g.incomplete || g.state != "yeni" { g.look(); }
                    let web = Web::new(&g.node_);
                    let now = now_();
                    let clock_off = clock_is_off(&web, now);
                    match read(&web, &Reader { address: &g.address, epochs: &g.epochs, others: &[], copies: true, network: &g.network }, now, READ_AT_MOST, READING) {
                        // the keys that the published manifest names are not known here, or the days are the wrong ones
                        Some(mut r) => { if g.incomplete || clock_off { r.cut_short(); } r.more |= g.older; shared.say(&reading_lines(r, &g.address, g.state, Some((to, g.older)), Names::new(&g.node_, NAMES))) }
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
    if !fits(text) { return Err("uzun"); }
    let own = &g.epochs[0].1;
    let to = if whom == g.address { RecipientBox { mailbox: mailbox_public_of(own), caps: OWN_CAPS.map(String::from).to_vec() } } else {
        match published(&g.node_, whom) { Ok(Some(p)) => p.to, Err(e) if e.starts_with("cannot reach") => return Err("dugum"), _ => return Err("kutu-yok") }
    };
    let (by, to) = (Signer { address: &g.address, key: &g.key, permission: Some(&g.permission), network: &g.network }, To { address: whom, mailbox: &to.mailbox, pads: to.pads(), permits: to.permits() });
    let gate = Gate { web: Web::new(&g.node_), shared, nr, late: Cell::new(false) };
    gate.within(POSTING);
    let sent = deliver(&gate, &by, &to, text, &now_).map_err(|c| if gate.late.get() { "bitti" } else { c })?;
    shared.say_sent(json!({ "to": nr, "tamam": true, "alici": whom, "zaman": sent.time }));
    let sent = copy(&gate.web, &by, own, &to, text, sent, &now_);
    shared.say(&[json!({ "to": nr, "kopya": sent.copy, "id": sent.id }).to_string()]);
    Ok(())
}
/// A line that has the form of a question
fn question(line: &[u8]) -> Option<Value> { crate::strict::json(line).filter(|v| full(v.get("nr")).is_some()) }
/// The user is there: only these two are written by somebody who does something. A window reads again and again by itself
fn shows_use(v: &Value) -> bool { v["is"] == "burada" || v["is"] == "gonder" }
/// Goes on to the end of the line. False: there is none, the input is closed
fn skip_line(input: &mut impl std::io::BufRead) -> bool {
    loop {
        let (used, end) = match input.fill_buf() { Ok([]) => return false, Ok(b) => b.iter().position(|c| *c == b'\n').map_or((b.len(), false), |i| (i + 1, true)), Err(e) if e.kind() == std::io::ErrorKind::Interrupted => continue, Err(_) => return false };
        input.consume(used);
        if end { return true; }
    }
}
/// The next line, Some(None) for one that is too long. None: the input is closed
fn next_line(input: &mut impl std::io::BufRead) -> Option<Option<Vec<u8>>> {
    let mut s = Vec::new();
    std::io::BufRead::read_until(&mut std::io::Read::take(&mut *input, LINE as u64), b'\n', &mut s).ok()?;
    if s.ends_with(b"\n") { return Some(Some(s)); }
    let long = s.len() == LINE;
    s.zeroize();
    (long && skip_line(input)).then_some(None)
}
/// Takes each line from the pipe at once: when it comes counts, not when its turn is. When the input closes this process ends, also if it waits for a node just then
fn listen(shared: &'static Shared) -> std::sync::mpsc::Receiver<Option<Vec<u8>>> {
    let (tx, rx) = std::sync::mpsc::channel();
    std::thread::spawn(move || {
        let mut input = std::io::BufReader::new(std::io::stdin());
        while let Some(line) = next_line(&mut input) {
            if let Some(l) = &line { shared.came(l, now_(), shared.ran()); }
            let _ = tx.send(line);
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
        let (s, nr) = (Shared::new(0, 1), json!(7));
        assert!(s.begin(&nr) && held(&s.state).posting == Some(json!(7)));
        // posted, and no answer when the time for that is over: it may have gone out, and that is said before the end
        held(&s.state).ending = Some("sure");
        assert_eq!(held(&s.state).last_words(), [r#"{"to":7,"hata":"bilinmiyor"}"#, r#"{"bitti":"sure"}"#]);
        held(&s.state).posting = None;
        assert_eq!(held(&s.state).last_words(), [r#"{"bitti":"sure"}"#]);
        assert!(!s.begin(&nr) && held(&s.state).posting.is_none());
        let gate = Gate { web: Web::new("http://127.0.0.1:1"), shared: &s, nr: &nr, late: Cell::new(false) };
        assert!(gate.put("", &Value::Null) == Put::NotSent && gate.late.get());
    }
    /// The process that stays has nothing that pays: what it is given is written down here in full
    #[test]
    fn what_is_handed_over() {
        let now = 700 * EPOCH_MS + 5;
        let t: [u8; 64] = std::array::from_fn(|i| i as u8 * 3 + 1);
        let (h, key) = (account(&t, 2), Zeroizing::new([9u8; 32]));
        let own = post::Own { ring: EpochKeyring::from_seed(&t, 2, now, EPOCH_MS, KEY_RETENTION_MS), old: derive_mailbox(&t, 2), state: "eski", incomplete: true, clock_off: false, older: true };
        let r = record("http://n:1", "jj-x", &t, &h, &own, &key, now);
        let secret = |epoch: i64| hex::encode(derive_epoch_mailbox(&t, 2, epoch).0.to_bytes());
        let l: Vec<&str> = r.split('\n').collect();
        let permission = Permission::give(&h, &account_from_seed(*key), "jj-x", now).record();
        assert_eq!(l[0], json!({ "dugum": "http://n:1", "ag": "jj-x", "adres": h.address, "izin": permission, "donem": 700, "kutu": "eski", "eksik": true, "eskiAnahtar": true }).to_string());
        assert_eq!(l[1..], [hex::encode(*key), secret(700), secret(699)]);
        // and by name, what must not be there
        for x in [hex::encode(&t[..32]), hex::encode(&t[32..]), hex::encode(derive_(&t, &path_(2)).unwrap()), hex::encode(own.old.0.to_bytes()), secret(698), secret(701)] { assert!(!r.contains(&x) && !r.contains(&x[..32])); }
        let g = taken(&r).unwrap();
        assert_eq!((&*g.node_, &*g.network, &g.address, g.permission.record(), &g.key.address, g.state, g.incomplete, g.older), ("http://n:1", "jj-x", &h.address, permission, &account_from_seed(*key).address, "eski", true, true));
        assert_eq!(g.epochs.iter().map(|(e, s)| (*e, hex::encode(s.to_bytes()))).collect::<Vec<_>>(), [(700, secret(700)), (699, secret(699))]);
        // one thing more, less or other than that is refused
        for other in [format!("{}\n{}", *r, hex::encode(&t[..32])), format!("{}\n", *r), l[..3].join("\n"), r.replacen("{", "{\"seed\":\"x\",", 1), r.replacen("\"eksik\":true,", "", 1), r.replacen("eksik", "eksix", 1), r.replacen("\"eksik\":true", "\"eksik\":1", 1), r.replacen("\"eski\"", "\"x\"", 1)] { assert!(other != *r && taken(&other).is_none(), "{other}"); }
        // the command line has the number of the pipe, and the environment nothing of ours
        let c = command(77).unwrap();
        assert!(c.get_args().eq([ROOM, "77"]) && c.get_envs().all(|(k, _)| k == "SystemRoot"));
    }
    #[test]
    fn which_lines_count_as_use() {
        for (l, reads, used) in [(r#"{"nr":1,"is":"burada"}"#, true, true), (r#"{"nr":1,"is":"gonder"}"#, true, true), (r#"{"nr":1,"is":"oku"}"#, true, false), (r#"{"nr":1,"is":"bitir"}"#, true, false), (r#"{"is":"burada"}"#, false, false), (r#"{"nr":1.5,"is":"burada"}"#, false, false), ("burada", false, false)] {
            let v = question(l.as_bytes());
            assert_eq!((v.is_some(), v.map_or(false, |v| shows_use(&v))), (reads, used), "{l}");
        }
    }
    #[test]
    fn use_puts_the_end_off() {
        let minute = 60_000;
        for (line, longer) in [(r#"{"nr":1,"is":"burada"}"#, true), (r#"{"nr":1,"is":"gonder"}"#, true), (r#"{"nr":1,"is":"oku"}"#, false), ("burada", false)] {
            let s = Shared::new(5, 60 * minute);
            s.came(line.as_bytes(), 5 + 14 * minute, 14 * minute);
            for (wall, ran) in [(16, 16), (28, 28)] { assert_eq!(held(&s.times).over(5 + wall * minute, ran * minute), if longer { None } else { Some("bos") }, "{line} {wall} {ran}"); }
            assert_eq!(held(&s.times).over(5 + 29 * minute, 29 * minute), Some("bos"));
        }
    }
    /// A line that is too long, or no text, is a line all the same: only a closed input is an end
    #[test]
    fn the_input_line_by_line() {
        let long = |n: usize| [vec![b'x'; n - 1], b"\n".to_vec()].concat();
        let all = [b"a\n\xff\n\n".to_vec(), long(LINE), long(LINE + 1), long(3 * LINE), b"b\nbroken off".to_vec()].concat();
        let mut input = std::io::BufReader::new(&all[..]);
        let got: Vec<Option<usize>> = std::iter::from_fn(|| next_line(&mut input)).map(|l| l.map(|l| l.len())).collect();
        assert_eq!(got, [Some(2), Some(2), Some(1), Some(LINE), None, None, Some(2)]);
        assert!(next_line(&mut std::io::BufReader::new(&vec![b'x'; LINE + 5][..])).is_none(), "too long, and closed in the middle");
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
