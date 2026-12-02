import { useCallback, useMemo } from 'react';
import { RenderingMode } from '@/constants/jmlib';
import type { DiagramColoring, DiagramMode, DiagramSide } from '@/lib/diagram/diagram';
import { INTERVAL_DEFAULT, INTERVAL_MAX, INTERVAL_MIN } from '@/lib/patterns/shuffle';
import { paramToEngine, type EngineParam } from '@/lib/engine';
import { DR_DEF, DR_MAX, DR_MIN, HR_DEF, HR_MAX, HR_MIN } from '@/lib/patterns/types';

export type ObjectParam = '' | 'ball' | 'club' | 'ring' | 'fish';

export interface AppUrlParams {
  pattern: string;
  name: string;
  style: string;
  /** The engine, when it is not the one picked for the site */
  engine: EngineParam;
  /** The engine every pattern opens in where it can, '' for each pattern's own */
  fixedEngine: EngineParam;
  /** A library pattern's height and dwell ratios (JuggleMaster's #HR and #DR) */
  hr: number;
  dr: number;
  mode: '2d' | '3d';
  showSiteswap: boolean;
  autoRotate: boolean;
  fromLibrary: boolean;
  categoryId: string;
  object: ObjectParam;
  speed: number;
  /** Several jugglers get different body colours */
  colorJugglers: boolean;
  /** How far apart the jugglers being fed stand: 0 (narrowest) to FEED_WIDEST */
  feedWidth: number;
  /** Randomize mode: a random library pattern every few seconds */
  randomize: boolean;
  /** Seconds per Randomize pattern */
  randomizeInterval: number;
  /** The diagram under the juggler, or null for none */
  diagram: DiagramMode | null;
  /** How the diagram colours throws */
  diagramColoring: DiagramColoring;
  /** Where the diagram goes */
  diagramSide: DiagramSide;
}

// The engine's feed widths (jm_get_feed_width_count() - 1 is the widest)
export const FEED_WIDEST = 5;
export const FEED_WIDTH_DEFAULT = 3;

// Engine clamps to the same range (JMLib::setSpeed)
export const SPEED_MIN = 0.1;
export const SPEED_MAX = 10;
export const SPEED_DEFAULT = 3;

const OBJECT_PARAM_TO_TYPE: Record<Exclude<ObjectParam, ''>, number> = { ball: 1, club: 2, ring: 3, fish: 6 };

export function objectParamToType(p: ObjectParam): number {
  return p === '' ? 0 : OBJECT_PARAM_TO_TYPE[p];
}

export function objectTypeToParam(t: number): ObjectParam {
  return t === 1 ? 'ball' : t === 2 ? 'club' : t === 3 ? 'ring' : t === 6 ? 'fish' : '';
}

const DEFAULTS: AppUrlParams = {
  pattern: '3',
  name: '3 Cascade',
  style: 'Normal',
  engine: '',
  fixedEngine: '',
  hr: HR_DEF,
  dr: DR_DEF,
  mode: '3d',
  showSiteswap: false,
  autoRotate: false,
  fromLibrary: false,
  categoryId: '',
  object: '',
  speed: SPEED_DEFAULT,
  colorJugglers: true,
  feedWidth: FEED_WIDTH_DEFAULT,
  randomize: false,
  randomizeInterval: INTERVAL_DEFAULT,
  diagram: null,
  diagramColoring: 'plain',
  diagramSide: 'bottom',
};

function readRatio(sp: URLSearchParams, key: string, min: number, max: number, def: number): number {
  const v = Number(sp.get(key) ?? def);
  return Number.isFinite(v) && v >= min && v <= max ? v : def;
}

function readSpeed(sp: URLSearchParams): number {
  const v = Number(sp.get('speed'));
  return Number.isFinite(v) && v >= SPEED_MIN && v <= SPEED_MAX ? v : SPEED_DEFAULT;
}

function readFeedWidth(sp: URLSearchParams): number {
  const v = Number(sp.get('feed') ?? FEED_WIDTH_DEFAULT);
  return Number.isInteger(v) && v >= 0 && v <= FEED_WIDEST ? v : FEED_WIDTH_DEFAULT;
}

function readInterval(sp: URLSearchParams): number {
  const v = Number(sp.get('interval') ?? INTERVAL_DEFAULT);
  return Number.isInteger(v) && v >= INTERVAL_MIN && v <= INTERVAL_MAX ? v : INTERVAL_DEFAULT;
}

