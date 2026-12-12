// Ladder diagram layout (jm_layout_diagram in jm_core.h): two rails per juggler (right hand above left), time
// running left to right, each throw a curve from its hand at the throw to the catching hand at the catch
import { coreJson } from '../core';
import { diagramJson, hex, objectsJson, type Diagram, type DiagramObject, type Point } from './diagram';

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

interface LayoutJson {
  rails: Rail[];
  rungs: number[];
  curves: (Omit<Curve, 'objectColor'> & { objectColor?: number })[];
  nodes: Node[];
  nowX: number;
}

/** The ladder for `now` (beats, on the engine's clock) in a strip of the given size; `objects` colours each
 * throw by the object thrown */
export const layoutLadder = (
  diagram: Diagram, now: number, width: number, height: number, objects?: DiagramObject[],
): LadderLayout => {
  const json = coreJson('jm_layout_diagram', 'ladder', diagramJson(diagram), objectsJson(objects), now, width, height) as
    LayoutJson | null;
  if (!json) return { rails: [], rungs: [], curves: [], nodes: [], nowX: 0 };
  return {
    ...json,
    curves: json.curves.map(({ objectColor, ...c }) => (objectColor === undefined ? c : { ...c, objectColor: hex(objectColor) })),
  };
};
