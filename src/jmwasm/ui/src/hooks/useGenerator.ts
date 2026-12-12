import { useEffect, useState } from 'react';
import {
  generate, loadGeneratorOptions, saveGeneratorOptions, type GeneratorOptions, type GeneratorResult,
} from '@/lib/generator';

const GENERATE_DELAY_MS = 150;
const OPEN_KEY = 'jm_generator_open';

const readOpen = () => {
  try { return localStorage.getItem(OPEN_KEY) === '1'; } catch { return false; }
};

export interface Generator {
  options: GeneratorOptions;
  setOptions: (patch: Partial<GeneratorOptions>) => void;
  result: GeneratorResult;
  /** The generator's section is open in the menu */
  open: boolean;
  setOpen: (open: boolean) => void;
}

/**
 * The generator's choices and whether its section is open, kept on the device, and its list for them, made a
 * moment after a change while the section is open or `needed` (a generated pattern is being stepped through)
 */
export const useGenerator = (module: typeof Module | null, isLoaded: boolean, needed: boolean): Generator => {
  const [options, setOptionsState] = useState(loadGeneratorOptions);
  const [result, setResult] = useState<GeneratorResult>({ patterns: [], more: false });
  const [open, setOpenState] = useState(readOpen);
  const active = open || needed;

  useEffect(() => {
    if (!module || !isLoaded || !active) return;
    const t = setTimeout(() => { setResult(generate(module, options)); }, GENERATE_DELAY_MS);
    return () => { clearTimeout(t); };
  }, [module, isLoaded, options, active]);

  const setOptions = (patch: Partial<GeneratorOptions>) => {
    setOptionsState(o => {
      const next = { ...o, ...patch };
      saveGeneratorOptions(next);
      return next;
    });
  };

  const setOpen = (next: boolean) => {
    setOpenState(next);
    try { localStorage.setItem(OPEN_KEY, next ? '1' : '0'); } catch { /* storage unavailable */ }
  };

  return { options, setOptions, result, open, setOpen };
};
