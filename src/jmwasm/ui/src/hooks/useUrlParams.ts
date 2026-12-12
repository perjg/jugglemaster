import { useCallback, useMemo } from 'react';
import { RenderingMode } from '@/constants/jmlib';
import type { DiagramColoring, DiagramMode, DiagramSide } from '@/lib/diagram/diagram';
import { INTERVAL_DEFAULT, INTERVAL_MAX, INTERVAL_MIN } from '@/lib/patterns/shuffle';
import { paramToEngine, type EngineParam } from '@/lib/engine';
import { DR_DEF, DR_MAX, DR_MIN, HR_DEF, HR_MAX, HR_MIN } from '@/lib/patterns/types';

// The object chosen: a kind (its standard look), another look or club style of it, or a random one of it for
// each object
const OBJECT_PARAM_TO_TYPE = {
  ball: 1, club: 2, ring: 3, fish: 6, 'solid-ball': 7, beanbag: 8, 'stage-ball': 9, 'silicone-ball': 10,
  'slim-club': 11, 'two-tone-ring': 12, 'random-ball': 13, 'random-club': 14, 'random-ring': 15,
} as const;
export type ObjectParam = '' | keyof typeof OBJECT_PARAM_TO_TYPE;
const OBJECT_PARAMS = Object.keys(OBJECT_PARAM_TO_TYPE) as Exclude<ObjectParam, ''>[];
// How clubs are decorated (jm_set_club_decoration); standard is no parameter
const DECORATION_PARAM_TO_ENGINE = {
  standard: 0, 'white-handle': 1, stripes: 2, bands: 3, single: 4, spiral: 5, glitter: 6, random: 7,
} as const;
export type DecorationParam = keyof typeof DECORATION_PARAM_TO_ENGINE;
const DECORATION_PARAMS = Object.keys(DECORATION_PARAM_TO_ENGINE) as DecorationParam[];
/** The floor or the shadows: 'auto' shows them for patterns that bounce on the floor */
export type SceneSetting = 'auto' | 'on' | 'off';
/** The jugglers' bodies: 'auto' gives the full body (with legs) to patterns that bounce on the floor */
export type BodySetting = 'auto' | 'torso' | 'full';
/** What colours the objects: each its own, the value of its throw, or the juggler who throws it */
export type ObjectColoring = 'object' | 'throw' | 'thrower';
/** The stages, in the engine's order (jm_set_stage): black, a studio with a backdrop and a pool of light, a night
 *  stage with glowing objects, and the places: a sports hall, a theatre and a park */
export const STAGES = ['plain', 'studio', 'night', 'hall', 'theatre', 'park'] as const;
export type StageSetting = typeof STAGES[number];

/** A dotted line along each object's path: none, its flight while in the air, or on through the hand to its next throw */
export type TrailsSetting = 'off' | 'air' | 'full';

