// Apply a saved preference before the first paint. CSS follows the system by default.
try {
  const mode = localStorage.getItem('sq3a-theme');
  if (mode === 'light' || mode === 'dark') document.documentElement.dataset.theme = mode;
} catch { /* use the system preference */ }
