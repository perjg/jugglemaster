/*
 * The pattern library (data/library) as the shared core reads it (jm_library_* in jm_core.h), and finding its
 * patterns and versions. Queries name patterns by id; these map them back to the library's own objects.
 */
import { coreJson, coreNumber, coreString } from '../core';
import type { Category, EngineId, JmVersion, JsVersion, ObjectName, Pattern, PatternLibrary, VersionPlay } from './types';

interface CategoryJson {
  id: string;
  name: string;
  children?: CategoryJson[];
}

export interface LibraryIndexJson {
  version: number;
  files: string[];
  categories: CategoryJson[];
  styles: Record<string, number[][]>;
}

interface PatternJson {
  id: string;
  name: string;
  categories: string[];
  credits?: string[];
  tags?: string[];
  objects: number;
  jugglers: number;
  prefer?: EngineId;
  only?: EngineId;
  jm?: Partial<JmVersion> & { site: string };
  js?: JsVersion;
}

export interface PatternFileJson {
  patterns: PatternJson[];
}

/** The library from index.json and its pattern files, in the index's order */
export function parseLibrary(index: LibraryIndexJson, files: PatternFileJson[]): PatternLibrary {
  const handle = coreNumber('jm_library_new', JSON.stringify(index));
  if (!handle) throw new Error('The pattern library index does not read');
  for (const file of files) coreNumber('jm_library_add_file', handle, JSON.stringify(file));
  const errors = coreJson('jm_library_errors', handle) as string[];
  if (errors.length > 0) throw new Error(`The pattern library does not read: ${errors.join('; ')}`);
  const json = coreJson('jm_library_json', handle) as Pick<PatternLibrary, 'patterns' | 'categories' | 'styles'>;
  return {
    ...json,
    handle,
    patternMap: new Map(json.patterns.map(p => [p.id, p])),
    categoryMap: new Map(json.categories.map(c => [c.id, c])),
  };
}

/** A pattern made in code (tests, tools) with what the apps read off it */
export const withDerived = (pattern: Omit<Pattern, 'derived'>): Pattern => ({
  ...pattern, derived: coreJson('jm_pattern_derive', JSON.stringify(pattern)) as Pattern['derived'],
});

/** The version a pattern opens in: the only one, the fixed engine's, the preferred one, else JuggleSaver's */
export const openVersion = (pattern: Pattern, fixed: EngineId | null = null): EngineId => pattern.derived.open[fixed ?? ''];

export type { VersionPlay };

/** What a version plays: JuggleSaver's site for the chosen object when it has one */
export const playOf = (pattern: Pattern, version: EngineId, object: ObjectName | null = null): VersionPlay | null =>
  (version === 'js' && object ? pattern.derived.plays.jsObjects?.[object] : undefined) ??
  pattern.derived.plays[version] ?? null;

/** Every site a pattern is written with */
export const sitesOf = (pattern: Pattern): string[] => pattern.derived.sites;

/** The version a site belongs to, or null when the pattern is not written with it */
export const versionOfSite = (pattern: Pattern, site: string): EngineId | null =>
  pattern.derived.siteVersions[site] ?? null;

export const isToy = (pattern: Pattern) => pattern.derived.toy;

export const categoryById = (library: PatternLibrary, id: string) => library.categoryMap.get(id) ?? null;

/** The category's path for showing it on its own: "Passing › 2 jugglers › 6 clubs" */
export const categoryLabel = (category: Category) => category.label;

/** The library's patterns with these ids (as the core lists them), in that order */
export const patternsById = (library: PatternLibrary, ids: string[]): Pattern[] =>
  ids.flatMap(id => library.patternMap.get(id) ?? []);

export const patternById = (library: PatternLibrary, id: string): Pattern | null => library.patternMap.get(id) ?? null;

/** The patterns in a category, in the library's order */
export const patternsIn = (library: PatternLibrary, categoryId: string) =>
  patternsById(library, coreJson('jm_library_patterns_in', library.handle, categoryId) as string[]);

/**
 * A library pattern written with this site: one named `name` first, then one in `categoryId`, then one
 * whose version with that site has `style`
 */
export const findPattern = (library: PatternLibrary, site: string, name = '', categoryId = '', style = ''): Pattern | null =>
  patternById(library, coreString('jm_library_find', library.handle, site, name, categoryId, style));

/** The categories with patterns, grouped under their parent's path, for a picker */
export function categoryGroups(library: PatternLibrary): { value: string; items: Category[] }[] {
  const groups = coreJson('jm_library_category_groups', library.handle) as { title: string; categories: string[] }[];
  return groups.map(g => ({
    value: g.title,
    items: g.categories.flatMap(id => library.categoryMap.get(id) ?? []),
  }));
}
