import { categoryGroups, findPattern, patternsIn } from './library';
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
export function findCurrent(library: PatternLibrary, current: CurrentPattern): Pattern | null {
  if (!current.fromLibrary) return null;
  return findPattern(library, current.site, current.name, current.categoryId, current.style);
}

/** The category the current pattern is browsed in: the link's when the pattern is in it, else its home */
export function currentCategory(pattern: Pattern, current: CurrentPattern): string {
  return pattern.categories.includes(current.categoryId) ? current.categoryId : pattern.categories[0];
}

/** The pattern `step` places on in the current one's category, wrapping at either end */
export function adjacentPattern(library: PatternLibrary, current: CurrentPattern, step: number): Pattern | null {
  const pattern = findCurrent(library, current);
  if (!pattern) return null;
  const inCategory = patternsIn(library, currentCategory(pattern, current));
  const index = inCategory.indexOf(pattern);
  return inCategory[(((index + step) % inCategory.length) + inCategory.length) % inCategory.length];
}

/**
 * The category `step` places on from the current pattern's, in the order the menu lists them (only those
 * with patterns, wrapping), with its first pattern; from a typed siteswap, the first or last category
 */
export function adjacentCategory(library: PatternLibrary, current: CurrentPattern, step: number):
  { categoryId: string; pattern: Pattern } | null {
  const categories = categoryGroups(library).flatMap(g => g.items).filter(c => patternsIn(library, c.id).length > 0);
  if (categories.length === 0) return null;
  const pattern = findCurrent(library, current);
  const index = pattern ? categories.findIndex(c => c.id === currentCategory(pattern, current)) : -1;
  const next = index < 0
    ? categories[step > 0 ? 0 : categories.length - 1]
    : categories[(((index + step) % categories.length) + categories.length) % categories.length];
  return { categoryId: next.id, pattern: patternsIn(library, next.id)[0] };
}
