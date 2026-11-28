/*
 * Picks library patterns at random for Randomize mode (port of
 * src/jmapple/JMKit/Sources/JMKit/PatternShuffler.swift; keep the two in step).
 *
 * Tutorials, joke categories and extreme patterns are left out, at least every
 * PASSING_EVERY-th pick is a passing pattern, and none of the last RECENT_LIMIT
 * picks comes up again.
 */
import type { Pattern } from './types';

export const OBJECTS_MIN = 3;
export const OBJECTS_MAX = 12;
export const PASSING_EVERY = 5;
export const RECENT_LIMIT = 10;
// Seconds per pattern, unless the user picks another from INTERVAL_MIN..INTERVAL_MAX in INTERVAL_STEP steps
export const INTERVAL_DEFAULT = 20;
export const INTERVAL_MIN = 10;
export const INTERVAL_MAX = 60;
export const INTERVAL_STEP = 5;
export const TWO_D_ONE_IN = 15;

export type ShuffleObject = 'ball' | 'club' | 'ring' | 'fish';

export interface ShufflePick {
  pattern: Pattern;
  /** The object type to juggle it with; null keeps the pattern's own objects */
  object: ShuffleObject | null;
  /** Show it in 2D: now and then for JuggleMaster patterns (the screensaver's choice; Randomize leaves the mode alone) */
  twoD: boolean;
}

// Category names (or their start) that are tutorials, jokes or deliberately extreme
const EXCLUDED_CATEGORIES = [
  'Numbers', 'Stupid Patterns', 'Valid patterns in my /usr/share/dict/words', 'Are You God?', 'Hard to Impossible',
];

export const isExcludedCategory = (name: string) =>
  name.includes('Step By Step') || EXCLUDED_CATEGORIES.some(prefix => name.startsWith(prefix));

const isJuggleSaver = (p: Pattern) => p.source === 'js' || p.categoryName.includes('JuggleSaver');

const pick = <T,>(items: readonly T[], random: () => number): T => items[Math.floor(random() * items.length)];

const squeezed = (text: string) => text.replace(/\s/g, '').toLowerCase();

/** The name to show next to the siteswap, or null when it only repeats the siteswap */
export const patternTitle = ({ name, data }: Pattern) => (squeezed(name) === squeezed(data) ? null : name);

export class PatternShuffler {
  private readonly solo: Pattern[] = [];
  private readonly passing: Pattern[] = [];
  private recent: string[] = [];
  private sincePassing = 0;
  private readonly random: () => number;

  /** objectCount and jugglerCount come from the engine; 0 objects means no engine juggles it */
  constructor(
    patterns: readonly Pattern[],
    objectCount: (p: Pattern) => number,
    jugglerCount: (p: Pattern) => number,
    random: () => number = Math.random,
  ) {
    this.random = random;
    for (const p of patterns) {
      if (isExcludedCategory(p.categoryName)) continue;
      const objects = objectCount(p);
      if (objects < OBJECTS_MIN || objects > OBJECTS_MAX) continue;
      (jugglerCount(p) > 1 ? this.passing : this.solo).push(p);
    }
  }

  get candidateCount() {
    return this.solo.length + this.passing.length;
  }

  /** The next pattern, or null if the library has none to offer */
  next(): ShufflePick | null {
    const mustPass = this.sincePassing >= PASSING_EVERY - 1;
    const wantPassing = this.passing.length > 0 &&
      (mustPass || this.solo.length === 0 || Math.floor(this.random() * 5) === 0);
    const pool = wantPassing ? this.passing : this.solo;
    if (pool.length === 0) return null;

    const fresh = pool.filter(p => !this.recent.includes(p.id));
    const pattern = pick(fresh.length > 0 ? fresh : pool, this.random);

    this.recent.push(pattern.id);
    if (this.recent.length > RECENT_LIMIT) this.recent.shift();
    this.sincePassing = wantPassing ? 0 : this.sincePassing + 1;

    const object: ShuffleObject | null = wantPassing
      ? pick(['club', 'fish'] as const, this.random)
      : isJuggleSaver(pattern) ? null : pick(['ball', 'club', 'ring'] as const, this.random);
    const twoD = !isJuggleSaver(pattern) && Math.floor(this.random() * TWO_D_ONE_IN) === 0;
    return { pattern, object, twoD };
  }
}
