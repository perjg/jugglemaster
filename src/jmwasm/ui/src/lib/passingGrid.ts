/*
 * A passing pattern in the bars notation ("<3p 3 3|3p 3 3>") or a "J<n>:" site ("J2:966") as a grid, from the
 * engine's checker (jm_check_passing, passing_check.h), and the edits the grid makes to its text. An edit rewrites
 * only the throws it changes, so object letters, spins, hand letters, spacing and a formation stay as written.
 */

export interface GridThrow {
  /** Beats in the air; slots in a "J<n>:" site */
  value: number;
  /** The receiving juggler */
  to: number;
  cross: boolean;
  /** Where it lands on its first time round: the receiver's hand, and the receiver's beat then (-1 between beats) */
  landHand: number;
  landBeat: number;
  /** That hand throws on that beat, so it catches the throw */
  caught: boolean;
}

export interface GridBeat {
  /** The throw (or multiplex, or sync pair) in the text */
  start: number;
  stop: number;
  /** 0 right, 1 left, on the beat's first time round */
  hand: number;
  /** Several for a multiplex, none for a 0 */
  throws: GridThrow[];
}

export interface GridRow {
  start: number;
  stop: number;
  sync: boolean;
  beats: GridBeat[];
}

export type ProblemKind = 'collide' | 'empty' | 'offbeat' | 'self' | 'high' | 'short' | 'zero' | 'hands' | 'engine';

export interface GridProblem {
  kind: ProblemKind;
  juggler: number;
  hand: number;
  beat: number;
  /** [juggler, beat, member]: the throws landing for collide, the throw for the others */
  throws: [number, number, number][];
}

export interface PassingGrid {
  /** Written in the bars notation */
  bars: boolean;
  /** A "J<n>:" site: one sequence of throws the jugglers take turns throwing, so a throw's value says who
   * catches it */
  interleaved: boolean;
  /** And its throws make sense: the jugglers it names are there, the values are whole beats */
  readable: boolean;
  jugglers: number;
  period: number;
  objects: number;
  rows: GridRow[];
  problems: GridProblem[];
}

const EMPTY: PassingGrid = { bars: false, interleaved: false, readable: false, jugglers: 0, period: 0, objects: 0, rows: [], problems: [] };

interface RawGrid {
  bars: number; jn: number; readable: number; jugglers: number; period: number; objects: number;
  rows: { start: number; stop: number; sync: number; beats: { start: number; stop: number; hand: number;
    throws: { v: number; to: number; x: number; lh: number; lb: number; c: number }[] }[] }[];
  problems: { kind: ProblemKind; j: number; h: number; b: number; throws: [number, number, number][] }[];
}

export const checkPassing = (module: typeof Module, site: string): PassingGrid => {
  try {
    const raw = JSON.parse(module.ccall('jm_check_passing', 'string', ['string'], [site]) as string) as RawGrid;
    return {
      bars: raw.bars === 1,
      interleaved: raw.jn === 1,
      readable: raw.readable === 1,
      jugglers: raw.jugglers,
      period: raw.period,
      objects: raw.objects,
      rows: raw.rows.map(r => ({
        start: r.start, stop: r.stop, sync: r.sync === 1,
        beats: r.beats.map(b => ({
          start: b.start, stop: b.stop, hand: b.hand,
          throws: b.throws.map(t => ({ value: t.v, to: t.to, cross: t.x === 1, landHand: t.lh, landBeat: t.lb,
            caught: t.c === 1 })),
        })),
      })),
      problems: raw.problems.map(p => ({ kind: p.kind, juggler: p.j, hand: p.h, beat: p.b, throws: p.throws })),
    };
  } catch {
    return EMPTY;
  }
};

export const BLANK_SITE = '<3p 3 3|3p 3 3>';
export const MAX_JUGGLERS = 8;
export const MAX_VALUE = 35;

/** A juggler's letter: A, B, ... */
export const jugglerLetter = (j: number): string => String.fromCharCode(65 + j);

/** 0-9, then A-Z for 10-35 */
export const valueText = (v: number): string => (v < 10 ? String(v) : String.fromCharCode(55 + v));

// One throw as written: its value, "x", "p" with any juggler number, and the rest (object, spins, ...)
const THROW = /^([0-9]+|[A-Z])(x?)(?:p(\d*))?(.*)$/s;

/** Whether the grid edits this beat itself: a single throw (or a 0) in a row that is not sync */
export const isEditable = (row: GridRow, site: string, beat: GridBeat): boolean =>
  !row.sync && beat.throws.length <= 1 && THROW.test(site.slice(beat.start, beat.stop));

