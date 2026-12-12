import { coreJson } from '../core';
import { patternsById } from './library';
import type { Pattern, PatternLibrary } from './types';

// Same-throws keys of a library's patterns, worked out on its first search by throws
const keys = new WeakMap<PatternLibrary, string>();

/**
 * Partial, case-insensitive match on a pattern's name and sites; with `keyOf` (jm_get_pattern_key),
 * text that is a site also finds the patterns with the same throws written in another notation.
 */
export function filterPatterns(library: PatternLibrary, searchText: string, keyOf?: (site: string) => string): Pattern[] {
  // words can read as sites (a, b, c are throws); only text with a digit is searched by its throws
  const byKey = keyOf !== undefined && /\d/.test(searchText);
  let own = keys.get(library);
  if (byKey && own === undefined) {
    own = JSON.stringify(Object.fromEntries(library.patterns.map(p => [p.id, keyOf(p.derived.sites[0] ?? '')])));
    keys.set(library, own);
  }
  const ids = coreJson('jm_library_search', library.handle, searchText, byKey ? keyOf(searchText.trim()) : '',
    byKey && own ? own : 'null') as string[];
  return patternsById(library, ids);
}
