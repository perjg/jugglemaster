import { useState, useEffect, useRef } from 'react';

/** One line of the siteswap overlay: `site[start, stop)` is the throw being made. */
export interface SiteswapRow {
  site: string;
  start: number;
  stop: number;
  /** Body colour of the row's juggler (passing patterns written per juggler) */
  color?: string;
}

const EMPTY: SiteswapRow[] = [];

const toHexColor = (rgb: number) => `#${rgb.toString(16).padStart(6, '0')}`;

// The rows as the display shows them: the throws without what styles them, the current throw moved to
// match; worked out once a site (the engine reads them every frame)
interface ShownSite { text: string; at: Map<number, number> }
const shownSites = new Map<string, ShownSite>();

const shown = (module: typeof Module, site: string, start: number, stop: number) => {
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
  return { site: text, start: pos(start), stop: pos(stop) };
};

const readRows = (module: typeof Module): SiteswapRow[] => {
  const count = module._jm_get_site_rows();
  if (count <= 1) {
    return [shown(module, module.ccall('jm_get_site', 'string', [], []) as string,
      module._jm_get_sitepos_start(), module._jm_get_sitepos_stop())];
  }
  return Array.from({ length: count }, (_, row) => ({
    ...shown(module, module.ccall('jm_get_row_site', 'string', ['number'], [row]) as string,
      module._jm_get_row_sitepos_start(row), module._jm_get_row_sitepos_stop(row)),
    color: toHexColor(module._jm_get_juggler_color(row)),
  }));
};

const sameRows = (a: SiteswapRow[], b: SiteswapRow[]) =>
  a.length === b.length &&
  a.every((r, i) => r.site === b[i].site && r.start === b[i].start && r.stop === b[i].stop && r.color === b[i].color);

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
