// The current pattern as the engine describes it (jm_get_diagram, src/jmlib/diagram.h): one period of
// throws, in beats of one juggler

export type DiagramMode = 'ladder' | 'causal';
/** How throws are coloured: one colour, by throw value, or by the object thrown */
export type DiagramColoring = 'plain' | 'throw' | 'object';
/** Where the diagram goes: along the bottom with time left to right, or down one side with time top to bottom */
export type DiagramSide = 'bottom' | 'left' | 'right';

export interface DiagramThrow {
  juggler: number;
  /** 0 is the juggler's right hand */
  hand: number;
  time: number;
  catchTime: number;
  toJuggler: number;
  toHand: number;
  /** The throw as written: "5", "4x", "3p" */
  label: string;
}

export interface Diagram {
  jugglers: number;
  /** Beats; the throws repeat every period */
  period: number;
  /** Per juggler: both hands throw at the same moments */
  sync: boolean[];
  throws: DiagramThrow[];
}

interface DiagramJson {
  jugglers?: number;
  period?: number;
  sync?: boolean[];
  throws?: { j: number; h: number; t: number; c: number; tj: number; th: number; l: string }[];
}

export const parseDiagram = (json: string): Diagram | null => {
  const raw = JSON.parse(json) as DiagramJson;
  if (!raw.throws?.length || !raw.period || !raw.jugglers) return null;
  return {
    jugglers: raw.jugglers,
    period: raw.period,
    sync: raw.sync ?? [],
    throws: raw.throws.map(t => ({
      juggler: t.j, hand: t.h, time: t.t, catchTime: t.c, toJuggler: t.tj, toHand: t.th, label: t.l,
    })),
  };
};

// One colour per throw value in beats (fractional passes take the nearest); keep in step with Diagram.swift
const VALUE_COLORS = ['#f472b6', '#a3a3a3', '#60a5fa', '#4ade80', '#facc15', '#fb923c', '#f87171', '#c084fc', '#2dd4bf'];

/** The colour for a throw of this many beats: 1 to 9, and everything higher like 9 */
export const valueColor = (beats: number) =>
  VALUE_COLORS[Math.min(VALUE_COLORS.length, Math.max(1, Math.round(beats))) - 1];

/** An object as it is juggled now (jm_get_diagram_objects): the throw it is on, on the diagram's clock
 * relative to the current period (so possibly negative), and the colour the engine draws it in */
export interface DiagramObject {
  juggler: number;
  hand: number;
  toJuggler: number;
  toHand: number;
  time: number;
  catchTime: number;
  color: string;
}

export const parseObjects = (json: string): DiagramObject[] =>
  (JSON.parse(json) as { j: number; h: number; tj: number; th: number; t: number; c: number; rgb: number }[]).map(o => ({
    juggler: o.j, hand: o.h, toJuggler: o.tj, toHand: o.th, time: o.t, catchTime: o.c,
    color: `#${o.rgb.toString(16).padStart(6, '0')}`,
  }));

/** Times come as decimals (thirds of a beat in three-person patterns), so compare them with some slack */
export const sameTime = (a: number, b: number) => Math.abs(a - b) < 1e-3;

export const isHold = (t: DiagramThrow) =>
  t.toJuggler === t.juggler && t.toHand === t.hand && sameTime(t.catchTime - t.time, 2);

export interface Point {
  x: number;
  y: number;
}

/** Where a strip of the given width shows `now`, and how many pixels a beat takes */
export interface Timeline {
  nowX: number;
  beatWidth: number;
  /** Beats shown before and after now */
  before: number;
  after: number;
}

const MIN_BEATS = 8;
const MAX_BEATS = 16;
/** "Now" sits this far across the strip, so most of it shows what comes next */
export const NOW_AT = 0.3;

