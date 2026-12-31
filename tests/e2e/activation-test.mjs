// Rules that become active on a network that is already running, in two waves, as docs/UPGRADING.md describes it ("Rules changes and future heights"):
// every node is stopped, gets a rules.json with a future height, and starts again; then the chain goes over the height with real mining.
//   Start:  one prober, and the commitment to a name locks half of its price.
//   Wave 1: a tenth is enough from H1 on (`params`). One node (C) does not get the file in time, and comes back later.
//   Wave 2: proberSetHeight, proberRecordHeight and two more probers (proberSchedule) at H2.
// Three nodes on free ports, three real probers, the real wallet. A temporary folder; never touches a live network. Usage: node tests/e2e/activation-test.mjs
import { spawn, spawnSync } from 'node:child_process';
import { mkdtempSync, mkdirSync, readFileSync, rmSync, writeFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { join, dirname } from 'node:path';
import { fileURLToPath } from 'node:url';
import { freePorts } from './lib/ports.mjs';

const ROOT = join(dirname(fileURLToPath(import.meta.url)), '..', '..');
const bin = (name) => join(ROOT, 'target', 'release', name + (process.platform === 'win32' ? '.exe' : ''));
const NODE = bin('node'), JJNET = bin('jjnet'), [A, B, C] = await freePorts(3), ALL = [A, B, C];
const temp = mkdtempSync(join(tmpdir(), 'jj-activation-')), keystore = join(temp, 'wallet.json'), P = 'activation test\n', nodes = new Map(), others = [];
let ok = 0, failed = 0, log = '';
const check = (name, condition, detail = '') => { if (condition) { ok++; console.log('  ok     ' + name); } else { failed++; console.log('  FAIL   ' + name + (detail ? '  -> ' + String(detail).slice(0, 600) : '')); } };
const sleep = (ms) => new Promise((r) => setTimeout(r, ms));
const u = (port) => 'http://127.0.0.1:' + port, data = (port) => join(temp, 'd' + port);
const get = async (url) => { try { const r = await fetch(url, { signal: AbortSignal.timeout(8000) }); return r.ok ? await r.json() : null; } catch { return null; } };
const until = async (condition, s) => { for (const t = Date.now(); Date.now() - t < s * 1000;) { if (await condition()) return true; await sleep(250); } return false; };
const status = (port) => get(u(port) + '/status');
const height = async (port) => (await status(port))?.yukseklik ?? 0;
const run = (program, args) => { const p = spawn(program, args, { stdio: ['ignore', 'pipe', 'pipe'] }); for (const s of [p.stdout, p.stderr]) s.on('data', (d) => { log += d; }); return p; };
const wallet = (...a) => { const r = spawnSync(JJNET, [...a, '--keystore', keystore, '--node', u(A)], { input: P + P, encoding: 'utf8', timeout: 120000 }); return { code: r.status, output: (r.stdout || '') + (r.stderr || '') }; };
let reward = '';
const start = (port) => nodes.set(port, run(NODE, ['--port', String(port), '--name', 'w' + port, '--peers', ALL.filter((p) => p !== port).map(u).join(','), '--rate', '1500', '--reward', reward, '--data', data(port), '--discovery-interval', '3']));
const stop = async (port) => { const p = nodes.get(port), gone = new Promise((r) => p.once('exit', r)); p.kill(); await gone; };
const rulesOf = (port) => JSON.parse(readFileSync(join(data(port), 'rules.json'), 'utf8'));
const upgrade = async (port, keys) => { await stop(port); writeFileSync(join(data(port), 'rules.json'), JSON.stringify({ ...rulesOf(port), ...keys })); start(port); };
const same = (ports, s) => until(async () => { const l = await Promise.all(ports.map(status)); return l.every((x) => x && x.tepe === l[0].tepe); }, s);
const chain = async (port) => (await get(u(port) + '/chain')) ?? [];
const txs = async (port, f) => (await chain(port)).flatMap((b) => b.txler.filter(f).map((t) => ({ height: b.yukseklik, t })));
const message = (s, id) => s?.puan?.mesaj?.[id] ?? 0;

try {
  check('a wallet', wallet('create', '--network', 'activation-1').code === 0);
  reward = wallet('address', '--internal', '1').output.trim().split(/\s+/).pop();
  const keys = [1, 2, 3].map((i) => join(temp, `prober-${i}.json`)), probers = keys.map((k) => spawnSync(JJNET, ['prober', '--key', k, '--address'], { encoding: 'utf8' }).stdout.trim());
  const rules = { network: 'activation-1', blockTime: 1000, window: 20, initialWork: 3000, scoreHeight: 1, minFee: 100000, probers: [probers[0]], params: [{ height: 0, values: { nameDepositBps: 5000 } }] };
  for (const p of ALL) { mkdirSync(data(p)); writeFileSync(join(data(p), 'rules.json'), JSON.stringify(rules)); start(p); }
  const probe = (i) => others.push(run(JJNET, ['prober', '--nodes', ALL.map(u).join(','), '--key', keys[i], '--interval', '2', '--mail-wait', '1']));
  check('three nodes run with the old rules', await until(async () => (await Promise.all(ALL.map(status))).every(Boolean), 30), log.slice(-1500));
  const ids = (await Promise.all(ALL.map(status))).map((s) => s.adres);
  probe(0);
  check('all three are scored', await until(async () => { const s = await status(A); return ids.every((i) => message(s, i) >= 0.6); }, 120), JSON.stringify((await status(A))?.puan));
  const little = wallet('name-register', 'before-it', '--deposit', '0.1'), early = wallet('name-register', 'before-it', '--deposit', '0.5');
  check('a name is bought with half of its price as deposit, and not with less', little.code !== 0 && /at least 0[.,]50/.test(little.output) && early.code === 0 && /step 2\/2/.test(early.output), little.output + early.output);

  // wave 1
  const H1 = await height(A) + 45, wave1 = { params: [...rules.params, { height: H1, values: { nameDepositBps: 1000 } }] };
  for (const p of [A, B]) await upgrade(p, wave1);
  check('two of three nodes have the new file; the chain goes on with all three', await until(async () => (await height(A)) > 0 && (await height(B)) > 0, 30) && await same(ALL, 40) && await height(A) < H1, `height ${await height(A)}, H1 ${H1}`);
  check('the old and the new file warn about each other', await until(async () => [await status(A), await status(C)].every((s) => (s?.peerWarnings ?? []).some((w) => w.includes(`height ${H1}`))), 30), JSON.stringify([(await status(A))?.peerWarnings, (await status(C))?.peerWarnings]));
  check(`A and B go over H1 = ${H1} and 10 blocks further, together`, await until(async () => await height(A) >= H1 + 10, 120) && await same([A, B], 20), String(await height(A)));
  const list = await chain(A), fork = (l, m) => { const own = new Set(m.map((b) => b.hash)); return Math.max(0, ...l.filter((b) => own.has(b.hash)).map((b) => b.yukseklik)); };
  check('the node with the old file is on its own from there', await until(async () => fork(await chain(A), await chain(C)) < await height(A) - 5, 60), `common up to ${fork(list, await chain(C))}`);
  const late = wallet('name-register', 'after-it', '--deposit', '0.1');
  check('a name is bought by the new rule', late.code === 0 && /step 2\/2/.test(late.output), late.output);
  const owner = (await get(u(A) + '/name/before-it'))?.sahip;
  check('the new name arrives, the old one is still there, with the same owner', await until(async () => (await get(u(B) + '/name/after-it'))?.sahip === owner && !!owner, 30), owner);
  // B had it; A can be a block behind
  const named = () => txs(A, (t) => t.tur === 'isim' || t.tur === 'isim-niyet');
  await until(async () => (await named()).length >= 4, 20);
  const names = await named();
  const deposits = names.filter((x) => x.t.tur === 'isim-niyet');
  check('in the chain: half of the price is locked below H1, a tenth from H1 on, and both names are there', names.length === 4 && deposits.length === 2 && deposits.every(({ height: h, t }) => t.depozito === (h < H1 ? 50_000_000 : 10_000_000)) && deposits[0].height < H1 && deposits[1].height >= H1, JSON.stringify(names.map((x) => [x.height, x.t.tur, x.t.depozito])));
  await upgrade(C, wave1);
  check('the late node gets the file, leaves its own blocks and follows the others', await until(async () => (await status(C)) !== null, 30) && await same(ALL, 90), JSON.stringify((await Promise.all(ALL.map(status))).map((s) => [s?.yukseklik, s?.tepe?.slice(0, 8)])));

  // wave 2: the new probers run before the height; nobody takes their results yet
  probe(1); probe(2);
  const H2 = await height(A) + 45, wave2 = { proberSetHeight: H2, proberRecordHeight: H2, proberSchedule: [{ height: H2, probers }] };
  for (const p of ALL) await upgrade(p, wave2);
  check('all three nodes have the second file and one chain', await until(async () => (await Promise.all(ALL.map(height))).every((h) => h > 0), 30) && await same(ALL, 60) && await height(A) < H2, `height ${await height(A)}, H2 ${H2}`);
  // no node may lose its score at the height
  const low = [];
  const over = await until(async () => { const s = await status(A); for (const i of ids) if (s && message(s, i) < 0.6) low.push([s.yukseklik, message(s, i)]); return (s?.yukseklik ?? 0) >= H2 + 25; }, 180);
  check(`the chain goes over H2 = ${H2} and 25 blocks further`, over && await same(ALL, 30), String(await height(A)));
  check('no node lost its score on the way', low.length === 0, JSON.stringify(low.slice(0, 5)));
  // Three nodes mine, so the last blocks below H2 can be left for others while the tip is over it. Their single results are refused from there on, and the next number of the
  // first prober at the node is lower than before: that is believed after 60 looks only (docs/PROBERS.md), longer than these 25 blocks take
  const probes = () => txs(A, (t) => t.tur === 'deneme' || t.tur === 'denemeler'), after = (l) => l.filter((x) => x.height >= H2), crossed = () => (log.match(/the height for records is here; given up/g) ?? []).length;
  await until(async () => crossed() >= 3 && new Set(after(await probes()).map((x) => x.t.gon)).size === 3, 150);
  const results = await probes(), said = () => log.split('\n').filter((l) => /height for records|rounds wait: |looks the node/.test(l)).slice(-4).join(' | ');
  check('below H2 only single results of the first prober', results.some((x) => x.height < H2) && results.filter((x) => x.height < H2).every((x) => x.t.tur === 'deneme' && x.t.gon === probers[0]));
  check('from H2 on only records, of all three probers', after(results).every((x) => x.t.tur === 'denemeler') && new Set(after(results).map((x) => x.t.gon)).size === 3, JSON.stringify([...new Set(after(results).map((x) => x.t.tur + x.t.gon.slice(-6)))]) + ' ' + said());
  check('each prober says once that it starts over there', crossed() === 3, said());
  const all = await Promise.all(ALL.map(status));
  check('all nodes on one chain with one version', await same(ALL, 30) && all.every((s) => s?.version === all[0]?.version), '');
  await stop(B); start(B);
  check('a restarted node reads the chain over both heights and follows', await until(async () => await height(B) >= H2, 40) && await same(ALL, 40));
  check('no rejected block of our own, no crash', !/MINED BLOCK REJECTED|panicked/.test(log), log.split('\n').filter((l) => /REJECTED|panicked/.test(l)).slice(0, 3).join(' | '));
} catch (e) { check('the test runs to its end', false, e.stack); } finally {
  for (const p of [...nodes.values(), ...others]) p.kill();
  await sleep(700);
  try { rmSync(temp, { recursive: true, force: true }); } catch {}
}
console.log(`\n${ok} ok, ${failed} failed`);
process.exit(failed ? 1 : 0);
