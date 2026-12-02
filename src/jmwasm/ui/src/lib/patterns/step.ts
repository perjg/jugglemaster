import { findPattern, patternsIn } from './library';
import type { Pattern, PatternLibrary } from './types';

/** The pattern being juggled, as the link records it */
export interface CurrentPattern {
  name: string;
  site: string;
  fromLibrary: boolean;
  categoryId: string;
  /** Tells apart patterns with the same site and name */
  style?: string;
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
