// Causal diagram layout (jm_layout_diagram in jm_core.h): one row per juggler (two, right above left, when its
// hands throw together), a node per throw and an arrow from each throw to the throw it forces: the catching
// hand's throw two beats before the catch. Holds (2s) force themselves and have no arrow; 1s point back.
import { coreJson } from '../core';
import { diagramJson, hex, objectsJson, type Diagram, type DiagramObject, type Point } from './diagram';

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

interface LayoutJson {
  rows: CausalRow[];
  arrows: (Omit<Arrow, 'objectColor'> & { objectColor?: number })[];
  nodes: CausalNode[];
  nowX: number;
}

export const layoutCausal = (
  diagram: Diagram, now: number, width: number, height: number, objects?: DiagramObject[],
): CausalLayout => {
  const json = coreJson('jm_layout_diagram', 'causal', diagramJson(diagram), objectsJson(objects), now, width, height) as
    LayoutJson | null;
  if (!json) return { rows: [], arrows: [], nodes: [], nowX: 0 };
  return {
    ...json,
    arrows: json.arrows.map(({ objectColor, ...a }) => (objectColor === undefined ? a : { ...a, objectColor: hex(objectColor) })),
  };
};
