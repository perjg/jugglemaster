import { useCallback, useEffect, useRef, useState } from 'react';
import { openVersion, playOf, type PatternLibrary } from '@/lib/patterns';
import { fixedVersion } from '@/lib/engine';
import { PatternShuffler } from '@/lib/patterns/shuffle';
import type { ShufflePick } from '@/lib/patterns/shuffle';

/**
 * Randomize mode: a random library pattern now and every intervalSeconds
 * until it is turned off. onShow applies the pick to the app's own state.
 * With a fixed engine, every pick plays in it where it can.
 */
export const useRandomizer = (
  module: typeof Module | null,
  isLoaded: boolean,
  library: PatternLibrary | null,
  onShow: (pick: ShufflePick) => void,
  initialRandomizing: boolean,
  intervalSeconds: number,
) => {
  const [isRandomizing, setIsRandomizing] = useState(initialRandomizing);
  const shufflerRef = useRef<PatternShuffler | null>(null);
  const onShowRef = useRef(onShow);
  useEffect(() => { onShowRef.current = onShow; }, [onShow]);

  const showNext = useCallback(() => {
    if (!module || !library) return;
    shufflerRef.current ??= new PatternShuffler(library.patterns);
    // skip any pick the engine refuses
    for (let attempt = 0; attempt < 5; attempt++) {
      const next = shufflerRef.current.next();
      if (!next) return;
      const fixed = fixedVersion();
      const pick = fixed
        ? { ...next, version: openVersion(next.pattern, fixed), switchEngine: false }
        : next;
      const site = playOf(pick.pattern, pick.version, pick.object)?.site ?? '';
      const valid = module.ccall('jm_is_valid_pattern', 'number', ['string'], [site]) as number;
      if (valid !== 1) continue;
      onShowRef.current(pick);
      return;
    }
  }, [module, library]);

  useEffect(() => {
    if (!isRandomizing || !isLoaded) return;
    showNext();
  }, [isRandomizing, isLoaded, showNext]);

  useEffect(() => {
    if (!isRandomizing || !isLoaded) return;
    const timer = setInterval(showNext, intervalSeconds * 1000);
    return () => { clearInterval(timer); };
  }, [isRandomizing, isLoaded, showNext, intervalSeconds]);

  const canRandomize = isLoaded && library !== null;
  return { isRandomizing: isRandomizing && canRandomize, setRandomizing: setIsRandomizing, canRandomize };
};
