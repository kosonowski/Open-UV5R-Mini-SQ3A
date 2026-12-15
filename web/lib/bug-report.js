const ENGLISH = {
  'report-required': 'Fill in this field.',
  'report-subject': '[SQ3A] Bug report',
  'report-body-component': 'Area',
  'report-body-version': 'Version',
  'report-body-variant': 'Radio variant',
  'report-body-subject': 'Subject',
  'report-draft': 'The draft is ready. Open it in your email app to send the report.',
  'report-copied': 'Report copied. Paste it into an email.',
  'report-copy-manually': 'Copy the selected text and paste it into an email.',
  'report-too-long': 'The report is too long to open as a draft. Copy it into an email instead.',
};

export function initBugReport(messages = ENGLISH) {
  const form = document.getElementById('bug-report');
  if (!form) return;
  const recipient = document.getElementById('report-recipient').getAttribute('href');
  const status = document.getElementById('report-status');
  const open = document.getElementById('report-open');
  const fallback = document.getElementById('report-fallback');
  const draft = fallback.querySelector('textarea');
  const required = form.querySelectorAll('[required]');

  function readReport() {
    for (const field of required)
      field.setCustomValidity(field.value.trim() ? '' : messages['report-required']);
    if (!form.reportValidity()) return;

    const data = new FormData(form);
    const summary = data.get('summary').trim();
    const component = form.elements.component.selectedOptions[0].textContent;
    const version = data.get('version').trim();
    const variant = data.get('variant');
    const metadata = [`${messages['report-body-component']} — ${component}`];
    if (version) metadata.push(`${messages['report-body-version']} — ${version}`);
    if (variant) metadata.push(`${messages['report-body-variant']} — ${variant}`);
    const subject = `${messages['report-subject']} — ${summary}`;
    const body = `${metadata.join('\n')}\n\n${data.get('description').trim()}`;
    return { subject, body, text: `${messages['report-body-subject']} — ${subject}\n\n${body}` };
  }

  function showDraft(report, message) {
    draft.value = report.text;
    fallback.hidden = false;
    status.textContent = messages[message];
    draft.focus();
    draft.select();
  }

  form.addEventListener('input', event => {
    event.target.setCustomValidity?.('');
    open.hidden = true;
    open.removeAttribute('href');
    fallback.hidden = true;
    status.textContent = '';
  });
  form.addEventListener('submit', event => {
    event.preventDefault();
    const report = readReport();
    if (!report) return;
    const encoded = new URLSearchParams({ subject: report.subject, body: report.body.replaceAll('\n', '\r\n') });
    const href = `${recipient}?${encoded.toString().replaceAll('+', '%20')}`;
    // Some email apps limit mailto URLs. Keep the entire report available to copy.
    if (href.length > 2000) {
      showDraft(report, 'report-too-long');
      return;
    }
    fallback.hidden = true;
    open.href = href;
    open.hidden = false;
    status.textContent = messages['report-draft'];
    open.focus();
  });
  document.getElementById('report-copy').addEventListener('click', async () => {
    const report = readReport();
    if (!report) return;
    try {
      await navigator.clipboard.writeText(report.text);
      status.textContent = messages['report-copied'];
      fallback.hidden = true;
    } catch {
      showDraft(report, 'report-copy-manually');
    }
  });
  form.hidden = false;
}
