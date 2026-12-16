export function initRadioGallery(gallery, labels) {
  const controls = gallery.querySelector('[data-gallery-controls]');
  const categories = gallery.querySelector('[data-gallery-categories]');
  const buttons = [...categories.querySelectorAll('button')];
  const panels = buttons.map(button => document.getElementById(button.getAttribute('aria-controls')));
  const track = gallery.querySelector('[data-gallery-track]');
  const toggle = gallery.querySelector('[data-gallery-play]');
  const status = gallery.querySelector('[data-gallery-status]');
  const preview = document.querySelector('.screenshot-preview');
  const motion = matchMedia('(prefers-reduced-motion: reduce)');
  const wide = matchMedia('(min-width: 48rem)');
  const cards = panels.map(panel => [...panel.querySelectorAll('figure')]);
  let pages = [];
  let current = -1;
  let playing = !motion.matches;
  let inView = !('IntersectionObserver' in window);
  let hovering = false;
  let timer;

  panels.forEach((panel, index) => {
    panel.setAttribute('aria-label', buttons[index].textContent);
    for (const card of cards[index]) {
      const title = card.querySelector('figcaption').textContent;
      card.querySelector('img').alt = title;
      const link = card.querySelector('a');
      link.dataset.screenshotPreview = title;
      link.setAttribute('aria-label', labels.enlarge(title));
    }
  });

  function canAdvance() {
    const focus = document.activeElement;
    return playing && inView && !document.hidden && !hovering && !preview?.open &&
      (focus === toggle || !gallery.contains(focus));
  }

  function schedule() {
    clearTimeout(timer);
    if (canAdvance()) timer = setTimeout(() => {
      if (canAdvance()) show(current + 1, 'forward');
    }, 7500);
  }

  function show(index, direction = '', manual = false) {
    const next = (index + pages.length) % pages.length;
    const { category, start, end } = pages[next];
    const previous = panels.findIndex(panel => !panel.hidden);
    if (previous >= 0 && previous !== category) {
      panels[previous].hidden = true;
      buttons[previous].removeAttribute('aria-current');
    }
    const panel = panels[category];
    cards[category].forEach((card, i) => { card.hidden = i < start || i >= end; });
    panel.dataset.direction = direction;
    panel.hidden = false;
    buttons[category].setAttribute('aria-current', 'true');
    current = next;
    if (manual) {
      const first = pages.findIndex(page => page.category === category);
      const total = pages.filter(page => page.category === category).length;
      status.textContent = labels.page(buttons[category].textContent, next - first + 1, total);
    }
    schedule();
  }

  function paginate() {
    const { category: selected, start: seen } = pages[current] ?? { category: 0, start: 0 };
    const size = wide.matches ? 4 : 2;
    pages = cards.flatMap((group, category) =>
      Array.from({ length: Math.ceil(group.length / size) }, (_, index) =>
        ({ category, start: index * size, end: (index + 1) * size })));
    show(pages.findIndex(page => page.category === selected && page.start <= seen && seen < page.end));
  }

  function setPlaying(value) {
    playing = value;
    toggle.textContent = playing ? labels.pause : labels.play;
    schedule();
  }

  buttons.forEach((button, category) => button.addEventListener('click', () => {
    const page = pages.findIndex(entry => entry.category === category);
    show(page, page < current ? 'backward' : 'forward', true);
  }));
  wide.addEventListener('change', paginate);
  for (const button of controls.querySelectorAll('[data-gallery-direction]')) {
    const step = Number(button.dataset.galleryDirection);
    button.addEventListener('click', () => show(current + step, step < 0 ? 'backward' : 'forward', true));
  }
  toggle.addEventListener('click', () => setPlaying(!playing));
  motion.addEventListener('change', event => { if (event.matches) setPlaying(false); });
  track.addEventListener('pointerenter', event => {
    if (event.pointerType === 'mouse') { hovering = true; schedule(); }
  });
  track.addEventListener('pointerleave', () => { hovering = false; schedule(); });
  gallery.addEventListener('focusin', schedule);
  gallery.addEventListener('focusout', () => queueMicrotask(schedule));
  document.addEventListener('visibilitychange', schedule);
  preview?.addEventListener('close', schedule);
  if ('IntersectionObserver' in window) {
    new IntersectionObserver(([entry]) => {
      inView = entry.intersectionRatio >= 0.25;
      schedule();
    }, { threshold: 0.25 }).observe(track);
  }

  controls.hidden = categories.hidden = false;
  paginate();
  setPlaying(playing);
}
