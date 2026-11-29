// Checks the diagram layouts (src/lib/diagram) against the same cases as the Swift DiagramTests.
// Usage: node scripts/check-diagram.mjs
import { build } from 'esbuild';
import { dirname, resolve } from 'node:path';
import { fileURLToPath } from 'node:url';
import assert from 'node:assert/strict';

const root = resolve(dirname(fileURLToPath(import.meta.url)), '..');
const load = async (file) => {
  const bundle = await build({ entryPoints: [resolve(root, file)], bundle: true, format: 'esm', platform: 'node', write: false });
  return import(`data:text/javascript;base64,${Buffer.from(bundle.outputFiles[0].text).toString('base64')}`);
};
const { parseDiagram, parseObjects, objectColors, nodeAt, timeline, repeatThrows, curvePoint, stripHeight, valueColor } = await load('src/lib/diagram/diagram.ts');
const { layoutLadder } = await load('src/lib/diagram/ladder.ts');
const { layoutCausal } = await load('src/lib/diagram/causal.ts');

// What the engine reports for 531 and [34]1 (JuggleMaster: even beats from the left hand)
const json531 = '{"jugglers":1,"period":6,"sync":[false],"throws":[' +
  '{"j":0,"h":1,"t":0,"c":5,"tj":0,"th":0,"l":"5"},{"j":0,"h":0,"t":1,"c":4,"tj":0,"th":1,"l":"3"},' +
  '{"j":0,"h":1,"t":2,"c":3,"tj":0,"th":0,"l":"1"},{"j":0,"h":0,"t":3,"c":8,"tj":0,"th":1,"l":"5"},' +
  '{"j":0,"h":1,"t":4,"c":7,"tj":0,"th":0,"l":"3"},{"j":0,"h":0,"t":5,"c":6,"tj":0,"th":1,"l":"1"}]}';
const jsonMultiplex = '{"jugglers":1,"period":2,"sync":[false],"throws":[' +
  '{"j":0,"h":1,"t":0,"c":3,"tj":0,"th":0,"l":"3"},{"j":0,"h":1,"t":0,"c":4,"tj":0,"th":1,"l":"4"},' +
  '{"j":0,"h":0,"t":1,"c":2,"tj":0,"th":1,"l":"1"}]}';
const jsonHold = '{"jugglers":1,"period":2,"sync":[false],"throws":[' +
  '{"j":0,"h":0,"t":0,"c":4,"tj":0,"th":0,"l":"4"},{"j":0,"h":1,"t":1,"c":3,"tj":0,"th":1,"l":"2"}]}';

// parsing
const d531 = parseDiagram(json531);
assert.equal(d531.period, 6);
assert.deepEqual(d531.throws[0], { juggler: 0, hand: 1, time: 0, catchTime: 5, toJuggler: 0, toHand: 0, label: '5' });
assert.equal(parseDiagram('{}'), null);

// about two periods across, at least 8 and at most 16 beats
assert.deepEqual(timeline(2, 800), { nowX: 240, beatWidth: 100, before: 2.4, after: 5.6 });
assert.equal(timeline(6, 1200).beatWidth, 100);
assert.equal(timeline(30, 1600).beatWidth, 100);

// repeats cover the window, including throws still in the air from before it
const repeated = repeatThrows(d531, 10, 14);
assert.ok(repeated.some(t => t.time === 9 && t.catchTime === 14), 'the 5 from beat 9 lands in the window');
assert.ok(repeated.every(t => t.catchTime >= 10 && t.time <= 14));

assert.deepEqual(curvePoint({ x: 0, y: 0 }, { x: 5, y: 10 }, { x: 10, y: 0 }, 0.5), { x: 5, y: 5 });

// 531 at beat 0.5 in a 1200 x 100 strip: rails at 24 and 76, 12 beats of 100 px, now at 360
{
  const layout = layoutLadder(d531, 0.5, 1200, 100);
  assert.deepEqual(layout.rails.map(r => [r.hand, r.y]), [[0, 24], [1, 76]]);
  assert.equal(layout.nowX, 360);
  assert.ok(layout.curves.every(c => c.kind === 'cross'), 'odd throws all cross');
  const five = layout.curves.find(c => c.from.x === 310 && c.to.x === 810);
  assert.ok(five, 'the 5 from beat 0 to beat 5');
  assert.deepEqual(five.from, { x: 310, y: 76 });
  assert.deepEqual(five.to, { x: 810, y: 24 });
  assert.ok(Math.abs(five.object.x - 360) < 1e-9 && Math.abs(five.object.y - 70.8) < 1e-9, 'a tenth of the way along');
  const current = layout.nodes.filter(n => n.current);
  assert.deepEqual(current.map(n => [n.at.x, n.label]), [[310, '5']]);
  // beat 0.5: objects thrown at 0 (5), -1 (3) and -3 (5) are in the air
  assert.equal(layout.curves.filter(c => c.object).length, 3);
  assert.deepEqual(layout.rungs.slice(0, 3), [10, 110, 210]);
}

