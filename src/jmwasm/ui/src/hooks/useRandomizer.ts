import { useCallback, useEffect, useRef, useState } from 'react';
import type { PatternLibrary } from '@/lib/patterns';
import { PatternShuffler } from '@/lib/patterns/shuffle';
import type { ShufflePick } from '@/lib/patterns/shuffle';

/**
 * Randomize mode: a random library pattern now and every intervalSeconds
 * until it is turned off. onShow applies the pick to the app's own state.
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
    shufflerRef.current ??= new PatternShuffler(
      library.patterns,
      p => module.ccall('jm_get_object_count', 'number', ['string'], [p.data]) as number,
      p => module.ccall('jm_get_pattern_juggler_count', 'number', ['string'], [p.data]) as number,
    );
    // skip any pick the engine refuses
    for (let attempt = 0; attempt < 5; attempt++) {
      const next = shufflerRef.current.next();
      if (!next) return;
      const valid = module.ccall('jm_is_valid_pattern', 'number', ['string'], [next.pattern.data]) as number;
      if (valid !== 1) continue;
      onShowRef.current(next);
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