interface Edit { start: number; stop: number; text: string }

const applyEdits = (site: string, edits: Edit[]): string =>
  [...edits].sort((a, b) => b.start - a.start).reduce((s, e) => s.slice(0, e.start) + e.text + s.slice(e.stop), site);

/** The pass part of a throw: none to the thrower, "p" between two jugglers, "pN" among more */
const passText = (thrower: number, to: number, jugglers: number): string =>
  to === thrower ? '' : jugglers === 2 ? 'p' : `p${String(to + 1)}`;

export interface ThrowChange { value: number; to: number; cross: boolean }

/** In a "J<n>:" site, the value nearest the given one that juggler j throws to juggler to */
export const valueTo = (grid: PassingGrid, j: number, value: number, to: number): number => {
  if (value === 0) return 0;
  for (let d = 0; d < grid.jugglers; d++) {
    for (const v of [value + d, value - d]) {
      if (v >= 1 && v <= MAX_VALUE && (j + v) % grid.jugglers === to) return v;
    }
  }
  return value;
};

// A "J<n>:" site's throws, one per slot, over until the site comes round to the first juggler again
const slotTexts = (site: string, grid: PassingGrid): string[] => {
  const texts = [...new Map(grid.rows.flatMap(r => r.beats).map(b => [b.start, site.slice(b.start, b.stop)])).entries()]
    .sort((a, b) => a[0] - b[0]).map(e => e[1]);
  return Array.from({ length: grid.period * grid.jugglers }, (_, s) => texts[s % texts.length]);
};

// The "J<n>:" site with these throws, spaced as it was
const withSlots = (site: string, grid: PassingGrid, texts: string[]): string => {
  const beats = grid.rows.flatMap(r => r.beats);
  const first = Math.min(...beats.map(b => b.start)), last = Math.max(...beats.map(b => b.stop));
  const second = beats.filter(b => b.start > first).reduce((n, b) => Math.min(n, b.start), last);
  const gap = /\s/.test(site.slice(first, second)) ? ' ' : '';
  return site.slice(0, first) + texts.join(gap) + site.slice(last);
};

/** The site with juggler j's beat k thrown as given; a 0 neither passes nor crosses. In a "J<n>:" site the value
 * alone says who catches, and a throw the jugglers share in turn becomes theirs alone */
export const setThrow = (site: string, grid: PassingGrid, j: number, k: number, change: ThrowChange): string => {
  const row = grid.rows[j];
  const beat = row.beats[k];
  const m = THROW.exec(site.slice(beat.start, beat.stop));
  if (!m) return site;
  let rest = m[4];
  // a throw where there was a 0 takes the row's objects
  if (beat.throws.length === 0 && rest === '') {
    const other = row.beats.map(b => THROW.exec(site.slice(b.start, b.stop))).find(t => t && t[1] !== '0');
    rest = other?.[4] ?? '';
  }
  if (grid.interleaved) {
    const text = change.value === 0 ? '0' : valueText(change.value) + rest;
    const texts = slotTexts(site, grid);
    if (new Set(grid.rows.flatMap(r => r.beats.map(b => b.start))).size === texts.length) {
      return applyEdits(site, [{ start: beat.start, stop: beat.stop, text }]);
    }
    texts[k * grid.jugglers + j] = text;
    return withSlots(site, grid, texts);
  }
  const text = change.value === 0
    ? '0'
    : valueText(change.value) + (change.cross ? 'x' : '') + passText(j, change.to, grid.jugglers) + rest;
  return applyEdits(site, [{ start: beat.start, stop: beat.stop, text }]);
};

/** The throws a single-throw beat (or a slashed multiplex) has, as spans of their "p..." part to rewrite */
const passEdits = (site: string, grid: PassingGrid, write: (thrower: number, to: number) => string | null): Edit[] => {
  const edits: Edit[] = [];
  grid.rows.forEach((row, j) => {
    if (row.sync) return;
    row.beats.forEach(beat => {
      const text = site.slice(beat.start, beat.stop);
      const members = text.startsWith('[') ? splitMultiplex(text, beat.start) : [{ start: beat.start, text }];
      if (members?.length !== Math.max(beat.throws.length, 1)) return;
      members.forEach((member, i) => {
        const m = THROW.exec(member.text);
        const thrown = beat.throws[i] as GridThrow | undefined;
        if (!m || !thrown) return;
        const pass = write(j, thrown.to);
        if (pass === null) return;
        const head = m[1].length + m[2].length;
        const target = m[3] as string | undefined;
        const old = target === undefined ? 0 : 1 + target.length;
        edits.push({ start: member.start + head, stop: member.start + head + old, text: pass });
      });
    });
  });
  return edits;
};

