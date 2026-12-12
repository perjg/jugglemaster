// Small throw changes that make a passing pattern pass the engine's checker (jm_passing_fixes,
// jm_passing_make_pass_type in jm_capi.h)
import { jugglerLetter, type PassType } from '@/lib/passingGrid';

export interface FixChange { j: number; k: number; text: string }

export interface Fix {
  site: string;
  changes: FixChange[];
}

/** "A1": a juggler's beat */
export const cellLabel = (j: number, k: number): string => `${jugglerLetter(j)}${String(k + 1)}`;

/** Up to max patterns one or two throw changes away that the checks pass, those changing the throws the
 * problems are about and changing least first; stops after budgetMs */
export const suggestFixes = (module: typeof Module, site: string, max = 3, budgetMs = 120): Fix[] =>
  JSON.parse(module.ccall('jm_passing_fixes', 'string', ['string', 'number', 'number'], [site, max, budgetMs]) as string) as Fix[];

/** The pass at juggler j's beat k made straight or diagonal by the smallest change that lands it in a hand that
 * catches then (its "x", or its value a beat longer or shorter), one that keeps the pattern working if there is
 * one; null when none does */
export const makePassType = (module: typeof Module, site: string, j: number, k: number, want: PassType): string | null =>
  (module.ccall('jm_passing_make_pass_type', 'string', ['string', 'number', 'number', 'number'],
    [site, j, k, want === 'diagonal' ? 1 : 0]) as string) || null;
