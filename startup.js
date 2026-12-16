(() => {
  const root = document.documentElement;
  root.classList.add('app-loading');
  const waiting = setTimeout(() => {
    const retry = document.querySelector('.app-splash-retry');
    if (!retry) return;
    const requested = new URLSearchParams(location.search).get('lang');
    let saved;
    try { saved = localStorage.getItem('sq3a-flasher-language'); } catch { /* private window */ }
    const pl = ([requested, saved].find(lang => lang === 'pl' || lang === 'en') ?? 'pl') === 'pl';
    retry.textContent = pl ? 'Wczytaj ponownie' : 'Reload';
    retry.hidden = false;
    retry.addEventListener('click', () => location.reload());
  }, 15_000);
  document.addEventListener('sq3a-ready', () => {
    clearTimeout(waiting);
    root.classList.remove('app-loading');
  }, { once: true });
})();
