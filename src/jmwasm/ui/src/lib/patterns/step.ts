import type { Pattern, PatternLibrary } from './types';

/** The pattern being juggled, as the link records it */
export interface CurrentPattern {
  name: string;
  site: string;
  fromLibrary: boolean;
  categoryId: string;
}

/** The library pattern being juggled, or null for a typed siteswap */
export function findCurrent(library: PatternLibrary, current: CurrentPattern): Pattern | null {
  if (!current.fromLibrary || !current.categoryId) return null;
  const candidates = library.patterns.filter(p => p.categoryId === current.categoryId && p.data === current.site);
  return candidates.find(p => p.name === current.name) ?? (candidates.length > 0 ? candidates[0] : null);
}

/** The pattern `step` places on in the current one's category, wrapping at either end */
export function adjacentPattern(library: PatternLibrary, current: CurrentPattern, step: number): Pattern | null {
  const pattern = findCurrent(library, current);
  if (!pattern) return null;
  const inCategory = library.patterns.filter(p => p.categoryId === pattern.categoryId);
  const index = inCategory.indexOf(pattern);
  return inCategory[(((index + step) % inCategory.length) + inCategory.length) % inCategory.length];
}