// multiplex: one node with both throws
{
  const layout = layoutLadder(parseDiagram(jsonMultiplex), 0, 800, 100);
  const at0 = layout.nodes.filter(n => n.at.x === 240);
  assert.deepEqual(at0.map(n => n.label), ['[34]']);
  assert.deepEqual(layout.curves.filter(c => c.from.x === 240).map(c => c.kind).sort(), ['cross', 'self']);
}

// same-hand throws arc away from the other rail; holds stay on the rail
{
  const layout = layoutLadder(parseDiagram(jsonHold), 0, 800, 100);
  const four = layout.curves.find(c => c.kind === 'self' && c.from.x === 240);
  assert.ok(four.control.y < 24, 'the right hand arcs above its rail');
  const hold = layout.curves.find(c => c.kind === 'hold');
  assert.equal(hold.control.y, 76);
}

// causal diagrams: an arrow from each throw to the catching hand's throw two beats before the catch
const json3 = '{"jugglers":1,"period":2,"sync":[false],"throws":[' +
  '{"j":0,"h":0,"t":0,"c":3,"tj":0,"th":1,"l":"3"},{"j":0,"h":1,"t":1,"c":4,"tj":0,"th":0,"l":"3"}]}';
const json441 = '{"jugglers":1,"period":6,"sync":[false],"throws":[' +
  '{"j":0,"h":1,"t":0,"c":4,"tj":0,"th":1,"l":"4"},{"j":0,"h":0,"t":1,"c":5,"tj":0,"th":0,"l":"4"},' +
  '{"j":0,"h":1,"t":2,"c":3,"tj":0,"th":0,"l":"1"},{"j":0,"h":0,"t":3,"c":7,"tj":0,"th":0,"l":"4"},' +
  '{"j":0,"h":1,"t":4,"c":8,"tj":0,"th":1,"l":"4"},{"j":0,"h":0,"t":5,"c":6,"tj":0,"th":1,"l":"1"}]}';
const jsonSync = '{"jugglers":1,"period":4,"sync":[true],"throws":[' +
  '{"j":0,"h":0,"t":0,"c":4,"tj":0,"th":0,"l":"4"},{"j":0,"h":1,"t":0,"c":2,"tj":0,"th":0,"l":"2x"},' +
  '{"j":0,"h":0,"t":2,"c":4,"tj":0,"th":1,"l":"2x"},{"j":0,"h":1,"t":2,"c":6,"tj":0,"th":1,"l":"4"}]}';
const jsonPass = '{"jugglers":2,"period":2,"sync":[false,false],"throws":[' +
  '{"j":0,"h":0,"t":0,"c":3,"tj":1,"th":1,"l":"3p"},{"j":1,"h":0,"t":0,"c":3,"tj":0,"th":1,"l":"3p"},' +
  '{"j":0,"h":1,"t":1,"c":4,"tj":1,"th":0,"l":"3p"},{"j":1,"h":1,"t":1,"c":4,"tj":0,"th":0,"l":"3p"}]}';
const from = (layout, x, y) => layout.arrows.filter(a => a.from.x === x && a.from.y === y);

// 3 at beat 0 in 800 x 100: one row at 50, 100 px per beat, now at 240; the 3 forces the next throw
{
  const layout = layoutCausal(parseDiagram(json3), 0, 800, 100);
  assert.deepEqual(layout.rows, [{ juggler: 0, hand: null, y: 50 }]);
  const [arrow] = from(layout, 240, 50);
  assert.deepEqual(arrow.to, { x: 340, y: 50 });
  assert.deepEqual(arrow.control, { x: 290, y: 26 }, 'arcs above the row');
  assert.ok(arrow.current && !arrow.pass);
  assert.deepEqual(layout.nodes.find(n => n.current), { at: { x: 240, y: 50 }, time: 0, label: '3', current: true, labelSide: 1 });
}

// 441: the 1 points back a beat; 4s two beats on
{
  const layout = layoutCausal(parseDiagram(json441), 0, 1200, 100);
  const x = t => 360 + t * 100;
  assert.deepEqual(from(layout, x(2), 50).map(a => a.to.x), [x(1)]);
  assert.deepEqual(from(layout, x(0), 50).map(a => a.to.x), [x(2)]);
}

// sync: a row per hand; the 2x forces the other hand's throw at the same time
{
  const layout = layoutCausal(parseDiagram(jsonSync), 0, 800, 90);
  assert.deepEqual(layout.rows.map(r => [r.hand, r.y]), [[0, 30], [1, 60]]);
  const [twoX] = from(layout, 240, 60);
  assert.deepEqual([twoX.to, twoX.control], [{ x: 240, y: 30 }, { x: 240, y: 45 }]);
  const [four] = from(layout, 240, 30);
  assert.equal(four.to.x, 440);
  assert.ok(four.control.y < 30);
  const [fourLeft] = from(layout, 440, 60);
  assert.ok(fourLeft.control.y > 60, 'the left row arcs down');
}

