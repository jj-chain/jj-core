// The first members of a new test network, named the way a real one names them: every node makes its identity in its own folder
// (`jjnet node --data <folder> --print-address`), and the addresses are in the rules before there is a block (`--first-members a,b,c`).
import { spawnSync } from 'node:child_process';

/** the addresses of the nodes with these folders, in the same order; `jjnet`: the program */
export const addresses = (jjnet, folders) => folders.map((folder) => {
  const r = spawnSync(jjnet, ['node', '--data', folder, '--print-address'], { encoding: 'utf8', timeout: 60_000 });
  const address = (r.stdout ?? '').trim();
  if (r.status !== 0 || !/^302a300506032b6570032100[0-9a-f]{64}$/.test(address)) throw new Error(`--print-address in ${folder}: ${r.status} ${r.stdout}${r.stderr}`);
  return address;
});
/** Does every one of these nodes (`/status` of each) see a score of all of them that makes a member? First members stay after the first two epochs only with it. */
export const allScored = (statuses) => statuses.every((s) => s && statuses.every((x) => x && (s.puan?.mesaj?.[x.adres] ?? 0) >= 0.6));
