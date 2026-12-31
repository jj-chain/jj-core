// Finality v2 on three Rust nodes on free ports, a prober, a temporary folder. Never touches a live network.
// The rules name the three node identities as first members (lib/first-members.mjs). Two of three votes are not more than two thirds: while the third
// node is not there no block is final, and the others say whom they wait for. Then the nodes sign v2 votes, gossip them
// (POST /vote), include them in blocks, and finality v2 must advance: /status shows it, /confirmed shows the kilit height.
// Usage: node tests/e2e/finality-v2-test.mjs
import { spawn, spawnSync } from 'node:child_process';
import { mkdtempSync, rmSync, readFileSync, existsSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { join, dirname } from 'node:path';
import { fileURLToPath } from 'node:url';
import { wallet } from './lib/protocol.mjs';
import { freePorts } from './lib/ports.mjs';
import { addresses } from './lib/first-members.mjs';

const HERE = dirname(fileURLToPath(import.meta.url)), ROOT = join(HERE, '..', '..');
const bin = (name) => join(ROOT, 'target', 'release', name + (process.platform === 'win32' ? '.exe' : ''));
const NODE = bin('node'), JJNET = bin('jjnet');
const temp = mkdtempSync(join(tmpdir(), 'jj-finality-v2-')), proberKey = join(temp, 'deneyici.json'), processes = new Map(), outputs = new Map();
let ok = 0, failed = 0;
const check = (name, condition, detail = '') => { if (condition) { ok++; console.log('  ok     ' + name); } else { failed++; console.log('  FAIL   ' + name + (detail ? '  -> ' + detail : '')); } };
const sleep = (ms) => new Promise((r) => setTimeout(r, ms));
const get = async (url) => { try { const r = await fetch(url, { signal: AbortSignal.timeout(4000) }); return r.ok ? await r.json() : null; } catch { return null; } };
const D = (port) => 'http://127.0.0.1:' + port;
const until = async (condition, s) => { for (let i = 0; i < s * 4; i++) { if (await condition()) return true; await sleep(250); } return false; };
const proberAddress = spawnSync(JJNET, ['prober', '--key', proberKey, '--address'], { encoding: 'utf8' }).stdout.trim();
const PORTS = await freePorts(3), FIRST = addresses(JJNET, PORTS.map((p) => join(temp, 'd' + p)));
const start = (port, reward) => {
  const peers = PORTS.filter((p) => p !== port).map(D).join(',');
  const p = spawn(NODE, ['--port', String(port), '--name', 'v' + port, '--peers', peers, '--randomx-initial-work', '16', '--rate', '10', '--prober', proberAddress,
    '--reward', reward, '--data', join(temp, 'd' + port), '--network', 'finality-1', '--block-time', '1', '--first-members', FIRST.join(',')], { stdio: ['ignore', 'pipe', 'pipe'] });
  p.stdout.on('data', (d) => outputs.set(port, (outputs.get(port) || '') + d)); p.stderr.on('data', (d) => outputs.set(port, (outputs.get(port) || '') + d));
  processes.set(port, p); return p;
};

try {
  const rewards = new Map(PORTS.map((p) => [p, wallet().address]));
  const [A, B, C] = PORTS;
  for (const port of [A, B]) start(port, rewards.get(port));
  const two = () => Promise.all([A, B].map((p) => get(D(p) + '/status')));
  let w = [];
  await until(async () => { w = await two(); return w.every((s) => s?.yukseklik >= 6 && s.finalityV2.firstMembers?.voted === 2); }, 60);
  const rules = await get(D(A) + '/rules');
  check('the rules name the three nodes as first members', JSON.stringify(rules?.firstMembers) === JSON.stringify(FIRST), JSON.stringify(rules));
  check('two of three vote: only the root is final', w.every((s) => s?.finalityV2?.active && s.finalityV2.final.height === 0 && s.yukseklik >= 6), JSON.stringify(w.map((s) => s?.finalityV2)));
  check('/status names the first member without a vote', w.every((s) => { const f = s?.finalityV2?.firstMembers; return f?.count === 3 && f.voted === 2 && JSON.stringify(f.missing) === JSON.stringify([FIRST[2]]); }), JSON.stringify(w.map((s) => s?.finalityV2?.firstMembers)));
  const said = () => [A, B].every((p) => /finality begins with the 3 first members of the rules.*; 2 have a vote in the chain/.test(outputs.get(p) || ''));
  await until(said, 20);      // a node looks every 5 s whether it has changed
  check('the log says how many have voted', said(), (outputs.get(A) || '').slice(-600));
  start(C, rewards.get(C));
  const pr = spawn(JJNET, ['prober', '--nodes', PORTS.map(D).join(','), '--key', proberKey, '--interval', '2'], { stdio: 'ignore' }); processes.set('prober', pr);
  const alone = Math.max(...w.map((s) => s?.yukseklik ?? 0));
  let st = [];
  const reached = await until(async () => {
    st = await Promise.all(PORTS.map((p) => get(D(p) + '/status')));
    return st.every((s) => s?.finalityV2?.active && s.finalityV2.final.height >= alone + 3);
  }, 150);
  const v = st.map((s) => s?.finalityV2);
  check(`all three nodes reach a v2 final from votes (finals ${v.map((x) => x?.final?.height)}, justified ${v.map((x) => x?.justified?.height)})`, reached);
  check('nothing is said about the first members any more', v.every((x) => x && !x.firstMembers && !x.startWarning), JSON.stringify(v.map((x) => [x?.firstMembers, x?.startWarning])));
  check('each node is a member of the epoch set, the set has three members', v.every((x) => x?.member && x.epochSetSize === 3), JSON.stringify(v.map((x) => [x?.member, x?.epochSetSize])));
  check('no RECOVERY, no halt, vote logs ok', v.every((x) => x && !x.recovery && !x.halted && x.voteLog === 'ok'), JSON.stringify(v.map((x) => [x?.recovery, x?.halted, x?.voteLog])));
  const c = await get(D(PORTS[0]) + '/confirmed?h=1');
  check(`/confirmed: kilit height ${c?.yukseklik}, block 1 shows "kilit"`, c?.yukseklik >= alone && c?.finalityV2?.lock === 'kilit', JSON.stringify(c));
  const open = await get(D(PORTS[0]) + '/confirmed?h=' + ((st[0]?.yukseklik ?? 0) + 5));
  check('a block above the tip shows "open"', open?.finalityV2?.lock === 'open', JSON.stringify(open?.finalityV2));
  const logs = PORTS.map((p) => join(temp, 'd' + p, 'oy-kaydi.jsonl'));
  check('every node keeps a vote log on disk', logs.every((f) => existsSync(f) && readFileSync(f, 'utf8').trim().split('\n').length >= 3));
  const bad = PORTS.map((p) => (outputs.get(p) || '').split('\n').filter((s) => /MINED BLOCK REJECTED|panicked|CONFLICTING FINALITY/.test(s)).length);
  check('no rejected mined block, no crash, no halt in the logs', bad.every((x) => x === 0), JSON.stringify(bad));
} finally {
  for (const p of processes.values()) p.kill();
  await sleep(700);
  try { rmSync(temp, { recursive: true, force: true }); } catch {}
}
console.log(`\n${ok} ok, ${failed} failed`);
process.exit(failed ? 1 : 0);
