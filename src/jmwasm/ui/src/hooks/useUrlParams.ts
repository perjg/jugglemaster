/*
 * The settings the app keeps in its link (jm_state_* in jm_core.h: what is read, written and remembered is the
 * same in every port). The browser keeps the link in its history and remembers settings in localStorage.
 */
import { useCallback, useMemo } from 'react';
import { ObjectType, RenderingMode } from '@/constants/jmlib';
import type { DiagramColoring, DiagramMode, DiagramSide } from '@/lib/diagram/diagram';
import { coreJson, coreString } from '@/lib/core';
import { STATE_SCHEMA } from '@/lib/stateSchema';
import { paramToEngine, type EngineParam } from '@/lib/engine';

/** The objects chosen: the site's own, or all of one kind */
export type ObjectParam = '' | 'ball' | 'club' | 'ring';
/** How the objects of a kind look, whatever chose them: random (picked again for each pattern) unless chosen */
export type BallStyle = 'random' | 'solid' | 'beanbag' | 'stage' | 'silicone';
export type ClubStyle = 'random' | 'standard' | 'slim' | 'fish';
export type RingStyle = 'random' | 'standard' | 'two-tone';
/** The setting that holds each kind's style */
export const STYLE_SETTING = {
  [ObjectType.BALL]: 'ballStyle', [ObjectType.CLUB]: 'clubStyle', [ObjectType.RING]: 'ringStyle',
} as const;
export type StyleSetting = (typeof STYLE_SETTING)[keyof typeof STYLE_SETTING];
/** How clubs are decorated (jm_set_club_decoration) */
export type DecorationParam = 'standard' | 'white-handle' | 'stripes' | 'bands' | 'single' | 'spiral' | 'glitter'
  | 'random';
/** The floor or the shadows: 'auto' shows them for patterns that bounce on the floor */
export type SceneSetting = 'auto' | 'on' | 'off';
/** The jugglers' bodies: 'auto' gives the full body (with legs) to patterns that bounce on the floor */
export type BodySetting = 'auto' | 'torso' | 'full';
/** What colours the objects: each its own, the value of its throw, or the juggler who throws it */
export type ObjectColoring = 'object' | 'throw' | 'thrower';
/** What the scene stands in: black, a studio with a backdrop and a pool of light, a night stage with glowing
 *  objects, or a place: a sports hall, a theatre or a park */
export type StageSetting = 'plain' | 'studio' | 'night' | 'hall' | 'theatre' | 'park';

/** A dotted line along each object's path: none, its flight while in the air, or on through the hand to its next throw */
export type TrailsSetting = 'off' | 'air' | 'full';

/** How the camera moves on its own while the pattern plays (jm_set_camera_motion): not at all, turning round
 *  (auto-rotate), on a tour, or on the tours in a random order */
export type CameraMotion = 'still' | 'rotate' | 'glide' | 'sweep' | 'zoom' | 'random';
export const CAMERA_MOTIONS: readonly CameraMotion[] = ['still', 'rotate', 'glide', 'sweep', 'zoom', 'random'];
/** Whom the camera follows (jm_set_follow): nobody, the middle of the jugglers, or juggler A to H */
export type FollowSetting = 'off' | 'all' | 'a' | 'b' | 'c' | 'd' | 'e' | 'f' | 'g' | 'h';
/** The follows a pattern with that many jugglers offers, in order */
export const followChoices = (jugglers: number): FollowSetting[] =>
  jugglers > 1 ? ['off', 'all', ...(['a', 'b', 'c', 'd', 'e', 'f', 'g', 'h'] as const).slice(0, jugglers)] : ['off'];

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
  camera: CameraMotion;
  follow: FollowSetting;
  fromLibrary: boolean;
  categoryId: string;
  object: ObjectParam;
  ballStyle: BallStyle;
  clubStyle: ClubStyle;
  ringStyle: RingStyle;
  /** How clubs are decorated, whatever chose them */
  decoration: DecorationParam;
  speed: number;
  /** Several jugglers get different body colours */
  colorJugglers: boolean;
  hands: boolean;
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

const SCHEMA = STATE_SCHEMA;

