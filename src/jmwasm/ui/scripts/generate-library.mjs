// Builds the curated pattern library (data/library/) from the two classic files, data/patterns.jm
// (JuggleMaster) and data/moresites.txt (JuggleSaver), and writes data/library-review.md with every
// merge, name, tag and category it decided, for a person to check.
//
// Usage: make -C tests/engine build/library_tool && node scripts/generate-library.mjs
//
// The library is edited by hand once generated; this script is kept to show how it was made and to
// regenerate it while the rules below are being settled.
import { spawnSync } from 'node:child_process';
import { mkdirSync, readFileSync, writeFileSync } from 'node:fs';
import { dirname, resolve } from 'node:path';
import { fileURLToPath } from 'node:url';

const root = resolve(dirname(fileURLToPath(import.meta.url)), '../../../..');
const dataDir = resolve(root, 'data');
const outDir = resolve(dataDir, 'library');
const tool = resolve(root, 'tests/engine/build/library_tool');

const HR_DEF = 0.17, HR_MIN = 0.04, HR_MAX = 1.0;
const DR_DEF = 0.5, DR_MIN = 0.1, DR_MAX = 0.9;
const clamp = (v, lo, hi) => Math.min(hi, Math.max(lo, v));

// ---------------------------------------------------------------------------------------------------
// The new category tree. Leaves hold patterns; at most three levels.

const TREE = [
  { id: 'learning', name: 'Learning', children: [
    { id: 'learn-3', name: '3-ball cascade, step by step' },
    { id: 'learn-4', name: '4-ball fountain, step by step' },
    { id: 'learn-5', name: '5-ball cascade, step by step' },
  ] },
  { id: 'tricks', name: 'Tricks', children: [
    { id: 'tricks-3', name: '3 objects' },
    { id: 'tricks-4', name: '4 objects' },
    { id: 'tricks-5', name: '5 or more objects' },
    { id: 'shower', name: 'Shower' },
    { id: 'mills-mess', name: 'Mills Mess' },
    { id: 'box', name: 'Box' },
    { id: 'columns', name: 'Columns' },
    { id: 'one-hand', name: 'One hand' },
    { id: 'clubs', name: 'Clubs' },
    { id: 'rings', name: 'Rings' },
  ] },
  { id: 'siteswaps', name: 'Siteswaps', children: [
    { id: 'siteswaps-3', name: '3 objects' },
    { id: 'siteswaps-4', name: '4 objects' },
    { id: 'siteswaps-5', name: '5 objects' },
    { id: 'siteswaps-6', name: '6 or more objects' },
    { id: 'synchronous', name: 'Synchronous' },
    { id: 'multiplex', name: 'Multiplex' },
    { id: 'hard', name: 'Hard to impossible' },
  ] },
  { id: 'passing', name: 'Passing', children: [
    { id: 'passing-2', name: '2 jugglers', children: [
      { id: 'passing-2-5', name: '5 clubs' },
      { id: 'passing-2-6', name: '6 clubs' },
      { id: 'passing-2-6-syncopations', name: '6 clubs, syncopations' },
      { id: 'passing-2-7', name: '7 clubs' },
      { id: 'passing-2-popcorn', name: 'Popcorn' },
      { id: 'passing-2-8', name: '8 or more clubs' },
    ] },
    { id: 'passing-3', name: '3 jugglers', children: [
      { id: 'passing-3-feeds', name: 'Feeds' },
      { id: 'passing-3-triangles', name: 'Triangles' },
    ] },
    { id: 'passing-4', name: '4 or more jugglers' },
    { id: 'passing-sync', name: 'Sync passing' },
    { id: 'passing-multiplex', name: 'Multiplex passing' },
  ] },
  { id: 'collections', name: 'Collections', children: [
    { id: 'isaac-orr', name: 'Isaac Orr' },
    { id: 'toshiyuki-mori', name: 'Toshiyuki Mori' },
    { id: 'pwn', name: 'PWN' },
    { id: 'jmpatt', name: 'JMpatt' },
    { id: 'jag', name: 'JAG' },
    { id: 'other-authors', name: 'Other authors' },
    { id: 'groups-of-tricks', name: 'Interesting groups of tricks' },
  ] },
  { id: 'fun', name: 'Just for fun', children: [
    { id: 'toys', name: 'Toys' },
    { id: 'words', name: 'Words' },
  ] },
];

