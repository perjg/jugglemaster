import { useEffect, useState } from 'react';

const INPUT_EVENTS = ['pointermove', 'pointerdown', 'keydown', 'wheel', 'touchstart'] as const;

/**
 * Whether there has been no mouse, touch or keyboard input for idleMs while active; any input ends
 * it. Elements with the class "fades-when-idle" fade out under an element marked data-idle (App.css).
 */
export const useIdle = (active: boolean, idleMs: number) => {
  const [idle, setIdle] = useState(false);

  useEffect(() => {
    if (!active) return;
    let timer = window.setTimeout(() => { setIdle(true); }, idleMs);
    const onInput = () => {
      setIdle(false);
      clearTimeout(timer);
      timer = window.setTimeout(() => { setIdle(true); }, idleMs);
    };
    for (const type of INPUT_EVENTS) window.addEventListener(type, onInput, { passive: true });
    return () => {
      clearTimeout(timer);
      for (const type of INPUT_EVENTS) window.removeEventListener(type, onInput);
      setIdle(false);
    };
  }, [active, idleMs]);

  return active && idle;
};
