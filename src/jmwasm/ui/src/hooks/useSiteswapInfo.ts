import { useState, useEffect, useRef } from 'react';

/** `site[start, stop)` */
export interface SiteSpan {
  start: number;
  stop: number;
}

/** One line of the siteswap overlay */
export interface SiteswapRow {
  site: string;
  /** The throws being made */
  throws: SiteSpan[];
  /** In a routine, the part being juggled */
  part?: SiteSpan;
  /** Body colour of the row's juggler (passing patterns written per juggler) */
  color?: string;
}

const EMPTY: SiteswapRow[] = [];

const toHexColor = (rgb: number) => `#${rgb.toString(16).padStart(6, '0')}`;

// The rows as the display shows them: the throws without what styles them, the current throw moved to
// match; worked out once a site (the engine reads them every frame)
interface ShownSite { text: string; at: Map<number, number> }
const shownSites = new Map<string, ShownSite>();

const shown = (module: typeof Module, site: string, spans: SiteSpan[], part?: SiteSpan) => {
  // JuggleMaster shows its sites as they are
  const key = `${String(module._jm_get_engine())}|${site}`;
  let entry = shownSites.get(key);
  if (!entry) {
    if (shownSites.size > 32) shownSites.clear();
    entry = { text: module.ccall('jm_shown_site', 'string', ['string'], [site]) as string, at: new Map() };
    shownSites.set(key, entry);
  }
  const { text, at } = entry;
  const pos = (p: number) => {
    let q = at.get(p);
    if (q === undefined) {
      q = module.ccall('jm_shown_site_pos', 'number', ['string', 'number'], [site, p]) as number;
      at.set(p, q);
    }
    return q;
  };
  const shownSpan = ({ start, stop }: SiteSpan) => ({ start: pos(start), stop: pos(stop) });
  return { site: text, throws: spans.map(shownSpan), part: part && shownSpan(part) };
};

const readRows = (module: typeof Module): SiteswapRow[] => {
  const count = module._jm_get_site_rows();
  if (count <= 1) {
    const site = module.ccall('jm_get_site', 'string', [], []) as string;
    const part = { start: module._jm_get_part_start(), stop: module._jm_get_part_stop() };
    if (part.stop <= part.start) {
      return [shown(module, site, [{ start: module._jm_get_sitepos_start(), stop: module._jm_get_sitepos_stop() }])];
    }
    // each juggler's throw in the routine's part, or the part itself where there are none
    const throws = Array.from({ length: module._jm_get_juggler_count() }, (_, j) => ({
      start: module._jm_get_part_throw_start(j),
      stop: module._jm_get_part_throw_stop(j),
    })).filter(t => t.stop > t.start);
    return [shown(module, site, throws.length > 0 ? throws : [part], throws.length > 0 ? part : undefined)];
  }
  return Array.from({ length: count }, (_, row) => ({
    ...shown(module, module.ccall('jm_get_row_site', 'string', ['number'], [row]) as string,
      [{ start: module._jm_get_row_sitepos_start(row), stop: module._jm_get_row_sitepos_stop(row) }]),
    color: toHexColor(module._jm_get_juggler_color(row)),
  }));
};

const sameSpan = (a?: SiteSpan, b?: SiteSpan) => a === b || (!!a && !!b && a.start === b.start && a.stop === b.stop);

const sameRows = (a: SiteswapRow[], b: SiteswapRow[]) =>
  a.length === b.length &&
  a.every((r, i) => r.site === b[i].site && r.color === b[i].color && sameSpan(r.part, b[i].part) &&
    r.throws.length === b[i].throws.length && r.throws.every((t, k) => sameSpan(t, b[i].throws[k])));

export const useSiteswapInfo = (
  module: typeof Module | null,
  isLoaded: boolean,
  enabled: boolean
): SiteswapRow[] => {
  const [rows, setRows] = useState<SiteswapRow[]>(EMPTY);
  const rafRef = useRef<number>(0);

  useEffect(() => {
    if (!module || !isLoaded || !enabled) return;

    let prev = EMPTY;
    const poll = () => {
      const next = readRows(module);
      // Only re-render when something actually changed
      if (!sameRows(prev, next)) {
        prev = next;
        setRows(next);
      }
      rafRef.current = requestAnimationFrame(poll);
    };

    rafRef.current = requestAnimationFrame(poll);

    return () => {
      cancelAnimationFrame(rafRef.current);
    };
  }, [module, isLoaded, enabled]);

  return rows;
};
