/*
 * The library in the classic file formats: JuggleMaster's patterns.jm (patterns with a JuggleMaster
 * version) and JuggleSaver's pattern list (patterns with a JuggleSaver version). A pattern in several
 * categories is listed in each. parseJm and parseJs read both back (scripts/check-export.mjs).
 */
import { DR_DEF, HR_DEF, type Category, type Pattern, type PatternLibrary } from './types';

// JuggleMaster's built-in Normal (jmlib.cpp), which a classic file defines like any other style
export const NORMAL_ROWS = [13, 0, 4, 0];

const leaves = (library: PatternLibrary) => library.categories.filter(c => c.leaf);
const inLeaf = (library: PatternLibrary, c: Category) => library.patterns.filter(p => p.categories.includes(c.id));
const categoryTitle = (c: Category) => c.path.join(' - ');
const number = (v: number) => String(Math.round(v * 1000) / 1000);

/** A style as a classic file writes it: %name, then {catch x, catch y}{throw x, throw y} a row */
export function styleBlock(name: string, rows: number[]): string[] {
  const lines = [`%${name}`];
  for (let i = 0; i + 3 < rows.length; i += 4) {
    lines.push(`{${String(rows[i]).padStart(3)},${String(rows[i + 1]).padStart(3)}}` +
      `{${String(rows[i + 2]).padStart(3)},${String(rows[i + 3]).padStart(3)}}`);
  }
  return lines;
}

export function exportJuggleMaster(library: PatternLibrary): string {
  const lines = [
    '/-------------------------------------',
    '/ JuggleMaster pattern library, exported from the JuggleMaster web app (jugglemaster.net)',
    '/ The original library: JuggleMaster Version 1.60, Copyright (c) 1995-1996 Ken Matsuoka',
    '/-------------------------------------',
    '',
  ];
  const defined = new Set<string>();
  for (const category of leaves(library)) {
    const patterns = inLeaf(library, category).filter(p => p.jm);
    if (patterns.length === 0) continue;
    lines.push(`/[ ${categoryTitle(category)} ]`, '');
    // a category starts with Normal at the default height and dwell
    let style = 'Normal', hr = HR_DEF, dr = DR_DEF;
    for (const p of patterns) {
      const v = p.jm;
      if (!v) continue;
      if (v.dr !== dr) lines.push(`#DR=${number(v.dr)}`);
      if (v.hr !== hr) lines.push(`#HR=${number(v.hr)}`);
      if (v.style !== style) {
        const rows = v.style === 'Normal' ? NORMAL_ROWS : library.styles[v.style] ?? [];
        lines.push(...(defined.has(v.style) ? [`%${v.style}`] : styleBlock(v.style, rows)));
        defined.add(v.style);
      }
      ({ style, hr, dr } = v);
      lines.push(p.name === v.site ? v.site : `${v.site}\t${p.name}`);
    }
    lines.push('');
  }
  return lines.join('\n');
}

// A JuggleSaver entry's parentheses hold its authors and its quotes delimit it
const entryName = (p: Pattern, object = '') =>
  `${p.name.replace(/\(/g, '[').replace(/\)/g, ']').replace(/"/g, "'")}${object ? `, ${object}s` : ''}` +
  (p.credits.length > 0 ? ` (${p.credits.join(' + ')})` : '');

export function exportJuggleSaver(library: PatternLibrary): string {
  const lines = [
    '$ ====================================================================== $',
    '$   JuggleSaver pattern library, exported from the JuggleMaster web app  $',
    '$   (jugglemaster.net). Each pattern names its author.                   $',
    '$ ====================================================================== $',
    '',
  ];
  for (const category of leaves(library)) {
    const patterns = inLeaf(library, category).filter(p => p.js);
    if (patterns.length === 0) continue;
    const title = categoryTitle(category);
    const entries = patterns.reduce((n, p) => n + 1 + Object.keys(p.js?.sites ?? {}).length, 0);
    lines.push('', `$ ${title}`, `$ ${'-'.repeat(title.length)}`, `$ (${String(entries)} entries)`, '');
    for (const p of patterns) {
      const v = p.js;
      if (!v) continue;
      lines.push(`"${entryName(p)}" ${v.site};`);
      for (const [object, site] of Object.entries(v.sites ?? {})) lines.push(`"${entryName(p, object)}" ${site};`);
    }
  }
  return lines.join('\r\n') + '\r\n';
}