function readParams(): AppUrlParams {
  const sp = new URLSearchParams(window.location.search);
  return {
    pattern: sp.get('pattern') ?? DEFAULTS.pattern,
    name: sp.get('name') ?? sp.get('pattern') ?? DEFAULTS.name,
    style: sp.get('style') ?? DEFAULTS.style,
    engine: (['jm', 'js'] as const).find(v => v === sp.get('engine')) ?? '',
    fixedEngine: (['jm', 'js'] as const).find(v => v === sp.get('fixengine')) ?? '',
    hr: readRatio(sp, 'hr', HR_MIN, HR_MAX, HR_DEF),
    dr: readRatio(sp, 'dr', DR_MIN, DR_MAX, DR_DEF),
    mode: sp.get('mode') === '2d' ? '2d' : '3d',
    showSiteswap: sp.get('siteswap') === '1',
    autoRotate: sp.get('autorotate') === '1',
    fromLibrary: sp.get('lib') === '1',
    categoryId: sp.get('cat') ?? '',
    object: (['ball', 'club', 'ring', 'fish'] as const).find(v => v === sp.get('object')) ?? '',
    speed: readSpeed(sp),
    colorJugglers: sp.get('jcolors') !== '0',
    feedWidth: readFeedWidth(sp),
    randomize: sp.get('random') === '1',
    randomizeInterval: readInterval(sp),
    diagram: (['ladder', 'causal'] as const).find(v => v === sp.get('diagram')) ?? null,
    diagramColoring: (['throw', 'object'] as const).find(v => v === sp.get('dcolor')) ?? 'plain',
    diagramSide: (['left', 'right'] as const).find(v => v === sp.get('dside')) ?? 'bottom',
  };
}

function writeParams(params: AppUrlParams): void {
  const sp = new URLSearchParams();
  if (params.pattern !== DEFAULTS.pattern) sp.set('pattern', params.pattern);
  if (params.name !== params.pattern && params.name !== DEFAULTS.name) sp.set('name', params.name);
  if (params.style !== DEFAULTS.style) sp.set('style', params.style);
  if (params.engine) sp.set('engine', params.engine);
  if (params.fixedEngine) sp.set('fixengine', params.fixedEngine);
  if (params.hr !== HR_DEF) sp.set('hr', String(params.hr));
  if (params.dr !== DR_DEF) sp.set('dr', String(params.dr));
  if (params.mode !== DEFAULTS.mode) sp.set('mode', params.mode);
  if (params.showSiteswap) sp.set('siteswap', '1');
  if (params.autoRotate) sp.set('autorotate', '1');
  if (params.fromLibrary) sp.set('lib', '1');
  if (params.categoryId) sp.set('cat', params.categoryId);
  if (params.object) sp.set('object', params.object);
  if (params.speed !== DEFAULTS.speed) sp.set('speed', String(params.speed));
  if (!params.colorJugglers) sp.set('jcolors', '0');
  if (params.feedWidth !== FEED_WIDTH_DEFAULT) sp.set('feed', String(params.feedWidth));
  if (params.randomize) sp.set('random', '1');
  if (params.randomizeInterval !== INTERVAL_DEFAULT) sp.set('interval', String(params.randomizeInterval));
  if (params.diagram) sp.set('diagram', params.diagram);
  if (params.diagramColoring !== 'plain') sp.set('dcolor', params.diagramColoring);
  if (params.diagramSide !== 'bottom') sp.set('dside', params.diagramSide);
  const search = sp.toString();
  window.history.replaceState(null, '', search ? `${window.location.pathname}?${search}` : window.location.pathname);
}

export function urlParamsToCanvas(params: AppUrlParams) {
  return {
    initialPattern: { name: params.name, site: params.pattern },
    initialStyle: params.style,
    initialEngine: paramToEngine(params.engine),
    initialHr: params.hr,
    initialDr: params.dr,
    initialMode: params.mode === '2d' ? RenderingMode.OPENGL_2D : RenderingMode.OPENGL_3D,
    initialObjectType: objectParamToType(params.object),
    initialSpeed: params.speed,
    initialColorJugglers: params.colorJugglers,
    initialFeedWidth: params.feedWidth,
  };
}

export function useUrlParams() {
  const initial = useMemo(() => readParams(), []);

  const setParams = useCallback((patch: Partial<AppUrlParams>) => {
    writeParams({ ...readParams(), ...patch });
  }, []);

  return { initial, setParams };
}
