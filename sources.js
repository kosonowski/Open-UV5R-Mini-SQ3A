// Apps from other repositories, on the Apps tab of remote.html: paste a GitHub link, see its apps, install them, keep them in step.
// lib/repos.js reads the repositories, lib/ownbuild.js builds, apps.js sends. docs/MAKE-APPS.md.
import { parseRepo, repoName, repoUrl, sameRepo, fetchRepo, stateOf } from './lib/repos.js';
import { buildAll, versionHas } from './lib/ownbuild.js';
import { APPS, appPicture, appAuthor } from './lib/appinfo.js';
import { OURS, RF_WARN } from './lib/ours.js';
import { rfOf, warnOf } from './lib/userapp.js';
import { verText } from './lib/patch.js';
import { installOwn, removeOwn, radioApps, radioHave, ourNames, marketVersion, chooseNewer } from './apps.js?v=0217';
import { t } from './lib/remote-locale.js';

const $ = id => document.getElementById(id);
const STORE = 'uv5r-repos';                         // [{repo, sha, date, at, apps, skipped, error}]
const SITE = () => [...APPS.filter(a => !a.moved).map(a => a.name), ...ourNames()];
let busy = false;

const el = (tag, cls, text) => { const e = document.createElement(tag); if (cls) e.className = cls; if (text != null) e.textContent = text; return e; };
const button = (text, cls, fn) => { const b = el('button', cls, text); b.type = 'button'; b.disabled = busy; b.onclick = fn; return b; };
const load = () => { try { const l = JSON.parse(localStorage.getItem(STORE) || '[]'); return Array.isArray(l) ? l.filter(s => !sameRepo(s.repo, OURS)) : []; } catch { return []; } };
let list = load();
function save() { try { localStorage.setItem(STORE, JSON.stringify(list)); return true; } catch { return false; } }
function msg(t, kind = '') { const m = $('sr-msg'); m.textContent = t; m.className = 'msg ' + kind; }
function log(t) { const l = $('alog'); l.textContent += t + '\n'; l.scrollTop = l.scrollHeight; }

async function run(fn) {
  if (busy) return;
  busy = true; render();
  try { await fn(); } catch (e) { msg(t("Not done: ") + e.message, 'bad'); log(t("Not done: ") + e.message); }
  busy = false; $('sr-bar').hidden = true; render();
}

// --- the repositories
async function sync(s) {
  try {
    const r = await fetchRepo(s.repo);
    Object.assign(s, r, { at: Date.now(), error: '' });
  } catch (e) { s.error = e.message; throw e; }
}
const add = text => run(async () => {
  const repo = parseRepo(text);
  if (sameRepo(repo, OURS)) throw new Error(t("those apps are in the list above already"));
  if (list.some(x => sameRepo(x.repo, repo))) throw new Error(t("that one is here already"));
  if (list.length >= 20) throw new Error(t("20 repositories at most"));
  msg(t("Looking at ") + repoName(repo) + '…');
  const s = { repo };
  await sync(s);
  if (!s.apps.length) throw new Error(t("no apps there: an app is a .c file with a USER_APP line"));
  list.push(s);
  $('sr-link').value = '';
  msg(t("Apps in {0}: {1}.", repoName(repo), s.apps.length) + (save() ? '' : t(" This browser has no room to remember it.")), 'good');
});
const syncAll = () => run(async () => {
  let bad = 0, news = 0;
  for (const s of list) {
    const was = s.sha;
    msg(t("Looking at ") + repoName(s.repo) + '…');
    try { await sync(s); news += s.sha !== was; } catch { bad++; }
  }
  save();
  const n = updates().length;
  msg([news ? t("{0} of {1} changed", news, list.length) : t("Nothing new"), n && t("Updates for your radio: {0}", n), bad && t("{0} could not be read", bad)].filter(Boolean).join(', ') + '.', bad ? 'bad' : 'good');
});
function drop(s) {
  if (!confirm(t("Take {0} off this page? Its apps stay in the radio.", repoName(s.repo)))) return;
  list = list.filter(x => x !== s);
  save(); msg(''); render();
}

// --- the apps
// the first repository with a name has it: two apps of one name can't be told apart in the radio
function rows() {
  const seen = new Set(), out = [];
  for (const s of list) for (const a of s.apps || []) {
    const twice = seen.has(a.name);
    seen.add(a.name);
    out.push({ s, a, twice, ...stateOf(a, radioApps(), SITE()) });
  }
  return out;
}
const updates = () => rows().filter(x => x.state === 'update' && !x.twice);

