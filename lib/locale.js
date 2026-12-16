// The web interface shares a language choice across the installer and the radio tools.
import { mountSite } from './site.js?v=workspace-layout';

const storageKey = 'sq3a-flasher-language';
const supported = value => value === 'pl' || value === 'en';
const requested = new URLSearchParams(globalThis.location?.search).get('lang');
let stored;
try { stored = globalThis.localStorage?.getItem(storageKey); } catch { /* storage disabled */ }

export const language = [requested, stored].find(supported) ?? 'pl';
export const number = new Intl.NumberFormat(language);

function save(value) {
  try { localStorage.setItem(storageKey, value); } catch { /* link URLs carry the choice */ }
}

export function initLocale(messages = {}, attributes = {}) {
  document.documentElement.lang = language;
  mountSite(language);
  const wiki = language === 'pl' ? 'wiki/' : 'wiki/en/';
  for (const link of document.querySelectorAll('[data-wiki-link], [data-wiki-page]')) {
    link.href = wiki + (link.dataset.wikiPage ?? 'index') + '.html' + link.hash;
  }
  if (supported(requested)) save(language);
  for (const selector of document.querySelectorAll('[data-site-language]')) {
    selector.value = language;
    selector.addEventListener('change', () => {
      save(selector.value);
      const url = new URL(location.href);
      url.searchParams.set('lang', selector.value);
      location.assign(url);
    });
  }
  if (supported(requested)) {
    for (const link of document.querySelectorAll('a[href]')) {
      if (link.getAttribute('href').startsWith('#')) continue;
      const url = new URL(link.href, location.href);
      if (url.origin === location.origin && /\/(?:index|remote|flash|android|about|changelog|report)\.html$/.test(url.pathname)) {
        url.searchParams.set('lang', language);
        link.href = url.href;
      }
    }
  }
  translate(document, messages, attributes);
}

export function translate(root, messages, attributes = {}) {
  if (language === 'en') return;
  for (const element of root.querySelectorAll('[data-i18n]')) {
    const text = messages[element.dataset.i18n];
    if (text === undefined) continue;
    const children = [...element.children];
    const parts = text.split(/\{(\d+)\}/);
    element.replaceChildren(...parts.map((part, i) => i % 2 ? children[Number(part)] : part));
  }
  for (const attr of ['aria-label', 'placeholder', 'title', 'alt']) {
    for (const element of root.querySelectorAll(`[${attr}]`)) {
      const translation = attributes[element.getAttribute(attr)];
      if (translation) element.setAttribute(attr, translation);
    }
  }
}
