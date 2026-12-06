/*
 * The pattern library (data/library, described by data/library/schema.json) and the classic
 * JuggleMaster (.jm) and JuggleSaver formats it exports to. Defaults/limits match src/jmlib/jmlib.h.
 */

export const HR_DEF = 0.17;
export const HR_MIN = 0.04;
export const HR_MAX = 1.0;
export const DR_DEF = 0.5;
export const DR_MIN = 0.1;
export const DR_MAX = 0.9;

export type EngineId = 'jm' | 'js';
export type ObjectName = 'ball' | 'club' | 'ring' | 'fish';

/** A pattern's JuggleMaster version, as written */
export interface JmVersion {
  site: string;
  style: string;
  hr: number;
  dr: number;
  object?: ObjectName;
}

/** A pattern's JuggleSaver version, as written */
export interface JsVersion {
  site: string;
  /** Height ratio; a bounce pattern keeps its gravity, so a lower one is a faster tempo */
  hr?: number;
  /** For throws without an object letter */
  object?: ObjectName;
  /** A site made for one object type, played when that object is chosen */
  sites?: Partial<Record<ObjectName, string>>;
}

export interface Pattern {
  id: string;
  name: string;
  /** Ids of categories without children, the first is the pattern's home */
  categories: string[];
  credits: string[];
  tags: string[];
  objects: number;
  jugglers: number;
  /** The version that opens from the library, when there are both */
  prefer?: EngineId;
  /** Never played in the other engine */
  only?: EngineId;
  jm?: JmVersion;
  js?: JsVersion;
}

export interface Category {
  id: string;
  name: string;
  /** Names from the top category down to this one */
  path: string[];
  parentId: string | null;
  /** Holds patterns; the others hold categories */
  leaf: boolean;
}

export interface PatternLibrary {
  patterns: Pattern[];
  /** Every category, parents before their children, in the library's order */
  categories: Category[];
  /** JuggleMaster styles by name: catch x, catch y, throw x, throw y per row */
  styles: Record<string, number[]>;
}

/** A pattern as the classic files list it (one engine, one category) */
export interface ClassicPattern {
  id: string;
  name: string;
  data: string;
  style: string;
  categoryName: string;
  categoryId: string;
  hr?: number;
  dr?: number;
  source: 'jm' | 'js';
}

export interface ClassicCategory {
  id: string;
  name: string;
  source: 'jm' | 'js';
}

export interface ParseJmResult {
  patterns: ClassicPattern[];
  categories: ClassicCategory[];
  /** A pattern file's styles by name: rows of catch x, catch y, throw x, throw y */
  styles?: Record<string, number[]>;
}

export type ParseJsResult = ParseJmResult;