// passing: a row per juggler, passes go across
{
  const layout = layoutCausal(parseDiagram(jsonPass), 0, 800, 100);
  assert.deepEqual(layout.rows.map(r => r.y), [25, 75]);
  const [pass] = from(layout, 240, 25);
  assert.deepEqual(pass.to, { x: 340, y: 75 });
  assert.ok(pass.pass);
}

// holds point at themselves and have no arrow
{
  const layout = layoutCausal(parseDiagram(jsonHold), 0, 800, 100);
  assert.equal(from(layout, 340, 50).length, 0);
}

// strip heights
assert.equal(stripHeight('ladder', d531), 110);
assert.equal(stripHeight('ladder', parseDiagram(jsonPass)), 140);
assert.equal(stripHeight('causal', d531), 70);
assert.equal(stripHeight('causal', parseDiagram(jsonSync)), 110);
assert.equal(stripHeight('causal', parseDiagram(jsonPass)), 110);

// passing ladders: a block per juggler, passes between them
{
  const layout = layoutLadder(parseDiagram(jsonPass), 0, 800, 140);
  assert.deepEqual(layout.rails.map(r => [r.juggler, r.hand, r.y]), [[0, 0, 21], [0, 1, 49], [1, 0, 91], [1, 1, 119]]);
  const pass = layout.curves.find(c => c.from.x === 240 && c.from.y === 21);
  assert.deepEqual([pass.kind, pass.to], ['pass', { x: 540, y: 119 }]);
}

// J3:86: thirds of a beat; the 2s are holds even though their times are rounded
{
  const d86 = parseDiagram('{"jugglers":3,"period":2,"sync":[false,false,false],"throws":[{"j":0,"h":0,"t":0,"c":2.66667,"tj":2,"th":0,"l":"2.67p"},{"j":1,"h":0,"t":0.333333,"c":2.33333,"tj":1,"th":0,"l":"2"},{"j":2,"h":0,"t":0.666667,"c":3.33333,"tj":1,"th":1,"l":"2.67p"},{"j":0,"h":1,"t":1,"c":3,"tj":0,"th":1,"l":"2"},{"j":1,"h":1,"t":1.33333,"c":4,"tj":0,"th":0,"l":"2.67p"},{"j":2,"h":1,"t":1.66667,"c":3.66667,"tj":2,"th":1,"l":"2"}]}');
  const layout = layoutLadder(d86, 0, 800, 210);
  assert.equal(layout.curves.filter(c => c.kind === 'hold').length, layout.curves.filter(c => c.beats < 2.01 && c.beats > 1.99).length);
  assert.ok(layout.curves.some(c => c.kind === 'hold'));
  const causal = layoutCausal(d86, 0, 800, 210);
  assert.ok(causal.arrows.every(a => !(a.beats > 1.99 && a.beats < 2.01)), 'holds have no causal arrow');
}

// colour by object: each object's throws follow from the one it is on, forward and back
{
  const objects = parseObjects('[{"j":0,"h":0,"tj":0,"th":1,"t":0,"c":3,"rgb":16711680},' +
    '{"j":0,"h":1,"tj":0,"th":0,"t":-1,"c":2,"rgb":65280},{"j":0,"h":0,"tj":0,"th":1,"t":-2,"c":1,"rgb":255}]');
  assert.deepEqual(objects[1], { juggler: 0, hand: 1, toJuggler: 0, toHand: 0, time: -1, catchTime: 2, color: '#00ff00' });
  const throws = repeatThrows(parseDiagram(json3), -1.9, 6.1);
  const colors = objectColors(throws, objects);
  const byTime = Object.fromEntries(throws.map((t, i) => [t.time, colors[i]]));
  assert.deepEqual(byTime, {
    '-4': '#00ff00', '-3': '#ff0000', '-2': '#0000ff', '-1': '#00ff00', 0: '#ff0000', 1: '#0000ff', 2: '#00ff00', 3: '#ff0000', 4: '#0000ff',
    5: '#00ff00', 6: '#ff0000',
  });
  const ladder = layoutLadder(parseDiagram(json3), 0.5, 800, 100, objects);
  assert.ok(ladder.curves.every(c => c.objectColor), 'every throw is coloured');
  assert.equal(ladder.curves.find(c => c.object && c.objectColor === '#ff0000').from.x, 190);
  const causal = layoutCausal(parseDiagram(json3), 0.5, 800, 100, objects);
  assert.ok(causal.arrows.every(a => a.objectColor));
}

// clicking picks the nearest node in reach, with its time on the diagram clock
{
  const layout = layoutLadder(d531, 0.5, 1200, 100);
  assert.equal(nodeAt(layout.nodes, { x: 415, y: 30 }).time, 1);
  assert.equal(nodeAt(layout.nodes, { x: 360, y: 50 }), undefined);
}

// value colours (same as DiagramTests.valueColors)
assert.equal(valueColor(3), '#60a5fa');
assert.equal(valueColor(4.5), '#facc15');
assert.equal(valueColor(12), '#2dd4bf');
assert.equal(valueColor(0.5), '#f472b6');

console.log('diagram checks passed');
