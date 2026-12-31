//! Test tool for the name bridge (not part of the node).
//!   bridge-tool selftest                              checks keccak, ENS namehash and signature recovery against known example values
//!   bridge-tool gen                                   random Ethereum key for testing: "secret address"
//!   bridge-tool sign <secret> <name> <jj1> <time>     prints a binding record (JSON)
//!   bridge-tool node <name>                           ENS namehash
//!   bridge-tool label <label>                         keccak of one label (base registrar token id)
//!   bridge-tool unsign <secret> <name> <time>         prints a signed tombstone of the name's owner (JSON)
//!   bridge-tool read <rpc url> <name>                 reads a .eth name's address from Ethereum (read only; several URLs comma-separated: majority)
//!   bridge-tool contracts                             the contracts that the program reads (JSON)
//!   bridge-tool holder <rpc urls> <name>              who holds a .eth or .base.eth name, by the rule of the node (JSON; read only)
use jj_core::services::random32;
use jj_core::bridge::{ens_style_find, now_secs, Whose, BASENAMES, BASE_REGISTRY, ENS, ENS_REGISTRY, base_address, bind_text, endpoints, ens_address, ens_namehash, eth_address, eth_sign, eth_signer, is_base_name, is_bridge_name, is_closed_name, is_eth_name, keccak, unbind_text};
use serde_json::json;

fn main() {
    let a: Vec<String> = std::env::args().collect();
    let p = |i: usize| a.get(i).map(|s| s.as_str()).unwrap_or("");
    match p(1) {
        "selftest" => {
            let (mut ok_, mut remaining) = (0, 0);
            let mut check = |name: &str, k: bool| { if k { ok_ += 1; println!("  ok     {}", name); } else { remaining += 1; println!("  FAIL   {}", name); } };
            check("keccak256 of empty input (known value)", hex::encode(keccak(b"")) == "c5d2460186f7233c927e7db2dcc703c0e500b653ca82273b7bfad8045d85a470");
            check("ENS namehash: eth (EIP-137 example)", hex::encode(ens_namehash("eth")) == "93cdeb708b7545dc668eb9280176169d1c33cfd8ed6f04690a0bcc88a93fc4ae");
            check("ENS namehash: foo.eth (EIP-137 example)", hex::encode(ens_namehash("foo.eth")) == "de9b09fd7c5f901e23a3f19fecc54828e9c848539801e86591bd9801b019f84f");
            // example from the web3.js docs: key 0x4c08...2318, message "Some data"
            let (secret, address) = ("4c0883a69102937d6231471b5dbb6204fe5129617082792ae468d01a3f362318", "0x2c7536e3605d9c16a7a3d7b1898e529396a65c23");
            let sig = "0xb91467e570a6466aa9e9876cbcd013baba02900b8979d43fe208a4a4f339f5fd6007e74cd82e037b800186422fc2da167c747ef045e5d18a5f5d4300f8e1a0291c";
            check("Ethereum address from secret key (web3.js docs example)", eth_address(secret).as_deref() == Some(address));
            check("known signature recovers the signer address (web3.js docs example)", eth_signer("Some data", sig).as_deref() == Some(address));
            check("our own signature equals the known signature", eth_sign(secret, "Some data").as_deref() == Some(sig));
            check("changed message recovers a different address", eth_signer("Some datb", sig).as_deref() != Some(address));
            check("name rule: .base.eth goes only to the Base reader", is_base_name("example.base.eth") && !is_eth_name("example.base.eth") && !is_base_name("base.eth") && !is_base_name("a..base.eth") && !is_eth_name("a.example.eth") && is_eth_name("example.eth"));
            check("name rule: names of other networks that are not in use", ["example.sol", "example.kaia", "example.polygon", "a.b.crypto", "a.example.eth"].iter().all(|n| is_bridge_name(n) && is_closed_name(n)) && !is_closed_name("example.eth") && !is_closed_name("example.base.eth") && !is_bridge_name("example.klay") && !is_bridge_name("alice.jj"));
            println!("\n{} ok, {} failed", ok_, remaining);
            std::process::exit(if remaining > 0 { 1 } else { 0 });
        }
        "gen" => { let g = hex::encode(random32()); println!("{} {}", g, eth_address(&g).unwrap_or_default()); }
        "sign" => {
            let time_: i64 = p(5).parse().unwrap_or(0);
            println!("{}", json!({ "isim": p(3), "adres": p(4), "zaman": time_, "imza": eth_sign(p(2), &bind_text(p(3), p(4), time_)).unwrap_or_default() }));
        }
        // unsign <secret> <name> <time>: a signed tombstone of the name's owner (Ethereum-style key), JSON
        "unsign" => {
            let time_: i64 = p(4).parse().unwrap_or(0);
            println!("{}", json!({ "isim": p(3), "zaman": time_, "imza": eth_sign(p(2), &unbind_text(p(3), time_)).unwrap_or_default() }));
        }
        "node" => println!("{}", hex::encode(ens_namehash(p(2)))),
        // label <label>: keccak of one label (the token id at an ENS-style base registrar, e.g. for nameExpires)
        "label" => println!("{}", hex::encode(keccak(p(2).as_bytes()))),
        "read" => match ens_address(&endpoints(p(2)), p(3)) { Ok(Some(x)) => println!("{}", x), Ok(None) => println!("none"), Err(n) => { println!("ERROR {}", n); std::process::exit(1); } },
        // read-base <base rpc> <name>: reads the address the name points to from Base (read only)
        "read-base" => {
            if !is_base_name(p(3)) { println!("ERROR name"); std::process::exit(1); }
            match base_address(&endpoints(p(2)), p(3)) { Ok(Some(x)) => println!("{}", x), Ok(None) => println!("none"), Err(n) => { println!("ERROR {}", n); std::process::exit(1); } }
        }
        "contracts" => println!("{}", json!({ "eth": { "registry": ENS_REGISTRY, "registrar": ENS.registrar, "after": ENS.after }, "base.eth": { "registry": BASE_REGISTRY, "registrar": BASENAMES.registrar } })),
        "holder" => {
            let system = if is_eth_name(p(3)) { &ENS } else if is_base_name(p(3)) { &BASENAMES } else { println!("ERROR name"); std::process::exit(1) };
            match ens_style_find(&endpoints(p(2)), system, p(3), now_secs()) {
                Ok(f) => { let (is, who) = match f.whose { Whose::Held(o) => ("held", Some(o)), Whose::NoName => ("no-name", None), Whose::Expired => ("expired", None), Whose::Unsettled => ("unsettled", None) };
                    println!("{}", json!({ "is": is, "holder": who, "end": f.end, "version": if f.second { 2 } else { 1 } })) }
                Err(n) => { println!("ERROR {}", n); std::process::exit(1); }
            }
        }
        _ => eprintln!("usage: bridge-tool selftest | contracts | holder <rpc> <name> | gen | sign <secret> <name> <jj1> <time> | node <name> | label <label> | unsign <secret> <name> <time> | read <rpc> <name> | read-base <rpc> <name>"),
    }
}
