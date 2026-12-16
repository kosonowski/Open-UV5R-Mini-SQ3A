// features.mk -> the switches, in file order: [{name, default, help, values?}]. The same rules as
// web/tools/mksite.py parse_features (tests/web_make_host.py checks they agree). A version without features.mk has none.

export function parseFeatures(text) {
  const out = [];
  let comment = [];
  for (const line of (text || '').replace(/\r\n?/g, '\n').split('\n')) {
    const m = line.match(/^([A-Z_]+)\s*\?=\s*(\d+)/);
    if (m) {
      if (comment.length && comment[0].startsWith('Apps (MENU')) {   // the Apps section's intro, not this switch's
        const end = comment.findIndex(c => c.includes('section itself goes'));
        comment = end >= 0 ? comment.slice(end + 1) : comment;
      }
      const item = { name: m[1], default: +m[2], help: comment.join(' ') };
      if (item.name === 'REGION') item.values = { 0: 'chosen in the menu', 1: 'US', 2: 'EU/UK', 3: 'AU' };
      if (item.name === 'DEFAULT_LANGUAGE') item.values = { 0: 'English', 1: 'Polski' };
      if (item.name === 'DEFAULT_BOOT_SCREEN') item.values = { 0: 'Text', 1: 'Custom picture', 2: 'Project logo', 3: 'Main screen' };
      if (item.name === 'DEFAULT_S_METER') item.values = { 0: 'Off', 1: 'S + dBm', 2: 'S', 3: 'dBm' };
      if (item.name === 'DEFAULT_VFO_ICONS') item.values = { 0: 'Classic', 1: 'Subtle', 2: 'Off' };
      if (item.name === 'DEFAULT_WATCH_MODE') item.values = { 0: 'Keep radio mode', 1: 'Single VFO', 2: 'Two VFOs', 3: 'Dual Watch', 4: 'Multiwatch VFO-B' };
      out.push(item);
      comment = [];
    } else if (line.startsWith('#')) {
      const t = line.replace(/^#+/, '').trim();
      if (t) comment.push(t); else comment = [];
    } else if (!line.trim()) {
      comment = [];
    }
  }
  return out;
}
