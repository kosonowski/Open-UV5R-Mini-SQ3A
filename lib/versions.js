// Which firmware version to build: the releases and recent commits this site carries (versions/, made by
// web/tools/mksite.py from git), or any other commit, branch or tag, fetched from GitHub by the page itself.
// A version is {sha, date, subject, files: {path: text}, features: [...], from: 'site' | 'github'}.
import { parseFeatures } from './features.js?v=1.43';

// Keep in sync with mksite.py, including the shared sources of bundled apps.
const BUILD_EXT = /\.(c|h|S|s|ld|inc|mk)$/;
export function isBuildFile(path) {
  if (!path.includes('/')) return path === 'Makefile' || path.endsWith('.mk');
  return ['src/', 'apps/sq3a/battery/', 'apps/sq3a/repeaters/', 'apps/sq3a/weather/', 'apps/sq3a/heard/'].some(dir => path.startsWith(dir)) && BUILD_EXT.test(path);
}

export async function loadIndex(base) {
  const r = await fetch(base + 'versions/index.json', { cache: 'no-cache' });
  if (!r.ok) throw new Error('versions/index.json: ' + r.status);
  return r.json();
}

// The version picked by default: the newest release, else the commit the site was made from (main's newest)
export function defaultSha(index) {
  return index.releases.length ? index.releases[0].sha : index.head;
}

export const isSq3aRelease = r => r.edition === 'SQ3A' && /^v\d+\.\d+\.\d+$/.test(r.tag);

// Tags in the site index are newest first. An unpublished branch tip is not a release.
export function latestSq3a(index) {
  return index.releases.find(isSq3aRelease);
}

export function installerSha(index) {
  return index.installer ?? latestSq3a(index)?.sha ?? index.commits.find(c => c.tips?.includes('sq3a'))?.sha ?? defaultSha(index);
}

function sq3aLabel(ref) {
  if (/^2\.\d+\.\d+$/.test(ref)) return 'v' + ref;
  return 'S.' + ref.replace(/^(\d+)\.0\.(\d+)$/, '$1.$2');
}

function legacySq3aLabel(release) {
  const tag = release && isSq3aRelease(release) && /^v(\d)\.(\d)\.(\d+)$/.exec(release.tag);
  return tag ? `S.${tag[1]}${tag[2]}.${tag[3]}` : null;
}

// Keep Git tags stable, and apply the fork's label only to SQ3A builds.
export function versionLabel(row) {
  const ref = row.tag || row.sha.slice(0, 7);
  return row.edition === 'SQ3A' ? row.label || sq3aLabel(ref.replace(/^v(?=\d)/, '')) : ref;
}

export function radioVersionLabel(label, release) {
  const shown = label.startsWith('SQ3A-') ? sq3aLabel(label.slice(5))
    : label.startsWith('S.') ? sq3aLabel(label.slice(2)) : label;
  // Match a renamed release against the version reported by its original binary.
  if (release && isSq3aRelease(release)
      && (shown === sq3aLabel(release.tag.slice(1)) || label === legacySq3aLabel(release))) {
    return versionLabel(release);
  }
  return shown;
}

// A selected older entry stays usable after the list is collapsed.
export function recentVersionOptions(rows, selected, all = rows) {
  const recent = rows.slice(0, 5);
  if (recent.some(([sha]) => sha === selected)) return recent;
  const current = all.find(([sha]) => sha === selected);
  return current ? [...recent.slice(0, 4), current] : recent;
}

export function buildStamp(date = new Date()) {
  return date.toISOString().slice(0, 19).replace('T', ' ');
}

export function validStamp(stamp) {
  if (!/^\d{4}-\d\d-\d\d \d\d:\d\d:\d\d$/.test(stamp)) return false;
  const d = new Date(stamp.replace(' ', 'T') + 'Z');
  return Number.isFinite(d.getTime()) && buildStamp(d) === stamp;
}

export function formatBuildStamp(stamp, language) {
  if (!stamp || !validStamp(stamp)) return '';
  const date = new Date(stamp.replace(' ', 'T') + 'Z');
  return new Intl.DateTimeFormat(language === 'pl' ? 'pl-PL' : 'en-GB', {
    year: 'numeric', month: '2-digit', day: '2-digit',
    hour: '2-digit', minute: '2-digit', timeZone: 'UTC', timeZoneName: 'short',
  }).format(date);
}

export function releaseOption(row, language) {
  return [row.sha, `${versionLabel(row)} · ${formatBuildStamp(row.buildStamp, language) || row.date}`];
}