export interface AppUrlParams {
  pattern: string;
  name: string;
  style: string;
  /** The engine, when it is not the one picked for the site */
  engine: EngineParam;
  /** The engine every pattern opens in where it can, '' for each pattern's own */
  fixedEngine: EngineParam;
  /** A new pattern is juggled into from the one playing, where JuggleSaver can */
  smooth: boolean;
  /** A library pattern's height and dwell ratios (JuggleMaster's #HR and #DR) */
  hr: number;
  dr: number;
  mode: '2d' | '3d';
  showSiteswap: boolean;
  autoRotate: boolean;
  fromLibrary: boolean;
  categoryId: string;
  object: ObjectParam;
  /** How clubs are decorated, whatever chose them */
  decoration: DecorationParam;
  speed: number;
  /** Several jugglers get different body colours */
  colorJugglers: boolean;
  floor: SceneSetting;
  shadows: SceneSetting;
  body: BodySetting;
  objectColoring: ObjectColoring;
  stage: StageSetting;
  /** Each object in the air shows its flight as a dotted line */
  trails: TrailsSetting;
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

// The engine's values (jm_set_floor, jm_set_shadows, jm_set_legs)
export function sceneToEngine(v: SceneSetting): number {
  return v === 'off' ? 0 : v === 'on' ? 1 : 2;
}

export function bodyToEngine(v: BodySetting): number {
  return v === 'torso' ? 0 : v === 'full' ? 1 : 2;
}

// jm_set_object_coloring
export function objectColoringToEngine(v: ObjectColoring): number {
  return v === 'throw' ? 1 : v === 'thrower' ? 2 : 0;
}

export function decorationToEngine(v: DecorationParam): number {
  return DECORATION_PARAM_TO_ENGINE[v];
}

export function engineToDecoration(n: number): DecorationParam {
  return DECORATION_PARAMS.find(p => DECORATION_PARAM_TO_ENGINE[p] === n) ?? 'standard';
}

// jm_set_stage
export function stageToEngine(v: StageSetting): number {
  return STAGES.indexOf(v);
}

// jm_set_trails
export function trailsToEngine(v: TrailsSetting): number {
  return v === 'air' ? 1 : v === 'full' ? 2 : 0;
}

// 'auto' is no parameter, so a link without one follows the pattern
function readScene(sp: URLSearchParams, key: string): SceneSetting {
  const v = sp.get(key);
  return v === '1' ? 'on' : v === '0' ? 'off' : 'auto';
}

function writeScene(sp: URLSearchParams, key: string, v: SceneSetting): void {
  if (v !== 'auto') sp.set(key, v === 'on' ? '1' : '0');
}

export function objectParamToType(p: ObjectParam): number {
  return p === '' ? 0 : OBJECT_PARAM_TO_TYPE[p];
}

export function objectTypeToParam(t: number): ObjectParam {
  return OBJECT_PARAMS.find(p => OBJECT_PARAM_TO_TYPE[p] === t) ?? '';
}

const DEFAULTS: AppUrlParams = {
  pattern: '3',
  name: '3 Cascade',
  style: 'Normal',
  engine: '',
  fixedEngine: '',
  smooth: false,
  hr: HR_DEF,
  dr: DR_DEF,
  mode: '3d',
  showSiteswap: false,
  autoRotate: false,
  fromLibrary: false,
  categoryId: '',
  object: '',
  decoration: 'standard',
  speed: SPEED_DEFAULT,
  colorJugglers: true,
  floor: 'auto',
  shadows: 'auto',
  body: 'auto',
  objectColoring: 'object',
  stage: 'plain',
  trails: 'off',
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

// Settings the browser remembers: a link's value replaces the remembered one, and one the link leaves out is
// put back into the URL
const REMEMBERED_PARAMS = ['siteswap', 'autorotate', 'feed', 'speed', 'interval', 'diagram', 'dcolor', 'dside', 'mode', 'fixengine', 'smooth', 'body', 'floor', 'shadows', 'ocolor', 'stage', 'trails', 'decoration'];
const REMEMBERED_KEY = 'jm_settings';

function readRemembered(): Record<string, string> {
  try {
    const raw = localStorage.getItem(REMEMBERED_KEY);
    const parsed: unknown = raw ? JSON.parse(raw) : null;
    if (!parsed || typeof parsed !== 'object') return {};
    return Object.fromEntries(Object.entries(parsed).filter((e): e is [string, string] => typeof e[1] === 'string'));
  } catch {
    return {};
  }
}

// Only what the URL holds: a setting at its default has no parameter, and is forgotten
function remember(sp: URLSearchParams): void {
  const values = Object.fromEntries(REMEMBERED_PARAMS.flatMap(key => {
    const v = sp.get(key);
    return v === null ? [] : [[key, v]];
  }));
  try { localStorage.setItem(REMEMBERED_KEY, JSON.stringify(values)); } catch { /* storage unavailable */ }
}

function readParams(sp = new URLSearchParams(window.location.search)): AppUrlParams {
  return {
    pattern: sp.get('pattern') ?? DEFAULTS.pattern,
    name: sp.get('name') ?? sp.get('pattern') ?? DEFAULTS.name,
    style: sp.get('style') ?? DEFAULTS.style,
    engine: (['jm', 'js'] as const).find(v => v === sp.get('engine')) ?? '',
    fixedEngine: (['jm', 'js'] as const).find(v => v === sp.get('fixengine')) ?? '',
    smooth: sp.get('smooth') === '1',
    hr: readRatio(sp, 'hr', HR_MIN, HR_MAX, HR_DEF),
    dr: readRatio(sp, 'dr', DR_MIN, DR_MAX, DR_DEF),
    mode: sp.get('mode') === '2d' ? '2d' : '3d',
    showSiteswap: sp.get('siteswap') === '1',
    autoRotate: sp.get('autorotate') === '1',
    fromLibrary: sp.get('lib') === '1',
    categoryId: sp.get('cat') ?? '',
    object: OBJECT_PARAMS.find(v => v === sp.get('object')) ?? '',
    decoration: DECORATION_PARAMS.find(v => v === sp.get('decoration')) ?? 'standard',
    speed: readSpeed(sp),
    colorJugglers: sp.get('jcolors') !== '0',
    floor: readScene(sp, 'floor'),
    shadows: readScene(sp, 'shadows'),
    body: (['torso', 'full'] as const).find(v => v === sp.get('body')) ?? 'auto',
    objectColoring: (['throw', 'thrower'] as const).find(v => v === sp.get('ocolor')) ?? 'object',
    stage: STAGES.find(v => v === sp.get('stage')) ?? 'plain',
    trails: (['air', 'full'] as const).find(v => v === sp.get('trails')) ?? 'off',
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
  if (params.smooth) sp.set('smooth', '1');
  if (params.hr !== HR_DEF) sp.set('hr', String(params.hr));
  if (params.dr !== DR_DEF) sp.set('dr', String(params.dr));
  if (params.mode !== DEFAULTS.mode) sp.set('mode', params.mode);
  if (params.showSiteswap) sp.set('siteswap', '1');
  if (params.autoRotate) sp.set('autorotate', '1');
  if (params.fromLibrary) sp.set('lib', '1');
  if (params.categoryId) sp.set('cat', params.categoryId);
  if (params.object) sp.set('object', params.object);
  if (params.decoration !== 'standard') sp.set('decoration', params.decoration);
  if (params.speed !== DEFAULTS.speed) sp.set('speed', String(params.speed));
  if (!params.colorJugglers) sp.set('jcolors', '0');
  writeScene(sp, 'floor', params.floor);
  writeScene(sp, 'shadows', params.shadows);
  if (params.body !== 'auto') sp.set('body', params.body);
  if (params.objectColoring !== 'object') sp.set('ocolor', params.objectColoring);
  if (params.stage !== 'plain') sp.set('stage', params.stage);
  if (params.trails !== 'off') sp.set('trails', params.trails);
  if (params.feedWidth !== FEED_WIDTH_DEFAULT) sp.set('feed', String(params.feedWidth));
  if (params.randomize) sp.set('random', '1');
  if (params.randomizeInterval !== INTERVAL_DEFAULT) sp.set('interval', String(params.randomizeInterval));
  if (params.diagram) sp.set('diagram', params.diagram);
  if (params.diagramColoring !== 'plain') sp.set('dcolor', params.diagramColoring);
  if (params.diagramSide !== 'bottom') sp.set('dside', params.diagramSide);
  remember(sp);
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
    initialDecoration: params.decoration,
    initialSpeed: params.speed,
    initialColorJugglers: params.colorJugglers,
    initialFloor: params.floor,
    initialShadows: params.shadows,
    initialBody: params.body,
    initialObjectColoring: params.objectColoring,
    initialStage: params.stage,
    initialTrails: params.trails,
    initialFeedWidth: params.feedWidth,
    initialSmooth: params.smooth,
  };
}

export function useUrlParams() {
  const initial = useMemo(() => {
    const sp = new URLSearchParams(window.location.search);
    for (const [key, v] of Object.entries(readRemembered())) {
      if (REMEMBERED_PARAMS.includes(key) && !sp.has(key)) sp.set(key, v);
    }
    const params = readParams(sp);
    writeParams(params);
    return params;
  }, []);

  const setParams = useCallback((patch: Partial<AppUrlParams>) => {
    writeParams({ ...readParams(), ...patch });
  }, []);

  return { initial, setParams };
}
