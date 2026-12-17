import { androidAction } from './android-link.js?v=0217';

// The radio may still be writing when the browser stops reporting progress.
export const STALLED_MS = 60_000;

export function transferScreen(locale) {
  const pl = locale === 'pl';
  const text = (polish, english) => pl ? polish : english;
  const windowTitle = text('Trwa operacja na radiu', 'Radio operation in progress');
  const updateTitles = {
    firmware: text('Aktualizacja oprogramowania radia', 'Radio firmware update'),
    'add-ons': text('Zmiany w dodatkach radia', 'Radio add-on changes'),
  };
  const protection = text('Nie odłączaj radia, nie wyłączaj go i nie zamykaj tej karty.',
    'Keep the radio connected and powered on, and leave this tab open.');
  const dialog = document.createElement('dialog');
  dialog.className = 'transfer-screen';
  dialog.setAttribute('aria-labelledby', 'transfer-screen-title');
  dialog.innerHTML = `
    <div class="transfer-screen-body">
      <img class="transfer-screen-icon" src="img/app-192.png" width="64" height="64" alt="">
      <h2 id="transfer-screen-title" tabindex="-1">${windowTitle}</h2>
      <div class="transfer-screen-details">
        <p class="transfer-screen-stage" role="status"></p>
        <p class="transfer-screen-instruction" hidden></p>
        <progress max="1" aria-label="${text('Postęp operacji', 'Operation progress')}"></progress>
        <p class="transfer-screen-percent" aria-hidden="true"></p>
      </div>
      <p class="transfer-screen-protection">${protection}</p>
      <p class="transfer-screen-stalled" role="status" hidden>${text(
        'Od minuty nie widać postępu. Radio może nadal pracować.',
        'No progress has been reported for a minute. The radio may still be working.')}</p>
      <button type="button" class="transfer-screen-hide" hidden>${text('Ukryj okno postępu', 'Hide progress window')}</button>
      <div class="transfer-screen-confirm" role="group" aria-labelledby="transfer-hide-question" hidden>
        <p id="transfer-hide-question">${text(
          'Ukryć szczegóły postępu? Operacja będzie trwała dalej.',
          'Hide progress details? The operation will continue.')}</p>
        <div class="transfer-screen-actions">
          <button type="button" class="transfer-screen-keep primary">${text('Zostaw postęp', 'Keep showing progress')}</button>
          <button type="button" class="transfer-screen-accept">${text('Ukryj', 'Hide')}</button>
        </div>
      </div>
      <button type="button" class="transfer-screen-show primary" hidden>${text('Pokaż postęp', 'Show progress')}</button>
    </div>`;
  document.body.append(dialog);
  const part = name => dialog.querySelector('.transfer-screen-' + name);
  const title = dialog.querySelector('h2'), bar = dialog.querySelector('progress');
  const details = part('details'), hide = part('hide'), show = part('show'), stalled = part('stalled');
  const confirmation = part('confirm');
  const percent = new Intl.NumberFormat(locale, { style: 'percent' });
  let active = false, timer, last;
  function preventLeave(event) { event.preventDefault(); event.returnValue = ''; }
  function heartbeat() {
    last = performance.now();
    if (confirmation.contains(document.activeElement)) title.focus();
    confirmation.hidden = true;
    stalled.hidden = hide.hidden = true;
    clearTimeout(timer);
    timer = setTimeout(() => {
      stalled.hidden = false;
      hide.hidden = details.hidden || dialog.classList.contains('full-transfer');
    }, STALLED_MS);
  }
  function display(minimized) {
    confirmation.hidden = true;
    details.hidden = minimized;
    show.hidden = !minimized;
    hide.hidden = minimized || stalled.hidden;
    (minimized ? show : title).focus();
  }
  function askToHide() {
    if (dialog.classList.contains('full-transfer') || details.hidden || stalled.hidden || performance.now() - last < STALLED_MS) return;
    hide.hidden = true;
    confirmation.hidden = false;
    part('keep').focus();
  }
  hide.addEventListener('click', askToHide);
  show.addEventListener('click', () => display(false));
  part('keep').addEventListener('click', () => display(false));
  part('accept').addEventListener('click', () => {
    if (!confirmation.hidden && performance.now() - last >= STALLED_MS) display(true);
  });
  dialog.addEventListener('cancel', event => {
    event.preventDefault();
    if (!confirmation.hidden) display(false);
    else askToHide();
  });
  return {
    get active() { return active; },
    start(full = false, operation = 'firmware') {
      if (active) return;
      active = true;
      dialog.classList.toggle('full-transfer', full);
      title.textContent = full ? updateTitles[operation] : windowTitle;
      part('stage').textContent = part('instruction').textContent = part('percent').textContent = '';
      part('instruction').hidden = true;
      bar.removeAttribute('value');
      if (full) {
        dialog.showModal();
        androidAction('screen-on');
        document.documentElement.classList.add('firmware-transfer-active');
      } else dialog.show();
      document.documentElement.classList.add('radio-transfer-active');
      window.addEventListener('beforeunload', preventLeave);
      heartbeat();
      details.hidden = false;
      show.hidden = true;
    },
    stage(label, instructions = '') {
      if (!active) return;
      const step = part('stage'), note = part('instruction');
      if (step.textContent !== label || note.textContent !== instructions) {
        bar.removeAttribute('value');
        part('percent').textContent = '';
        heartbeat();
      }
      step.textContent = label;
      note.textContent = instructions;
      note.hidden = !instructions;
    },
    progress(fraction) {
      if (!active || !Number.isFinite(fraction)) return;
      const value = Math.max(bar.value, Math.min(1, fraction));
      if (!bar.hasAttribute('value') || value > bar.value) heartbeat();
      bar.value = value;
      part('percent').textContent = percent.format(Math.floor(value * 100) / 100);
    },
    end() {
      if (!active) return;
      active = false;
      clearTimeout(timer);
      window.removeEventListener('beforeunload', preventLeave);
      if (dialog.classList.contains('full-transfer')) androidAction('screen-off');
      document.documentElement.classList.remove('radio-transfer-active', 'firmware-transfer-active');
      dialog.close();
    },
  };
}