/** About two periods, at least MIN_BEATS and at most MAX_BEATS */
export const timeline = (period: number, width: number): Timeline => {
  const beats = Math.min(MAX_BEATS, Math.max(MIN_BEATS, 2 * period));
  return { nowX: width * NOW_AT, beatWidth: width / beats, before: beats * NOW_AT, after: beats * (1 - NOW_AT) };
};

/** Points (CSS pixels) a strip needs: ladders two rails per juggler, causal diagrams one row per juggler
 * and another for each juggler whose hands throw together */
export const stripHeight = (mode: DiagramMode, diagram: Diagram) => {
  if (mode === 'ladder') return diagram.jugglers === 1 ? 110 : Math.min(240, 70 * diagram.jugglers);
  const rows = diagram.jugglers + diagram.sync.filter(Boolean).length;
  return Math.min(240, 30 + 40 * rows);
};

/** The throws of every period that overlaps [from, to], with their times moved to that period */
export const repeatThrows = (diagram: Diagram, from: number, to: number): DiagramThrow[] => {
  const longest = Math.max(...diagram.throws.map(t => t.catchTime - t.time));
  const first = Math.floor((from - longest) / diagram.period) - 1;
  const last = Math.ceil(to / diagram.period);
  const out: DiagramThrow[] = [];
  for (let k = first; k <= last; k++) {
    const shift = k * diagram.period;
    for (const t of diagram.throws) {
      if (t.catchTime + shift < from || t.time + shift > to) continue;
      out.push({ ...t, time: t.time + shift, catchTime: t.catchTime + shift });
    }
  }
  return out;
};

/** The colour of the object making each of `throws` (as listed by repeatThrows), where known: each object is
 * followed from the throw it is on, forward (the catching hand's throw at the catch is its next throw) and
 * back (its previous throw is the one caught by this hand when this one is made) */
export const objectColors = (throws: DiagramThrow[], objects: DiagramObject[]): (string | undefined)[] => {
  const colors: (string | undefined)[] = throws.map(() => undefined);
  const find = (match: (t: DiagramThrow) => boolean) => throws.findIndex((t, i) => colors[i] === undefined && match(t));
  // Every object takes its own throw first: in a multiplex several throws leave one hand together
  const starts = objects.map(o => {
    const start = find(t => t.juggler === o.juggler && t.hand === o.hand && t.toJuggler === o.toJuggler &&
      t.toHand === o.toHand && sameTime(t.time, o.time) && sameTime(t.catchTime, o.catchTime));
    if (start >= 0) colors[start] = o.color;
    return start;
  });
  objects.forEach((o, k) => {
    const start = starts[k];
    if (start < 0) return;
    for (let i = start; ;) {
      const t = throws[i];
      i = find(n => n.juggler === t.toJuggler && n.hand === t.toHand && sameTime(n.time, t.catchTime));
      if (i < 0) break;
      colors[i] = o.color;
    }
    for (let i = start; ;) {
      const t = throws[i];
      i = find(p => p.toJuggler === t.juggler && p.toHand === t.hand && sameTime(p.catchTime, t.time));
      if (i < 0) break;
      colors[i] = o.color;
    }
  });
  return colors;
};

/** The node a click at `at` picks: the nearest within `reach` points */
export const nodeAt = <N extends { at: Point }>(nodes: N[], at: Point, reach = 16): N | undefined => {
  let best: N | undefined;
  let bestDistance = reach;
  for (const n of nodes) {
    const distance = Math.hypot(n.at.x - at.x, n.at.y - at.y);
    if (distance <= bestDistance) {
      best = n;
      bestDistance = distance;
    }
  }
  return best;
};

/** Point on the quadratic curve from-control-to at p in [0, 1] */
export const curvePoint = (from: Point, control: Point, to: Point, p: number): Point => {
  const q = 1 - p;
  return {
    x: q * q * from.x + 2 * q * p * control.x + p * p * to.x,
    y: q * q * from.y + 2 * q * p * control.y + p * p * to.y,
  };
};
