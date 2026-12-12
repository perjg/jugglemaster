import { JugglingEngine } from '@/constants/jmlib';
import { openVersion, playOf } from '@/lib/patterns/library';
import { DR_DEF, HR_DEF, type EngineId, type ObjectName, type Pattern } from '@/lib/patterns/types';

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

// Smooth changes: only JuggleSaver juggles into a new pattern, so patterns open in it where they can
let smoothChanges = false;

export function setSmoothChanges(on: boolean): void {
  smoothChanges = on;
}

const engineId = (engine: JugglingEngine | null): EngineId | null =>
  engine === JugglingEngine.JUGGLESAVER ? 'js' : engine === JugglingEngine.JUGGLEMASTER ? 'jm' : null;

export const idToEngine = (id: EngineId) => (id === 'js' ? JugglingEngine.JUGGLESAVER : JugglingEngine.JUGGLEMASTER);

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
  const smooth = smoothChanges ? JugglingEngine.JUGGLESAVER : null;
  const wanted = style === JUGGLESAVER_STYLE ? JugglingEngine.JUGGLESAVER : linked ?? fixedEngine ?? smooth ?? own;
  if (wanted !== null) module._jm_set_engine(wanted);
  return shown;
}

/** What applyLibraryPattern set: the version's site and style, and its height and dwell ratios */
export interface LibraryPlay {
  version: EngineId;
  site: string;
  style: string;
  hr: number;
  dr: number;
}

/** Gives the pattern being juggled a library pattern's own object style (jm_set_pattern_object_style) */
export function applyObjectStyle(module: Module, pattern: Pattern | null): void {
  module.ccall('jm_set_pattern_object_style', null, ['string'], [pattern?.objectStyle ?? '']);
}

/**
 * Sets a library pattern: `version` (by default the one it opens in, which follows the fixed engine)
 * in its own engine, with JuggleSaver's site for `object` when it has one, and its object style. A pattern
 * that plays in one engine only stays in it whatever the fixed engine.
 */
export function applyLibraryPattern(
  module: Module, pattern: Pattern, version?: EngineId, object: ObjectName | null = null,
): LibraryPlay {
  const chosen = version ?? openVersion(pattern, fixedVersion());
  const play = playOf(pattern, chosen, object) ?? playOf(pattern, openVersion(pattern), object);
  if (!play) throw new Error(`library pattern ${pattern.id} has no version`);
  // a version asked for plays in its own engine, whatever the fixed engine
  const linked = pattern.only ?? version;
  const style = applyPattern(module, pattern.name, play.site, play.style, idToEngine(chosen), play.hr, play.dr,
    linked ? idToEngine(linked) : null);
  applyObjectStyle(module, pattern);
  return { version: chosen, site: play.site, style, hr: play.hr, dr: play.dr };
}

/** The version the fixed engine opens patterns in, or null for each pattern's own */
export const fixedVersion = () => engineId(fixedEngine);

/** Whether the engine switch may leave the pattern's engine: not for a pattern that plays in one only */
export const switchAllowed = (pattern: Pattern | null) => !pattern?.only;

export function currentStyle(module: Module): string {
  return module.ccall('jm_get_style', 'string', [], []) as string;
}

export function currentEngine(module: Module): JugglingEngine {
  return module._jm_get_engine() === 1 ? JugglingEngine.JUGGLESAVER : JugglingEngine.JUGGLEMASTER;
}

/**
 * The engine param for the link: left out only when the engine is the one picked for the site and
 * the fixed engine (if any), so the link opens in it either way
 */
export function engineParam(module: Module): EngineParam {
  const engine = module._jm_get_engine();
  if (engine === module._jm_get_pattern_engine() && (fixedEngine ?? engine) === engine) return '';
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