/** "[3p/3]" as its members and where each starts; null for a multiplex without slashes */
const splitMultiplex = (text: string, at: number): { start: number; text: string }[] | null => {
  if (!text.endsWith(']') || !text.includes('/')) return null;
  const out: { start: number; text: string }[] = [];
  let from = 1;
  for (const part of text.slice(1, -1).split('/')) {
    const lead = part.length - part.trimStart().length;
    out.push({ start: at + from + lead, text: part.trim() });
    from += part.length + 1;
  }
  return out;
};

/** A copy of column k after it, in every row but sync ones */
export const insertBeat = (site: string, grid: PassingGrid, k: number): string => {
  if (grid.interleaved) {
    const texts = slotTexts(site, grid), n = grid.jugglers;
    texts.splice((k + 1) * n, 0, ...texts.slice(k * n, (k + 1) * n));
    return withSlots(site, grid, texts);
  }
  return applyEdits(site, grid.rows.filter(row => !row.sync).map(row => {
    const beat = row.beats[k % row.beats.length];
    return { start: beat.stop, stop: beat.stop, text: ` ${site.slice(beat.start, beat.stop)}` };
  }));
};

/** Column k taken out of every row that has more than one beat */
export const removeBeat = (site: string, grid: PassingGrid, k: number): string => {
  if (grid.interleaved) {
    const texts = slotTexts(site, grid), n = grid.jugglers;
    if (texts.length <= n) return site;
    texts.splice(k * n, n);
    return withSlots(site, grid, texts);
  }
  return applyEdits(site, grid.rows.filter(row => row.beats.length > 1 && !row.sync).map(row => {
    const i = k % row.beats.length;
    const beat = row.beats[i];
    // with the space before it, or after it for the first
    return i > 0
      ? { start: row.beats[i - 1].stop, stop: beat.stop, text: '' }
      : { start: beat.start, stop: row.beats[1].start, text: '' };
  }));
};

/** Whether jugglers can be added and removed: the passes of sync rows are not rewritten, and in a "J<n>:" site
 * every value would change */
export const canChangeJugglers = (grid: PassingGrid): boolean =>
  grid.readable && !grid.interleaved && grid.rows.every(r => !r.sync);

/** Another juggler, throwing 3s as many beats as the first: every pass names its juggler, since "p" alone
 * passes to the next one */
export const addJuggler = (site: string, grid: PassingGrid): string => {
  if (!canChangeJugglers(grid) || grid.jugglers >= MAX_JUGGLERS) return site;
  const edits = passEdits(site, grid, (thrower, to) => (to === thrower ? null : `p${String(to + 1)}`));
  const last = grid.rows[grid.rows.length - 1];
  const threes = Array.from({ length: grid.rows[0].beats.length }, () => '3').join(' ');
  edits.push({ start: last.stop, stop: last.stop, text: `|${threes}` });
  return applyEdits(site, edits);
};

/** Juggler j left out: passes to them become self throws, and the others are numbered again */
export const removeJuggler = (site: string, grid: PassingGrid, j: number): string => {
  if (!canChangeJugglers(grid) || grid.jugglers <= 2 || j >= grid.jugglers) return site;
  const after = (n: number) => (n > j ? n - 1 : n);
  const edits = passEdits(site, grid, (thrower, to) =>
    thrower === j ? null : to === j ? '' : passText(after(thrower), after(to), grid.jugglers - 1),
  ).filter(e => e.start < grid.rows[j].start || e.start >= grid.rows[j].stop);
  const row = grid.rows[j];
  // the row with the "|" before it, or after it for the first
  edits.push(j > 0
    ? { start: grid.rows[j - 1].stop, stop: row.stop, text: '' }
    : { start: row.start, stop: grid.rows[1].start, text: '' });
  return applyEdits(site, edits);
};

/** A pass to the partner's hand opposite the thrower's (right to left) is straight, to the same hand diagonal */
export type PassType = 'straight' | 'diagonal';

export const passType = (beat: GridBeat, t: GridThrow): PassType => (t.landHand === beat.hand ? 'diagonal' : 'straight');

/** Whether a grid's pattern has nothing wrong with it */
export const isOk = (grid: PassingGrid): boolean => grid.readable && grid.problems.length === 0;

/** Problems that follow from others: a hand left empty or catching too much because a throw went elsewhere */
export const isKnockOn = (p: GridProblem): boolean => p.kind === 'collide' || p.kind === 'empty';
