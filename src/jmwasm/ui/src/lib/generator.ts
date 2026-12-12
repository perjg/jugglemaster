/*
 * The siteswap generator's choices and what it lists (jm_generate in jm_capi.h). The choices are kept on the
 * device, not in the link: what is shared is the pattern played. Their defaults, ranges and the engine's
 * arguments for them come from jm_generator_* in jm_core.h.
 */
import { coreJson } from './core';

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

const SCHEMA = coreJson('jm_generator_schema') as {
  defaults: GeneratorOptions;
  ranges: Record<'objects' | 'period' | 'maxThrow', { min: number; max: number }>;
  limit: number;
};

export const GENERATOR_DEFAULTS: GeneratorOptions = SCHEMA.defaults;
export const GENERATOR_RANGES = SCHEMA.ranges;
export const GENERATOR_LIMIT = SCHEMA.limit;

const STORAGE_KEY = 'jm_generator';

/** The choices kept on the device (jm_generator_options keeps them to their ranges) */
export const loadGeneratorOptions = (): GeneratorOptions => {
  let saved: string | null = null;
  try { saved = localStorage.getItem(STORAGE_KEY); } catch { /* storage unavailable */ }
  return coreJson('jm_generator_options', saved ?? 'null') as GeneratorOptions;
};

export const saveGeneratorOptions = (options: GeneratorOptions) => {
  try { localStorage.setItem(STORAGE_KEY, JSON.stringify(options)); } catch { /* storage unavailable */ }
};

/** The patterns for the options, shorter periods first and highest throws first */
export const generate = (module: typeof Module, o: GeneratorOptions): GeneratorResult => {
  const a = coreJson('jm_generator_args', JSON.stringify(o)) as {
    kind: number; objects: number; maxPeriod: number; maxThrow: number; multiplex: number; bounce: number; flags: number;
    limit: number;
  };
  const json = module.ccall('jm_generate', 'string',
    ['number', 'number', 'number', 'number', 'number', 'number', 'number', 'number'],
    [a.kind, a.objects, a.maxPeriod, a.maxThrow, a.multiplex, a.bounce, a.flags, a.limit]) as string;
  try {
    const parsed = JSON.parse(json) as { patterns: { site: string; ground: number }[]; more: number };
    return { patterns: parsed.patterns.map(p => ({ site: p.site, ground: p.ground === 1 })), more: parsed.more === 1 };
  } catch {
    return { patterns: [], more: false };
  }
};
