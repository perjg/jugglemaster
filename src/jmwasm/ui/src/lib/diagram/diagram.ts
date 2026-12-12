// The current pattern as the engine describes it (jm_get_diagram, src/jmlib/diagram.h): one period of
// throws, in beats of one juggler. The layouts are the shared core's (jm_layout_* in jm_core.h).
import { coreJson, coreNumber } from '../core';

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
  /** The engine's JSON it was read from, which the layouts are given */
  json?: string;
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
    json,
    jugglers: raw.jugglers,
    period: raw.period,
    sync: raw.sync ?? [],
    throws: raw.throws.map(t => ({
      juggler: t.j, hand: t.h, time: t.t, catchTime: t.c, toJuggler: t.tj, toHand: t.th, label: t.l,
    })),
  };
};

/** The colour for a throw of this many beats: 1 to 9, and everything higher like 9 */
export const valueColor = (beats: number) => hex(coreNumber('jm_layout_value_color', beats));

/** 0xRRGGBB as CSS writes it */
export const hex = (rgb: number) => `#${rgb.toString(16).padStart(6, '0')}`;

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
    color: hex(o.rgb),
  }));

/** Times come as decimals (thirds of a beat in three-person patterns), so compare them with some slack */
export const sameTime = (a: number, b: number) => Math.abs(a - b) < 1e-3;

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

/** About two periods, at least 8 and at most 16 beats, with now 0.3 of the way across */
export const timeline = (period: number, width: number): Timeline =>
  coreJson('jm_layout_timeline', period, width) as Timeline;

/** Points (CSS pixels) a strip needs: ladders two rails per juggler, causal diagrams one row per juggler
 * and another for each juggler whose hands throw together */
export const stripHeight = (mode: DiagramMode, diagram: Diagram) =>
  coreNumber('jm_layout_strip_height', mode, diagramJson(diagram));

/** The engine's JSON for a diagram and objects, as the core's layouts read it */
export const diagramJson = (d: Diagram) => d.json ?? JSON.stringify({
  jugglers: d.jugglers, period: d.period, sync: d.sync,
  throws: d.throws.map(t => ({ j: t.juggler, h: t.hand, t: t.time, c: t.catchTime, tj: t.toJuggler, th: t.toHand, l: t.label })),
});

export const objectsJson = (objects: DiagramObject[] | undefined) => (objects ? JSON.stringify(objects.map(o => ({
  j: o.juggler, h: o.hand, tj: o.toJuggler, th: o.toHand, t: o.time, c: o.catchTime, rgb: parseInt(o.color.slice(1), 16),
}))) : 'null');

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
