// scripts/check-names.mjs against networks and services made here: it ends with 0 when everything agrees, and with 1 for each thing that does not, or that cannot be read.
// Nothing leaves this computer. Usage: node tests/e2e/names-check-test.mjs   (needs target/release/bridge-tool)
import { spawn, spawnSync } from 'node:child_process';
import { createServer } from 'node:http';
import { dirname, join } from 'node:path';
import { fileURLToPath } from 'node:url';

const ROOT = join(dirname(fileURLToPath(import.meta.url)), '..', '..'), TOOL = join(ROOT, 'target', 'release', 'bridge-tool' + (process.platform === 'win32' ? '.exe' : ''));
const tool = (...a) => spawnSync(TOOL, a, { encoding: 'utf8' }).stdout.trim();
const C = JSON.parse(tool('contracts')), DAY = 86400, NOW = Math.floor(Date.now() / 1000), END = NOW + 400 * DAY;
const WRAPPER = '0xd4416b13d2b3a9abae7acd5d6c2bbdbe25686401', who = (n) => '0x' + String(n).repeat(40);
const word = (x) => (typeof x === 'string' ? x.replace(/^0x/, '') : BigInt(x).toString(16)).padStart(64, '0');
const label = (n) => tool('label', n.split('.')[0]), number = (n) => BigInt('0x' + label(n)).toString();
let ok = 0, failed = 0;
const check = (name, good, said) => { if (good) ok++; else failed++; console.log(`  ${good ? 'ok    ' : 'FAIL  '} ${name}${good ? '' : '\n' + said}`); };

/** the world as it should be: what the contracts say (to + data -> words) and what the services say (path -> answer) */
function world() {
  const calls = {}, pages = {}, call = (to, data, ...words) => { calls[(to + data).toLowerCase()] = '0x' + words.map(word).join(''); };
  call(C.eth.registry, '0x02571be3' + tool('node', 'eth'), C.eth.registrar);
  call(C['base.eth'].registry, '0x02571be3' + tool('node', 'base.eth'), C['base.eth'].registrar);
  const first = (n, end, owner, wrapped) => {       // of version 1
    call(C.eth.after, '0x44c9af28' + label(n), end + 62 * DAY > NOW ? 1 : 0, end + 62 * DAY, 0, 5, 5);
    call(C.eth.registrar, '0xd6e4fa86' + label(n), end);
    call(C.eth.registrar, '0x6352211e' + label(n), wrapped ? WRAPPER : owner);
    if (wrapped) call(WRAPPER, '0x6352211e' + tool('node', n), owner);
    pages['/there/' + n] = { registrant: { hash: wrapped ? WRAPPER : owner }, wrapped_owner: wrapped ? { hash: owner } : null, expiry_date: new Date((end + 90 * DAY) * 1000).toISOString() };
    pages[`/meta/${C.eth.registrar}/${number(n)}`] = { attributes: [{ trait_type: 'Migration Status', value: 'unmigrated' }] };
  };
  first('plain.eth', END, who(1)); first('wrapped.eth', END, who(2), true); first('ended.eth', NOW - 10 * DAY, who(3)); first('last.eth', NOW - 70 * DAY, who(3));
  call(C.eth.after, '0x44c9af28' + label('moved.eth'), 2, END, who(4), 77, 77); call(C.eth.after, '0x6352211e' + word(77), who(4));
  pages['/there/moved.eth'] = { registrant: { hash: who(9) }, wrapped_owner: null, expiry_date: new Date((END + 28 * DAY) * 1000).toISOString() };
  pages[`/meta/${C.eth.registrar}/${number('moved.eth')}`] = { attributes: [{ trait_type: 'Migration Status', value: 'migrated' }] };
  call(C.eth.after, '0x44c9af28' + label('nobody.eth'), 0, 0, 0, 0, 0);
  call(C['base.eth'].registrar, '0xd6e4fa86' + label('b.base.eth'), END); call(C['base.eth'].registrar, '0x6352211e' + label('b.base.eth'), who(5));
  call(C['base.eth'].registry, '0x02571be3' + tool('node', 'b.base.eth'), who(5));
  pages['/base/' + number('b.base.eth')] = { name: 'b.base.eth', nameExpires: END };
  return { calls, pages, call };
}
let w = world();
const server = createServer((q, a) => {
  const parts = [];
  q.on('data', (d) => parts.push(d));
  q.on('end', () => {
    const say = (code, o) => { a.writeHead(code, { 'content-type': 'application/json', connection: 'close' }); a.end(JSON.stringify(o)); };
    if (q.method !== 'POST') { const p = w.pages[q.url]; return p === 'down' ? say(503, {}) : p ? say(200, p) : say(404, {}); }
    if (w.down === q.url) return say(503, {});
    const { id, params: [{ to, data }] } = JSON.parse(Buffer.concat(parts)), r = w.calls[(to + data).toLowerCase()];
    say(200, r ? { jsonrpc: '2.0', id, result: r } : { jsonrpc: '2.0', id, error: { code: 3, message: 'execution reverted', data: '0x' } });
  });
});
await new Promise((r) => server.listen(0, '127.0.0.1', r));
const at = `http://127.0.0.1:${server.address().port}`;
const run = (names = 'plain.eth,wrapped.eth,ended.eth,last.eth,moved.eth,nobody.eth,b.base.eth') => new Promise((done) => {
  const p = spawn(process.execPath, [join(ROOT, 'scripts', 'check-names.mjs'), '--tool', TOOL, '--eth-rpc', at + '/eth', '--base-rpc', at + '/b', '--blockscout', at + '/there', '--ens-metadata', at + '/meta', '--basenames', at + '/base', '--pause', '10', ...(names ? ['--names', names] : [])]);
  let said = '';
  for (const s of [p.stdout, p.stderr]) s.on('data', (d) => { said += d; });
  p.on('close', (code) => done({ code, said }));
});