export const FEED_WIDEST = SCHEMA.ranges.feedWidth.max;
export const FEED_WIDTH_DEFAULT = SCHEMA.defaults.feedWidth;

export const SPEED_MIN = SCHEMA.ranges.speed.min;
export const SPEED_MAX = SCHEMA.ranges.speed.max;
export const SPEED_DEFAULT = SCHEMA.defaults.speed;

// The engine's value for a setting's value (jm_set_floor, jm_set_stage, ...)
const engineValue = (setting: keyof AppUrlParams, value: string): number =>
  SCHEMA.choices[setting]?.find(c => c.value === value)?.engine ?? 0;

export const sceneToEngine = (v: SceneSetting): number => engineValue('floor', v);
export const bodyToEngine = (v: BodySetting): number => engineValue('body', v);
export const objectColoringToEngine = (v: ObjectColoring): number => engineValue('objectColoring', v);
export const stageToEngine = (v: StageSetting): number => engineValue('stage', v);
export const trailsToEngine = (v: TrailsSetting): number => engineValue('trails', v);
export const cameraToEngine = (v: CameraMotion): number => engineValue('camera', v);
export const followToEngine = (v: FollowSetting): number => engineValue('follow', v);
export const objectParamToType = (p: ObjectParam): number => engineValue('object', p);
export const decorationToEngine = (v: DecorationParam): number => engineValue('decoration', v);

/** jm_set_object_style's style for a kind's style, and back */
export const styleToEngine = (kind: number, v: string): number =>
  engineValue(STYLE_SETTING[kind as keyof typeof STYLE_SETTING], v);
export function engineToStyle(kind: number, n: number): string {
  return SCHEMA.choices[STYLE_SETTING[kind as keyof typeof STYLE_SETTING]]?.find(c => c.engine === n)?.value ?? 'random';
}

export function engineToDecoration(n: number): DecorationParam {
  const value = SCHEMA.choices.decoration?.find(c => c.engine === n)?.value;
  return (value ?? 'standard') as DecorationParam;
}

export function objectTypeToParam(t: number): ObjectParam {
  const value = SCHEMA.choices.object?.find(c => c.engine === t)?.value;
  return (value ?? '') as ObjectParam;
}

const REMEMBERED_KEY = 'jm_settings';

function readRemembered(): string {
  try {
    return localStorage.getItem(REMEMBERED_KEY) ?? '{}';
  } catch {
    return '{}';
  }
}

const readParams = (search = window.location.search): AppUrlParams =>
  coreJson('jm_state_from_query', search) as AppUrlParams;

/** Whether a link asks for nothing: no pattern, and no setting that differs from the defaults */
const saysNothing = (search: string): boolean =>
  !new URLSearchParams(search).has('pattern')
  && JSON.stringify(readParams(search)) === JSON.stringify(readParams(''));

function writeParams(params: AppUrlParams): void {
  const search = coreString('jm_state_to_query', JSON.stringify(params));
  try { localStorage.setItem(REMEMBERED_KEY, coreString('jm_state_remembered', search)); } catch { /* storage unavailable */ }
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
    initialStyles: { ballStyle: params.ballStyle, clubStyle: params.clubStyle, ringStyle: params.ringStyle },
    initialSpeed: params.speed,
    initialColorJugglers: params.colorJugglers,
    initialHands: params.hands,
    initialFloor: params.floor,
    initialShadows: params.shadows,
    initialBody: params.body,
    initialObjectColoring: params.objectColoring,
    initialStage: params.stage,
    initialTrails: params.trails,
    initialCamera: params.camera,
    initialFollow: params.follow,
    initialFeedWidth: params.feedWidth,
    initialSmooth: params.smooth,
  };
}

export function useUrlParams() {
  const { initial, opensAtRandom } = useMemo(() => {
    const opensAtRandom = saysNothing(window.location.search);
    const params = readParams(coreString('jm_state_merge_remembered', window.location.search, readRemembered()));
    writeParams(params);
    return { initial: params, opensAtRandom };
  }, []);

  const setParams = useCallback((patch: Partial<AppUrlParams>) => {
    writeParams({ ...readParams(), ...patch });
  }, []);

  return { initial, opensAtRandom, setParams };
}
