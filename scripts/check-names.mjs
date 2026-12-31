// Are the names of other networks still read rightly? The program has the contracts of ENS and Basenames built in, and it reads them in fixed steps (PROTOCOL.md, "Names of
// other networks"). If those networks change their contracts, a node goes on reading the old ones without an error. This script compares what the program reads with what others say:
//   1. the registries: are the owners of `eth` and `base.eth` still the registrars that are built in?
//   2. a few known names: do the holder, the end and the version of ENS agree with services that read the networks on their own?
// It reads public addresses only, needs no key and changes nothing. Ends with 0 only if every line says "same"; "COULD NOT BE READ" is not "same".
// What a red run means and what to do then: docs/LONG-RUNS.md, "The names of other networks".
// Usage: node scripts/check-names.mjs [--tool <bridge-tool>] [--eth-rpc a,b] [--base-rpc a,b] [--names a.eth,b.base.eth] [--blockscout <url>] [--ens-metadata <url>] [--basenames <url>]
import { spawnSync } from 'node:child_process';

const option = (name, otherwise) => { const i = process.argv.indexOf('--' + name); return i < 0 ? otherwise : process.argv[i + 1]; };
const TOOL = option('tool', process.platform === 'win32' ? 'target/release/bridge-tool.exe' : 'target/release/bridge-tool');
const RPC = { eth: option('eth-rpc', 'https://ethereum-rpc.publicnode.com,https://cloudflare-eth.com'), 'base.eth': option('base-rpc', 'https://base-rpc.publicnode.com,https://mainnet.base.org') };
const BLOCKSCOUT = option('blockscout', 'https://bens.services.blockscout.com/api/v1/1/domains');
const METADATA = option('ens-metadata', 'https://metadata.ens.domains/mainnet');
const BASENAMES = option('basenames', 'https://www.base.org/api/basenames/metadata');
// of version 1: two plain ones and one in the NameWrapper; one that moved to version 2; one whose end has passed; one of Base
const NAMES = option('names', 'vitalik.eth,brantly.eth,ninja.eth,nick.eth,planet.eth,jesse.base.eth').split(',');
const DAY = 86400;

class Unread extends Error {}
let bad = 0;
const line = (word, what, more = '') => { if (word !== 'same') bad++; console.log(`${word.padEnd(18)} ${what}${more && '  ' + more}`); };
const compare = (what, ours, theirs) => (ours === theirs ? line('same', what, String(ours)) : line('DIFFERENT', what, `the program: ${ours}, the other source: ${theirs}`));
/** one look; what cannot be read is a line of its own, and the run goes on */
const look = async (what, f) => { try { await f(); } catch (e) { if (!(e instanceof Unread)) throw e; line('COULD NOT BE READ', what, e.message); } };

const pause = (ms) => new Promise((r) => setTimeout(r, ms));
/** three tries; `none`: 404 is an answer (there is no such name) */
async function read(url, body, none = false) {
  let why = '';
  for (let i = 0; i < 3; i++) {
    if (i) await pause(Number(option('pause', 15000)));
    try {
      const r = await fetch(url, { signal: AbortSignal.timeout(20000), ...(body ? { method: 'POST', headers: { 'content-type': 'application/json' }, body: JSON.stringify(body) } : {}) });
      if (none && r.status === 404) return null;
      if (r.ok) return await r.json();
      why = `status ${r.status}`;
    } catch (e) { why = e.cause?.code ?? e.name; }
  }
  throw new Unread(`${new URL(url).host}: ${why}`);
}
const tool = (...a) => {
  const r = spawnSync(TOOL, a, { encoding: 'utf8', timeout: 120000 }), said = (r.stdout ?? '').trim();
  if (r.error) throw r.error;
  if (r.status !== 0 && a[0] !== 'holder') throw new Error(`bridge-tool ${a[0]}: ${said} ${r.stderr}`);
  return said;
};
/** by the program itself, with three tries */
async function holder(network, name) {
  let said = '';
  for (let i = 0; i < 3; i++) {
    if (i) await pause(Number(option('pause', 15000)));
    said = tool('holder', RPC[network], name);
    if (!said.startsWith('ERROR')) return JSON.parse(said);
  }
  throw new Unread(`bridge-tool: ${said}`);
}
const word = (r) => (/^0x([0-9a-f]{64})+$/i.test(r ?? '') ? r.slice(2) : null);
/** an address-valued read, asked of every endpoint, without the program */
async function address(network, to, data) {
  const l = [];
  for (const url of RPC[network].split(',')) {
    const w = word((await read(url, { jsonrpc: '2.0', id: 1, method: 'eth_call', params: [{ to, data }, 'latest'] })).result);
    if (!w) throw new Unread(`${new URL(url).host}: no address in the answer`);
    l.push('0x' + w.slice(24, 64).toLowerCase());
  }
  if (new Set(l).size !== 1) throw new Unread(`the endpoints of ${network} do not agree`);
  return l[0];
}
const OWNER = '0x02571be3', OWNER_OF = '0x6352211e', GET_STATE = '0x44c9af28';      // owner(bytes32), ownerOf(uint256), getState(uint256)
const seconds = (date) => { const t = Date.parse(date ?? '') / 1000; if (!Number.isFinite(t)) throw new Unread('no end in the answer'); return t; };
const lower = (a) => a?.hash?.toLowerCase() ?? null;

