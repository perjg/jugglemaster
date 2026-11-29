// Causal diagram layout: one row per juggler (two, right above left, when its hands throw together), a
// node per throw and an arrow from each throw to the throw it forces: the catching hand's throw two beats
// before the catch. Holds (2s) force themselves and have no arrow; 1s point back.
import { objectColors, repeatThrows, sameTime, timeline, type Diagram, type DiagramObject, type Point } from './diagram';

export interface CausalRow {
  juggler: number;
  /** The hand, for a juggler whose hands throw together; null when the row has both */
  hand: number | null;
  y: number;
}

export interface Arrow {
  /** The throw's beats in the air and in the hand */
  beats: number;
  from: Point;
  control: Point;
  to: Point;
  pass: boolean;
  /** From the throw being made now */
  current: boolean;
  /** The colour of the object thrown, when the objects are given */
  objectColor?: string;
}

export interface CausalNode {
  at: Point;
  /** When the throw is made, on the diagram's clock */
  time: number;
  label: string;
  current: boolean;
  /** Which side of the row the label goes, away from the arrows: -1 above, 1 below */
  labelSide: number;
}

export interface CausalLayout {
  rows: CausalRow[];
  arrows: Arrow[];
  nodes: CausalNode[];
  nowX: number;
}

/** How far an arrow within a row arcs away from it, per beat it spans, as a share of a juggler's block */
const ARC_PER_BEAT = 0.12;
const MAX_ARC = 0.4;

export const layoutCausal = (
  diagram: Diagram, now: number, width: number, height: number, objects?: DiagramObject[],
): CausalLayout => {
  const { nowX, beatWidth, before, after } = timeline(diagram.period, width);
  const x = (t: number) => nowX + (t - now) * beatWidth;
  const block = height / diagram.jugglers;
  const sync = (j: number) => diagram.sync[j] ?? false;
  const y = (j: number, h: number) => j * block + (sync(j) ? (h === 0 ? block / 3 : (2 * block) / 3) : block / 2);
  // Arrows in the top row of a block arc up, in the bottom row of a sync block down
  const away = (j: number, h: number) => (sync(j) && h === 1 ? 1 : -1);

  const rows: CausalRow[] = [];
  for (let j = 0; j < diagram.jugglers; j++) {
    if (sync(j)) rows.push({ juggler: j, hand: 0, y: y(j, 0) }, { juggler: j, hand: 1, y: y(j, 1) });
    else rows.push({ juggler: j, hand: null, y: y(j, 0) });
  }

  const arrows: Arrow[] = [];
  const nodes: CausalNode[] = [];
  const throws = repeatThrows(diagram, now - before - 2, now + after + 2);
  const colors = objects ? objectColors(throws, objects) : [];
  for (const [index, t] of throws.entries()) {
    const from = { x: x(t.time), y: y(t.juggler, t.hand) };
    const current = now >= t.time && now < t.time + 1;
    const forced = t.catchTime - 2;
    const to = { x: x(forced), y: y(t.toJuggler, t.toHand) };
    const pass = t.toJuggler !== t.juggler;
    if (!sameTime(forced, t.time) || to.y !== from.y) {
      let control = { x: (from.x + to.x) / 2, y: (from.y + to.y) / 2 };
      if (to.y === from.y) {
        const rise = Math.min(MAX_ARC, ARC_PER_BEAT * Math.abs(forced - t.time)) * block;
        control = { x: control.x, y: from.y + 2 * rise * away(t.juggler, t.hand) };
      }
      arrows.push({ beats: t.catchTime - t.time, from, control, to, pass, current, objectColor: colors[index] });
    }
    if (t.time < now - before || t.time > now + after) continue;
    const same = nodes.find(n => n.at.x === from.x && n.at.y === from.y);
    if (same) {
      same.label = `[${same.label.replace(/^\[|\]$/g, '')}${t.label}]`;
      continue;
    }
    nodes.push({ at: from, time: t.time, label: t.label, current, labelSide: -away(t.juggler, t.hand) });
  }
  return { rows, arrows, nodes, nowX };
};