// The file each top category's patterns go in
const FILES = ['learning', 'tricks', 'siteswaps', 'passing', 'collections', 'fun'];

// Old category or section → new leaf; a function picks by the pattern (object count, ...)
const bySiteswapObjects = p => `siteswaps-${String(Math.min(6, Math.max(3, p.objects)))}`;
const JM_CATEGORIES = {
  '3-Cascade Step By Step': 'learn-3',
  '4-Fountain Step By Step': 'learn-4',
  '5-Cascade Step By Step': 'learn-5',
  '3-Cascade Tricks': 'tricks-3',
  '3-ball Tricks': 'tricks-3',
  '4-ball Tricks': 'tricks-4',
  '5-ball Tricks': 'tricks-5',
  'Shower': 'shower',
  'Mills Mess': 'mills-mess',
  'Box': 'box',
  'Columns': 'columns',
  'One Hand Tricks': 'one-hand',
  'Site Swaps': bySiteswapObjects,
  'Multiplex': 'multiplex',
  'Synchronous': 'synchronous',
  'Numbers': bySiteswapObjects,
  'Are You God?': 'hard',
  'Tricks by Isaac Orr': 'isaac-orr',
  'Tough tricks by Isaac Orr': 'hard',
  'Tricks by JMpatt': 'jmpatt',
  'Tricks by JAG': 'jag',
  'Multiplex mills mess': 'mills-mess',
  'Patterns By Toshiyuki Mori': 'toshiyuki-mori',
  'Patterns by PWN': 'pwn',
  'Interesting groups of tricks': 'groups-of-tricks',
  'Patterns by Other Authors': 'other-authors',
  'Patterns By Scotch Tom': 'other-authors',
  'Stupid Patterns By Chunky Kibbles': 'toys',
  'Valid patterns in my /usr/share/dict/words': 'words',
};
// JuggleSaver: "top section / subsection"
const JS_CATEGORIES = {
  '3 Object (e.g. balls) patterns': 'tricks-3',
  '3 Object (e.g. balls) patterns / Siteswaps:': bySiteswapObjects,
  '3 Object (e.g. balls) patterns / 3 in 1 hand tricks:': 'one-hand',
  '4 Object (e.g. balls) patterns / Base Siteswaps:': bySiteswapObjects,
  '4 Object (e.g. balls) patterns / Combination Tricks:': 'tricks-4',
  '4 Object (e.g. balls) patterns / Shower:': 'shower',
  '4 Object (e.g. balls) patterns / Amusing tricks:': 'toys',
  '5 Object (e.g. balls) patterns / Siteswaps:': bySiteswapObjects,
  'Club patterns': 'clubs',
  'Ring patterns': 'rings',
  'Hard to Impossible patterns (objects > 5 , Height > 8 )': 'hard',
  'Mills Mess': 'mills-mess',
  'Miscellaneous': 'toys',
  'Passing / 2 jugglers, 6 clubs': 'passing-2-6',
  'Passing / 2 jugglers, 6 clubs, syncopations': 'passing-2-6-syncopations',
  'Passing / 2 jugglers, 5 clubs': 'passing-2-5',
  'Passing / 2 jugglers, 7 clubs': 'passing-2-7',
  'Passing / 2 jugglers, popcorn': 'passing-2-popcorn',
  'Passing / 2 jugglers, 8 or more clubs': 'passing-2-8',
  'Passing / 3 jugglers, feeds': 'passing-3-feeds',
  'Passing / 3 jugglers, triangles': 'passing-3-triangles',
  'Passing / 4 or more jugglers': 'passing-4',
  'Passing / Sync passing': 'passing-sync',
  'Passing / Multiplex passing (balls)': 'passing-multiplex',
  // the pairs merge into one pattern each; what is left goes by objects and jugglers
  'Passing / Notations': p => p.objects === 7 ? 'passing-2-7' : 'passing-2-6',
  'Synchronous': 'synchronous',
};

