// Refresh the small public FM snapshot used by GitHub Pages. Usage: node web/tools/mkrepeaters.mjs YYYY-MM-DD
import { mkdir, writeFile } from 'node:fs/promises';
import { EXPORT_URL, repeatersFromExport } from '../lib/repeaters.js';

const date = process.argv[2];
if (!/^\d{4}-\d{2}-\d{2}$/.test(date || '')) throw new Error('Provide the download date (YYYY-MM-DD)');
const response = await fetch(EXPORT_URL, { signal: AbortSignal.timeout(15000) });
if (!response.ok) throw new Error(`Przemienniki.eu: HTTP ${response.status}`);
const rows = repeatersFromExport(await response.json());
if (!rows.length) throw new Error('Przemienniki.eu returned no eligible FM repeaters');
const dir = new URL('../data/', import.meta.url);
await mkdir(dir, { recursive: true });
const entries = rows.map(row => '    ' + JSON.stringify(row)).join(',\n');
await writeFile(new URL('repeaters.json', dir), `{"date": "${date}", "repeaters": [\n${entries}\n]}\n`);
console.log(`Przemienniki.eu: ${rows.length} FM entries (${date})`);
