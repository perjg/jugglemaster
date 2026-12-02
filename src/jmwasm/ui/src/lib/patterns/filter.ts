import { sitesOf } from './library';
import type { Pattern } from './types';

// Same-throws keys of the library's patterns, worked out on the first search by throws
const keys = new WeakMap<Pattern, string>();

/**
 * Partial, case-insensitive match on a pattern's name and sites; with `keyOf` (jm_get_pattern_key),
 * text that is a site also finds the patterns with the same throws written in another notation.
 */
export function filterPatterns(patterns: Pattern[], searchText: string, keyOf?: (site: string) => string): Pattern[] {
  const text = searchText.trim();
  const q = text.toLowerCase();
  // words can read as sites (a, b, c are throws); only text with a digit is searched by its throws
  const key = keyOf && /\d/.test(text) ? keyOf(text) : '';
  return patterns.filter(p => {
    if (q === '' || p.name.toLowerCase().includes(q) || sitesOf(p).some(s => s.toLowerCase().includes(q))) return true;
    if (!key || !keyOf) return false;
    let own = keys.get(p);
    if (own === undefined) {
      own = keyOf(sitesOf(p)[0]);
      keys.set(p, own);
    }
    return own === key;
  });
}
