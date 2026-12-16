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
  let current = -1;
  let playing = !motion.matches;
  let inView = !('IntersectionObserver' in window);
  let hovering = false;
  let timer;

  panels.forEach((panel, index) => {
    panel.setAttribute('aria-label', buttons[index].textContent);
    for (const card of panel.querySelectorAll('figure')) {
      const title = card.querySelector('h3').textContent;
      card.querySelector('img').alt = title;
      const link = card.querySelector('a');
      link.dataset.screenshotPreview = title;
      link.setAttribute('aria-label', `${labels.enlarge} ${title}`);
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
    const next = (index + panels.length) % panels.length;
    if (next !== current) {
      if (current >= 0) {
        panels[current].hidden = true;
        buttons[current].removeAttribute('aria-current');
      }
      current = next;
      panels[current].dataset.direction = direction;
      panels[current].hidden = false;
      buttons[current].setAttribute('aria-current', 'true');
      if (manual) status.textContent = buttons[current].textContent;
    }
    schedule();
  }

  function setPlaying(value) {
    playing = value;
    toggle.textContent = playing ? labels.pause : labels.play;
    schedule();
  }

  buttons.forEach((button, index) => button.addEventListener('click', () => {
    show(index, index < current ? 'backward' : 'forward', true);
  }));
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
  show(0);
  setPlaying(playing);
}
