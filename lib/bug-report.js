const ENGLISH = {
  'report-required': 'Fill in this field.',
  'report-body-component': 'Area',
  'report-body-version': 'Version',
  'report-body-variant': 'Radio variant',
  'report-body-subject': 'Subject',
  'report-copied': 'Report copied. Open a blank report on GitHub to paste it.',
  'report-copy-manually': 'Copy the selected text and paste it into a blank report on GitHub.',
  'report-too-long': 'This report is too long to open prefilled. Copy the text and paste it into a blank report on GitHub.',
};

export function initBugReport(messages = ENGLISH) {
  const form = document.getElementById('bug-report');
  if (!form) return;
  const newIssue = document.getElementById('report-new').href;
  const status = document.getElementById('report-status');
  const fallback = document.getElementById('report-fallback');
  const draft = fallback.querySelector('textarea');
  const required = form.querySelectorAll('[required]');

  function readReport() {
    for (const field of required)
      field.setCustomValidity(field.value.trim() ? '' : messages['report-required']);
    if (!form.reportValidity()) return;

    const data = new FormData(form);
    const title = data.get('summary').trim();
    const component = form.elements.component.selectedOptions[0].textContent;
    const version = data.get('version').trim();
    const variant = data.get('variant');
    const metadata = [`${messages['report-body-component']} — ${component}`];
    if (version) metadata.push(`${messages['report-body-version']} — ${version}`);
    if (variant) metadata.push(`${messages['report-body-variant']} — ${variant}`);
    const body = `${metadata.join('\n')}\n\n${data.get('description').trim()}`;
    return { title, body, text: `${messages['report-body-subject']} — ${title}\n\n${body}` };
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
    fallback.hidden = true;
    status.textContent = '';
  });
  form.addEventListener('submit', event => {
    event.preventDefault();
    const report = readReport();
    if (!report) return;
    const issue = new URL(newIssue);
    issue.searchParams.set('title', report.title);
    issue.searchParams.set('body', report.body);
    // Keep long Unicode descriptions available when the encoded draft URL would be too long.
    if (issue.href.length > 7000) {
      showDraft(report, 'report-too-long');
      return;
    }
    location.assign(issue.href);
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
