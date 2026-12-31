//! The network of one run of the wallet program. The node is asked for its rules once, and the answer is held: what was checked is what is used. A node that
//! says something else a moment later changes nothing. What a run signs carries the name that the keystore names itself, never one from an answer.
//! Whoever starts the program can say which network it is meant for: `--expect-network <name>`. A node of a network of jjnet 0.2 gets nothing: transactions have
//! another form there.
use super::Outcome;
use crate::client::get_within;
use serde_json::Value;
use std::cell::OnceCell;

/// This is asked before everything else, so it must have an end
const TIME: std::time::Duration = std::time::Duration::from_secs(10);
pub(super) struct Net { node: String, expected: Option<String>, held: OnceCell<(Value, String)>, signs: OnceCell<String> }
impl Net {
    pub fn new(node: &str, expected: Option<&String>) -> Outcome<Net> {
        if expected.map_or(false, |n| !crate::join::name_ok(n)) { return Err("--expect-network needs the name of a network. Nothing was sent.".into()); }
        Ok(Net { node: node.into(), expected: expected.cloned(), held: OnceCell::new(), signs: OnceCell::new() })
    }
    fn held(&self) -> Outcome<&(Value, String)> {
        if let Some(h) = self.held.get() { return Ok(h); }
        let rules = get_within(&format!("{}/rules", self.node), TIME, TIME, 1_000_000).ok().filter(|r| r.is_object()).ok_or_else(|| format!("cannot reach node: {}", self.node))?;
        if let Some(e) = crate::chain::of_an_old_network(&rules) { return Err(format!("OTHER NETWORK: what the node runs is not for this wallet: {}", e)); }
        let name = match rules["network"].as_str() {
            Some(n) if crate::join::name_ok(n) => n.to_string(),
            _ => return Err("OTHER NETWORK: the name that the node gives for its network is none. Nothing was sent".into()),
        };
        if let Some(e) = self.expected.as_ref().filter(|e| **e != name) { return Err(format!("OTHER NETWORK: this was meant for '{}', the node runs '{}'. Nothing was sent", e, name)); }
        Ok(self.held.get_or_init(|| (rules, name)))
    }
    /// the node's rules, as it gave them the first time
    pub fn rules(&self) -> Outcome<&Value> { Ok(&self.held()?.0) }
    /// the name of the node's network
    pub fn name(&self) -> Outcome<&str> { Ok(&self.held()?.1) }
    /// Does this keystore belong to the node's network? It names the one network that it works with (`create --network`), so its keys and another network never
    /// meet by mistake. Asked before the password.
    pub fn keystore(&self, k: &Value) -> Outcome<()> {
        let own = Self::mark(k)?;
        let there = self.name()?;
        if own != there { return Err(format!("OTHER NETWORK: this keystore belongs to the network '{}', the node runs '{}'. Nothing was sent", own, there)); }
        let _ = self.signs.set(own.into());
        Ok(())
    }
    /// For a command that talks to no node: is the keystore the one that the caller means?
    pub fn offline(&self, k: &Value) -> Outcome<()> {
        let own = Self::mark(k)?;
        match &self.expected { Some(e) if e != own => Err(format!("OTHER NETWORK: this was meant for '{}', the keystore is for '{}'", e, own)), _ => Ok(()) }
    }
    fn mark(k: &Value) -> Outcome<&str> {
        match k.get("network") {
            None | Some(Value::Null) => Err("OTHER NETWORK: this keystore names no network, so it is for the first chain of jjnet 0.2; use jjnet 0.2 for it. A wallet for a network of this program: create --network <name> --keystore <another file>. Let it make new words: the words of another wallet would give the same keys on both networks. Nothing was changed".into()),
            Some(Value::String(n)) if crate::join::name_ok(n) => Ok(n),
            _ => Err("the keystore names a network that has no valid name".into()),
        }
    }
    /// A node's identity key names no network. What it signs is for the network that this run has read
    pub fn identity(&self) -> Outcome<()> { let n = self.name()?.to_string(); let _ = self.signs.set(n); Ok(()) }
    /// The name that goes into what is signed. An error if no key was checked against the network before.
    pub fn signs(&self) -> Outcome<&str> { self.signs.get().map(|n| n.as_str()).ok_or_else(|| "no key was checked for this network. Nothing was sent".into()) }
}
