import { coreJson, coreString } from '../core';
import { patternById } from './library';
import type { Pattern, PatternLibrary } from './types';

/** The pattern being juggled, as the link records it */
export interface CurrentPattern {
  name: string;
  site: string;
  fromLibrary: boolean;
  categoryId: string;
  /** Tells apart patterns with the same site and name */
  style?: string;
  /** Chosen from the generator's list, which [ and ] then step through */
  generated?: boolean;
}

/** The library pattern being juggled, or null for a typed siteswap */
export const findCurrent = (library: PatternLibrary, current: CurrentPattern): Pattern | null =>
  patternById(library, coreString('jm_library_find_current', library.handle, JSON.stringify(current)));

/** The category the current pattern is browsed in: the link's when the pattern is in it, else its home */
export const currentCategory = (library: PatternLibrary, pattern: Pattern, current: CurrentPattern): string =>
  coreString('jm_library_current_category', library.handle, pattern.id, JSON.stringify(current));

/** The pattern `step` places on in the current one's category, wrapping at either end */
export const adjacentPattern = (library: PatternLibrary, current: CurrentPattern, step: number): Pattern | null =>
  patternById(library, coreString('jm_library_adjacent_pattern', library.handle, JSON.stringify(current), step));

/**
 * The category `step` places on from the current pattern's, in the order the menu lists them (only those
 * with patterns, wrapping), with its first pattern; from a typed siteswap, the first or last category
 */
export function adjacentCategory(library: PatternLibrary, current: CurrentPattern, step: number):
  { categoryId: string; pattern: Pattern } | null {
  const next = coreJson('jm_library_adjacent_category', library.handle, JSON.stringify(current), step) as
    { categoryId: string; pattern: string } | null;
  const pattern = next ? patternById(library, next.pattern) : null;
  return next && pattern ? { categoryId: next.categoryId, pattern } : null;
}
