// Run with node tests/firmware_notice.mjs. No radio or network needed.
import assert from 'node:assert/strict';
import { buildName, installerSha, loadIndex, loadVersion, radioVersionLabel, recentVersionOptions, versionLabel } from '../web/lib/versions.js';
import { firmwareUpgrade } from '../web/lib/updater.js';
import { LineLink } from '../web/lib/remote.js';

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
assert.equal(check('v1.0.9', 'S.1.9').to.tag, 'v1.0.30');
assert.equal(check('v1.0.9', 'S.1.0.9').to.tag, 'v1.0.30');
const release36 = { tag: 'v1.0.36', edition: 'SQ3A' };
assert.equal(versionLabel(release36), 'S.1.36');
assert.equal(radioVersionLabel('S.10.36', release36), 'S.1.36');
assert.equal(versionLabel({ tag: 'v10.0.34', edition: 'SQ3A' }), 'S.10.34');
assert.equal(versionLabel({ tag: 'v1.10.34', edition: 'SQ3A' }), 'S.1.10.34');
assert.equal(versionLabel({ tag: 'v1.0.25' }), 'v1.0.25');
assert.equal(versionLabel({ sha: 'aa5aa5a55', edition: 'SQ3A' }), 'S.aa5aa5a');
assert.equal(radioVersionLabel('S.10.29', releases[1]), 'S.1.29');
assert.equal(radioVersionLabel('S.10.29', { tag: 'v10.0.29', edition: 'SQ3A' }), 'S.10.29');
const renamed = [['v1.2.4', 'v2.1.3'], ['v1.2.3', 'v2.1.2'], ['v1.2.2', 'v2.1.1'], ['v1.2.1', 'S.1.51']]
  .map(([tag, label], i) => ({ tag, label, sha: String(7 + i).repeat(40), edition: 'SQ3A' }));
const catalogue = { releases: [...renamed, ...releases], commits: [...renamed, ...commits] };
assert.deepEqual(renamed.map(versionLabel), ['v2.1.3', 'v2.1.2', 'v2.1.1', 'S.1.51']);
for (const label of ['S.1.2.1', 'SQ3A-1.2.1', 'S.12.1', 'S.1.51'])
  assert.equal(radioVersionLabel(label, renamed[3]), 'S.1.51');
assert.equal(firmwareUpgrade(catalogue, { build: 'v1.2.1', version: 'SQ3A-1.2.1' }).from, renamed[3]);
for (const label of ['S.1.2.3', 'SQ3A-1.2.3', 'S.12.3', 'v2.1.2'])
  assert.equal(radioVersionLabel(label, renamed[1]), 'v2.1.2');
assert.equal(radioVersionLabel('SQ3A-1.2.3', renamed[0]), 'S.1.2.3');
assert.equal(firmwareUpgrade(catalogue, { build: 'v1.2.3-web-9269a36c-c5a01', version: 'SQ3A-1.2.3' }).to, renamed[0]);
assert.equal(firmwareUpgrade(catalogue, { build: 'v1.2.4', version: 'SQ3A-1.2.4' }), null);
assert.equal(firmwareUpgrade(catalogue, { build: 'v1.2.4', version: 'SQ3A-1.2.3' }), null);
assert.equal(buildName({ ...catalogue, toolchain: '9269a36c' }, renamed[0], '5a01'), 'v1.2.4-web-9269a36c-c5a01');
const nextRelease = { tag: 'v2.1.4', sha: 'f'.repeat(40), edition: 'SQ3A' };
assert.equal(versionLabel(nextRelease), 'v2.1.4');
assert.equal(radioVersionLabel('SQ3A-2.1.4', nextRelease), 'v2.1.4');
assert.equal(firmwareUpgrade({ releases: [nextRelease, ...renamed], commits: [nextRelease, ...renamed] },
  { build: 'v1.2.4', version: 'SQ3A-1.2.4' }).to, nextRelease);

const rows = Array.from({ length: 10 }, (_, n) => [String(n), `S.1.${35 - n}`]);
assert.deepEqual(recentVersionOptions(rows).map(([id]) => id), ['0', '1', '2', '3', '4']);
assert.deepEqual(recentVersionOptions(rows, '7').map(([id]) => id), ['0', '1', '2', '3', '7']);
const realFetch = globalThis.fetch;
try {
  globalThis.fetch = async (url, options) => {
    assert.equal(url, 'https://radio.example/versions/index.json');
    assert.equal(options?.cache, 'no-cache', 'revalidate the release list even when the browser has a fresh copy');
    return { ok: true, json: async () => index };
  };
  assert.equal(await loadIndex('https://radio.example/'), index);
  globalThis.fetch = async () => ({ ok: true, json: async () => ({ files: {}, features: [] }) });
  for (const ref of ['S.1.29', 'S.10.29', 'SQ3A-1.0.29', 'v1.0.29']) assert.equal((await loadVersion('', index, ref)).sha, releases[1].sha);
  for (const ref of ['S.1.2.4', 'S.12.4', 'SQ3A-1.2.4', 'v1.2.4', 'v2.1.3'])
    assert.equal((await loadVersion('', catalogue, ref)).sha, renamed[0].sha);
  for (const ref of ['S.1.51', 'S.1.2.1', 'S.12.1', 'SQ3A-1.2.1', 'v1.2.1'])
    assert.equal((await loadVersion('', catalogue, ref)).sha, renamed[3].sha);
  const future = { tag: 'v10.0.29', edition: 'SQ3A', sha: 'b'.repeat(40) };
  const withFuture = { releases: [...releases, future], commits: [...commits, future] };
  assert.equal((await loadVersion('', withFuture, 'S.10.29')).sha, future.sha);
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

const restartLink = new LineLink(), commands = [];
restartLink.write = async bytes => { commands.push(new TextDecoder().decode(bytes)); };
await assert.rejects(restartLink.cmd('up done', 5, false), /no reply/);
assert.deepEqual(commands, ['!up done\r\n'], 'the update commit is sent once even when the restart reply is lost');
console.log('SQ3A firmware notifications OK');