// What the firmware calls itself (FW_BUILD; the Makefile uses git describe): a release's tag, else the short hash, then
// "-web", the id of the compiler that built it (index.toolchain, a hash of llvm.wasm) and the settings code (cfg.js:
// the switch values, "-c<hex>"). Two compilers, or two switch sets, give two names, so a build this site cannot
// rebuild says so in its name instead of only differing in its checksum.
export function buildName(index, v, cfg = '') {
  const rel = index.releases.find(r => r.sha === v.sha);
  return (rel ? rel.tag : v.sha.slice(0, 7)) + '-web' + (index.toolchain ? '-' + index.toolchain : '') +
    (cfg ? '-c' + cfg : '');
}

const cache = new Map();

// ref: a hash (whole or at least 4 characters), branch, tag or SQ3A display label
export async function loadVersion(base, index, ref, log = () => {}) {
  ref = ref.trim();
  if (!ref) throw new Error('no version given');
  const local = findLocal(index, ref);
  if (local) return fromSite(base, local);
  if (!index.repo) throw new Error(`${ref} is not one of the versions on this site`);
  const info = await api(index.repo, `commits/${encodeURIComponent(ref)}`);
  const known = index.commits.find(c => c.sha === info.sha);
  if (known) return fromSite(base, known);
  return fromGitHub(index.repo, info, log);
}

function findLocal(index, ref) {
  const r = ref.toLowerCase();
  const rel = index.releases.find(x => x.tag === ref || versionLabel(x).toLowerCase() === r
    || (isSq3aRelease(x) && [`sq3a-${x.tag.slice(1)}`, sq3aLabel(x.tag.slice(1)).toLowerCase()].includes(r)))
    ?? index.releases.find(x => legacySq3aLabel(x)?.toLowerCase() === r);
  if (rel) return index.commits.find(c => c.sha === rel.sha);
  const tip = index.commits.filter(c => (c.tips || []).includes(ref));
  if (tip.length === 1) return tip[0];
  if (/^[0-9a-f]{4,40}$/.test(r)) {
    const hits = index.commits.filter(c => c.sha.startsWith(r));
    if (hits.length === 1) return hits[0];
  }
  return null;
}

async function fromSite(base, c) {
  if (cache.has(c.sha)) return cache.get(c.sha);
  const file = c.same || c.sha;            // same: a commit that changed nothing in the build has that one's files
  const r = await fetch(base + 'versions/' + file + '.json');
  if (!r.ok) throw new Error(`versions/${file}.json: ${r.status}`);
  const j = await r.json();
  const v = { sha: c.sha, date: c.date, subject: c.subject, edition: c.edition, files: j.files, features: j.features, from: 'site' };
  cache.set(c.sha, v);
  return v;
}

async function api(repo, path) {
  const r = await fetch(`https://api.github.com/repos/${repo}/${path}`, { headers: { Accept: 'application/vnd.github+json' } });
  if (r.status === 404 || r.status === 422) throw new Error('GitHub has no such commit, branch or tag in ' + repo);
  if (r.status === 403 || r.status === 429) {
    const reset = +r.headers.get('x-ratelimit-reset');
    const when = reset ? ' Try again after ' + new Date(reset * 1000).toLocaleTimeString() + '.' : '';
    throw new Error('GitHub\'s limit for pages like this one (60 requests an hour) is used up.' + when);
  }
  if (!r.ok) throw new Error(`GitHub: ${r.status}`);
  return r.json();
}

async function fromGitHub(repo, info, log) {
  const sha = info.sha;
  if (cache.has(sha)) return cache.get(sha);
  log(`Fetching ${sha.slice(0, 7)} from GitHub...`);
  const tree = await api(repo, `git/trees/${sha}?recursive=1`);
  if (tree.truncated) throw new Error('GitHub sent only part of this commit\'s file list');
  const paths = tree.tree.filter(t => t.type === 'blob' && t.mode !== '120000' && isBuildFile(t.path)).map(t => t.path);
  if (!paths.includes('Makefile')) throw new Error(`${sha.slice(0, 7)} has no Makefile: it is from before the firmware could be built`);
  const files = {};
  let next = 0, done = 0;
  await Promise.all(Array.from({ length: 16 }, async () => {
    while (next < paths.length) {
      const p = paths[next++];
      const r = await fetch(`https://raw.githubusercontent.com/${repo}/${sha}/${p.split('/').map(encodeURIComponent).join('/')}`);
      if (!r.ok) throw new Error(`${p}: ${r.status}`);
      files[p] = await r.text();
      if (++done % 50 === 0) log(`  ${done}/${paths.length} files`);
    }
  }));
  const c = info.commit || {};
  const v = {
    sha, date: (c.committer?.date || '').slice(0, 10), subject: (c.message || '').split('\n')[0],
    files, edition: files['src/store/sq3a.c'] ? 'SQ3A' : undefined, features: parseFeatures(files['features.mk']), from: 'github',
  };
  cache.set(sha, v);
  return v;
}
