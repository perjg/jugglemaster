// Ladder diagram layout: two rails per juggler (right hand above left), time running left to right,
// each throw a curve from its hand at the throw to the catching hand at the catch
import { curvePoint, isHold, objectColors, repeatThrows, timeline, type Diagram, type DiagramObject, type Point } from './diagram';

export type CurveKind = 'self' | 'cross' | 'hold' | 'pass';

export interface Rail {
  juggler: number;
  hand: number;
  y: number;
}

export interface Curve {
  kind: CurveKind;
  /** The throw's beats in the air and in the hand */
  beats: number;
  from: Point;
  control: Point;
  to: Point;
  /** Where the object is along the curve now, if it is in the air */
  object?: Point;
  /** The colour of the object thrown, when the objects are given */
  objectColor?: string;
}

export interface Node {
  at: Point;
  /** When the throw is made, on the diagram's clock */
  time: number;
  label: string;
  /** The throw being made now */
  current: boolean;
  /** Which side of the rail the label goes: -1 above, 1 below */
  labelSide: number;
}

export interface LadderLayout {
  rails: Rail[];
  /** x of each beat that is visible: the ladder's rungs */
  rungs: number[];
  curves: Curve[];
  nodes: Node[];
  nowX: number;
}

/** Room above the top rail and below the bottom one for same-hand arcs, as a share of a juggler's block;
 * more when several pass, so each juggler's rails stand apart from the next juggler's */
const arcRoom = (jugglers: number) => (jugglers > 1 ? 0.3 : 0.24);
/** A same-hand arc this many beats long or more uses all of the room */
const TALLEST_ARC = 6;

const railY = (juggler: number, hand: number, jugglers: number, height: number) => {
  const block = height / jugglers;
  const room = block * arcRoom(jugglers);
  return juggler * block + (hand === 0 ? room : block - room);
};

/** The ladder for `now` (beats, on the engine's clock) in a strip of the given size; `objects` colours each
 * throw by the object thrown */
export const layoutLadder = (
  diagram: Diagram, now: number, width: number, height: number, objects?: DiagramObject[],
): LadderLayout => {
  const { nowX, beatWidth, before, after } = timeline(diagram.period, width);
  const x = (t: number) => nowX + (t - now) * beatWidth;
  const y = (j: number, h: number) => railY(j, h, diagram.jugglers, height);
  const room = (height / diagram.jugglers) * arcRoom(diagram.jugglers);

  const rails: Rail[] = [];
  for (let j = 0; j < diagram.jugglers; j++) {
    for (const h of [0, 1]) rails.push({ juggler: j, hand: h, y: y(j, h) });
  }

  const rungs: number[] = [];
  for (let b = Math.ceil(now - before); b <= now + after; b++) rungs.push(x(b));

  const curves: Curve[] = [];
  const nodes: Node[] = [];
  const throws = repeatThrows(diagram, now - before, now + after);
  const colors = objects ? objectColors(throws, objects) : [];
  for (const [index, t] of throws.entries()) {
    const from = { x: x(t.time), y: y(t.juggler, t.hand) };
    const to = { x: x(t.catchTime), y: y(t.toJuggler, t.toHand) };
    const kind: CurveKind = t.toJuggler !== t.juggler ? 'pass'
      : t.toHand !== t.hand ? 'cross'
        : isHold(t) ? 'hold' : 'self';
    let control = { x: (from.x + to.x) / 2, y: (from.y + to.y) / 2 };
    if (kind === 'self') {
      // Bulges away from the other rail; the curve's peak is half the control point's offset
      const rise = 2 * room * Math.min(1, (t.catchTime - t.time) / TALLEST_ARC) * 0.9;
      control = { x: control.x, y: from.y + (t.hand === 0 ? -rise : rise) };
    }
    const flying = now >= t.time && now < t.catchTime;
    curves.push({
      kind, beats: t.catchTime - t.time, from, control, to,
      object: flying ? curvePoint(from, control, to, (now - t.time) / (t.catchTime - t.time)) : undefined,
      objectColor: colors[index],
    });
    if (t.time < now - before || t.time > now + after) continue;
    // A multiplex is one node with all its throws: "[34]"
    const same = nodes.find(n => n.at.x === from.x && n.at.y === from.y);
    if (same) {
      same.label = `[${same.label.replace(/^\[|\]$/g, '')}${t.label}]`;
      continue;
    }
    nodes.push({
      at: from, time: t.time, label: t.label, current: now >= t.time && now < t.time + 1, labelSide: t.hand === 0 ? 1 : -1,
    });
  }
  return { rails, rungs, curves, nodes, nowX };
};
