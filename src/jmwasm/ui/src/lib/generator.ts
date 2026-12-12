/*
 * The siteswap generator's choices and what it lists (jm_generate in jm_capi.h). The choices are kept on the
 * device, not in the link: what is shared is the pattern played. The Apple apps keep the same ones
 * (JMKit GeneratorOptions).
 */

export type GeneratorKind = 'async' | 'sync' | 'passing';
export type GeneratorBounce = 'off' | 'lift' | 'force';

export interface GeneratorOptions {
  kind: GeneratorKind;
  objects: number;
  /** Patterns of up to this many beats */
  period: number;
  maxThrow: number;
  multiplex: boolean;
  bounce: GeneratorBounce;
  prime: boolean;
  ground: boolean;
  no0: boolean;
  no2: boolean;
}

export interface GeneratedPattern {
  site: string;
  /** Passes through the ground state */
  ground: boolean;
}

export interface GeneratorResult {
  patterns: GeneratedPattern[];
  /** The list stops short: there are more */
  more: boolean;
}

export const GENERATOR_DEFAULTS: GeneratorOptions = {
  kind: 'async', objects: 3, period: 5, maxThrow: 7, multiplex: false, bounce: 'off', prime: true, ground: false,
  no0: true, no2: true,
};

export const GENERATOR_RANGES = {
  objects: { min: 1, max: 12 },
  period: { min: 1, max: 10 },
  maxThrow: { min: 1, max: 15 },
} as const;

export const GENERATOR_LIMIT = 500;

const STORAGE_KEY = 'jm_generator';
const KINDS: GeneratorKind[] = ['async', 'sync', 'passing'];
const BOUNCES: GeneratorBounce[] = ['off', 'lift', 'force'];

const clamp = (n: unknown, range: { min: number; max: number }, fallback: number) =>
  typeof n === 'number' && Number.isInteger(n) ? Math.min(range.max, Math.max(range.min, n)) : fallback;

export const loadGeneratorOptions = (): GeneratorOptions => {
  let saved: Record<string, unknown> = {};
  try {
    const raw = localStorage.getItem(STORAGE_KEY);
    const parsed: unknown = raw ? JSON.parse(raw) : null;
    if (parsed && typeof parsed === 'object') saved = parsed as Record<string, unknown>;
  } catch { /* storage unavailable */ }
  const d = GENERATOR_DEFAULTS;
  const flag = (v: unknown, fallback: boolean) => (typeof v === 'boolean' ? v : fallback);
  return {
    kind: KINDS.find(k => k === saved.kind) ?? d.kind,
    objects: clamp(saved.objects, GENERATOR_RANGES.objects, d.objects),
    period: clamp(saved.period, GENERATOR_RANGES.period, d.period),
    maxThrow: clamp(saved.maxThrow, GENERATOR_RANGES.maxThrow, d.maxThrow),
    multiplex: flag(saved.multiplex, d.multiplex),
    bounce: BOUNCES.find(b => b === saved.bounce) ?? d.bounce,
    prime: flag(saved.prime, d.prime),
    ground: flag(saved.ground, d.ground),
    no0: flag(saved.no0, d.no0),
    no2: flag(saved.no2, d.no2),
  };
};

export const saveGeneratorOptions = (options: GeneratorOptions) => {
  try { localStorage.setItem(STORAGE_KEY, JSON.stringify(options)); } catch { /* storage unavailable */ }
};

// generator.h: GEN_ASYNC etc., GEN_BOUNCE_*, and the flags
const KIND_VALUE: Record<GeneratorKind, number> = { async: 0, sync: 1, passing: 2 };
const BOUNCE_VALUE: Record<GeneratorBounce, number> = { off: 0, lift: 1, force: 2 };
const GEN_GROUND = 1;
const GEN_PRIME = 2;
const GEN_NO0 = 4;
const GEN_NO2 = 8;

/** The patterns for the options, shorter periods first and highest throws first */
export const generate = (module: typeof Module, o: GeneratorOptions): GeneratorResult => {
  const flags = (o.ground ? GEN_GROUND : 0) | (o.prime ? GEN_PRIME : 0) | (o.no0 ? GEN_NO0 : 0) |
    (o.no2 ? GEN_NO2 : 0);
  const json = module.ccall('jm_generate', 'string',
    ['number', 'number', 'number', 'number', 'number', 'number', 'number', 'number'],
    [KIND_VALUE[o.kind], o.objects, o.period, o.maxThrow, o.multiplex ? 2 : 1,
      o.multiplex ? 0 : BOUNCE_VALUE[o.bounce], flags, GENERATOR_LIMIT]) as string;
  try {
    const parsed = JSON.parse(json) as { patterns: { site: string; ground: number }[]; more: number };
    return { patterns: parsed.patterns.map(p => ({ site: p.site, ground: p.ground === 1 })), more: parsed.more === 1 };
  } catch {
    return { patterns: [], more: false };
  }
};
