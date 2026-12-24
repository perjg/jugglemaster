import { useEffect } from 'react';

/** A visible Randomize session may keep the display on, subject to browser and battery policy. */
export function useScreenWakeLock(active: boolean) {
  useEffect(() => {
    if (!active || !('wakeLock' in navigator)) return;
    let current: Promise<WakeLockSentinel | null> | null = null;

    const release = () => {
      const lock = current;
      current = null;
      // The request may still be pending when the page hides or playback pauses.
      void lock?.then(sentinel => sentinel?.release()).catch(() => undefined);
    };
    const sync = () => {
      if (document.visibilityState !== 'visible') {
        release();
      } else {
        current ??= navigator.wakeLock.request('screen').catch(() => null);
      }
    };

    document.addEventListener('visibilitychange', sync);
    window.addEventListener('pagehide', release);
    window.addEventListener('pageshow', sync);
    sync();
    return () => {
      document.removeEventListener('visibilitychange', sync);
      window.removeEventListener('pagehide', release);
      window.removeEventListener('pageshow', sync);
      release();
    };
  }, [active]);
}