const install = what => run(async () => {
  if (!$('sr-ok').checked) { msg(t("Tick the box first."), 'bad'); $('src-box').open = true; $('sr-ok').scrollIntoView({ block: 'center' }); return; }
  const have = radioHave();
  if (!have) throw new Error(t("connect a radio first"));
  msg(t("Building. First time: 21 MB download."));
  const made = await buildAll(what.map(x => x.a.code), marketVersion(), have, log, SITE()).catch(async e => {
    if (!e.needs) throw e;
    const name = await chooseNewer(sha => versionHas(sha, e.needs)).catch(() => '');
    throw new Error(e.message + (name ? t(". It needs firmware {0}. Update the system, then return to install the add-on.", name)
      : t(". Update the radio first.")));
  });
  msg(t("Press MENU on the radio to go ahead."));
  const bar = $('sr-bar');
  await installOwn(made, msg, (a, b) => { bar.hidden = false; bar.max = b; bar.value = a; });
});
const remove = x => run(async () => {
  msg(t("Press MENU on the radio to delete {0}.", x.a.name));
  await removeOwn(x.mod, msg);
});

function card(x) {
  const c = el('article', 'app-card'), b = el('div', 'app-body'), head = el('div', 'app-head');
  head.append(el('h3', null, x.a.name));
  if (x.state === 'installed' || x.state === 'update') head.append(el('span', 'badge ' + x.state, x.state === 'update' ? t("Update") : t("Installed")));
  const warn = [warnOf(x.a.code), rfOf(x.a.code) && RF_WARN].filter(Boolean).join(' ');
  b.append(head, ...(warn ? [el('p', 'app-warn', warn)] : []), el('p', 'app-text', x.a.about.charAt(0).toUpperCase() + x.a.about.slice(1)));
  const bits = [x.state === 'update' ? `${verText(x.mod.ver)} → ${verText(x.a.ver)}` : t("version ") + verText(x.a.ver), ...(x.a.path ? [x.a.path] : [])];
  if (x.state === 'taken') bits.push(t("has the name of one of the site's apps, so it can't be installed"));
  if (x.twice) bits.push(t("another repository has an app of this name"));
  const meta = el('p', 'app-meta', bits.join(' · '));
  meta.append(...appAuthor(x.a.author));
  b.append(meta);
  const acts = el('div', 'app-acts');
  const put = (label, cls, fn) => { const e = button(label, cls, fn); if (!radioApps()) { e.disabled = true; e.title = t("Connect a radio first"); } e.setAttribute('aria-label', `${label} ${x.a.name}`); acts.append(e); };
  if (!x.twice && x.state === 'available') put(t("Install"), 'primary', () => install([x]));
  if (!x.twice && x.state === 'update') put(t("Update"), 'primary', () => install([x]));
  if (!x.twice && x.mod) put(t("Delete"), '', () => remove(x));
  const look = button(t("Look at the code"), '', () => { document.dispatchEvent(new CustomEvent('own-code', { detail: x.a.code })); });
  look.setAttribute('aria-label', t("Look at the code of {0}", x.a.name));
  acts.append(look);
  b.append(acts);
  c.append(appPicture({ title: x.a.name, img: null }), b);
  return c;
}

export function render() {
  const all = rows(), box = $('sr-list');
  box.textContent = '';
  for (const s of list) {
    const h = el('div', 'src-head'), a = el('a', null, repoName(s.repo));
    a.href = repoUrl(s.repo); a.target = '_blank'; a.rel = 'noopener noreferrer';
    h.append(a, el('span', 'small', s.at ? t("{0}, {1}. Looked at {2}.", s.date, s.sha.slice(0, 7), new Date(s.at).toLocaleString()) : ''), button(t("Remove"), '', () => drop(s)));
    box.append(h);
    if (s.error) box.append(el('p', 'msg bad', s.error));
    const g = el('div', 'app-grid');
    g.append(...all.filter(x => x.s === s).map(card));
    box.append(g);
    if (s.skipped?.length) box.append(el('p', 'small', t("Left out: ") + s.skipped.map(k => `${k.path} (${k.why})`).join(', ') + '.'));
  }
  const up = updates();
  $('sr-sync').hidden = !list.length;
  $('sr-sync').disabled = $('sr-add').disabled = busy;
  $('sr-up').hidden = !up.length || !radioApps();
  $('sr-up').disabled = busy;
  $('sr-up').textContent = t("Update ({0})", up.length);
  $('sr-note').hidden = !list.length;
}

$('sr-form').addEventListener('submit', e => { e.preventDefault(); if ($('sr-link').value.trim()) add($('sr-link').value); });
$('sr-sync').addEventListener('click', syncAll);
$('sr-up').addEventListener('click', () => install(updates()));
document.addEventListener('our-apps', render);
document.addEventListener('radio-addons', render);

// ?add=owner/repo#apps: a link that fills in the box, nothing more
const want = new URLSearchParams(location.search).get('add');
if (want) $('sr-link').value = want.slice(0, 200);
render();
if (list.some(s => !(s.at > Date.now() - 86400e3))) syncAll();      // once a day by itself
