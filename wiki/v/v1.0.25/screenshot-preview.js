function initScreenshotPreviews() {
  if (!globalThis.HTMLDialogElement?.prototype.showModal) return;

  const dialog = document.createElement('dialog');
  dialog.className = 'screenshot-preview';
  dialog.setAttribute('aria-labelledby', 'screenshot-preview-title');
  const header = document.createElement('header');
  const title = document.createElement('h2');
  title.id = 'screenshot-preview-title';
  const close = document.createElement('button');
  close.type = 'button';
  close.autofocus = true;
  const image = document.createElement('img');
  image.alt = '';
  const media = document.createElement('div');
  media.append(image);
  header.append(title, close);
  dialog.append(header, media);
  document.body.append(dialog);

  let opener;
  for (const link of document.querySelectorAll('a[data-screenshot-preview]')) link.setAttribute('aria-haspopup', 'dialog');
  document.addEventListener('click', event => {
    if (event.defaultPrevented || event.button || event.ctrlKey || event.metaKey || event.shiftKey || event.altKey) return;
    const link = event.target.closest?.('a[data-screenshot-preview]');
    if (!link || dialog.open) return;
    event.preventDefault();
    opener = link;
    const polish = document.documentElement.lang === 'pl';
    const fallbackTitle = polish ? 'Podgląd obrazu' : 'Image preview';
    title.textContent = link.dataset.screenshotPreview || link.querySelector('img')?.alt || link.textContent.trim() || fallbackTitle;
    close.textContent = polish ? 'Zamknij' : 'Close';
    media.classList.toggle('radio-lcd-preview', link.hasAttribute('data-radio-lcd'));
    image.src = link.href;
    dialog.showModal();
  });
  close.addEventListener('click', () => dialog.close());
  dialog.addEventListener('click', event => { if (event.target === dialog) dialog.close(); });
  dialog.addEventListener('close', () => opener?.focus({ preventScroll: true }));
}

initScreenshotPreviews();
