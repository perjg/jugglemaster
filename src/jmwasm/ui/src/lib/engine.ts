import { JugglingEngine } from '@/constants/jmlib';
import { DR_DEF, HR_DEF, type Pattern } from '@/lib/patterns/types';

/** The style name older links and saved patterns use for "juggle this with JuggleSaver" */
export const JUGGLESAVER_STYLE = 'JuggleSaver';

/** The engine a link asks for when it is not the one the engine picks for the site */
export type EngineParam = '' | 'jm' | 'js';

type Module = EmscriptenModule;

// The engine every pattern opens in where it can ("fix engine"), or null for each pattern's own
let fixedEngine: JugglingEngine | null = null;

export function setFixedEngine(engine: JugglingEngine | null): void {
  fixedEngine = engine;
}

/**
 * Sets a pattern, its style and its engine: the one `linked` (a link's) asks for, else the fixed
 * engine, else `own` (a JuggleSaver library pattern's), else the one the engine picks for the
 * site. `hr` and `dr` are a library pattern's height and dwell ratios. Returns the style to show.
 */
export function applyPattern(
  module: Module, name: string, site: string, style: string, own: JugglingEngine | null,
  hr = HR_DEF, dr = DR_DEF, linked: JugglingEngine | null = null,
): string {
  module.ccall('jm_set_pattern_ex', 'number', ['string', 'string', 'number', 'number'], [name, site, hr, dr]);
  const shown = style === JUGGLESAVER_STYLE ? 'Normal' : style;
  module.ccall('jm_set_style', null, ['string'], [shown]);
  const wanted = style === JUGGLESAVER_STYLE ? JugglingEngine.JUGGLESAVER : linked ?? fixedEngine ?? own;
  if (wanted !== null) module._jm_set_engine(wanted);
  return shown;
}

/** Sets a library pattern in its own engine (JuggleSaver's for its patterns) and style; returns the style */
export function applyLibraryPattern(module: Module, pattern: Pattern): string {
  const isJuggleSaver = isJuggleSaverPattern(pattern);
  return applyPattern(module, pattern.name, pattern.data, isJuggleSaver ? 'Normal' : pattern.style,
    isJuggleSaver ? JugglingEngine.JUGGLESAVER : null, pattern.hr ?? HR_DEF, pattern.dr ?? DR_DEF);
}

export function isJuggleSaverPattern(pattern: Pattern): boolean {
  return pattern.source === 'js' || pattern.categoryName.includes('JuggleSaver');
}

export function currentStyle(module: Module): string {
  return module.ccall('jm_get_style', 'string', [], []) as string;
}

export function currentEngine(module: Module): JugglingEngine {
  return module._jm_get_engine() === 1 ? JugglingEngine.JUGGLESAVER : JugglingEngine.JUGGLEMASTER;
}

/** The engine param for the link: set only when it is not the engine picked for the site */
export function engineParam(module: Module): EngineParam {
  const engine = module._jm_get_engine();
  if (engine === module._jm_get_pattern_engine()) return '';
  return engine === 1 ? 'js' : 'jm';
}

export function paramToEngine(param: EngineParam): JugglingEngine | null {
  return param === 'js' ? JugglingEngine.JUGGLESAVER : param === 'jm' ? JugglingEngine.JUGGLEMASTER : null;
}

/** Whether a site places its own throws (`@(x,y)`, `>(x,y)`), which its Normal style keeps */
export function hasOwnPositions(site: string): boolean {
  return /[@>]\(/.test(site);
}

/** Hands a pattern file's styles to the engine, so jm_set_style finds them by name */
export function defineStyles(module: Module, styles: Record<string, number[]>): void {
  for (const [name, data] of Object.entries(styles)) {
    module.ccall('jm_define_style', null, ['string', 'array', 'number'], [name, Int8Array.from(data), data.length / 4]);
  }
}
