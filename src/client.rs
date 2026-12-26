//! Small HTTP client for talking to a node (used by the wallet; http:// only).
use serde_json::Value;
use std::io::{Read, Write};
use std::net::{TcpStream, ToSocketAddrs};
use std::time::{Duration, Instant};

/// What became of something that was handed to a node
#[derive(Debug, PartialEq, Eq)]
pub enum Lost { NotSent, Unknown }
/// POST for what must not be done twice. `NotSent`: no connection, so the node never had it. `Unknown`: it may have it, but no answer came. An answer comes with its status
pub fn hand_over(url: &str, body: &Value) -> Result<(u16, Value), Lost> {
    let (mut b, server, path_) = connect(url, 60000).ok_or(Lost::NotSent)?;
    exchange(&mut b, "POST", server, path_, &body.to_string()).and_then(|(code_, x)| Some((code_, serde_json::from_slice(&x).ok()?))).ok_or(Lost::Unknown)
}
/// Why there is no answer: it was larger than is taken, or anything else
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Cut { Large, Silent }
/// `hand_over` with an end for everything together, and for the size of the answer: a node could send a byte now and then, or bytes without end
pub fn hand_over_within(url: &str, body: &Value, total: Duration, most: usize) -> Result<(u16, Value), Lost> {
    let end = Instant::now() + total;
    let (mut b, server, path_) = connect(url, total.as_millis().max(1) as u64).ok_or(Lost::NotSent)?;
    ask(&mut b, "POST", server, path_, &body.to_string()).and_then(|()| answer_within(b, end, total, most).ok()).and_then(|(code_, x)| Some((code_, serde_json::from_slice(&x).ok()?))).ok_or(Lost::Unknown)
}
/// `get_json` with these ends, and one more: an answer must begin within `quiet`, and then come no slower than a node sends. So a slow line has the time that it needs, and a
/// node that sends nothing does not
pub fn get_within(url: &str, total: Duration, quiet: Duration, most: usize) -> Result<Value, Cut> {
    let (code_, body) = request_within(url, total, quiet, most)?;
    if (200..300).contains(&code_) { serde_json::from_slice(&body).map_err(|_| Cut::Silent) } else { Err(Cut::Silent) }
}
/// GET with these ends, whatever the status
pub fn request_within(url: &str, total: Duration, quiet: Duration, most: usize) -> Result<(u16, Vec<u8>), Cut> {
    let end = Instant::now() + total;
    let (mut b, server, path_) = connect(url, total.min(quiet).as_millis().max(1) as u64).ok_or(Cut::Silent)?;
    ask(&mut b, "GET", server, path_, "").ok_or(Cut::Silent)?;
    answer_within(b, end, quiet, most)
}
fn answer_within(mut b: TcpStream, end: Instant, quiet: Duration, most: usize) -> Result<(u16, Vec<u8>), Cut> {
    let (mut all, mut part, begin) = (Vec::new(), [0u8; 16384], Instant::now());
    loop {
        let until = end.min(begin + crate::p2p::time_to_send(all.len(), quiet));
        let left = until.checked_duration_since(Instant::now()).filter(|d| !d.is_zero()).ok_or(Cut::Silent)?;
        b.set_read_timeout(Some(left)).map_err(|_| Cut::Silent)?;
        match b.read(&mut part).map_err(|_| Cut::Silent)? { 0 => return answer(&all).ok_or(Cut::Silent), n => all.extend_from_slice(&part[..n]) }
        if all.len() > most { return Err(Cut::Large); }
    }
}
fn connect(url: &str, duration_ms: u64) -> Option<(TcpStream, &str, &str)> {
    let remaining = url.strip_prefix("http://")?;
    let (server, path_) = match remaining.find('/') { Some(i) => (&remaining[..i], &remaining[i..]), None => (remaining, "/") };
    let duration = Duration::from_millis(duration_ms);
    let b = TcpStream::connect_timeout(&server.to_socket_addrs().ok()?.next()?, duration).ok()?;
    b.set_read_timeout(Some(duration)).ok()?;
    b.set_write_timeout(Some(duration)).ok()?;
    Some((b, server, path_))
}
/// Sends a request to `http://host:port/path`; returns (status code, body). None if the node cannot be reached.
pub fn request(method: &str, url: &str, body: Option<&str>, duration_ms: u64) -> Option<(u16, Vec<u8>)> {
    let (mut b, server, path_) = connect(url, duration_ms)?;
    exchange(&mut b, method, server, path_, body.unwrap_or(""))
}
fn exchange(b: &mut TcpStream, method: &str, server: &str, path_: &str, g: &str) -> Option<(u16, Vec<u8>)> {
    ask(b, method, server, path_, g)?;
    let mut response = Vec::new();
    b.read_to_end(&mut response).ok()?;
    answer(&response)
}
fn ask(b: &mut TcpStream, method: &str, server: &str, path_: &str, g: &str) -> Option<()> {
    b.write_all(format!("{} {} HTTP/1.0\r\nHost: {}\r\nContent-Type: application/json\r\nContent-Length: {}\r\nConnection: close\r\n\r\n{}", method, path_, server, g.len(), g).as_bytes()).ok()
}
fn answer(response: &[u8]) -> Option<(u16, Vec<u8>)> {
    let separator = response.windows(4).position(|w| w == b"\r\n\r\n")?;
    let code_: u16 = String::from_utf8_lossy(&response[..separator]).split_whitespace().nth(1)?.parse().ok()?;
    Some((code_, response[separator + 4..].to_vec()))
}
/// GET; None if the status is not 2xx or the body is not JSON
pub fn get_json(url: &str) -> Option<Value> {
    let (code_, body) = request("GET", url, None, 5000)?;
    if (200..300).contains(&code_) { serde_json::from_slice(&body).ok() } else { None }
}
/// POST; the response's JSON body (whatever the status), None if the node cannot be reached
pub fn send_to(url: &str, body: &Value) -> Option<Value> {
    serde_json::from_slice(&request("POST", url, Some(&body.to_string()), 60000)?.1).ok()
}

