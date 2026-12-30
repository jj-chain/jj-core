// Two versions of the program. Which of the two tests runs is decided by their numbers:
// - both of 0.3 or later, in one network: does an upgrade, one node after the other, keep one chain? And the way back, before any height is reached?
// - one of 0.2 or earlier: they have no network in common. Does each refuse the folder and the rules of the other, say so, and change nothing? And does the other then go on with its folder?
//   node tests/e2e/two-versions-test.mjs --old <jjnet of the earlier version> [--new <jjnet>]      (default: target/release/jjnet)
// The prober of one version must be able to test the nodes of the other (mail, messages, sites): where it cannot, they lose their scores and their membership, and the test says
// that the start block could not be set. Then all nodes and probers have to be upgraded together.
// (Two versions of 0.2 are compared by this file as it is on the branch of 0.2.)
// Run by .github/workflows/by-hand.yml. At most three nodes on free ports, all finality members, every rule of a new network active. A temporary folder; never touches a live network.
import { spawn, spawnSync } from 'node:child_process';
import { createHash } from 'node:crypto';
import { existsSync, mkdtempSync, mkdirSync, readdirSync, readFileSync, rmSync, statSync, writeFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { join, dirname, resolve } from 'node:path';
import { fileURLToPath } from 'node:url';
import { pinFinalityStart } from './lib/finality-start.mjs';
import { freePorts } from './lib/ports.mjs';

const ROOT = join(dirname(fileURLToPath(import.meta.url)), '..', '..'), option = (name) => { const i = process.argv.indexOf(name); return i > 0 ? resolve(process.argv[i + 1]) : null; };
const OLD = option('--old'), NEW = option('--new') ?? join(ROOT, 'target', 'release', 'jjnet' + (process.platform === 'win32' ? '.exe' : ''));
if (!OLD) { console.log('usage: two-versions-test.mjs --old <jjnet of the earlier version> [--new <jjnet>]'); process.exit(2); }
const [A, B, C] = await freePorts(3), ALL = [A, B, C], temp = mkdtempSync(join(tmpdir(), 'jj-two-versions-')), P = 'two versions test\n';
const nodes = new Map(), program = new Map([[A, OLD], [B, NEW], [C, OLD]]), rewards = new Map(), address = new Map(), others = [];
let ok = 0, failed = 0, log = '';
const check = (name, condition, detail = '') => { if (condition) { ok++; console.log('  ok     ' + name); } else { failed++; console.log('  FAIL   ' + name + (detail ? '  -> ' + String(detail).slice(0, 700) : '')); } };
const sleep = (ms) => new Promise((r) => setTimeout(r, ms));
const u = (port) => 'http://127.0.0.1:' + port, data = (port) => join(temp, 'd' + port);
const get = async (url) => { try { const r = await fetch(url, { signal: AbortSignal.timeout(8000) }); return r.ok ? await r.json() : null; } catch { return null; } };
const until = async (condition, s) => { for (const t = Date.now(); Date.now() - t < s * 1000;) { if (await condition()) return true; await sleep(250); } return false; };
const status = (port) => get(u(port) + '/status');
const run = (exe, args) => { const p = spawn(exe, args, { stdio: ['ignore', 'pipe', 'pipe'], env: { ...process.env, JJ_DATA: temp } }); for (const s of [p.stdout, p.stderr]) s.on('data', (d) => { log += d; }); return p; };
const tool = (exe, keystore, port, ...a) => { const r = spawnSync(exe, [...a, '--keystore', join(temp, keystore), '--node', u(port)], { input: P + P, encoding: 'utf8', timeout: 120000 }); return { code: r.status, output: ((r.stdout || '') + (r.stderr || '')).trim() }; };
const start = (port) => nodes.set(port, run(program.get(port), ['node', '--port', String(port), '--name', 'n' + port, '--peers', ALL.filter((p) => p !== port).map(u).join(','), '--rate', '2000', '--reward', rewards.get(port), '--data', data(port)]));
const stop = async (ports) => { for (const p of ports) { const n = nodes.get(p); if (!n || n.exitCode !== null) continue; const gone = new Promise((r) => n.once('exit', r)); n.kill(); await gone; } };
const same = (s) => until(async () => { const l = await Promise.all(ALL.map(status)); return l.every((x) => x && x.tepe === l[0].tepe && x.arz === l[0].arz && JSON.stringify(x.puan) === JSON.stringify(l[0].puan)); }, s);
const height = async () => (await status(A))?.yukseklik ?? 0;
const final = async () => (await Promise.all(ALL.map(status))).map((s) => s?.finalityV2?.final?.height ?? 0);
// the finals of all nodes move on, with votes of both versions (three members: more than two thirds means all three)
const finals = async (what) => { const f = Math.max(...await final()); check(what, await until(async () => (await final()).every((x) => x >= f + 5), 90), JSON.stringify(await final())); };

// ---- a program of 0.2 and one of 0.3
/** every file of a folder with its bytes, and every folder in it */
const all = (d) => Object.fromEntries(readdirSync(d, { recursive: true }).map(String).sort().map((f) => [f, statSync(join(d, f)).isDirectory() ? null : readFileSync(join(d, f)).toString('hex')]));
/** the node of this program on this folder: it must end by itself */
const refused = (exe, dir, ...more) => { const r = spawnSync(exe, ['node', '--port', String(C), '--name', 'refused', '--data', dir, ...more], { encoding: 'utf8', timeout: 60000, env: { ...process.env, JJ_DATA: temp } }); return { code: r.status, output: (r.stdout || '') + (r.stderr || '') }; };
async function apart() {
  const sides = [[A, OLD, NEW, 'of-the-old', /RULES INVALID: these rules are of a network of jjnet 0\.2 .*use jjnet 0\.2 for that network/], [B, NEW, OLD, 'of-the-new', /RULES INVALID: /]];
  for (const [port, own, other, network, says] of sides) {
    const what = own === OLD ? 'the old program' : 'the new program', whose = own === OLD ? 'the new program' : 'the old program', dir = data(port), nr = async () => (await status(port))?.yukseklik ?? 0;
    const run_ = () => nodes.set(port, run(own, ['node', '--port', String(port), '--name', 'n' + port, '--network', network, '--block-time', '1', '--difficulty', '10', '--rate', '2000', '--data', dir]));
    run_();
    check(`${what} has a network of its own with blocks`, await until(async () => await nr() >= 10, 90), log.slice(-800));
    await stop([port]);
    const before = all(dir);
    for (const [name, more] of [['', []], [', with the name of the network', ['--network', network]], [', with a peer and without mining', ['--peers', u(port), '--mine', '0']]]) {
      const r = refused(other, dir, ...more);
      check(`${whose} does not open that folder${name}, and says why`, r.code === 3 && says.test(r.output) && (other === OLD || r.output.includes('Nothing was changed')), `${r.code} ${r.output.slice(-500)}`);
      const now = all(dir), changed = [...new Set([...Object.keys(before), ...Object.keys(now)])].filter((f) => before[f] !== now[f]);
      check('  and nothing in it has changed', changed.length === 0, changed.join(', '));
    }
    const height = before['zincir.jsonl'] ? Buffer.from(before['zincir.jsonl'], 'hex').toString().trim().split('\n').length : 0;
    run_();
    check(`${what} goes on with its folder`, height >= 10 && await until(async () => await nr() >= height + 3, 60), `${await nr()} after ${height}`);
    // an empty folder, and the rules come from that node: they are not written either
    const rules = await (await fetch(u(port) + '/status', { signal: AbortSignal.timeout(8000) })).json().catch(() => ({})), empty = join(temp, 'empty-' + port);
    const r = refused(other, empty, '--peers', u(port), '--rules-hash', String(rules.rulesHash));
    check(`${whose} does not take the rules of that network from its node`, r.code === 3 && says.test(r.output), `${r.code} ${r.output.slice(-500)}`);
    check('  and writes no rules and no chain', !existsSync(join(empty, 'rules.json')) && !existsSync(join(empty, 'zincir.jsonl')));
  }
}

async function together() {
  for (const p of ALL) { tool(program.get(p), `w${p}.json`, p, 'create', '--network', 'two-versions'); rewards.set(p, tool(program.get(p), `w${p}.json`, p, 'address', '--internal', '1').output.split(/\s+/).pop()); address.set(p, tool(program.get(p), `w${p}.json`, p, 'address').output.split(/\s+/).pop()); mkdirSync(data(p)); }
  const key = join(temp, 'prober.json'), prober = spawnSync(OLD, ['prober', '--key', key, '--address'], { encoding: 'utf8' }).stdout.trim();
  const rules = { network: 'two-versions', networkSigHeight: 1, p2pEncryption: 'require', blockTime: 1000, window: 20, initialWork: 4000, scoreHeight: 1, feeHeight: 1, minFee: 100000, transferHeight: 1, nameCommitHeight: 1,
    proberSetHeight: 1, proberRecordHeight: 1, probers: [prober] };
  for (const p of ALL) { writeFileSync(join(data(p), 'rules.json'), JSON.stringify(rules)); start(p); }
  check('old, new and old run together', await until(async () => (await Promise.all(ALL.map(status))).every(Boolean), 40), log.slice(-1500));
  const probe = (exe) => { const p = run(exe, ['prober', '--nodes', ALL.map(u).join(','), '--key', key, '--interval', '3', '--mail-wait', '1']); others.push(p); return p; };
  let pr = probe(OLD);
  const pin = await pinFinalityStart({ ports: ALL, members: ALL, get, url: u, dataDir: data, stop, start });
  if (!pin) throw new Error('the start block could not be set: ' + JSON.stringify((await status(A))?.puan));
  check(`finality v2 starts at ${pin.H}`, await until(async () => (await final()).every((x) => x >= pin.H), 150), JSON.stringify(await final()));
  await finals('finals go on with the votes of both versions');
  check('the same chain, supply and scores on all three', await same(40));

  // every command of the one version through a node of the other
  const pays = [tool(OLD, `w${A}.json`, B, 'send', address.get(B), '1'), tool(NEW, `w${B}.json`, A, 'send', address.get(A), '1')];
  check('payments: old wallet through the new node, new wallet through an old node', pays.every((x) => x.code === 0), JSON.stringify(pays));
  const names = [tool(OLD, `w${A}.json`, B, 'name-register', 'by-the-old-one'), tool(NEW, `w${B}.json`, A, 'name-register', 'by-the-new-one')];
  check('names the same way', names.every((x) => x.code === 0) && await until(async () => (await Promise.all(ALL.flatMap((p) => ['by-the-old-one', 'by-the-new-one'].map((n) => get(`${u(p)}/name/${n}`))))).every((x) => x?.sahip), 30), JSON.stringify(names));
  // mail is not consensus and may differ between versions: said, not counted
  tool(NEW, `w${C}.json`, B, 'mailbox-open');
  for (const [what, exe, port] of [['old wallet, new node', OLD, B], ['new wallet, old node', NEW, A]]) {
    const m = tool(exe, `w${port === B ? A : B}.json`, port, 'mail-send', address.get(C), 'subject', 'text');
    console.log(`  note   mail, ${what}: ${m.code === 0 ? 'taken' : m.output.split('\n').pop()}`);
  }
  const miners = async () => new Set(((await get(u(A) + '/chain')) ?? []).slice(-60).map((b) => b.kazan));
  check('blocks of all three nodes are in the chain', await until(async () => (await miners()).size === 3, 90), [...await miners()].map((x) => x.slice(-6)).join(' '));

  // the upgrade, one node after the other, and one node the other way
  for (const [port, exe, what] of [[A, NEW, 'an old node becomes a new one'], [C, NEW, 'the last old node too: all are new'], [A, OLD, 'one goes back to the old program']]) {
    await stop([port]); program.set(port, exe); start(port);
    const h = (await status(B))?.yukseklik;
    check(`${what}: it reads its data and follows`, await until(async () => ((await status(port))?.yukseklik ?? 0) > 0, 60) && await same(60), log.slice(-800));
    const v = (await status(port))?.finalityV2;
    check('  it votes again, without quarantine', await until(async () => (await status(port))?.finalityV2?.voteQuarantine === null, 30), JSON.stringify(v));
    await finals(`  finals go on (from height ${h})`);
  }
  pr.kill(); pr = probe(NEW);
  const before = await height();
  check('the new prober writes into the same chain', await until(async () => ((await get(u(A) + '/chain')) ?? []).some((b) => b.yukseklik > before && b.txler.some((t) => t.tur === 'denemeler')), 60));
  check('one chain at the end, no halt, no RECOVERY', await same(60) && (await Promise.all(ALL.map(status))).every((s) => s?.finalityV2 && !s.finalityV2.halted && !s.finalityV2.recovery));
  check('no rejected block of our own, no crash', !/MINED BLOCK REJECTED|panicked|CONFLICTING FINALITY/.test(log), log.split('\n').filter((l) => /REJECTED|panicked|CONFLICTING/.test(l)).slice(0, 3).join(' | '));
}

try {
  const hash = (exe) => createHash('sha256').update(readFileSync(exe)).digest('hex'), version = (exe) => spawnSync(exe, ['--version'], { encoding: 'utf8' }).stdout.trim();
  console.log(`old: ${version(OLD)}\nnew: ${version(NEW)}`);
  check('two different programs', hash(OLD) !== hash(NEW));
  /** is it of 0.2 or earlier? */
  const early = (exe) => { const v = /\b(\d+)\.(\d+)\.\d+/.exec(version(exe)); if (!v) throw new Error('no version number: ' + version(exe)); return +v[1] === 0 && +v[2] < 3; };
  if (early(NEW)) throw new Error('two versions of 0.2: take this file from the branch of 0.2');
  await (early(OLD) ? apart() : together());
} catch (e) { check('the test runs to its end', false, e.stack + log.slice(-600)); } finally {
  for (const p of [...nodes.values(), ...others]) p.kill();
  await sleep(700);
  try { rmSync(temp, { recursive: true, force: true }); } catch {}
}
console.log(`\n${ok} ok, ${failed} failed`);
process.exit(failed ? 1 : 0);
