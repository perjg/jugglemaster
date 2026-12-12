// Checks that the library exported in the classic formats (src/lib/patterns/export.ts) reads back with
// the classic parsers: every JuggleMaster version with its style, height and dwell, every JuggleSaver site.
// Usage: node scripts/check-export.mjs
import './jmcore-node.mjs';
import { build } from 'esbuild';
import { readFileSync } from 'node:fs';
import { dirname, resolve } from 'node:path';
import { fileURLToPath } from 'node:url';
import assert from 'node:assert/strict';

const root = resolve(dirname(fileURLToPath(import.meta.url)), '..');
const dir = resolve(root, '../../../data/library');
const bundle = await build({
  stdin: {
    contents: "export * from './src/lib/patterns/index.ts'; export * from './src/lib/patterns/export.ts';",
    resolveDir: root, loader: 'ts',
  },
  bundle: true, format: 'esm', platform: 'node', write: false,
});
const lib = await import(`data:text/javascript;base64,${Buffer.from(bundle.outputFiles[0].text).toString('base64')}`);

const read = file => JSON.parse(readFileSync(resolve(dir, file), 'utf8'));
const index = read('index.json');
const library = lib.parseLibrary(index, index.files.map(read));
const listings = p => p.categories.length;

const jm = lib.parseJm(lib.exportJuggleMaster(library));
const expectedJm = library.patterns.filter(p => p.jm).flatMap(p => Array(listings(p)).fill(p.jm));
assert.equal(jm.patterns.length, expectedJm.length, 'every JuggleMaster version in each of its categories');
const key = v => `${v.site}|${v.style}|${v.hr.toFixed(3)}|${v.dr.toFixed(3)}`;
assert.deepEqual(jm.patterns.map(p => key({ site: p.data, style: p.style, hr: p.hr, dr: p.dr })).sort(),
  expectedJm.map(key).sort());
for (const [name, rows] of Object.entries(library.styles)) {
  if (jm.styles[name]) assert.deepEqual(jm.styles[name], rows, `style ${name}`);
}

const js = lib.parseJs(lib.exportJuggleSaver(library));
const expectedJs = library.patterns.filter(p => p.js)
  .flatMap(p => Array(listings(p)).fill([p.js.site, ...Object.values(p.js.sites ?? {})]).flat());
assert.deepEqual(js.patterns.map(p => p.data).sort(), expectedJs.sort(), 'every JuggleSaver site in each of its categories');

console.log(`export checks passed: ${String(jm.patterns.length)} JuggleMaster and ${String(js.patterns.length)} JuggleSaver entries`);
