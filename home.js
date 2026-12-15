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
  document.querySelector('meta[name=description]').content =
    'SQ3A Edition dla Baofenga UV-5R Mini. Polski instalator, aplikacje radia, edytor kanałów i katalog przemienników FM.';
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
  const more = document.getElementById('release-more');
  const date = new Intl.DateTimeFormat(language, { dateStyle: 'long', timeZone: 'UTC' });
  const number = new Intl.NumberFormat(language);
  let shown = 0;
  function appendPage(focus) {
    const batch = document.createDocumentFragment();
    let firstSummary;
    for (const release of releases.slice(shown, shown + PAGE_SIZE)) {
      const entry = document.createElement('details');
      entry.innerHTML = '<summary><span><span class="release-version"></span><time></time></span>' +
        '<span class="release-topic"></span></summary><div class="release-notes"></div>';
      entry.open = shown === 0;
      entry.querySelector('.release-version').textContent = versionLabel(release);
      const when = entry.querySelector('time');
      when.dateTime = release.date;
      when.textContent = date.format(new Date(release.date));
      const notes = release.notes[language];
      entry.querySelector('.release-topic').textContent = notes.topic;
      // This HTML is generated from the repository's changelog by mksite.py.
      entry.querySelector('.release-notes').innerHTML = notes.body;
      firstSummary ??= entry.querySelector('summary');
      batch.append(entry);
      ++shown;
    }
    list.append(batch);
    list.hidden = shown === 0;
    const remaining = releases.length - shown;
    more.hidden = remaining === 0;
    more.textContent = remaining < PAGE_SIZE
      ? (language === 'pl' ? page['last-releases'] : 'Load remaining releases')
      : (language === 'pl' ? page['more-releases'] : 'Load 5 more releases');
    const values = [number.format(shown), number.format(releases.length)];
    releaseStatus.textContent = (language === 'pl' ? page['release-count'] : 'Showing {0} of {1} releases.')
      .replace(/\{(\d)\}/g, (_, i) => values[i]);
    if (focus) firstSummary?.focus();
  }
  more.addEventListener('click', () => appendPage(true));
  appendPage(false);
}
showReleases().catch(() => {
  releaseStatus.textContent = language === 'pl' ? page['release-error'] : 'Could not load the release list.';
});
