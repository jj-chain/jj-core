// Work stamps in numbers: hundreds of mails or messages need some hundred million hashes, which take minutes here and seconds in the release build.
// The suites that need a few use `findStamp` of protocol.mjs.
import { spawnSync } from 'node:child_process';
import { join, dirname } from 'node:path';
import { fileURLToPath } from 'node:url';

const TOOL = join(dirname(fileURLToPath(import.meta.url)), '..', '..', '..', 'target', 'release', 'wallet-tool' + (process.platform === 'win32' ? '.exe' : ''));
/** the stamp of each text, in their order */
export function findStamps(texts, bits) {
  const r = spawnSync(TOOL, [], { input: JSON.stringify({ is: 'stamps', texts, bits }), encoding: 'utf8', maxBuffer: 1 << 24 });
  if (r.status !== 0) throw new Error('wallet-tool: ' + (r.error || r.stderr));
  return JSON.parse(r.stdout);
}
