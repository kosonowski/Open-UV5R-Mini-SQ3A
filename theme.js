// Apply a saved preference before the first paint. CSS follows the system by default.
globalThis.SQ3A_THEME = (() => {
  const legacy = new Map([
    ['violet-night', 'dark'], ['neon-docks', 'dark'], ['desert-gold', 'dark'],
    ['palm-coast', 'light'], ['sunny-harbor', 'light'],
  ]);
  function apply(mode, save = true) {
    if (mode !== 'light' && mode !== 'dark') mode = 'auto';
    document.documentElement.dataset.theme = mode;
    if (save) try { localStorage.setItem('sq3a-theme', mode); } catch { /* private mode */ }
  }
  try {
    const stored = localStorage.getItem('sq3a-theme');
    apply(legacy.get(stored) ?? stored, legacy.has(stored));
  } catch { apply('auto', false); }
  return { apply };
})();
