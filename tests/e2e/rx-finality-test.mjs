// Does block finality go on when the key of RandomX changes: three Rust nodes on free ports, a prober, temporary folder. Never touches a live network.
// The three nodes are first members (lib/first-members.mjs). With an epoch of 48 blocks and a lag of 8, block 57 is the first with the second key:
// above the first finals. From there on each node needs a new machine (256 MB), and finality must keep going.
// Usage: node tests/e2e/rx-finality-test.mjs
import { spawn, spawnSync } from 'node:child_process';
import { mkdtempSync, rmSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { join, dirname } from 'node:path';
import { fileURLToPath } from 'node:url';
import { wallet } from './lib/protocol.mjs';
import { waitUntil } from './lib/wait.mjs';
import { freePorts } from './lib/ports.mjs';
import { addresses } from './lib/first-members.mjs';

const HERE = dirname(fileURLToPath(import.meta.url)), ROOT = join(HERE, '..', '..');
const bin = (name) => join(ROOT, 'target', 'release', name + (process.platform === 'win32' ? '.exe' : ''));
const NODE = bin('node'), JJNET = bin('jjnet');
const temp = mkdtempSync(join(tmpdir(), 'jj-rx-finality-')), proberKey = join(temp, 'deneyici.json'), processes = new Map(), outputs = new Map();
let ok = 0, failed = 0;
const check = (name, condition, detail = '') => { if (condition) { ok++; console.log('  ok     ' + name); } else { failed++; console.log('  FAIL   ' + name + (detail ? '  -> ' + detail : '')); } };
const sleep = (ms) => new Promise((r) => setTimeout(r, ms));
const get = async (url) => { try { const r = await fetch(url, { signal: AbortSignal.timeout(4000) }); return r.ok ? await r.json() : null; } catch { return null; } };
const D = (port) => 'http://127.0.0.1:' + port;
const until = async (condition, s) => { for (let i = 0; i < s * 4; i++) { if (await condition()) return true; await sleep(250); } return false; };
const EPOCH = 48, LAG = 8, SWITCH = EPOCH + LAG + 1;      // the first block with the second key
// the prober is the Rust one (`jjnet prober`); with --address it creates the key file if needed and prints the prober's address
const proberAddress = spawnSync(JJNET, ['prober', '--key', proberKey, '--address'], { encoding: 'utf8' }).stdout.trim();
const [A, B, C] = await freePorts(3), ALL = [A, B, C], rewards = new Map(ALL.map((p) => [p, wallet().address])), w1 = { address: rewards.get(A) }, w2 = { address: rewards.get(B) };
const FIRST = addresses(JJNET, ALL.map((p) => join(temp, 'd' + p)));
const start = (port) => {
  const p = spawn(NODE, ['--port', String(port), '--name', 'f' + port, '--peers', ALL.filter((p) => p !== port).map(D).join(','), '--rate', '10', '--prober', proberAddress, '--reward', rewards.get(port), '--data', join(temp, 'd' + port),
    '--network', 'finality-5', '--block-time', '1', '--randomx-epoch', String(EPOCH), '--randomx-lag', String(LAG), '--randomx-initial-work', '40', '--first-members', FIRST.join(',')], { stdio: ['ignore', 'pipe', 'pipe'] });
  p.stdout.on('data', (d) => outputs.set(port, (outputs.get(port) || '') + d)); p.stderr.on('data', (d) => outputs.set(port, (outputs.get(port) || '') + d));
  processes.set(port, p); return p;
};
const statuses = () => Promise.all(ALL.map((p) => get(D(p) + '/status')));
const stop = async (ports) => { for (const p of ports) { processes.get(p)?.kill(); processes.delete(p); } await sleep(1200); };      // fixed wait: the programs end

try {
  for (const p of ALL) start(p);
  const bound = await until(async () => (await statuses()).every((s, i) => s?.bag === rewards.get(ALL[i])), 40);
  check('the nodes wrote their reward bind to the chain', bound);
  const pr = spawn(JJNET, ['prober', '--nodes', ALL.map(D).join(','), '--key', proberKey, '--interval', '2'], { stdio: 'ignore' }); processes.set('prober', pr);
  let st = [];
  await until(async () => { st = await statuses(); return st.every((s) => s?.uye && s.kilitYuksekligi > 3); }, 60);
  check(`with the first key: the nodes are finality members, blocks get finalized (height ${st[0]?.yukseklik}, finalized ${st.map((s) => s?.kilitYuksekligi)}, second key from height ${SWITCH})`, st.every((s) => s?.uye && s.kilitYuksekligi > 3 && s.yukseklik < SWITCH), `member ${st.map((s) => s?.uye)}`);
  const passed = await until(async () => (await get(D(A) + '/tip'))?.yukseklik >= SWITCH + 3, 120);
  check('the chain passed the change of the key', passed, JSON.stringify(await get(D(A) + '/tip')));
  // 45 seconds after the change: the finalized height must follow right behind the chain (a block is final once the votes for it and for the next one are in blocks), the nodes must stay on the same tip.
  // All three members have to vote for the same block, so one vote that comes late holds up a few heights: 2 to 5 blocks behind is usual, up to 9 was seen. Finality that stops falls behind by a block a second
  let reads = 0, behind = 0, apart = 0, mostBehind = 0;
  for (let i = 0; i < 30; i++) {
    await sleep(1500);      // fixed wait: one reading every 1.5 s
    const l = await statuses();
    reads++; if (!l.every(Boolean)) { apart++; continue; }
    const gap = Math.max(...l.map((s) => s.yukseklik - s.kilitYuksekligi)), heights = l.map((s) => s.yukseklik); mostBehind = Math.max(mostBehind, gap);
    if (gap > 5) behind++;
    if (Math.max(...heights) - Math.min(...heights) > 2) apart++;
  }
  await waitUntil(async () => { st = await statuses(); return st.every((s) => s?.kilitYuksekligi > SWITCH + 5); }, { most: 90 });
  const a = st[0];
  check(`finality keeps going after the change: in ${behind} of ${reads} reads finality was more than 5 blocks behind (at most ${mostBehind}); height ${a?.yukseklik}, finalized ${a?.kilitYuksekligi}`, behind <= 6 && mostBehind <= 12 && st.every((s) => s?.kilitYuksekligi > SWITCH + 5));
  check('all are still finality members after it and move together, and none halted', st.every((s) => s?.uye && !s.finalityV2?.halted && !s.finalityV2?.recovery) && apart === 0, `member ${st.map((s) => s?.uye)}, apart ${apart}`);
  const chain = (await get(D(A) + '/chain')) || [], rx = chain.filter((b) => b.yukseklik >= SWITCH), miners = new Set(rx.map((b) => b.kazan));
  check(`every node mined blocks with the second key (${rx.length} blocks); rewards go to their wallets`, miners.size === 3 && a?.bakiye?.[w1.address] > 0 && a?.bakiye?.[w2.address] > 0, `${miners.size} miners`);
  check('in these blocks the service share goes to the wallet of the node that did not mine the block', rx.some((b) => (b.kazan === w1.address && b.odeme?.[w2.address] > 0) || (b.kazan === w2.address && b.odeme?.[w1.address] > 0)));
  // one node restarts: it loads the chain and the finality state from disk, finality keeps going
  await stop([B]);
  const aloneHeight = (await get(D(A) + '/status'))?.yukseklik;
  start(B);
  const back = await until(async () => { const x = await get(D(A) + '/status'), y = await get(D(B) + '/status'); return x && y && y.uye && x.tepe === y.tepe && x.kilitYuksekligi > aloneHeight + 3 && y.kilitYuksekligi > aloneHeight + 3; }, 90);
  const last = await get(D(B) + '/status');
  check(`the restarted node loaded the chain from disk, finality moved on again (height ${last?.yukseklik}, finalized ${last?.kilitYuksekligi})`, back, `height while alone ${aloneHeight}`);
  const bad = ALL.map((p) => (outputs.get(p) || '').split('\n').filter((s) => /MINED BLOCK REJECTED|panicked|CONFLICTING FINALITY/.test(s)).length);
  check('no rejected mined block and no crash in the node logs', bad.every((x) => x === 0), JSON.stringify(bad));
} finally {
  for (const p of processes.values()) p.kill();
  await sleep(700);
  try { rmSync(temp, { recursive: true, force: true }); } catch {}
}
console.log(`\n${ok} ok, ${failed} failed`);
process.exit(failed ? 1 : 0);
