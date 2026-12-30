// Node-to-node encryption test (DESIGN-GAPS 3d, core-notlar/NOISE-DESIGN.md; Rust nodes on this machine, ports 7781-7784, relays
// 7786-7787, gateways 7791-7794, temporary folder; does not touch the live network).
//   A  7781  mines
//   B  7782  reaches A only through the recording relay 7786; its operator also names O as a peer, so A and R find O in B's /peers
//   R  7783  --peers A
//   O  7784  --p2p-encryption off: plain HTTP only, answers /p2p with 404, like a program that knows no encryption; reaches A through the
//            recording relay 7787, and knows R
// A, B and R have the mode that a network writes into its rules: require. Checks: they never take the plain node as a peer but
// serve it as a client; the bytes between two of them are encrypted after the /p2p upgrade (only the plain client-style
// /rules read, at first start and for the network check, is in clear), while the plain node's traffic is plain (control).
// A relay cannot tell who connects to it, and nodes find the relay addresses in each other's /peers: the plain node O would also
// probe B's relay, in plain. So the wire between the encrypted nodes is recorded and judged BEFORE O starts, while only they run.
// Usage: node tests/e2e/p2p-encryption-test.mjs   (needs target/release/node; build with cargo build --release)
import { spawn } from 'node:child_process';
import { mkdtempSync, mkdirSync, rmSync, readFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { join, dirname } from 'node:path';
import { fileURLToPath } from 'node:url';
import net from 'node:net';
import { joinArgs } from './lib/rules.mjs';

const ROOT = join(dirname(fileURLToPath(import.meta.url)), '..', '..');
const NODE = join(ROOT, 'target', 'release', 'node' + (process.platform === 'win32' ? '.exe' : ''));
const temp = mkdtempSync(join(tmpdir(), 'jj-p2p-encryption-')), procs = new Map(), servers = [], logs = new Map();
let ok = 0, failed = 0;
const check = (name, cond, extra = '') => { if (cond) { ok++; console.log('  ok     ' + name); } else { failed++; console.log('  FAIL   ' + name + (extra ? '  -> ' + extra : '')); } };
const sleep = (ms) => new Promise((c) => setTimeout(c, ms));
const u = (port) => 'http://127.0.0.1:' + port;
const get = async (url) => { try { const r = await fetch(url, { signal: AbortSignal.timeout(4000) }); return r.ok ? await r.json() : null; } catch { return null; } };
const post = async (url, body) => { try { const r = await fetch(url, { method: 'POST', headers: { 'content-type': 'application/json' }, body: JSON.stringify(body), signal: AbortSignal.timeout(4000) }); return await r.json(); } catch { return null; } };
const until = async (cond, ms) => { const t = Date.now(); while (Date.now() - t < ms) { if (await cond()) return Date.now() - t; await sleep(400); } return -1; };
const start = (port, options) => {
  const d = join(temp, 'v' + port); mkdirSync(d, { recursive: true });
  const p = spawn(NODE, ['--port', String(port), '--name', 'e' + port, '--data', d, '--difficulty', '8', '--discovery-interval', '2', ...options], { stdio: ['ignore', 'pipe', 'pipe'] });
  logs.set(port, ''); p.stdout.on('data', (x) => logs.set(port, logs.get(port) + x)); p.stderr.on('data', (x) => logs.set(port, logs.get(port) + x));
  procs.set(port, p); return p;
};
const ready = (port) => until(async () => !!(await get(u(port) + '/tip')), 30000);
/** a TCP relay to `target` that records every connection: { c2s: Buffer, s2c: Buffer } */
const relay = (port, target) => {
  const conns = [];
  const srv = net.createServer((c) => {
    const rec = { c2s: [], s2c: [] }; conns.push(rec);
    const up = net.connect(target, '127.0.0.1');
    c.on('data', (d) => { rec.c2s.push(d); up.write(d); }); up.on('data', (d) => { rec.s2c.push(d); c.write(d); });
    const end = () => { c.destroy(); up.destroy(); };
    c.on('close', end); up.on('close', end); c.on('error', end); up.on('error', end);
  });
  srv.listen(port, '127.0.0.1'); servers.push(srv);
  return () => conns.map((r) => ({ c2s: Buffer.concat(r.c2s), s2c: Buffer.concat(r.s2c) }));
};
const [A, B, R, O, RELAY_B, RELAY_O] = [7781, 7782, 7783, 7784, 7786, 7787];
const PLAIN_MARKERS = ['"tepe"', '"yukseklik"', '"txler"', '"kimden"', 'HTTP/1.0', '"saat"'];

try {
  console.log('setup: A mines; A, B and R ask for encryption (require); O speaks plain only (off)');
  const recB = relay(RELAY_B, A), recO = relay(RELAY_O, A);
  start(A, ['--network', 'encrypted-1', '--block-time', '1']); check('A started', (await ready(A)) >= 0);
  const rules = await get(u(A) + '/rules');
  check('a new network writes "p2pEncryption": "require" into its rules', rules?.p2pEncryption === 'require', JSON.stringify(rules));
  start(B, ['--peers', `${u(RELAY_B)},${u(O)}`, ...await joinArgs(u(A)), '--mine', '0']);
  start(R, ['--peers', u(A), ...await joinArgs(u(A)), '--mine', '0']);
  await Promise.all([ready(B), ready(R)]);
  const st = async (p) => (await get(u(p) + '/status'))?.p2p;

  // ---------------------------------------------------------------- 0. the wire between encrypted nodes (O is not running yet)
  console.log('0) what a recording relay sees between encrypted nodes');
  const hb = await until(async () => { const [a, b] = [await get(u(A) + '/tip'), await get(u(B) + '/tip')]; return a && b && b.yukseklik >= a.yukseklik - 2 && b.yukseklik > 5; }, 60000);
  check(`B follows A through the relay (${(hb / 1000).toFixed(1)} s)`, hb >= 0);
  await sleep(22000);          // discovery, polling, the 15 s network check and the 20 s clock measurement all run at least once
  check('B counted encrypted requests', ((await st(B))?.encrypted ?? 0) > 0, JSON.stringify(await st(B)));
  const conns = recB().filter((c) => c.c2s.length > 0);          // a connection just opened has sent nothing yet
  const firstLine = (c) => c.c2s.toString('latin1').split('\r\n')[0];
  const upgraded = conns.filter((c) => firstLine(c) === 'GET /p2p HTTP/1.1' && c.s2c.toString('latin1').startsWith('HTTP/1.1 101'));
  const plainOnes = conns.filter((c) => !firstLine(c).startsWith('GET /p2p '));
  const after = (buf) => { const t = buf.toString('latin1'); const i = t.indexOf('\r\n\r\n'); return i < 0 ? '' : t.slice(i + 4); };
  const leaks = upgraded.filter((c) => PLAIN_MARKERS.some((m) => after(c.c2s).includes(m) || after(c.s2c).includes(m)));
  check(`encrypted nodes: ${upgraded.length} upgraded connections, none with plaintext after the upgrade`, upgraded.length >= 5 && leaks.length === 0, `leaks ${leaks.length}`);
  check(`encrypted nodes: the only plain connections (${plainOnes.length}) are client-style GET /rules reads`, plainOnes.every((c) => firstLine(c) === 'GET /rules HTTP/1.0'), [...new Set(plainOnes.map(firstLine))].join(' | '));

  start(O, ['--peers', `${u(RELAY_O)},${u(R)}`, ...await joinArgs(u(A)), '--mine', '0', '--p2p-encryption', 'off']);
  check('O started', (await ready(O)) >= 0);
  check('modes in /status: A, B and R require (from the rules), O off', (await st(A))?.mode === 'require' && (await st(B))?.mode === 'require' && (await st(R))?.mode === 'require' && (await st(O))?.mode === 'off',
    JSON.stringify(await Promise.all([A, B, R, O].map(st))));
  check('O logged that it weakens the rules', /P2P ENCRYPTION WEAKENED/.test(logs.get(O)));

  // ---------------------------------------------------------------- 1. the plain node reads as a client
  console.log('1) a plain node beside encrypted ones');
  const h0 = (await get(u(A) + '/tip'))?.yukseklik ?? 0;
  const follow = await until(async () => { const [a, o] = [await get(u(A) + '/tip'), await get(u(O) + '/tip')]; return a && o && o.yukseklik >= h0 + 5 && o.yukseklik >= a.yukseklik - 2; }, 60000);
  check(`O follows A's chain over plain HTTP (${(follow / 1000).toFixed(1)} s)`, follow >= 0, JSON.stringify([await get(u(A) + '/tip'), await get(u(O) + '/tip')]));

  // ---------------------------------------------------------------- 2. a client, never a peer
  console.log('2) the plain node is nobody\'s peer');
  // O's own announcements come on a plain connection and are not even noted; A and R hear of O from B, ask it, and refuse it
  const refusal = `P2P REFUSED ${u(O)} (plain-peer)`;
  const refused = await until(async () => [A, B, R].every((p) => logs.get(p).includes(refusal)), 60000);
  check(`A, B and R asked O and refused it (${(refused / 1000).toFixed(1)} s)`, refused >= 0, JSON.stringify([A, B, R].map((p) => logs.get(p).includes(refusal))));
  await sleep(5000);           // two more discovery rounds
  const [aPeers, rPeers] = [(await get(u(A) + '/peers')) || [], (await get(u(R) + '/peers')) || []];
  check('neither A nor R took O as a peer (it announced itself to both, and B lists it)', !aPeers.includes(u(O)) && !rPeers.includes(u(O)) && rPeers.includes(u(A)), JSON.stringify([aPeers, rPeers]));
  check('R serves a plain client: GET /tip answers', !!(await get(u(R) + '/tip')));
  const oFromR = await until(async () => ((await get(u(O) + '/tip'))?.yukseklik ?? 0) > 0, 5000);
  check('O (as a client of R and A) still has the chain', oFromR >= 0);
  const all = await Promise.all([A, B, R, O].map(st));
  check('/status counts what was refused, and knows no plain request to a peer', all.every((x) => x && !('plain' in x)) && all.slice(0, 3).every((x) => x.refused > 0), JSON.stringify(all));

  // ---------------------------------------------------------------- 3. the plain node on the wire
  console.log('3) the plain node on the wire (control)');
  // the encrypted nodes find this relay too (O lists it in its /peers) and upgrade on it; a plain GET /tip can only be O's
  // the control needs the relay to read plain chain data (not only /rules) on O's own path; the detail lists what it carried
  const oConns = recO(), oSt = await st(O);
  const oPlain = oConns.filter((c) => /^(GET|POST) \/(?!p2p|rules)/.test(firstLine(c)) && /HTTP\/1\.\d 200[\s\S]*[{\[]/.test(c.s2c.toString('latin1')));
  const lines = {}; for (const c of oConns) { const l = firstLine(c); lines[l] = (lines[l] || 0) + 1; }
  check(`control: O -> A traffic is plain: the relay reads the JSON of ${oPlain.length} plain chain requests`, oPlain.length > 0, JSON.stringify(lines).slice(0, 400));
  check('control: O itself never used the encrypted transport', oSt?.encrypted === 0 && oSt?.refused === 0, JSON.stringify(oSt));
  check('peer-ids.json and noise-key.json were written by B', (() => { try { const p = JSON.parse(readFileSync(join(temp, 'v' + B, 'peer-ids.json'), 'utf8')); return Object.keys(p.pins).includes(u(RELAY_B)) && !!readFileSync(join(temp, 'v' + B, 'noise-key.json')); } catch { return false; } })());
} finally {
  for (const p of procs.values()) p.kill();
  for (const s of servers) s.close();
  await sleep(600);
  try { rmSync(temp, { recursive: true, force: true }); } catch {}
}
console.log(`\n${ok} ok, ${failed} failed`);
process.exit(failed ? 1 : 0);
