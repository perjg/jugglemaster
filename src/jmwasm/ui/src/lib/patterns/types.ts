/*
 * The pattern library (data/library, described by data/library/schema.json) and the classic
 * JuggleMaster (.jm) and JuggleSaver formats it exports to. Defaults/limits match src/jmlib/jmlib.h.
 */
import { STATE_SCHEMA } from '../stateSchema';

export const HR_DEF = STATE_SCHEMA.defaults.hr;
export const HR_MIN = STATE_SCHEMA.ranges.hr.min;
export const HR_MAX = STATE_SCHEMA.ranges.hr.max;
export const DR_DEF = STATE_SCHEMA.defaults.dr;
export const DR_MIN = STATE_SCHEMA.ranges.dr.min;
export const DR_MAX = STATE_SCHEMA.ranges.dr.max;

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
  /** The style its objects of the style's kind take while that kind's style is random (jm_set_pattern_object_style) */
  objectStyle?: string;
  jm?: JmVersion;
  js?: JsVersion;
  derived: PatternDerived;
}

/** What a version plays: JuggleSaver's site for the chosen object when it has one */
export interface VersionPlay {
  site: string;
  style: string;
  hr: number;
  dr: number;
}

/** What the apps read off a pattern (jm_pattern_derive in jm_core.h) */
export interface PatternDerived {
  /** Every site it is written with */
  sites: string[];
  /** The version it opens in, by the fixed engine ('' for none) */
  open: Record<'' | EngineId, EngineId>;
  plays: { jm?: VersionPlay; js?: VersionPlay; jsObjects?: Partial<Record<ObjectName, VersionPlay>> };
  /** The version each site belongs to */
  siteVersions: Record<string, EngineId | undefined>;
  toy: boolean;
  /** The site it opens with, to show after its name: '' when long, placed or the name itself */
  shownSite: string;
}

export interface Category {
  id: string;
  name: string;
  /** Names from the top category down to this one */
  path: string[];
  /** The path for showing it on its own: "Passing › 2 jugglers › 6 clubs" */
  label: string;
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
  /** The library in jmcore (jm_library_*), and its patterns and categories by id */
  handle: number;
  patternMap: ReadonlyMap<string, Pattern>;
  categoryMap: ReadonlyMap<string, Category>;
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