let r = await run();
check('all agree: exit code 0, and every line says "same"', r.code === 0 && r.said.trim().split('\n').slice(0, -2).every((l) => l.startsWith('same ')) && r.said.split('\n').filter((l) => l.startsWith('same ')).length === 18, r.said);
/** one thing changes: the run is red, with one line for it, and that line names what it is about */
async function red(name, change, begins, about, names) {
  w = world(); change(w);
  const x = await run(names), lines = x.said.split('\n').filter((l) => /^(DIFFERENT|COULD NOT|NOT LOOKED)/.test(l));
  check(name, x.code === 1 && lines.length >= 1 && lines.every((l) => l.startsWith(begins) && l.includes(about)), x.said);
}
await red('another registrar of eth', (w) => w.call(C.eth.registry, '0x02571be3' + tool('node', 'eth'), who(8)), 'DIFFERENT', 'registrar of eth');
await red('another registrar of base.eth', (w) => w.call(C['base.eth'].registry, '0x02571be3' + tool('node', 'base.eth'), who(8)), 'DIFFERENT', 'registrar of base.eth');
await red('another holder of a plain name', (w) => { w.pages['/there/plain.eth'].registrant.hash = who(8); }, 'DIFFERENT', 'plain.eth: holder');
await red('another holder of a wrapped name', (w) => { w.pages['/there/wrapped.eth'].wrapped_owner.hash = who(8); }, 'DIFFERENT', 'wrapped.eth: holder');
await red('another holder of a moved name', (w) => w.call(C.eth.after, '0x6352211e' + word(77), who(8)), 'DIFFERENT', 'moved.eth: holder');
await red('another holder of a name of Base', (w) => w.call(C['base.eth'].registry, '0x02571be3' + tool('node', 'b.base.eth'), who(8)), 'DIFFERENT', 'b.base.eth: holder');
await red('another end', (w) => { w.pages['/there/plain.eth'].expiry_date = new Date((END + 91 * DAY) * 1000).toISOString(); }, 'DIFFERENT', 'plain.eth: last day');
await red('another end on Base', (w) => { w.pages['/base/' + number('b.base.eth')].nameExpires++; }, 'DIFFERENT', 'b.base.eth: end');
await red('ENS says that a name has moved, and the program still reads it in version 1', (w) => { w.pages[`/meta/${C.eth.registrar}/${number('plain.eth')}`].attributes[0].value = 'migrated'; }, 'DIFFERENT', 'plain.eth: version');
await red('a name that only the program does not know', (w) => { w.pages['/there/nobody.eth'] = w.pages['/there/plain.eth']; }, 'DIFFERENT', 'nobody.eth');
await red('a name that only the program knows', (w) => { delete w.pages['/there/plain.eth']; }, 'DIFFERENT', 'plain.eth');
await red('a service that does not answer is not "same"', (w) => { w.pages['/there/plain.eth'] = 'down'; }, 'COULD NOT BE READ', 'plain.eth');
await red('a service whose answer has another form', (w) => { w.pages[`/meta/${C.eth.registrar}/${number('plain.eth')}`] = {}; }, 'COULD NOT BE READ', 'plain.eth');
await red('an endpoint of Base that does not answer', (w) => { w.down = '/b'; }, 'COULD NOT BE READ', 'base.eth');
await red('the known names no longer have one of each kind', (w) => { for (const n of ['vitalik', 'brantly', 'ninja', 'nick', 'planet']) w.call(C.eth.after, '0x44c9af28' + label(n + '.eth'), 0, 0, 0, 0, 0); w.call(C['base.eth'].registrar, '0xd6e4fa86' + label('jesse.base.eth'), END); w.call(C['base.eth'].registrar, '0x6352211e' + label('jesse.base.eth'), who(5)); w.call(C['base.eth'].registry, '0x02571be3' + tool('node', 'jesse.base.eth'), who(5)); w.pages['/base/' + number('jesse.base.eth')] = { name: 'jesse.base.eth', nameExpires: END }; }, 'NOT LOOKED AT', 'no name of the kind', null);
server.close();
console.log(`\n${ok} ok, ${failed} failed`);
process.exitCode = failed ? 1 : 0;
