// A node that is asked to end by the system (SIGTERM, Ctrl+C) ends by itself, between two writes, also while it mines and is asked by many at once. In a container
// that is the only polite way to stop it: the first process there gets the signal only if the program has a handler for it (`man 7 pid_namespaces`), so "it ends
// with an exit code of its own, and is not ended by the signal" is what is looked at here. Unix only.
// Run: cargo test --release --test ending   (about 40 s)
#![cfg(unix)]
use std::io::{Read, Write};
use std::net::{TcpListener, TcpStream};
use std::os::unix::process::ExitStatusExt;
use std::path::{Path, PathBuf};
use std::process::{Child, Command, ExitStatus, Stdio};
use std::sync::{atomic::{AtomicBool, AtomicUsize, Ordering::SeqCst}, Arc};
use std::time::{Duration, Instant};

struct Run { p: Child, said: PathBuf }
impl Drop for Run { fn drop(&mut self) { let _ = self.p.kill(); let _ = self.p.wait(); } }
impl Run {
    fn new(dir: &Path, args: &[&str]) -> Run {
        let said = dir.join("said.txt");
        let out = std::fs::File::create(&said).unwrap();
        Run { p: Command::new(env!("CARGO_BIN_EXE_jjnet")).args(args).env("XDG_STATE_HOME", dir).stdin(Stdio::null()).stdout(out.try_clone().unwrap()).stderr(out).spawn().unwrap(), said }
    }
    fn said(&self) -> String { std::fs::read_to_string(&self.said).unwrap_or_default() }
    fn until(&mut self, what: &str) {
        let t = Instant::now();
        while !self.said().contains(what) {
            assert!(self.p.try_wait().unwrap().is_none() && t.elapsed() < Duration::from_secs(60), "{what:?} does not come:\n{}", self.said());
            std::thread::sleep(Duration::from_millis(50));
        }
    }
    /// how it ended, and after what time
    fn asked(&mut self, signal: i32) -> (ExitStatus, Duration) {
        assert_eq!(unsafe { libc::kill(self.p.id() as i32, signal) }, 0);
        let t = Instant::now();
        loop {
            if let Some(s) = self.p.try_wait().unwrap() { return (s, t.elapsed()); }
            assert!(t.elapsed() < Duration::from_secs(20), "it still runs 20 s after the signal {signal}:\n{}", self.said());
            std::thread::sleep(Duration::from_millis(10));
        }
    }
}
fn folder(name: &str) -> PathBuf {
    let d = std::env::temp_dir().join(format!("jj-ending-{}-{}", name, std::process::id()));
    let _ = std::fs::remove_dir_all(&d);
    std::fs::create_dir_all(&d).unwrap();
    d
}
/// a port that is free, and the one ten above it (the gateway) too; below the range from which the system takes ports for connections
fn port() -> u16 { (22_000 + (std::process::id() % 150) as u16 * 13..).step_by(13).find(|p| [*p, p + 10].iter().all(|p| TcpListener::bind(("127.0.0.1", *p)).is_ok())).unwrap() }
/// whether the node answered
fn get(port: u16, path: &str) -> bool {
    let ask = || -> std::io::Result<bool> {
        let mut s = TcpStream::connect(("127.0.0.1", port))?;
        s.set_read_timeout(Some(Duration::from_secs(5)))?;
        s.write_all(format!("GET {path} HTTP/1.1\r\nHost: 127.0.0.1:{port}\r\nConnection: close\r\n\r\n").as_bytes())?;
        let mut head = [0u8; 12];
        s.read_exact(&mut head)?;
        Ok(&head == b"HTTP/1.1 200")
    };
    ask().unwrap_or(false)
}

#[test]
fn a_node_that_mines_and_is_busy_ends_when_the_system_asks_and_its_files_are_whole() {
    let (dir, port) = (folder("node"), port());
    let (data, number) = (dir.join("d"), port.to_string());
    let mut longest = Duration::ZERO;
    for signal in [libc::SIGTERM, libc::SIGINT, libc::SIGTERM, libc::SIGTERM, libc::SIGTERM, libc::SIGTERM] {
        let mut n = Run::new(&dir, &["node", "--difficulty", "8", "--discovery", "0", "--block-time", "1", "--network", "ending-test", "--mining-thread", "1", "--port", &number, "--data", data.to_str().unwrap()]);
        n.until(" ready ");
        n.until("mined block");
        assert!(!n.said().contains("CHAIN FILE"), "the file of the run before is not whole:\n{}", n.said());
        // eight callers, each with the next question as soon as it has an answer
        let (over, answers) = (Arc::new(AtomicBool::new(false)), Arc::new(AtomicUsize::new(0)));
        let callers: Vec<_> = (0..8).map(|_| { let (over, answers) = (over.clone(), answers.clone()); std::thread::spawn(move || while !over.load(SeqCst) { if get(port, "/status") { answers.fetch_add(1, SeqCst); } else { std::thread::sleep(Duration::from_millis(5)); } }) }).collect();
        std::thread::sleep(Duration::from_secs(2));
        let (how, after) = n.asked(signal);
        over.store(true, SeqCst);
        for c in callers { c.join().unwrap(); }
        assert!(answers.load(SeqCst) > 100, "the node was not busy: {answers:?} answers in 2 s");
        assert_eq!((how.code(), how.signal()), (Some(0), None), "{}", n.said());
        assert!(n.said().contains("stopping, as asked by the system"), "{}", n.said());
        let blocks = std::fs::read_to_string(data.join("zincir.jsonl")).unwrap();
        assert!(blocks.ends_with('\n') && blocks.lines().all(|l| serde_json::from_str::<serde_json::Value>(l).is_ok_and(|b| b["hash"].is_string())), "a line of the chain file is not whole");
        longest = longest.max(after);
    }
    // Docker waits ten seconds before it uses force
    assert!(longest < Duration::from_secs(5), "{longest:?}");
    let _ = std::fs::remove_dir_all(&dir);
}

#[test]
fn a_prober_ends_when_the_system_asks() {
    let dir = folder("prober");
    let key = dir.join("k.json");
    // nobody answers at that address: the round is over soon, and the prober waits for the next one
    let mut p = Run::new(&dir, &["prober", "--nodes", "http://127.0.0.1:9", "--key", key.to_str().unwrap(), "--interval", "300"]);
    p.until("prober started");
    std::thread::sleep(Duration::from_secs(1));
    let (how, after) = p.asked(libc::SIGTERM);
    assert_eq!((how.code(), how.signal()), (Some(128 + libc::SIGTERM), None), "{}", p.said());
    assert!(after < Duration::from_secs(2), "{after:?}");
    let _ = std::fs::remove_dir_all(&dir);
}
