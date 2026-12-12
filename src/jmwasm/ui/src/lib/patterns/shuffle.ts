/*
 * Picks library patterns at random for Randomize mode (jm_shuffler_* in jm_core.h).
 *
 * Tutorials, toys and extreme patterns are left out, at least every
 * PASSING_EVERY-th pick is a passing pattern, and none of the last RECENT_LIMIT
 * picks comes up again. Now and then a pick plays in the other engine, or in 2D.
 */
import { coreJson, coreNumber } from '../core';
import { STATE_SCHEMA } from '../stateSchema';
import type { EngineId, Pattern, PatternLibrary } from './types';

const SETTINGS = coreJson('jm_shuffler_settings') as {
  objectsMin: number; objectsMax: number; passingEvery: number; recentLimit: number; twoDOneIn: number;
  otherEngineOneIn: number;
};

export const OBJECTS_MIN = SETTINGS.objectsMin;
export const OBJECTS_MAX = SETTINGS.objectsMax;
export const PASSING_EVERY = SETTINGS.passingEvery;
export const RECENT_LIMIT = SETTINGS.recentLimit;
// Seconds per pattern, unless the user picks another from INTERVAL_MIN..INTERVAL_MAX in INTERVAL_STEP steps
export const INTERVAL_DEFAULT = STATE_SCHEMA.defaults.randomizeInterval;
export const INTERVAL_MIN = STATE_SCHEMA.ranges.randomizeInterval.min;
export const INTERVAL_MAX = STATE_SCHEMA.ranges.randomizeInterval.max;
export const INTERVAL_STEP = STATE_SCHEMA.ranges.randomizeInterval.step ?? 1;
export const TWO_D_ONE_IN = SETTINGS.twoDOneIn;
export const OTHER_ENGINE_ONE_IN = SETTINGS.otherEngineOneIn;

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

/** The name to show next to the siteswap, or null when it only repeats the siteswap */
export const patternTitle = (name: string, site: string) => coreJson('jm_pattern_title', name, site) as string | null;

// The core's shuffler of a PatternShuffler, and the library it made for its patterns (0 for a PatternLibrary's),
// freed when it is
const handles = new FinalizationRegistry<{ library: number; shuffler: number }>(h => {
  coreNumber('jm_shuffler_free', h.shuffler);
  if (h.library) coreNumber('jm_library_free', h.library);
});

export class PatternShuffler {
  private readonly shuffler: number;
  private readonly byId: ReadonlyMap<string, Pattern>;
  private readonly random: () => number;

  /** Picks from a loaded library, or from patterns made in code */
  constructor(source: PatternLibrary | readonly Pattern[], random: () => number = Math.random) {
    this.random = random;
    let own = 0;
    if ('handle' in source) {
      this.byId = source.patternMap;
    } else {
      this.byId = new Map(source.map(p => [p.id, p]));
      own = coreNumber('jm_library_new', '{}');
      coreNumber('jm_library_add_file', own, JSON.stringify({ patterns: source }));
    }
    this.shuffler = coreNumber('jm_shuffler_new', 'handle' in source ? source.handle : own);
    handles.register(this, { library: own, shuffler: this.shuffler });
  }

  get candidateCount() {
    return coreNumber('jm_shuffler_candidates', this.shuffler);
  }

  /** The next pattern, or null if the library has none to offer */
  next(): ShufflePick | null {
    const seed = Math.floor(this.random() * 4294967296);
    const pick = coreJson('jm_shuffler_next', this.shuffler, seed) as Omit<ShufflePick, 'pattern'> & { pattern: string } | null;
    const pattern = pick ? this.byId.get(pick.pattern) : undefined;
    return pick && pattern ? { ...pick, pattern } : null;
  }
}
