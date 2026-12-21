/*
 * A passing pattern in the bars notation ("<3p 3 3|3p 3 3>") or a "J<n>:" site ("J2:966") as a grid, from the
 * engine's checker (jm_check_passing, passing_check.h), and the edits the grid makes to its text (jm_passing_*,
 * passing_grid.h). An edit rewrites only the throws it changes, so object letters, spins, hand letters, spacing and
 * a formation stay as written.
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

export type ProblemKind = 'collide' | 'empty' | 'offbeat' | 'self' | 'high' | 'bounce' | 'short' | 'zero' | 'hands' | 'engine';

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

/** A juggler's letter: A, B, ... */
export const jugglerLetter = (j: number): string => String.fromCharCode(65 + j);

/** 0-9, then A-Z for 10-35 */
export const valueText = (v: number): string => (v < 10 ? String(v) : String.fromCharCode(55 + v));

/** What the editor may do to a site (jm_passing_editor): change its jugglers, and edit which beats itself (single
 * throws in rows that are not sync), up to these limits */
export interface PassingEditorInfo {
  canChangeJugglers: boolean;
  maxJugglers: number;
  maxValue: number;
  /** Per juggler, per beat */
  editable: boolean[][];
}

export const passingEditor = (module: typeof Module, site: string): PassingEditorInfo =>
  JSON.parse(module.ccall('jm_passing_editor', 'string', ['string'], [site]) as string) as PassingEditorInfo;

export interface ThrowChange { value: number; to: number; cross: boolean }

/** In a "J<n>:" site, the value nearest the given one that juggler j throws to juggler to */
export const valueTo = (module: typeof Module, site: string, j: number, value: number, to: number): number =>
  module.ccall('jm_passing_value_to', 'number', ['string', 'number', 'number', 'number'], [site, j, value, to]) as number;

/** The site with juggler j's beat k thrown as given; a 0 neither passes nor crosses. In a "J<n>:" site the value
 * alone says who catches, and a throw the jugglers share in turn becomes theirs alone */
export const setThrow = (module: typeof Module, site: string, j: number, k: number, change: ThrowChange): string =>
  module.ccall('jm_passing_set_throw', 'string', ['string', 'number', 'number', 'number', 'number', 'number'],
    [site, j, k, change.value, change.to, change.cross ? 1 : 0]) as string;

/** A copy of column k after it, in every row but sync ones */
export const insertBeat = (module: typeof Module, site: string, k: number): string =>
  module.ccall('jm_passing_insert_beat', 'string', ['string', 'number'], [site, k]) as string;

/** Column k taken out of every row that has more than one beat */
export const removeBeat = (module: typeof Module, site: string, k: number): string =>
  module.ccall('jm_passing_remove_beat', 'string', ['string', 'number'], [site, k]) as string;

/** Another juggler, throwing 3s as many beats as the first: every pass names its juggler, since "p" alone
 * passes to the next one */
export const addJuggler = (module: typeof Module, site: string): string =>
  module.ccall('jm_passing_add_juggler', 'string', ['string'], [site]) as string;

/** Juggler j left out: passes to them become self throws, and the others are numbered again */
export const removeJuggler = (module: typeof Module, site: string, j: number): string =>
  module.ccall('jm_passing_remove_juggler', 'string', ['string', 'number'], [site, j]) as string;

/** A pass to the partner's hand opposite the thrower's (right to left) is straight, to the same hand diagonal */
export type PassType = 'straight' | 'diagonal';

export const passType = (beat: GridBeat, t: GridThrow): PassType => (t.landHand === beat.hand ? 'diagonal' : 'straight');

/** Whether a grid's pattern has nothing wrong with it */
export const isOk = (grid: PassingGrid): boolean => grid.readable && grid.problems.length === 0;

/** Problems that follow from others: a hand left empty or catching too much because a throw went elsewhere */
export const isKnockOn = (p: GridProblem): boolean => p.kind === 'collide' || p.kind === 'empty';