const contracts = JSON.parse(tool('contracts'));
for (const network of ['eth', 'base.eth']) await look(`registrar of ${network}`, async () => {
  compare(`registrar of ${network}`, contracts[network].registrar.toLowerCase(), await address(network, contracts[network].registry, OWNER + tool('node', network)));
});

const seen = new Set();
for (const name of NAMES) await look(name, async () => {
  const network = name.endsWith('.base.eth') ? 'base.eth' : 'eth', label = tool('label', name.slice(0, -network.length - 1)), id = BigInt('0x' + label).toString();
  const ours = await holder(network, name);
  if (network === 'base.eth') {
    // no service without a key names the holder of a token on Base. The registry of Basenames is another contract, and agrees as long as the holder has not left the entry to somebody else
    const theirs = await read(`${BASENAMES}/${id}`);
    if (theirs.name !== name || !Number.isFinite(theirs.nameExpires)) throw new Unread('basenames: no end in the answer');
    compare(`${name}: end`, ours.end, theirs.nameExpires);
    compare(`${name}: holder`, ours.holder, await address(network, contracts[network].registry, OWNER + tool('node', name)));
    seen.add('base');
    return;
  }
  const there = await read(`${BLOCKSCOUT}/${name}`, null, true);
  if (ours.is === 'no-name') { compare(`${name}: exists`, false, there !== null); return; }
  if (!there) { line('DIFFERENT', name, `the program: ${ours.is}, the other source knows no such name`); return; }
  // Blockscout names the last day on which the holder can renew the name: 90 days after the end in version 1, 28 after the one in version 2
  const last = seconds(there.expiry_date), now = Date.now() / 1000;
  compare(`${name}: last day to renew`, ours.end + (ours.version === 2 ? 28 : 90) * DAY, last);
  if (ours.is !== 'held') { compare(`${name}: state`, ours.is, now >= last ? 'expired' : 'unsettled'); seen.add('ended'); return; }
  const m = await read(`${METADATA}/${contracts.eth.registrar}/${id}`), moved = m.attributes?.find((a) => a.trait_type === 'Migration Status')?.value;
  if (!['migrated', 'unmigrated'].includes(moved)) throw new Unread(`metadata of ENS: the version is ${moved}`);
  compare(`${name}: version of ENS`, ours.version, moved === 'migrated' ? 2 : 1);
  if (ours.version === 1) {
    compare(`${name}: holder`, ours.holder, lower(there.wrapped_owner) ?? lower(there.registrant));
    seen.add(there.wrapped_owner ? 'wrapped' : 'plain');
    return;
  }
  // Blockscout does not read version 2 yet, and no service without a key is known that does. So the holder is read a second way: the owner of the token that the registry names
  const state = word((await read(RPC.eth.split(',').at(-1), { jsonrpc: '2.0', id: 1, method: 'eth_call', params: [{ to: contracts.eth.after, data: GET_STATE + label }, 'latest'] })).result);
  if (state?.length !== 320) throw new Unread('the registry of version 2: no state in the answer');
  compare(`${name}: holder`, ours.holder, await address('eth', contracts.eth.after, OWNER_OF + state.slice(192, 256)));
  seen.add('version 2');
});
// a name can be sold, moved or given up: then the list above no longer has one of each kind, and a kind that nobody looks at is not "same"
if (option('names') === undefined) for (const kind of ['plain', 'wrapped', 'version 2', 'base']) if (!seen.has(kind)) line('NOT LOOKED AT', `no name of the kind "${kind}" was compared: put another one into NAMES`);
console.log(bad ? `\n${bad} lines are not "same"` : '\nall the same');
process.exitCode = bad ? 1 : 0;
