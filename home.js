import { loadIndex, versionLabel } from './lib/versions.js';
import { initLocale, language } from './lib/locale.js';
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
}

// Summaries are keyed by tag and shown only for published fork releases in this site's index.
const english = {
  'v1.0.30': ['Offsets, scanning and SQ3A versions', 'Editing RX preserves the offset. You can manually include skipped channels in Multiwatch. System information includes the SQ3A version and build time.'],
  'v1.0.29': ['Saving repeater offsets', 'Confirming with MENU stores the transmit frequency in the channel and preserves its name, tones and scan settings.'],
  'v1.0.28': ['Multiwatch replies on VFO B', 'With PTT-B replies enabled, the assigned channel is available before first reception. The radio explains when transmission is unavailable.'],
  'v1.0.27': ['Signal meter readability', 'Separate dBm and S readings, smoother digit, bar and graph updates, and a peak marker that stays inside the bar.'],
  'v1.0.26': ['Channel tools, Polish manual and S-meter', 'Added an FM repeater directory, group channel moves and a Polish wiki. Signal readings refresh more smoothly, including during Multiwatch.'],
};
async function showReleases() {
  const index = await loadIndex(new URL('.', import.meta.url).href);
  const list = document.getElementById('release-list');
  const date = new Intl.DateTimeFormat(language, { dateStyle: 'long', timeZone: 'UTC' });
  for (const release of index.releases) {
    if (release.edition !== 'SQ3A' || !/^v\d+\.\d+\.\d+$/.test(release.tag)) continue;
    const row = document.createElement('article');
    row.innerHTML = '<div><a></a> <time></time></div><div><h3></h3><p></p></div>';
    const link = row.querySelector('a'), when = row.querySelector('time');
    link.textContent = versionLabel(release);
    link.href = 'https://github.com/kosonowski/Open-UV5R-Mini-SQ3A/releases/tag/' + release.tag;
    when.dateTime = release.date;
    when.textContent = date.format(new Date(release.date));
    const [title, summary] = (language === 'pl' ? page : english)[release.tag] ||
      [language === 'pl' ? page['release-notes'] : 'Release details', release.subject];
    row.querySelector('h3').textContent = title;
    row.querySelector('p').textContent = summary;
    list.append(row);
  }
  list.hidden = !list.childElementCount;
}
showReleases().catch(() => { /* The full changelog link also works without the version index. */ });