#[cfg(test)]
mod tests {
    use super::*;
    /// A server that gives `piece` again and again, with a pause before each
    fn node(piece: Vec<u8>, times: usize, pause: u64) -> String {
        let l = std::net::TcpListener::bind("127.0.0.1:0").unwrap();
        let url = format!("http://{}/x", l.local_addr().unwrap());
        std::thread::spawn(move || {
            let mut s = l.accept().unwrap().0;
            let _ = s.read(&mut [0; 4096]);
            let _ = s.write_all(b"HTTP/1.0 200 OK\r\n\r\n");
            for _ in 0..times { std::thread::sleep(Duration::from_millis(pause)); if s.write_all(&piece).is_err() { return; } }
        });
        url
    }
    #[test]
    fn one_answer_has_its_ends() {
        let s = Duration::from_secs;
        let ask = |url: String, total: u64, quiet: u64, most: usize| { let begin = Instant::now(); (request_within(&url, s(total), s(quiet), most).map(|a| a.1.len()), begin.elapsed()) };
        // a byte now and then ends with the quiet time, bytes without end with the size, and everything with the total
        let (r, took) = ask(node(b"1".to_vec(), 100, 100), 60, 1, 1_000);
        assert!(r == Err(Cut::Silent) && took < s(4), "{r:?} {took:?}");
        assert_eq!(ask(node(vec![b'1'; 10_000], 1_000, 0), 60, 10, 1_000_000).0, Err(Cut::Large));
        let (r, took) = ask(node(vec![b'1'; 10_000], usize::MAX, 100), 1, 10, 100_000_000);
        assert!(r == Err(Cut::Silent) && took < s(4), "{r:?} {took:?}");
        // a line that is slow but goes on has more than the quiet time
        assert_eq!(ask(node(vec![b'1'; 10_000], 20, 100), 60, 1, 1_000_000).0, Ok(200_000));
        assert_eq!(get_within(&node(b"[7]".to_vec(), 1, 0), s(5), s(5), 100), Ok(serde_json::json!([7])));
        assert_eq!(hand_over_within(&node(b"1".to_vec(), 100, 100), &Value::Null, s(1), 1_000), Err(Lost::Unknown));
    }
}
