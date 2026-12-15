// Run with node tests/firmware_notice.mjs. No radio or network needed.
import assert from 'node:assert/strict';
import { installerSha, loadVersion, recentVersionOptions, versionLabel } from '../web/lib/versions.js';
import { firmwareUpgrade } from '../web/lib/updater.js';

const releases = ['1.0.30', '1.0.29', '1.0.9'].map((version, n) => ({
  edition: 'SQ3A', tag: 'v' + version, sha: String(n + 1).repeat(40),
}));
releases.push({ tag: 'v1.0.8', sha: 'a'.repeat(40) });
const commits = releases.map(({ sha }) => ({ sha, fw: sha.slice(0, 7) }));
const index = { releases, commits, installer: releases[0].sha };
const oldBranch = { tips: ['sq3a'], sha: 'old-tip' };
const local = { releases, commits: [...commits, oldBranch] };
assert.equal(installerSha(local), releases[0].sha);
assert.equal(installerSha({ ...local, installer: 'explicit' }), 'explicit');
assert.equal(installerSha({ ...local, releases: [] }), oldBranch.sha);
const check = (build, version) => firmwareUpgrade(index, { build, version });

for (const build of ['v1.0.29', 'v1.0.29-web-4f2a9c1d-c5a01', '2222222-web']) {
  assert.deepEqual(check(build), { from: releases[1], to: releases[0] });
}
assert.equal(check('v1.0.9', 'SQ3A-1.0.9').to.tag, 'v1.0.30');
assert.equal(check('v1.0.9', 'S.10.9').to.tag, 'v1.0.30');
assert.equal(versionLabel({ tag: 'v1.0.34', edition: 'SQ3A' }), 'S.10.34');
assert.equal(versionLabel({ tag: 'v1.10.34', edition: 'SQ3A' }), 'S.1.10.34');
assert.equal(versionLabel({ tag: 'v1.0.25' }), 'v1.0.25');
const rows = Array.from({ length: 10 }, (_, n) => [String(n), `S.10.${35 - n}`]);
assert.deepEqual(recentVersionOptions(rows).map(([id]) => id), ['0', '1', '2', '3', '4']);
assert.deepEqual(recentVersionOptions(rows, '7').map(([id]) => id), ['0', '1', '2', '3', '7']);
const realFetch = globalThis.fetch;
try {
  globalThis.fetch = async () => ({ ok: true, json: async () => ({ files: {}, features: [] }) });
  for (const ref of ['S.10.29', 'SQ3A-1.0.29', 'v1.0.29']) assert.equal((await loadVersion('', index, ref)).sha, releases[1].sha);
} finally {
  globalThis.fetch = realFetch;
}
for (const build of ['v1.0.30-web', 'v1.0.31', 'v1.0.8', 'v1.0.29-dirty', 'dev', '', undefined])
  assert.equal(check(build), null);
assert.equal(check('v1.0.29', 'SQ3A-1.0.31'), null);
assert.equal(firmwareUpgrade(null, { build: 'v1.0.29' }), null);
assert.equal(firmwareUpgrade({ ...index, releases: releases.slice(1) }, { build: 'v1.0.29' }), null);
assert.equal(firmwareUpgrade({ ...index, installer: 'development' }, { build: 'v1.0.29' }).to.tag, 'v1.0.30');
const unchanged = commits.map(c => ({ ...c, fw: 'same' }));
assert.equal(firmwareUpgrade({ ...index, commits: unchanged }, { build: 'v1.0.29' }), null);
console.log('SQ3A firmware notifications OK');
