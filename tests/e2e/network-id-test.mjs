// Network identity test (Rust nodes, on this machine, free ports, temporary folder; does not touch the live network):
// do two networks with different names mix? They must not: separate
// root, a foreign peer given with --peers is named in the log on both sides, a pushed block is not added, and a node never starts with the rules
// of the wrong network.
// Usage: node tests/e2e/network-id-test.mjs   (needs target/release/node; build with cargo build --release)
import { spawn } from 'node:child_process';
import { createHash } from 'node:crypto';
import { mkdtempSync, mkdirSync, rmSync, readFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { join, dirname } from 'node:path';
import { fileURLToPath } from 'node:url';
import { wallet, sign, UNIT } from './lib/protocol.mjs';
import { joinArgs } from './lib/rules.mjs';
import { freePorts, started } from './lib/ports.mjs';

const ROOT = join(dirname(fileURLToPath(import.meta.url)), '..', '..');
const bin = (name) => join(ROOT, 'target', 'release', name + (process.platform === 'win32' ? '.exe' : ''));
const NODE = bin('node');
const temp = mkdtempSync(join(tmpdir(), 'jj-network-id-')), procs = new Map(), outputs = new Map();
let ok = 0, failed = 0;
const check = (name, cond, extra = '') => { if (cond) { ok++; console.log('  ok     ' + name); } else { failed++; console.log('  FAIL   ' + name + (extra ? '  -> ' + extra : '')); } };
const sleep = (ms) => new Promise((c) => setTimeout(c, ms));
const get = async (url) => { try { const r = await fetch(url, { signal: AbortSignal.timeout(4000) }); return r.ok ? await r.json() : null; } catch { return null; } };
const post = async (url, body) => { try { const r = await fetch(url, { method: 'POST', headers: { 'content-type': 'application/json' }, body: JSON.stringify(body), signal: AbortSignal.timeout(4000) }); return await r.json(); } catch { return null; } };
const u = (port) => 'http://127.0.0.1:' + port;
const folder = (port) => join(temp, 'v' + port);
// starts a node; collects its output; `done` resolves to the exit code
const start = (port, options) => {
  mkdirSync(folder(port), { recursive: true });
  const p = spawn(NODE, ['--port', String(port), '--name', 'd' + port, '--data', folder(port), '--discovery-interval', '2', '--difficulty', '8', '--rate', '4000', '--faucet', '1', ...options], { stdio: ['ignore', 'pipe', 'pipe'] });
  outputs.set(port, '');
  p.stdout.on('data', (d) => outputs.set(port, outputs.get(port) + d));
  p.stderr.on('data', (d) => outputs.set(port, outputs.get(port) + d));
  p.done = new Promise((c) => p.on('exit', (code) => c(code)));
  procs.set(port, p);
  return p;
};
const stop = async (port) => { procs.get(port)?.kill(); procs.delete(port); await sleep(700); };
const until = async (cond, ms) => { const t = Date.now(); while (Date.now() - t < ms) { if (await cond()) return Date.now() - t; await sleep(400); } return -1; };
const ready = (port) => started(procs.get(port), port, async () => !!(await get(u(port) + '/tip')));
const tip = async (port) => (await get(u(port) + '/tip'))?.tepe;
const height = async (port) => (await get(u(port) + '/tip'))?.yukseklik ?? -1;
const root = (network) => createHash('sha256').update('JJ ag ' + network).digest('hex');      // signed/hashed text: unchanged
// first block of the chain: walk back from the tip
const firstBlock = async (port) => { let h = await tip(port), b = null; for (let i = 0; i < 5000 && h; i++) { const x = await get(u(port) + '/block/' + h); if (!x) break; b = x; if (x.yukseklik === 1) break; h = x.onceki; } return b; };
const [A, B, C, D, E] = await freePorts(5);

try {
  // A: network "test-1". B: network "test-b". Each first starts its own chain alone (rules are written to disk).
  const w = wallet(), w2 = wallet(), x = wallet();
  start(A, ['--network', 'test-1', '--block-time', '1', '--reward', w2.address]);
  start(B, ['--network', 'test-b', '--block-time', '1']);
  await ready(A); await ready(B);
  await until(async () => (await height(A)) >= 5 && (await height(B)) >= 5, 60000);
  const [rA, rB] = [await get(u(A) + '/rules'), await get(u(B) + '/rules')];
  check('the rules carry the name of the network', rA?.network === 'test-1' && rB?.network === 'test-b', JSON.stringify([rA?.network, rB?.network]));
  const [iA, iB] = [await firstBlock(A), await firstBlock(B)];
  check('the first block of each links to the root of its network (sha256("JJ ag " + name))', iA?.yukseklik === 1 && iA.onceki === root('test-1') && iB?.yukseklik === 1 && iB.onceki === root('test-b'), JSON.stringify([iA?.onceki, iB?.onceki]));

  // ---- txs: a tx carries the name of its network and does not pass on another one
  check('the rules of a new network: a transaction names it, and the fee rule, both from block 1; and no key of a network of 0.2', [rA, rB].every((r) => ['networkSigHeight', 'feeHeight'].every((k) => r?.[k] === 1) && ['timedHeight', 'timeHeight', 'strictBlockHeight', 'blockLimitHeight'].every((k) => r && !(k in r))), JSON.stringify([rA?.networkSigHeight, rB?.networkSigHeight]));
  const bs = await until(async () => (await get(u(A) + '/status'))?.bag === w2.address, 40000);
  check(`the node's reward bind tx (network name + work stamp) entered the chain (${(bs / 1000).toFixed(1)} s)`, bs >= 0, JSON.stringify((await get(u(A) + '/status'))?.bag));
  const seq = async (port, c) => (await get(u(port) + '/seq/' + c.address))?.sira ?? 0;
  // tx keys are protocol names: `ag` is the network-name field of a tx
  const pay = (c, s, network) => sign(network === undefined ? { tur: 'para', gon: c.address, al: x.address, miktar: UNIT / 10, ucret: 100000, sira: s } : { tur: 'para', gon: c.address, al: x.address, miktar: UNIT / 10, ucret: 100000, sira: s, ag: network }, c);
  // faucet: the node signs with its own identity (it adds the network name itself). A's reward goes to w2,
  // so A's identity holds no JJ; w2 (A's reward address) sends directly. On B the reward goes to the node identity and the faucet pays from it.
  await until(async () => ((await get(u(A) + '/status'))?.bakiye?.[w2.address] ?? 0) >= UNIT && ((await get(u(B) + '/status'))?.boy ?? (await height(B))) >= 3, 40000);
  const fund = await post(u(A) + '/tx', { tx: sign({ tur: 'para', gon: w2.address, al: w.address, miktar: 2 * UNIT, ucret: 100000, sira: await seq(A, w2), ag: 'test-1' }, w2) });
  const fb = await post(u(B) + '/pay', { al: w.address, miktar: 2 * UNIT });
  const fs = await until(async () => ((await get(u(A) + '/status'))?.bakiye?.[w.address] ?? 0) >= 2 * UNIT && ((await get(u(B) + '/status'))?.bakiye?.[w.address] ?? 0) >= 2 * UNIT, 40000);
  check('the test wallet was funded on both networks (on the first one with a tx, on the second one from the faucet)', fs >= 0 && fund?.sonuc === null, JSON.stringify([fund, fb]));
  const [sa, sb] = [await seq(A, w), await seq(B, w)];
  const nameless = pay(w, sa), wrong = pay(w, sa, 'test-2'), right = pay(w, sa, 'test-1');
  const [r1, r2] = [await post(u(A) + '/tx', { tx: nameless }), await post(u(A) + '/tx', { tx: wrong })];
  check('a tx without the network name was refused ("network")', r1?.sonuc === 'network', JSON.stringify(r1));
  check('a tx carrying another network\'s name was refused ("network")', r2?.sonuc === 'network', JSON.stringify(r2));
  const r3 = await post(u(A) + '/tx', { tx: right });
  const ds3 = await until(async () => ((await get(u(A) + '/status'))?.bakiye?.[x.address] ?? 0) === UNIT / 10, 40000);
  check('a tx carrying its own name was accepted and went into a block', r3?.sonuc === null && ds3 >= 0, JSON.stringify(r3));
  // replay: a valid tx of each network is given to the other one (same key, matching seq)
  const r4 = await post(u(B) + '/tx', { tx: pay(w, sb, 'test-1') });
  check('a tx of the first network did not pass on the second one (cannot be replayed)', r4?.sonuc === 'network', JSON.stringify(r4));
  const r5 = await post(u(B) + '/tx', { tx: pay(w, sb, 'test-b') });
  const ds5 = await until(async () => ((await get(u(B) + '/status'))?.bakiye?.[x.address] ?? 0) === UNIT / 10, 40000);
  check('its own went into a block there', r5?.sonuc === null && ds5 >= 0, JSON.stringify(r5));
  const r6 = await post(u(A) + '/tx', { tx: pay(w, await seq(A, w), 'test-b') });
  check('a tx of the second network did not pass on the first one (cannot be replayed)', r6?.sonuc === 'network', JSON.stringify(r6));

  // both stop and restart knowing each other through --peers (a misconfiguration). A node of another network cannot answer encrypted, so this is only heard in plain:
  // the entry of the operator stays, the log and /status say what it is, and nothing is taken from it
  await stop(A); await stop(B);
  start(A, ['--network', 'test-1', '--block-time', '1', '--peers', u(B), '--reward', w2.address]);
  start(B, ['--network', 'test-b', '--block-time', '1', '--peers', u(A)]);
  await ready(A); await ready(B);
  const says = async (p, other, own) => { const l = `shows other rules (other network): network '${other}', ours '${own}'`; return outputs.get(p).includes(l) && ((await get(u(p) + '/status'))?.peerWarnings || []).some((w) => w.includes(l)); };
  const cs = await until(async () => await says(A, 'test-b', 'test-1') && await says(B, 'test-1', 'test-b'), 30000);
  check(`a node of another network given with --peers is named in the log and in /status, on both sides (${(cs / 1000).toFixed(1)} s)`, cs >= 0, JSON.stringify([await get(u(A) + '/peers'), await get(u(B) + '/peers')]));
  check('the entry of the operator stays', !/PEER REMOVED/.test(outputs.get(A) + outputs.get(B)) && (await get(u(A) + '/peers'))?.length === 1 && (await get(u(B) + '/peers'))?.length === 1);

  // pushed block: A's tip is given to B and B's tip to A. It must not be added.
  const [tA, tB] = [await tip(A), await tip(B)];
  const [bA, bB] = [await get(u(A) + '/block/' + tA), await get(u(B) + '/block/' + tB)];
  const [pB, pA] = [await post(u(B) + '/block', { blok: bA, kimden: u(A) }), await post(u(A) + '/block', { blok: bB, kimden: u(B) })];
  const [i1A, p1B] = [iA, await post(u(B) + '/block', { blok: iA })];
  await sleep(6000);
  check('another network\'s tip block was not added when pushed (both directions)', !(await get(u(B) + '/block/' + tA)) && !(await get(u(A) + '/block/' + tB)), JSON.stringify([pA, pB]));
  check('another network\'s FIRST block was not added either (root does not match)', p1B?.tamam !== true && (await firstBlock(B))?.onceki === root('test-b'), JSON.stringify(p1B) + ' ' + i1A?.yukseklik);
  // both chains go their own way
  const [yA, yB] = [await height(A), await height(B)];
  await until(async () => (await height(A)) >= yA + 3 && (await height(B)) >= yB + 3, 30000);
  const [sA, sB] = [await firstBlock(A), await firstBlock(B)];
  check('both networks move on their own chain; their first blocks did not change', (await height(A)) >= yA + 3 && (await height(B)) >= yB + 3 && sA?.onceki === root('test-1') && sB?.onceki === root('test-b'), JSON.stringify([await height(A), await height(B)]));

  // C: a new node of the same network (--network test-1, peer A): takes the rules with the given hash from its peer, catches up with the chain
  start(C, ['--network', 'test-1', '--peers', u(A), ...await joinArgs(u(A)), '--mine', '0']); await ready(C);
  const ys = await until(async () => { const t = await tip(A); return !!(await get(u(C) + '/block/' + t)); }, 40000);
  check(`a new node of the same network caught up with the chain (${(ys / 1000).toFixed(1)} s)`, ys >= 0 && (await get(u(C) + '/rules'))?.network === 'test-1', 'C height ' + (await height(C)));

  // D: a node asking for another network takes A's rules by hash: the network does not match, it does NOT start (exit code 3)
  const d = start(D, ['--network', 'test-2', '--peers', u(A), ...await joinArgs(u(A)), '--mine', '0']);
  const dk = await Promise.race([d.done, sleep(20000).then(() => 'still-running')]);
  check('a node asking for another network name did not start when the peer\'s rules did not match (exit 3, "NETWORK MISMATCH")', dk === 3 && /NETWORK MISMATCH/.test(outputs.get(D)), 'exit ' + dk + ' ' + outputs.get(D).slice(-200));
  procs.delete(D);

  // E: invalid network name
  const e = start(E, ['--network', 'Test 1!', '--block-time', '1']);
  const ek = await Promise.race([e.done, sleep(10000).then(() => 'still-running')]);
  check('the node did not start with an invalid network name', ek === 3 && /INVALID NETWORK NAME/.test(outputs.get(E)), 'exit ' + ek);
  procs.delete(E);

  // A stops; the same data dir does not open with a wrong network name, and opened without a name it keeps its chain
  const before = await height(A);
  await stop(A);
  const onDisk = JSON.parse(readFileSync(join(folder(A), 'rules.json'), 'utf8'));
  check('the network name is in rules.json on disk', onDisk.network === 'test-1');
  const y = start(A, ['--network', 'test-9', '--block-time', '1']);
  const yk = await Promise.race([y.done, sleep(20000).then(() => 'still-running')]);
  check('the data dir did not open with another network name', yk === 3 && /NETWORK MISMATCH/.test(outputs.get(A)), 'exit ' + yk);
  procs.delete(A);
  start(A, ['--block-time', '1']); await ready(A);
  const ds = await until(async () => (await height(A)) > before, 40000);
  check('the same dir opened without --network learned its network from the rules and continued its chain', ds >= 0 && (await firstBlock(A))?.onceki === root('test-1') && (await get(u(A) + '/rules'))?.network === 'test-1', 'height ' + (await height(A)) + ' before ' + before);
} finally {
  for (const p of procs.values()) p.kill();
  await sleep(800);
  try { rmSync(temp, { recursive: true, force: true }); } catch {}
}
console.log(`\n${ok} ok, ${failed} failed`);
process.exit(failed ? 1 : 0);
