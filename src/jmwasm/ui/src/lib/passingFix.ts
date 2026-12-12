// Small throw changes that make a passing pattern pass the engine's checker (jm_check_passing)
import {
  MAX_VALUE, checkPassing, isEditable, isOk, jugglerLetter, passType, setThrow, valueText, type PassType,
  type PassingGrid, type ThrowChange,
} from '@/lib/passingGrid';

export interface FixChange { j: number; k: number; text: string }

export interface Fix {
  site: string;
  changes: FixChange[];
}

interface Cell { j: number; k: number }

/** "6p", "4xp3", "3": a throw as the grid writes it */
export const throwLabel = (grid: PassingGrid, j: number, c: ThrowChange): string =>
  c.value === 0 || grid.interleaved ? valueText(c.value)
    : `${valueText(c.value)}${c.cross ? 'x' : ''}${c.to === j ? '' : grid.jugglers === 2 ? 'p' : `p${String(c.to + 1)}`}`;

/** "A1": a juggler's beat */
export const cellLabel = (j: number, k: number): string => `${jugglerLetter(j)}${String(k + 1)}`;

// A throw a beat or two longer or shorter, to another juggler, with its "x" taken off or put on
const variants = (grid: PassingGrid, site: string, { j, k }: Cell): ThrowChange[] => {
  const row = grid.rows.at(j);
  const beat = row?.beats.at(k);
  if (!row || !beat || !isEditable(row, site, beat)) return [];
  const t = beat.throws.at(0);
  const value = t?.value ?? 0, to = t?.to ?? j, cross = t?.cross ?? false;
  const out: ThrowChange[] = [];
  if (grid.interleaved) {
    for (const d of [1, -1, 2, -2]) {
      const v = value + d;
      if (v >= 0 && v <= MAX_VALUE) out.push({ value: v, to: (j + v) % grid.jugglers, cross: false });
    }
    return out;
  }
  if (value > 0) out.push({ value, to, cross: !cross });
  for (const d of [1, -1, 2, -2]) {
    const v = value + d;
    if (v >= 0 && v <= MAX_VALUE) out.push({ value: v, to, cross: cross && v > 0 });
  }
  if (value > 0) {
    for (let r = 0; r < grid.jugglers; r++) if (r !== to) out.push({ value, to: r, cross: false });
  }
  return out;
};

const editableCells = (grid: PassingGrid, site: string): Cell[] =>
  grid.rows.flatMap((row, j) => row.beats.flatMap((beat, k) => (isEditable(row, site, beat) ? [{ j, k }] : [])));

/** The cells the problems are about, the throws behind them first */
const problemCells = (grid: PassingGrid): Cell[] => {
  const cells: Cell[] = [];
  const add = (j: number, k: number) => {
    if (k >= 0 && !cells.some(c => c.j === j && c.k === k)) cells.push({ j, k });
  };
  for (const p of grid.problems) for (const t of p.throws) add(t[0], t[1]);
  for (const p of grid.problems) add(p.juggler, p.beat);
  return cells;
};

/** Up to max patterns one or two throw changes away that the checks pass, those changing the throws the
 * problems are about and changing least first; stops after budgetMs */
export const suggestFixes = (module: typeof Module, site: string, grid: PassingGrid, max = 3, budgetMs = 120): Fix[] => {
  if (!grid.readable || isOk(grid)) return [];
  const deadline = performance.now() + budgetMs;
  const focus = problemCells(grid);
  const all = editableCells(grid, site);
  const rest = all.filter(c => !focus.some(f => f.j === c.j && f.k === c.k));
  const fixes: Fix[] = [];
  const seen = new Set<string>();
  const add = (s: string, changes: FixChange[]) => {
    if (seen.has(s)) return;
    seen.add(s);
    fixes.push({ site: s, changes });
  };
  const done = () => fixes.length >= max || performance.now() > deadline;

  for (const cell of [...focus, ...rest]) {
    for (const c of variants(grid, site, cell)) {
      if (done()) return fixes;
      const s = setThrow(site, grid, cell.j, cell.k, c);
      if (isOk(checkPassing(module, s))) add(s, [{ ...cell, text: throwLabel(grid, cell.j, c) }]);
    }
  }
  for (const first of focus) {
    for (const c1 of variants(grid, site, first)) {
      if (done()) return fixes;
      const s1 = setThrow(site, grid, first.j, first.k, c1);
      const g1 = checkPassing(module, s1);
      if (!g1.readable) continue;
      for (const second of all) {
        if (second.j === first.j && second.k === first.k) continue;
        for (const c2 of variants(g1, s1, second)) {
          if (done()) return fixes;
          const s2 = setThrow(s1, g1, second.j, second.k, c2);
          if (isOk(checkPassing(module, s2))) {
            add(s2, [{ ...first, text: throwLabel(grid, first.j, c1) }, { ...second, text: throwLabel(g1, second.j, c2) }]);
          }
        }
      }
    }
  }
  return fixes;
};

/** The pass at juggler j's beat k made straight or diagonal by the smallest change that lands it in a hand that
 * catches then (its "x", or its value a beat longer or shorter), one that keeps the pattern working if there is
 * one; null when none does */
export const makePassType = (
  module: typeof Module, site: string, grid: PassingGrid, j: number, k: number, want: PassType,
): string | null => {
  const beat = grid.rows[j].beats[k];
  const t = beat.throws.at(0);
  if (!t || t.to === j || grid.interleaved) return null;
  const tries: ThrowChange[] = [
    { value: t.value, to: t.to, cross: !t.cross },
    { value: t.value + 1, to: t.to, cross: t.cross },
    { value: t.value - 1, to: t.to, cross: t.cross },
    { value: t.value + 1, to: t.to, cross: false },
    { value: t.value - 1, to: t.to, cross: false },
  ];
  // one that keeps the pattern working first
  let landed: string | null = null;
  for (const c of tries) {
    if (c.value < 2 || c.value > MAX_VALUE) continue;
    const s = setThrow(site, grid, j, k, c);
    const g = checkPassing(module, s);
    const b = g.rows.at(j)?.beats.at(k);
    const moved = b?.throws.at(0);
    if (!b || !moved?.caught || passType(b, moved) !== want) continue;
    if (isOk(g)) return s;
    landed ??= s;
  }
  return landed;
};
