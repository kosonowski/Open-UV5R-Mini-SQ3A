// Apply a saved preference before the first paint. CSS follows the system by default.
globalThis.SQ3A_THEME = (() => {
  const root = document.documentElement;
  const skins = globalThis.SQ3A_SKINS || [];
  const colors = ['paper', 'surface', 'ink', 'muted', 'rule', 'control-border', 'accent', 'accent-ink',
    'wash', 'rail-bg', 'ok', 'bad', 'warn', 'warn-bg'];
  function apply(id, save = true) {
    const skin = skins.find(entry => entry.id === id);
    if (!skin && id !== 'light' && id !== 'dark') id = 'auto';
    root.dataset.theme = skin?.mode || id;
    root.dataset.skin = id;
    for (const role of colors) {
      if (skin) root.style.setProperty('--' + role, skin[role]);
      else root.style.removeProperty('--' + role);
    }
    if (save) {
      try { localStorage.setItem('sq3a-theme', id); } catch { /* private mode */ }
    }
  }
  try { apply(localStorage.getItem('sq3a-theme'), false); } catch { apply('auto', false); }
  return { skins, apply };
})();
