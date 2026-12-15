import { versionLabel } from './lib/versions.js';
import { initLocale, language } from './lib/locale.js';
import './lib/screenshot-preview.js';
import page from './lib/home-page-pl.js';

initLocale(page, {
  Pages: 'Strony',
  'Radio screen showing channels on VFO A and B': 'Ekran radia pokazujący kanały na VFO A i B',
});

const androidDownload = document.getElementById('android-download');
fetch(androidDownload.href, { method: 'HEAD' }).then(response => {
  if (response.ok) androidDownload.hidden = false;
}).catch(() => { /* The APK is added when publishing the SQ3A Pages bundle. */ });

if (language === 'pl') {
  const screenshot = document.getElementById('radio-screenshot');
  screenshot.href = 'wiki/img/pl/main-names.png';
  screenshot.querySelector('img').src = screenshot.href;
}

const releaseSource = document.getElementById('release-source');
if (language === 'pl') releaseSource.href = releaseSource.href.replace(/docs\/CHANGELOG\.en\.md$/, 'CHANGELOG.md');

const releaseStatus = document.getElementById('release-status');
const PAGE_SIZE = 5;

async function showReleases() {
  const response = await fetch(new URL('changelog.json', import.meta.url));
  if (!response.ok) throw new Error('changelog: ' + response.status);
  const releases = await response.json();
  const list = document.getElementById('release-list');
  const archive = document.getElementById('release-archive');
  const more = document.getElementById('release-more');
  const date = new Intl.DateTimeFormat(language, { dateStyle: 'long', timeZone: 'UTC' });
  const number = new Intl.NumberFormat(language);
  function entries(rows, openFirst = false) {
    return rows.map((release, i) => {
      const entry = document.createElement('details');
      entry.innerHTML = '<summary><span><span class="release-version"></span><time></time></span>' +
        '<span class="release-topic"></span></summary><div class="release-notes"></div>';
      entry.open = openFirst && i === 0;
      entry.querySelector('.release-version').textContent = versionLabel(release);
      const when = entry.querySelector('time');
      when.dateTime = release.date;
      when.textContent = date.format(new Date(release.date));
      const notes = release.notes[language];
      entry.querySelector('.release-topic').textContent = notes.topic;
      // This HTML is generated from the repository's changelog by mksite.py.
      entry.querySelector('.release-notes').innerHTML = notes.body;
      return entry;
    });
  }
  const latest = releases.slice(0, PAGE_SIZE), older = releases.slice(PAGE_SIZE);
  list.append(...entries(latest, true));
  list.hidden = !latest.length;
  more.hidden = !older.length;
  function updateCount(shown) {
    const values = [number.format(shown), number.format(releases.length)];
    releaseStatus.textContent = (language === 'pl' ? page['release-count'] : 'Showing {0} of {1} releases.')
      .replace(/\{(\d)\}/g, (_, i) => values[i]);
  }
  more.addEventListener('click', () => {
    const expanded = archive.hidden;
    if (expanded && !archive.childElementCount) archive.append(...entries(older));
    archive.hidden = !expanded;
    more.setAttribute('aria-expanded', expanded);
    more.textContent = expanded
      ? (language === 'pl' ? page['hide-older-releases'] : 'Hide older releases')
      : (language === 'pl' ? page['older-releases'] : 'Show older releases');
    updateCount(expanded ? releases.length : latest.length);
  });
  updateCount(latest.length);
}
showReleases().catch(() => {
  releaseStatus.textContent = language === 'pl' ? page['release-error'] : 'Could not load the release list.';
});
