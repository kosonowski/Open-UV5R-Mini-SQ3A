// Apply a saved preference before the first paint. New visitors see the light theme.
globalThis.SQ3A_THEME = (() => {
  const root = document.documentElement;
  const system = matchMedia('(prefers-color-scheme: dark)');
  const legacy = new Map([
    ['violet-night', 'dark'], ['neon-docks', 'dark'], ['desert-gold', 'dark'],
    ['palm-coast', 'light'], ['sunny-harbor', 'light'],
  ]);
  function applyColors() {
    const mode = root.dataset.theme;
    const dark = mode === 'dark' || (mode === 'auto' && system.matches);
    root.dataset.colorMode = dark ? 'dark' : 'light';
    document.querySelector('meta[name="theme-color"]')?.setAttribute('content', dark ? '#0b1528' : '#f4f7fb');
  }
  function apply(mode, save = true) {
    if (mode !== 'auto' && mode !== 'dark') mode = 'light';
    root.dataset.theme = mode;
    applyColors();
    if (save) try { localStorage.setItem('sq3a-theme', mode); } catch { /* private mode */ }
  }
  try {
    const stored = localStorage.getItem('sq3a-theme');
    apply(legacy.get(stored) ?? stored, legacy.has(stored));
  } catch { apply('light', false); }
  system.addEventListener?.('change', applyColors);
  return { apply };
})();
