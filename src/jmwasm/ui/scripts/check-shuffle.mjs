// Checks the Randomize shuffler (src/lib/patterns/shuffle.ts) against the same rules as the Swift
// PatternShufflerTests. Usage: node scripts/check-shuffle.mjs
import { build } from 'esbuild';
import { dirname, resolve } from 'node:path';
import { fileURLToPath } from 'node:url';
import assert from 'node:assert/strict';

const root = resolve(dirname(fileURLToPath(import.meta.url)), '..');
const bundle = await build({
  entryPoints: [resolve(root, 'src/lib/patterns/shuffle.ts')], bundle: true, format: 'esm', platform: 'node', write: false,
});
const { PatternShuffler, PASSING_EVERY, RECENT_LIMIT } =
  await import(`data:text/javascript;base64,${Buffer.from(bundle.outputFiles[0].text).toString('base64')}`);

// deterministic random numbers in [0, 1)
const seeded = (seed) => () => {
  seed = (seed * 1664525 + 1013904223) % 4294967296;
  return seed / 4294967296;
};
const pattern = (id, categoryName, source = 'jm', objects = 3) =>
  ({ id, name: id, data: String(objects), style: 'Normal', categoryName, categoryId: categoryName, source });
const shuffler = (patterns, seed) =>
  new PatternShuffler(patterns, p => Number(p.data), p => (p.id.startsWith('pass') ? 2 : 1), seeded(seed));
const library = [
  ...Array.from({ length: 30 }, (_, i) => pattern(`solo${i}`, 'Tricks by Isaac Orr')),
  ...Array.from({ length: 12 }, (_, i) => pattern(`pass${i}`, 'Passing (JuggleSaver)', 'js', 6)),
  ...Array.from({ length: 6 }, (_, i) => pattern(`js${i}`, 'Club patterns (JuggleSaver)', 'js', 5)),
];

// exclusions and the 3-12 object window
{
  const s = shuffler([
    pattern('a', '3-Cascade Step By Step'), pattern('b', 'Numbers'), pattern('c', 'Stupid Patterns By Chunky Kibbles'),
    pattern('d', 'Valid patterns in my /usr/share/dict/words'), pattern('e', 'Are You God?'),
    pattern('f', 'Hard to Impossible patterns (objects > 5 , Height > 8 ) (JuggleSaver)', 'js'),
    pattern('g', 'Shower', 'jm', 2), pattern('h', 'Shower', 'jm', 13), pattern('i', 'Shower', 'jm', 0),
    pattern('ok3', 'Shower'), pattern('ok12', 'Shower', 'jm', 12),
  ], 1);
  assert.equal(s.candidateCount, 2);
  assert.deepEqual(new Set(Array.from({ length: 20 }, () => s.next().pattern.id)), new Set(['ok3', 'ok12']));
}

// at least every fifth pick passes, no repeats within ten, objects by kind, 2D only for JuggleMaster
{
  const s = shuffler(library, 7);
  let sincePassing = 0, passing = 0, twoD = 0, solo = 0;
  const history = [];
  const passObjects = new Set(), soloObjects = new Set();
  for (let i = 0; i < 2000; i++) {
    const { pattern: p, object, twoD: flat } = s.next();
    assert.ok(!history.slice(-RECENT_LIMIT).includes(p.id), 'no repeats');
    history.push(p.id);
    if (p.id.startsWith('pass')) { passing++; sincePassing = 0; passObjects.add(object); }
    else { sincePassing++; }
    assert.ok(sincePassing < PASSING_EVERY, 'every fifth passes');
    if (p.id.startsWith('js')) assert.equal(object, null);
    if (p.id.startsWith('solo')) { soloObjects.add(object); solo++; if (flat) twoD++; }
    else assert.equal(flat, false);
  }
  assert.ok(passing > 2000 / 5);
  assert.deepEqual(passObjects, new Set(['club', 'fish']));
  assert.deepEqual(soloObjects, new Set(['ball', 'club', 'ring']));
  assert.ok(twoD > solo / 30 && twoD < solo / 8, 'about one in fifteen in 2D');
}

assert.equal(shuffler([], 1).next(), null);
console.log('shuffle checks passed');
