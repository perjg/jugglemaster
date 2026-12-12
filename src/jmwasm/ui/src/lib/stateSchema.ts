/*
 * Every link setting's default, the numbers' ranges and the engine's values for settings with a few
 * (jm_state_schema in jm_core.h), read once when the app's modules load.
 */
import { coreJson } from './core';

export interface Range { min: number; max: number; step?: number }
export interface Choice { value: string | null; engine?: number }

export interface StateSchema {
  defaults: {
    hr: number;
    dr: number;
    speed: number;
    feedWidth: number;
    randomizeInterval: number;
  } & Record<string, unknown>;
  ranges: Record<'hr' | 'dr' | 'speed' | 'feedWidth' | 'randomizeInterval', Range>;
  choices: Record<string, Choice[] | undefined>;
}

export const STATE_SCHEMA = coreJson('jm_state_schema') as StateSchema;
