import { versionLabel } from './lib/versions.js';
import { initLocale, language } from './lib/locale.js';
import { initBugReport } from './lib/bug-report.js';
import page from './lib/home-page-pl.js';

const $ = id => document.getElementById(id);
const t = (key, english) => language === 'pl' ? page[key] : english;

initLocale(page);
document.title = document.querySelector('main h1').textContent + ' · UV-5R Mini';

async function showAndroidDownload() {
  const download = $('android-download');
  // The release manifest and APK are added together when publishing the Pages bundle.
  try {
    const meta = await fetch(new URL('downloads/android-update.json', import.meta.url), { cache: 'no-cache' });
    if (meta.ok) {
      const { file } = await meta.json();
      if (/^Baofeng-UV5R-\d+\.\d+\.\d+-debug\.apk$/.test(file)) download.href = 'downloads/' + file;
    }
  } catch { /* an older release can still use the link in the page */ }
  const { href, pathname } = new URL(download.href);
  const response = await fetch(href, { method: 'HEAD' });
  if (!response.ok || response.headers.get('content-type')?.startsWith('text/html')) throw new Error('APK unavailable');
  const version = pathname.match(/-(\d+\.\d+\.\d+)-debug\.apk$/)?.[1];
  if (version) {
    $('android-version').textContent = version;
    $('android-release').hidden = false;
  }
  $('android-build').hidden = false;
  download.hidden = false;
}

async function showReleases() {
  if (language === 'pl') {
    const source = $('release-source');
    source.href = source.href.replace(/docs\/CHANGELOG\.en\.md$/, 'CHANGELOG.md');
  }
  const response = await fetch(new URL('changelog.json', import.meta.url));
  if (!response.ok) throw new Error('changelog: ' + response.status);
  const releases = await response.json();
  const list = $('release-list');
  const more = $('release-more');
  const date = new Intl.DateTimeFormat(language, { dateStyle: 'long', timeZone: 'UTC' });
  const number = new Intl.NumberFormat(language);
  const pageSize = 5;

  function releaseCard(release) {
    const card = document.createElement('details');
    card.className = 'release-card';
    card.innerHTML = '<summary><span><span class="release-version"></span><time></time></span>' +
      '<span class="release-topic"></span></summary><div class="release-notes"></div>';
    card.querySelector('.release-version').textContent = versionLabel(release);
    const when = card.querySelector('time');
    when.dateTime = release.date;
    when.textContent = date.format(new Date(release.date));
    const notes = release.notes[language];
    card.querySelector('.release-topic').textContent = notes.topic;
    // This HTML is generated from the repository's changelog by mksite.py.
    const body = card.querySelector('.release-notes');
    body.innerHTML = notes.body;
    const heading = body.firstElementChild;
    if (heading?.matches('h2, h3') && heading.textContent.trim() === notes.topic) heading.remove();
    return card;
  }

  function appendReleases(firstPage = false) {
    const start = list.childElementCount;
    const cards = releases.slice(start, start + pageSize).map(releaseCard);
    if (firstPage && cards.length) cards[0].open = true;
    list.append(...cards);
    const shown = list.childElementCount;
    list.hidden = shown === 0;
    more.hidden = shown >= releases.length;
    const counts = [number.format(shown), number.format(releases.length)];
    $('release-status').textContent = shown === 0
      ? t('release-empty', 'There are no published releases.')
      : t('release-count', 'Showing {0} of {1} releases.')
        .replace(/\{(\d)\}/g, (_, i) => counts[i]);
    if (!firstPage) cards[0]?.querySelector('summary').focus();
  }

  more.addEventListener('click', () => appendReleases());
  appendReleases(true);
}

switch (document.querySelector('header[data-site]').dataset.site) {
  case 'android':
    showAndroidDownload().catch(() => { $('android-unavailable').hidden = false; });
    break;
  case 'changes':
    showReleases().catch(() => {
      $('release-status').textContent = t('release-error', 'Could not load the release list.');
    });
    break;
  case 'report':
    initBugReport(language === 'pl' ? page : undefined);
    break;
}