// Toys and show-off patterns outside the toy categories, by name as written in the classic file
const TOYS = new Set([
  'Eating Apples', 'Eating an Apple (for light eaters)', 'magnus. What Isaac says jugglemaster can\'t do.',
  'Macdonalds!', '19 Balls: Macdonalds!', '24 Balls: Itzik', '26 Balls: Orr', '33 Balls: zxv', '33 Balls: x',
  'Complete Waste of a 5 Ball Juggler', 'Playing catch', 'Looking idle', 'Playing catch while juggling',
  'Looking idle with 4', 'Looking idle with 5', 'How About That Cascade!', 'How About That Shower!',
  'Long Name for Pointless Trick', 'Random Doodle 1', 'Random Doodle 2', 'Ben Beaver at Chocfest',
  'Ken', 'x', 'zxv', 'zxvtrpnljhfdb97531', 'trpnljhfdb97531', '123456789abcdefghijklmnopqrstuvwxyz', 'Itzik', 'Orr',
]);

// JuggleSaver authors, to tell "Name (Author)" from a name with parentheses
const JS_AUTHORS = new Set([
  'Isaac Orr', 'Greg Kennedy', 'Brian Apps', 'Matt Macauley', 'Matt Shacklady', 'Bendy Dan', 'Bruce Tiemann',
  'Guy Tavori', 'Steve Nagosky', 'JAG', 'Henrik Nilsson', 'Duncan Hoyle',
]);

// ---------------------------------------------------------------------------------------------------
// The classic files

