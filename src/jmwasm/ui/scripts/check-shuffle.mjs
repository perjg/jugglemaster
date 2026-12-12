// Checks the Randomize shuffler (src/lib/patterns/shuffle.ts) against the same rules as the Swift
// PatternShufflerTests. Usage: node scripts/check-shuffle.mjs
import './jmcore-node.mjs';
import { build } from 'esbuild';
import { dirname, resolve } from 'node:path';
import { fileURLToPath } from 'node:url';
import assert from 'node:assert/strict';

const root = resolve(dirname(fileURLToPath(import.meta.url)), '..');
const bundle = await build({
  stdin: {
    contents: "export * from './src/lib/patterns/shuffle.ts'; export { withDerived } from './src/lib/patterns/library.ts';",
    resolveDir: root, loader: 'ts',
  },
  bundle: true, format: 'esm', platform: 'node', write: false,
});
const { PatternShuffler, PASSING_EVERY, RECENT_LIMIT, OTHER_ENGINE_ONE_IN, withDerived } =
  await import(`data:text/javascript;base64,${Buffer.from(bundle.outputFiles[0].text).toString('base64')}`);

// deterministic random numbers in [0, 1)
const seeded = (seed) => () => {
  seed = (seed * 1664525 + 1013904223) % 4294967296;
  return seed / 4294967296;
};
const pattern = (id, category, version = 'jm', objects = 3, tags = []) => withDerived({
  id, name: id, categories: [category], credits: [], tags, objects, jugglers: id.startsWith('pass') ? 2 : 1,
  [version]: version === 'jm' ? { site: String(objects), style: 'Normal', hr: 0.17, dr: 0.5 } : { site: `${objects}c` },
});
const shuffler = (patterns, seed) => new PatternShuffler(patterns, seeded(seed));
const library = [
  ...Array.from({ length: 30 }, (_, i) => pattern(`solo${i}`, 'isaac-orr')),
  ...Array.from({ length: 12 }, (_, i) => pattern(`pass${i}`, 'passing-2-6', 'js', 6)),
  ...Array.from({ length: 6 }, (_, i) => pattern(`js${i}`, 'clubs', 'js', 5)),
];

// exclusions and the 3-12 object window
{
  const s = shuffler([
    pattern('a', 'learn-3'), pattern('b', 'hard'), pattern('c', 'toys', 'jm', 3, ['toy']),
    pattern('d', 'words', 'jm', 3, ['toy']), pattern('e', 'hard', 'js'),
    pattern('g', 'shower', 'jm', 2), pattern('h', 'shower', 'jm', 13), pattern('i', 'shower', 'jm', 0),
    pattern('ok3', 'shower'), pattern('ok12', 'shower', 'jm', 12),
  ], 1);
  assert.equal(s.candidateCount, 2);
  assert.deepEqual(new Set(Array.from({ length: 20 }, () => s.next().pattern.id)), new Set(['ok3', 'ok12']));
}

// at least every fifth pick passes, no repeats within ten, objects by kind, 2D only in JuggleMaster
{
  const s = shuffler(library, 7);
  let sincePassing = 0, passing = 0, twoD = 0, inJuggleMaster = 0, other = 0;
  const history = [];
  const passObjects = new Set(), soloObjects = new Set();
  for (let i = 0; i < 2000; i++) {
    const { pattern: p, version, switchEngine, object, twoD: flat } = s.next();
    assert.ok(!history.slice(-RECENT_LIMIT).includes(p.id), 'no repeats');
    history.push(p.id);
    assert.ok(p[version], 'a version the pattern has');
    if (switchEngine) other++;
    const inJuggleSaver = (version === 'js') !== switchEngine;
    if (p.id.startsWith('pass')) { passing++; sincePassing = 0; passObjects.add(object); }
    else {
      sincePassing++;
      if (inJuggleSaver) assert.equal(object, null); else soloObjects.add(object);
    }
    assert.ok(sincePassing < PASSING_EVERY, 'every fifth passes');
    if (inJuggleSaver) assert.equal(flat, false);
    else { inJuggleMaster++; if (flat) twoD++; }
  }
  assert.ok(passing > 2000 / 5);
  assert.deepEqual(passObjects, new Set(['club', 'fish']));
  assert.deepEqual(soloObjects, new Set(['ball', 'club', 'ring']));
  assert.ok(twoD > inJuggleMaster / 30 && twoD < inJuggleMaster / 8, 'about one in fifteen in 2D');
  assert.ok(other > 2000 / OTHER_ENGINE_ONE_IN / 2 && other < 2000 / OTHER_ENGINE_ONE_IN * 2, 'now and then the other engine');
}

// the other engine: the other stored version where there is one, never for a pattern in one engine only
{
  const both = { ...pattern('both', 'shower'), prefer: 'js', js: { site: '3c' } };
  const only = { ...pattern('only', 'shower'), only: 'jm' };
  const s = shuffler([both, only], 3);
  const versions = new Set();
  for (let i = 0; i < 400; i++) {
    const pick = s.next();
    if (pick.pattern.id === 'only') assert.ok(pick.version === 'jm' && !pick.switchEngine);
    else { assert.equal(pick.switchEngine, false); versions.add(pick.version); }
  }
  assert.deepEqual(versions, new Set(['jm', 'js']));
}

// a bounce pattern keeps its balls, passing or not
{
  const bouncePass = { ...pattern('passB', 'bounce-passing', 'js', 7), only: 'js', js: { site: '<4pB 3|3 4pB>' } };
  const bounceSolo = { ...pattern('soloB', 'bounce-solo', 'js', 4), only: 'js', js: { site: '4B' } };
  const s = shuffler([bouncePass, bounceSolo], 5);
  for (let i = 0; i < 50; i++) assert.equal(s.next().object, null, 'bounce patterns keep their balls');
}

assert.equal(shuffler([], 1).next(), null);
console.log('shuffle checks passed');
