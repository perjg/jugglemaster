/*
 * Picks library patterns at random for Randomize mode (port of
 * src/jmapple/JMKit/Sources/JMKit/PatternShuffler.swift; keep the two in step).
 *
 * Tutorials, toys and extreme patterns are left out, at least every
 * PASSING_EVERY-th pick is a passing pattern, and none of the last RECENT_LIMIT
 * picks comes up again. Now and then a pick plays in the other engine, or in 2D.
 */
import { isToy, openVersion } from './library';
import type { EngineId, Pattern } from './types';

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
export const OTHER_ENGINE_ONE_IN = 4;

export type ShuffleObject = 'ball' | 'club' | 'ring' | 'fish';

export interface ShufflePick {
  pattern: Pattern;
  /** The version to play: now and then the pattern's other one, where it has one */
  version: EngineId;
  /** Play the version's site in the other engine, where that engine juggles it */
  switchEngine: boolean;
  /** The object type to juggle it with; null keeps the pattern's own objects */
  object: ShuffleObject | null;
  /** Show it in 2D, if it plays in JuggleMaster */
  twoD: boolean;
}

// Categories of tutorials and deliberately extreme patterns
const EXCLUDED_CATEGORIES = ['learn-3', 'learn-4', 'learn-5', 'hard'];

export const isExcluded = (p: Pattern) => isToy(p) || p.categories.some(c => EXCLUDED_CATEGORIES.includes(c));

// A JuggleSaver site that bounces throws on the floor ("4B", "<4pB 3|3 4pB>"), which keeps its balls
export const bounces = (p: Pattern) => p.js !== undefined && /[0-9xp]\^?B/.test(p.js.site);

const pick = <T,>(items: readonly T[], random: () => number): T => items[Math.floor(random() * items.length)];

const squeezed = (text: string) => text.replace(/\s/g, '').toLowerCase();

/** The name to show next to the siteswap, or null when it only repeats the siteswap */
export const patternTitle = (name: string, site: string) => (squeezed(name) === squeezed(site) ? null : name);

export class PatternShuffler {
  private readonly solo: Pattern[] = [];
  private readonly passing: Pattern[] = [];
  private recent: string[] = [];
  private sincePassing = 0;
  private readonly random: () => number;

  constructor(patterns: readonly Pattern[], random: () => number = Math.random) {
    this.random = random;
    for (const p of patterns) {
      if (isExcluded(p) || p.objects < OBJECTS_MIN || p.objects > OBJECTS_MAX) continue;
      (p.jugglers > 1 ? this.passing : this.solo).push(p);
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

    const own = openVersion(pattern);
    const other: EngineId = own === 'js' ? 'jm' : 'js';
    const otherEngine = !pattern.only && Math.floor(this.random() * OTHER_ENGINE_ONE_IN) === 0;
    const version = otherEngine && pattern[other] ? other : own;
    const switchEngine = otherEngine && version === own;
    const inJuggleSaver = (version === 'js') !== switchEngine;

    // a JuggleSaver site brings its own objects, and a bounce pattern bounces balls
    const object: ShuffleObject | null = bounces(pattern)
      ? null
      : wantPassing
        ? pick(['club', 'fish'] as const, this.random)
        : inJuggleSaver ? null : pick(['ball', 'club', 'ring'] as const, this.random);
    const twoD = !inJuggleSaver && Math.floor(this.random() * TWO_D_ONE_IN) === 0;
    return { pattern, version, switchEngine, object, twoD };
  }
}
