/*
 * Reading the pattern library (data/library) and finding its patterns and versions
 * (port: src/jmapple/JMKit/Sources/JMKit/PatternLibrary.swift; keep the two in step).
 */
import {
  DR_DEF, HR_DEF, type Category, type EngineId, type JmVersion, type JsVersion, type ObjectName, type Pattern,
  type PatternLibrary,
} from './types';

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
  jm?: { site: string; style?: string; hr?: number; dr?: number; object?: ObjectName };
  js?: JsVersion;
}

export interface PatternFileJson {
  patterns: PatternJson[];
}

/** The library from index.json and its pattern files, in the index's order */
export function parseLibrary(index: LibraryIndexJson, files: PatternFileJson[]): PatternLibrary {
  const categories: Category[] = [];
  const walk = (nodes: CategoryJson[], parent: Category | null) => {
    for (const n of nodes) {
      const category: Category = {
        id: n.id, name: n.name, path: [...(parent?.path ?? []), n.name], parentId: parent?.id ?? null,
        leaf: !n.children?.length,
      };
      categories.push(category);
      if (n.children) walk(n.children, category);
    }
  };
  walk(index.categories, null);

  const patterns = files.flatMap(f => f.patterns).map((p): Pattern => ({
    id: p.id,
    name: p.name,
    categories: p.categories,
    credits: p.credits ?? [],
    tags: p.tags ?? [],
    objects: p.objects,
    jugglers: p.jugglers,
    ...(p.prefer ? { prefer: p.prefer } : {}),
    ...(p.only ? { only: p.only } : {}),
    ...(p.jm ? {
      jm: {
        site: p.jm.site, style: p.jm.style ?? 'Normal', hr: p.jm.hr ?? HR_DEF, dr: p.jm.dr ?? DR_DEF,
        ...(p.jm.object ? { object: p.jm.object } : {}),
      } satisfies JmVersion,
    } : {}),
    ...(p.js ? { js: p.js } : {}),
  }));

  const styles: Record<string, number[]> = {};
  for (const [name, rows] of Object.entries(index.styles)) styles[name] = rows.flat();
  return { patterns, categories, styles };
}

/** The version a pattern opens in: the only one, the fixed engine's, the preferred one, else JuggleSaver's */
export function openVersion(pattern: Pattern, fixed: EngineId | null = null): EngineId {
  if (pattern.only) return pattern.only;
  if (fixed && pattern[fixed]) return fixed;
  if (pattern.prefer) return pattern.prefer;
  return pattern.js ? 'js' : 'jm';
}

/** What a version plays: JuggleSaver's site for the chosen object when it has one */
export interface VersionPlay {
  site: string;
  style: string;
  hr: number;
  dr: number;
}

export function playOf(pattern: Pattern, version: EngineId, object: ObjectName | null = null): VersionPlay | null {
  if (version === 'jm') {
    const v = pattern.jm;
    return v ? { site: v.site, style: v.style, hr: v.hr, dr: v.dr } : null;
  }
  const v = pattern.js;
  if (!v) return null;
  return { site: (object ? v.sites?.[object] : undefined) ?? v.site, style: 'Normal', hr: v.hr ?? HR_DEF, dr: DR_DEF };
}

/** Every site a pattern is written with */
export function sitesOf(pattern: Pattern): string[] {
  const sites: string[] = [];
  if (pattern.jm) sites.push(pattern.jm.site);
  if (pattern.js) sites.push(pattern.js.site, ...Object.values(pattern.js.sites ?? {}));
  return sites;
}

/** The version a site belongs to, or null when the pattern is not written with it */
export function versionOfSite(pattern: Pattern, site: string): EngineId | null {
  if (pattern.js && (pattern.js.site === site || Object.values(pattern.js.sites ?? {}).includes(site))) return 'js';
  if (pattern.jm?.site === site) return 'jm';
  return null;
}

export const categoryById = (library: PatternLibrary, id: string) => library.categories.find(c => c.id === id) ?? null;

/** The category's path for showing it on its own: "Passing › 2 jugglers › 6 clubs" */
export const categoryLabel = (category: Category) => category.path.join(' › ');

/** The patterns in a category, in the library's order */
export const patternsIn = (library: PatternLibrary, categoryId: string) =>
  library.patterns.filter(p => p.categories.includes(categoryId));

/**
 * A library pattern written with this site: one named `name` first, then one in `categoryId`, then one
 * whose version with that site has `style`
 */
export function findPattern(
  library: PatternLibrary, site: string, name = '', categoryId = '', style = '',
): Pattern | null {
  const written = library.patterns.filter(p => sitesOf(p).includes(site));
  const narrow = (pool: Pattern[], test: (p: Pattern) => boolean) => {
    const kept = pool.filter(test);
    return kept.length > 0 ? kept : pool;
  };
  const styleOf = (p: Pattern) => (versionOfSite(p, site) === 'jm' ? p.jm?.style : 'Normal');
  const pool = narrow(narrow(narrow(written, p => p.name === name), p => p.categories.includes(categoryId)),
    p => style === '' || style === styleOf(p) || (style === 'JuggleSaver' && styleOf(p) === 'Normal'));
  return pool.length > 0 ? pool[0] : null;
}

/** The categories with patterns, grouped under their parent's path, for a picker */
export function categoryGroups(library: PatternLibrary): { value: string; items: Category[] }[] {
  const groups: { value: string; items: Category[] }[] = [];
  for (const c of library.categories) {
    if (!c.leaf) continue;
    const label = c.path.length > 1 ? c.path.slice(0, -1).join(' › ') : c.name;
    const group = groups.find(g => g.value === label);
    if (group) group.items.push(c);
    else groups.push({ value: label, items: [c] });
  }
  return groups;
}

export const isToy = (pattern: Pattern) => pattern.tags.includes('toy');
