import { useCallback, useEffect, useRef, useState } from 'react';
import { openVersion, playOf, type PatternLibrary } from '@/lib/patterns';
import { fixedVersion } from '@/lib/engine';
import { PatternShuffler } from '@/lib/patterns/shuffle';
import type { ShufflePick } from '@/lib/patterns/shuffle';

export type FavoriteSource = 'site' | 'pattern';

/**
 * Randomize mode: a random library pattern now and every intervalSeconds
 * until it is turned off; next() picks again at once. onShow applies the pick to the app's own state.
 * With a fixed engine, every pick plays in it where it can. While held (paused) no pick comes; the next comes a
 * full interval after it goes on.
 */
export const useRandomizer = (
  module: typeof Module | null,
  isLoaded: boolean,
  library: PatternLibrary | null,
  onShow: (pick: ShufflePick) => void,
  initialRandomizing: boolean,
  intervalSeconds: number,
  onFavorite: (source: FavoriteSource) => void,
  held = false,
) => {
  const [mode, setMode] = useState<FavoriteSource | 'all' | null>(initialRandomizing ? 'all' : null);
  const isRandomizing = mode !== null;
  const favoriteSource = mode === 'all' ? null : mode;
  const setRandomizing = useCallback((on: boolean) => { setMode(on ? 'all' : null); }, []);
  const shufflerRef = useRef<PatternShuffler | null>(null);
  const onShowRef = useRef(onShow);
  useEffect(() => { onShowRef.current = onShow; }, [onShow]);

  const pickNext = useCallback((): ShufflePick | null => {
    if (!module || !library) return null;
    shufflerRef.current ??= new PatternShuffler(library);
    // skip any pick the engine refuses
    for (let attempt = 0; attempt < 5; attempt++) {
      const next = shufflerRef.current.next();
      if (!next) return null;
      const fixed = fixedVersion();
      const pick = fixed
        ? { ...next, version: openVersion(next.pattern, fixed), switchEngine: false }
        : next;
      const site = playOf(pick.pattern, pick.version, pick.object)?.site ?? '';
      const valid = module.ccall('jm_is_valid_pattern', 'number', ['string'], [site]) as number;
      if (valid === 1) return pick;
    }
    return null;
  }, [module, library]);

  const showNext = useCallback(() => {
    if (!module || !library) return;
    if (favoriteSource) {
      onFavorite(favoriteSource);
      return;
    }
    const pick = pickNext();
    if (pick) onShowRef.current(pick);
  }, [module, library, favoriteSource, onFavorite, pickNext]);

  useEffect(() => {
    if (!isRandomizing || !isLoaded) return;
    showNext();
  }, [isRandomizing, isLoaded, showNext]);

  // bumped to restart the interval
  const [cycle, setCycle] = useState(0);
  useEffect(() => {
    if (!isRandomizing || !isLoaded || held) return;
    const timer = setInterval(showNext, intervalSeconds * 1000);
    return () => { clearInterval(timer); };
  }, [isRandomizing, isLoaded, showNext, intervalSeconds, cycle, held]);

  /** A new pick now, turning Randomize on if it is off; the next pick comes a full interval later. */
  const next = useCallback(() => {
    if (!isRandomizing) {
      setMode('all');
      return;
    }
    showNext();
    setCycle(c => c + 1);
  }, [isRandomizing, showNext]);

  /** One pick, leaving Randomize off; in the chosen mode, as a pick's own 2D would stay on. */
  const showOne = useCallback(() => {
    const pick = pickNext();
    if (pick) onShowRef.current({ ...pick, twoD: false });
  }, [pickNext]);

  const canRandomize = isLoaded && library !== null;
  return {
    isRandomizing: isRandomizing && canRandomize, setRandomizing, favoriteSource, setFavoriteSource: setMode, next,
    showOne, canRandomize,
  };
};