function readJuggleMaster(text) {
  const entries = [];
  const styles = {};
  const redefined = new Set();
  let category = null, style = 'Normal', defining = null, rows = null;
  let hr = HR_DEF, dr = DR_DEF, author = '';
  for (const raw of text.split(/\r?\n/)) {
    const line = raw.trim();
    if (!line || line.startsWith(';')) continue;
    let m;
    if ((m = /^#HR=(\d*\.?\d+)/.exec(line))) { hr = clamp(parseFloat(m[1]), HR_MIN, HR_MAX); continue; }
    if ((m = /^#DR=(\d*\.?\d+)/.exec(line))) { dr = clamp(parseFloat(m[1]), DR_MIN, DR_MAX); continue; }
    if (line.startsWith('/[') && line.endsWith(']')) {
      category = line.slice(2, -1).trim();
      style = 'Normal'; hr = HR_DEF; dr = DR_DEF; author = '';
      continue;
    }
    if (line.startsWith('*')) { author = line.slice(1).replace(/\s*[(<].*$/, '').trim(); continue; }
    if (line.startsWith('%')) {
      style = line.slice(1).trim() || 'Normal';
      defining = style in styles ? null : style;
      rows = [];
      if (defining) styles[defining] = rows;
      continue;
    }
    if (line.startsWith('{')) {
      const v = (line.match(/-?\d+/g) ?? []).map(Number);
      if (v.length !== 2 && v.length < 4) continue;
      const row = v.length >= 4 ? v.slice(0, 4) : [v[0], v[1], v[0], v[1]];
      rows.push(...row);
      continue;
    }
    if (!/^[[(a-zA-Z0-9]/.test(line) || category === null) continue;
    const cut = line.includes('\t') ? line.indexOf('\t') : line.indexOf(' ');
    const site = cut < 0 ? line : line.slice(0, cut).trim();
    const name = cut < 0 ? '' : line.slice(cut + 1).trim();
    entries.push({ engine: 'jm', category, site, name, style, hr, dr, author });
  }
  // a later block under a name already defined is ignored by the apps; note where it differs
  let current = null;
  const seen = {};
  for (const raw of text.split(/\r?\n/)) {
    const line = raw.trim();
    if (line.startsWith('%')) { current = { name: line.slice(1).trim() || 'Normal', rows: [] }; continue; }
    if (line.startsWith('{') && current) {
      const v = (line.match(/-?\d+/g) ?? []).map(Number);
      current.rows.push(...(v.length >= 4 ? v.slice(0, 4) : [v[0], v[1], v[0], v[1]]));
      continue;
    }
    if (current && current.rows.length) {
      const key = current.rows.join(',');
      if (current.name in seen && seen[current.name] !== key) redefined.add(current.name);
      seen[current.name] ??= key;
    }
    current = line.startsWith('{') ? current : null;
  }
  return { entries, styles, redefined };
}

// Sites joined as engine_golden.cpp joins them, so golden.txt keeps its keys
function readJuggleSaver(text) {
  const entries = [];
  let top = '', sub = '', underline = false, previous = '';
  let reading = null;
  for (const raw of text.split(/\r?\n/)) {
    const line = raw.replace(/\r$/, '');
    if (!reading) {
      const t = line.trim();
      if (t.startsWith('$')) {
        const rest = t.slice(1).trim();
        if (/^-{3,}/.test(rest)) { top = previous; sub = ''; underline = true; continue; }
        if (rest.startsWith('(') || rest.startsWith('=') || !rest) continue;
        previous = rest;
        if (underline) sub = rest;
        continue;
      }
      const start = line.search(/\S/);
      if (start < 0 || line[start] !== '"') continue;
      const close = line.indexOf('"', start + 1);
      if (close < 0) continue;
      reading = { full: line.slice(start + 1, close), data: '', top, sub };
      readSite(line.slice(close + 1));
    }
    else readSite(line);
  }
  function readSite(rest) {
    let s = rest.replace(/^[ \t]+/, '');
    const end = s.indexOf(';');
    if (end >= 0) s = s.slice(0, end);
    if (s) reading.data += (reading.data ? ' ' : '') + s;
    if (end >= 0) {
      const site = reading.data.replace(/[ \t]+$/, '');
      if (site) entries.push({ engine: 'js', ...splitAuthor(reading.full), site, section: reading.top, sub: reading.sub });
      reading = null;
    }
  }
  return entries;
}

function splitAuthor(full) {
  const m = /^(.*?)\s*\(([^()]*)\)\s*$/.exec(full);
  if (m) {
    const authors = m[2].split(/\s*\+\s*|\s*,\s*/);
    if (authors.every(a => JS_AUTHORS.has(a))) return { name: m[1].trim(), credits: authors };
  }
  return { name: full.trim(), credits: [] };
}

// ---------------------------------------------------------------------------------------------------
// The engine's view of every site

function engineInfo(sites) {
  const unique = [...new Set(sites)];
  const run = spawnSync(tool, ['info'], { input: unique.join('\n') + '\n', maxBuffer: 1 << 28 });
  if (run.status !== 0) throw new Error(`library_tool failed: ${String(run.stderr)}`);
  const info = new Map();
  for (const line of String(run.stdout).split('\n')) {
    if (!line) continue;
    const [site, valid, jm, js, objects, jugglers, key] = line.split('\t');
    info.set(site, { valid: valid === '1', jm: jm === '1', js: js === '1', objects: +objects, jugglers: +jugglers, key });
  }
  return info;
}

// ---------------------------------------------------------------------------------------------------

const review = [];
const note = (section, text) => review.push({ section, text });

const jmFile = readJuggleMaster(readFileSync(resolve(dataDir, 'patterns.jm'), 'latin1'));
const jsEntries = readJuggleSaver(readFileSync(resolve(dataDir, 'moresites.txt'), 'latin1'));
const info = engineInfo([...jmFile.entries.map(e => e.site), ...jsEntries.map(e => e.site)]);

const objectWord = /\b(Balls?|Clubs?|Rings?)\b/;
const objectOf = { ball: 'ball', balls: 'ball', club: 'club', clubs: 'club', ring: 'ring', rings: 'ring' };
const letterFor = { ball: 'b', club: 'c', ring: 'r' };
const stripLetters = site => site.replace(/(?<=[0-9A-Zpx\]])[bcdr]/g, '');
const tidy = s => s.replace(/\s+/g, ' ').trim();

// Each classic entry becomes a draft pattern
let drafts = [];
for (const e of jmFile.entries) {
  if (!jmFile.styles[e.style]?.length) e.style = 'Normal';
  const i = info.get(e.site);
  if (!i?.valid) { note('Dropped: not valid', `JuggleMaster "${e.name || e.site}" \`${e.site}\` (${e.category})`); continue; }
  const unnamed = !e.name || e.name === e.site;
  let name = unnamed ? e.site : e.name;
  if (unnamed && e.style !== 'Normal' && e.category.toLowerCase().includes(e.style.toLowerCase())) {
    name = `${e.site} ${e.style}`;
    note('Names made for unnamed JuggleMaster sites', `\`${e.site}\` (${e.category}, style ${e.style}) → "${name}"`);
  }
  const map = JM_CATEGORIES[e.category];
  if (!map) throw new Error(`no category for JuggleMaster "${e.category}"`);
  const credits = e.author ? [e.author] : e.category === 'Tricks by JMpatt' ? ['JMpatt'] : [];
  drafts.push({
    name, credits, objects: i.objects, jugglers: i.jugglers, key: i.key,
    from: [`JuggleMaster: ${e.category} / ${e.name || e.site}`], rawName: e.name || e.site,
    categoryRule: map, oldCategory: e.category,
    jm: { site: e.site, style: e.style, hr: e.hr, dr: e.dr },
  });
}
for (const e of jsEntries) {
  const i = info.get(e.site);
  if (!i?.valid) { note('Dropped: not valid', `JuggleSaver "${e.name}" \`${e.site}\``); continue; }
  const section = e.sub ? `${e.section} / ${e.sub}` : e.section;
  const map = JS_CATEGORIES[section];
  if (!map) throw new Error(`no category for JuggleSaver "${section}"`);
  // upper-case throws JuggleSaver reads as positions or letters, but JuggleMaster as 10, 11, ...
  const version = i.js ? { js: { site: e.site } } : { jm: { site: e.site, style: 'Normal', hr: HR_DEF, dr: DR_DEF } };
  if (!i.js) note('JuggleSaver patterns only JuggleMaster juggles', `"${e.name}" \`${e.site}\``);
  drafts.push({
    name: e.name, credits: e.credits, objects: i.objects, jugglers: i.jugglers, key: i.key,
    from: [`JuggleSaver: ${section} / ${e.name}`], rawName: e.name,
    categoryRule: map, oldCategory: section,
    ...version,
  });
}
for (const d of drafts) {
  d.categories = [typeof d.categoryRule === 'function' ? d.categoryRule(d) : d.categoryRule];
  d.tags = [];
  if (TOYS.has(d.rawName) || d.categories[0] === 'toys' || d.categories[0] === 'words') {
    d.tags.push('toy');
    if (d.categories[0] !== 'words') d.categories = ['toys'];
  }
}

const union = (a, b) => [...a, ...b.filter(x => !a.includes(x))];
function absorb(into, other) {
  into.categories = union(into.categories, other.categories);
  into.credits = union(into.credits, other.credits);
  into.tags = union(into.tags, other.tags);
  into.from.push(...other.from);
  other.gone = true;
}

// 1. Object-variant families in JuggleSaver: names that differ only by Ball/Club/Ring, same author
{
  const families = new Map();
  for (const d of drafts) {
    if (!d.js || d.jm || !objectWord.test(d.name)) continue;
    const word = objectWord.exec(d.name)[1].toLowerCase();
    const familyName = tidy(d.name.replace(objectWord, ''));
    const k = `${familyName}|${d.credits.join('+')}`;
    if (!families.has(k)) families.set(k, []);
    families.get(k).push({ d, object: objectOf[word] });
  }
  for (const [k, members] of families) {
    const objects = new Set(members.map(m => m.object));
    if (members.length < 2 || objects.size < 2) continue;
    const keys = new Set(members.map(m => m.d.key));
    if (keys.size > 1) { note('Object variants not merged (different throws)', k); continue; }
    const club = members.find(m => m.object === 'club') ?? members[0];
    const base = club.d;
    const baseSite = stripLetters(base.js.site).replace(/\s+/g, '');
    const sites = {};
    for (const m of members) {
      if (m === club || m.object === club.object) continue;
      if (stripLetters(m.d.js.site).replace(/\s+/g, '') !== baseSite) sites[m.object] = m.d.js.site;
    }
    const memberNames = members.map(m => m.d.rawName).join(', ');
    base.name = tidy(base.name.replace(objectWord, ''));
    // made for every object, so no longer a club or ring site
    base.rawName = base.name;
    for (const m of members) if (m.d !== base && !m.d.gone) absorb(base, m.d);
    if (Object.keys(sites).length) base.js.sites = sites;
    if (club.object !== 'club') {
      const letter = letterFor[club.object];
      note('Object variants without a club version', `"${base.name}": default site keeps its ${club.object} letters (${letter})`);
    }
    note('Object variants merged', `"${base.name}": ${memberNames}` +
      (Object.keys(sites).length ? ` — own sites for ${Object.keys(sites).join(', ')}` : ' — one site'));
  }
  drafts = drafts.filter(d => !d.gone);
}

// 2. The same pattern in two notations: keep the four-handed J<n>: site
{
  const byKey = new Map();
  for (const d of drafts) if (d.js && d.jugglers > 1) {
    if (!byKey.has(d.key)) byKey.set(d.key, []);
    byKey.get(d.key).push(d);
  }
  for (const group of byKey.values()) {
    if (group.length < 2) continue;
    const keep = group.find(d => d.js.site.startsWith('J')) ?? group[0];
    for (const d of group) if (d !== keep) {
      note('Notations merged', `"${keep.name}" \`${keep.js.site}\` ← "${d.name}" \`${d.js.site}\``);
      absorb(keep, d);
    }
    keep.name = keep.name.replace(/,? four-handed \S+$/i, '').replace(/^Four-handed (\S+)$/, 'Four-handed $1');
  }
  drafts = drafts.filter(d => !d.gone);
}

// 3. Duplicates within one engine: one pattern in all their categories, under the first one's name. A
// JuggleMaster site and style is one pattern whatever height its category gave it, unless the two are in
// the same category at different heights (the step-by-step "Slower 3-Cascade" has a longer dwell).
{
  const seen = new Map();
  const named = d => d.name !== (d.jm ?? d.js).site;
  for (const d of drafts) {
    const k = d.jm ? `jm|${d.jm.site}|${d.jm.style}` : `js|${d.js.site}`;
    const first = seen.get(k);
    if (!first) { seen.set(k, d); continue; }
    const sameHeight = first.jm && first.jm.hr === d.jm.hr && first.jm.dr === d.jm.dr;
    if (first.jm && first.oldCategory === d.oldCategory && !sameHeight) continue;
    if (first.jm && named(first) && named(d) && first.name !== d.name)
      note('Same pattern under two names (the first name is kept)', `"${first.name}" and "${d.name}" \`${d.jm.site}\`/${d.jm.style}`);
    note('Duplicates merged', `"${first.name}" ← "${d.name}" (${d.from[0]})`);
    if (first.jm && (first.jm.hr !== d.jm.hr || first.jm.dr !== d.jm.dr))
      note('Duplicates with other heights (the first is kept)', `"${first.name}" hr ${String(first.jm.hr)}/${String(d.jm.hr)}, dr ${String(first.jm.dr)}/${String(d.jm.dr)}`);
    if (first.name === first.jm?.site && d.name !== d.jm?.site) first.name = d.name;
    absorb(first, d);
  }
  drafts = drafts.filter(d => !d.gone);
}

// 4. JuggleMaster ↔ JuggleSaver: same throws and the same name, one to one. Names are compared without
// object words, parentheses and a leading object count; a name may add one trailing letter or digit
// ("Boston Mess A" ↔ "Boston Mess"). A JuggleSaver site made for clubs or rings ("7 Club Cascade") is
// not merged with a JuggleMaster pattern that does not name that object.
const words = (name, objects) => {
  const w = tidy(name.toLowerCase().replace(/\(.*?\)/g, ' ')
    .replace(/\b\d+[- ]?(balls?|clubs?|rings?|objects?)\b/g, ' ')
    .replace(/\b(balls?|clubs?|rings?|standard|the)\b/g, ' ').replace(/[^a-z0-9]+/g, ' ')).split(' ').filter(Boolean);
  // the object count, which one name gives and the other leaves out ("Alternate 3 in Hand A")
  return w.length > 1 ? w.filter(x => x !== String(objects)) : w;
};
const objectNamed = name => (/\b(club|ring)s?\b/i.exec(name)?.[1] ?? '').toLowerCase();
{
  const jsByKey = new Map();
  for (const d of drafts) if (d.js && !d.jm && d.jugglers === 1) {
    if (!jsByKey.has(d.key)) jsByKey.set(d.key, []);
    jsByKey.get(d.key).push(d);
  }
  const fits = (jm, js) => {
    const o = objectNamed(js.rawName);
    return !o || objectNamed(jm.name) === o;
  };
  const same = (a, b) => a.join(' ') === b.join(' ');
  const variant = (a, b) => {
    const [long, short] = a.length > b.length ? [a, b] : [b, a];
    return long.length === short.length + 1 && same(long.slice(0, -1), short) && long[long.length - 1].length === 1;
  };
  const claimed = new Set();
  const merge = (jm, js, how) => {
    const keepName = jm.name === jm.jm.site ? js.name : jm.name;
    note('Engine pairs merged', `"${keepName}": JuggleMaster "${jm.name}" \`${jm.jm.site}\`/${jm.jm.style} + JuggleSaver "${js.name}"${how}`);
    jm.js = js.js;
    jm.name = keepName;
    jm.prefer = 'js';
    absorb(jm, js);
    claimed.add(js);
  };
  for (const pass of ['exact', 'variant']) {
    const pairs = [];
    for (const d of drafts) {
      if (!d.jm || d.js || d.gone) continue;
      const w = words(d.name, d.objects);
      const candidates = (jsByKey.get(d.key) ?? []).filter(s => !claimed.has(s) && !s.gone && fits(d, s) &&
        (pass === 'exact' ? same(w, words(s.name, s.objects)) : variant(w, words(s.name, s.objects))));
      if (candidates.length > 1) {
        // several with the same name: the one written as the same plain siteswap
        const plain = [s => s.js.site === d.jm.site, s => stripLetters(s.js.site) === d.jm.site]
          .map(test => candidates.filter(test)).find(found => found.length === 1);
        if (plain) candidates.splice(0, candidates.length, plain[0]);
      }
      if (candidates.length) pairs.push({ jm: d, js: candidates });
    }
    const use = new Map();
    for (const p of pairs) for (const s of p.js) use.set(s, (use.get(s) ?? 0) + 1);
    for (const p of pairs) {
      if (p.js.length === 1 && use.get(p.js[0]) === 1) merge(p.jm, p.js[0], pass === 'variant' ? ' (name variant)' : '');
      else if (pass === 'variant' || p.js.length > 1)
        note('Engine pairs not merged (more than one match)',
          `JuggleMaster "${p.jm.name}" \`${p.jm.jm.site}\`/${p.jm.jm.style} ↔ ${p.js.map(s => `"${s.name}"`).join(', ')}`);
    }
  }
  drafts = drafts.filter(d => !d.gone);
}

// 5. Burke's Barrage only plays in JuggleMaster
for (const d of drafts) if (/Burke's Barrage/.test(d.name) && d.jm) {
  d.only = 'jm';
  delete d.prefer;
  note('Only in one engine', `"${d.name}" → jm`);
}

// ---------------------------------------------------------------------------------------------------
// Write the library

const slug = s => s.toLowerCase().replace(/'/g, '').replace(/[^a-z0-9]+/g, '-').replace(/^-|-$/g, '') || 'pattern';
const ids = new Set();
for (const d of drafts) {
  let id = slug(d.name), n = 2;
  while (ids.has(id)) id = `${slug(d.name)}-${String(n++)}`;
  ids.add(id);
  d.id = id;
}
const names = new Map();
for (const d of drafts) names.set(d.name, (names.get(d.name) ?? 0) + 1);
for (const [n, c] of names) if (c > 1) note('Names used by more than one pattern', `"${n}" ×${String(c)}`);

const leafTop = new Map();
const walk = (nodes, top) => { for (const n of nodes) { if (n.children) walk(n.children, top ?? n.id); else leafTop.set(n.id, top ?? n.id); } };
walk(TREE, null);
const empty = [...leafTop.keys()].filter(id => !drafts.some(d => d.categories.includes(id)));
if (empty.length) throw new Error(`empty categories: ${empty.join(', ')}`);

const usedStyles = new Set(drafts.filter(d => d.jm).map(d => d.jm.style));
const styles = {};
for (const [name, rows] of Object.entries(jmFile.styles)) {
  if (!usedStyles.has(name)) continue;
  const grouped = [];
  for (let i = 0; i < rows.length; i += 4) grouped.push(rows.slice(i, i + 4));
  styles[name] = grouped;
}
for (const name of jmFile.redefined) if (usedStyles.has(name))
  note('Styles defined twice with different rows (the first is used, as the apps do today)', name);

function patternJson(d) {
  const out = { id: d.id, name: d.name, categories: d.categories };
  if (d.credits.length) out.credits = d.credits;
  if (d.tags.length) out.tags = d.tags;
  out.objects = d.objects;
  out.jugglers = d.jugglers;
  if (d.prefer) out.prefer = d.prefer;
  if (d.only) out.only = d.only;
  if (d.jm) out.jm = { site: d.jm.site, style: d.jm.style, hr: +d.jm.hr.toFixed(3), dr: +d.jm.dr.toFixed(3) };
  if (d.js) out.js = d.js.sites ? { site: d.js.site, sites: d.js.sites } : { site: d.js.site };
  const lines = Object.entries(out).map(([k, v]) => `      ${JSON.stringify(k)}: ${JSON.stringify(v)}`);
  return `    {\n${lines.join(',\n')}\n    }`;
}

function treeJson(nodes, indent) {
  const pad = ' '.repeat(indent);
  return nodes.map(n => n.children
    ? `${pad}{ "id": ${JSON.stringify(n.id)}, "name": ${JSON.stringify(n.name)}, "children": [\n${treeJson(n.children, indent + 2)}\n${pad}] }`
    : `${pad}{ "id": ${JSON.stringify(n.id)}, "name": ${JSON.stringify(n.name)} }`).join(',\n');
}

mkdirSync(outDir, { recursive: true });
const styleLines = Object.entries(styles).map(([n, rows]) => `    ${JSON.stringify(n)}: ${JSON.stringify(rows)}`);
writeFileSync(resolve(outDir, 'index.json'),
  `{\n  "version": 1,\n  "files": ${JSON.stringify(FILES.map(f => `${f}.json`))},\n` +
  `  "categories": [\n${treeJson(TREE, 4)}\n  ],\n  "styles": {\n${styleLines.join(',\n')}\n  }\n}\n`);
for (const file of FILES) {
  const patterns = drafts.filter(d => leafTop.get(d.categories[0]) === file);
  writeFileSync(resolve(outDir, `${file}.json`), `{\n  "patterns": [\n${patterns.map(patternJson).join(',\n')}\n  ]\n}\n`);
}

// library-review.md
const sections = new Map();
for (const r of review) {
  if (!sections.has(r.section)) sections.set(r.section, []);
  sections.get(r.section).push(r.text);
}
const toys = drafts.filter(d => d.tags.includes('toy') && !d.categories.includes('words'));
let md = '# Pattern library: generator review\n\n' +
  `Generated from data/patterns.jm (${String(jmFile.entries.length)} entries) and data/moresites.txt ` +
  `(${String(jsEntries.length)} entries): ${String(drafts.length)} patterns, ` +
  `${String(drafts.filter(d => d.jm && d.js).length)} in both engines.\n\n`;
for (const [section, items] of sections) md += `## ${section} (${String(items.length)})\n\n${items.map(t => `- ${t}`).join('\n')}\n\n`;
md += `## Toys (${String(toys.length)}, plus ${String(drafts.filter(d => d.categories.includes('words')).length)} words)\n\n` +
  toys.map(d => `- "${d.name}" (${d.from[0]})`).join('\n') + '\n\n';
md += '## Categories\n\n';
const count = id => drafts.filter(d => d.categories.includes(id)).length;
const list = (nodes, depth) => nodes.map(n => `${'  '.repeat(depth)}- ${n.name} \`${n.id}\`` +
  (n.children ? `\n${list(n.children, depth + 1)}` : ` (${String(count(n.id))})`)).join('\n');
md += `${list(TREE, 0)}\n\n## Where each old category went\n\n`;
const oldTo = new Map();
for (const d of drafts) for (const f of d.from) {
  const old = f.slice(0, f.lastIndexOf(' / '));
  if (!oldTo.has(old)) oldTo.set(old, new Map());
  for (const c of d.categories) oldTo.get(old).set(c, (oldTo.get(old).get(c) ?? 0) + 1);
}
for (const [old, to] of oldTo) md += `- ${old} → ${[...to].map(([c, n]) => `${c} (${String(n)})`).join(', ')}\n`;
writeFileSync(resolve(dataDir, 'library-review.md'), md);
console.log(`${String(drafts.length)} patterns, ${String(drafts.filter(d => d.jm && d.js).length)} in both engines`);
