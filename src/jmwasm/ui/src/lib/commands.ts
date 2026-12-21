/*
 * Everything the quick bar, the keyboard and the help screen can do: the keyboard handler, the buttons'
 * tooltips and the help all read it. The groups, the commands' order and keys, the quick controls and the
 * default pins are the shared core's (jm_commands in jm_core.h); the titles are this app's strings.
 */
import { coreJson } from './core';
import type { CameraMotion, FollowSetting } from '@/hooks/useUrlParams';
import type { TranslationFunctions } from '@/i18n/i18n-types';

const COMMAND_IDS = [
  'patternBrowser', 'siteswapEntry', 'previousPattern', 'nextPattern', 'previousCategory', 'nextCategory',
  'pause', 'nextThrow', 'nextFrame', 'slower', 'faster', 'baseSpeed', 'nextObject',
  'camera1', 'camera2', 'camera3', 'camera4', 'camera5', 'camera6',
  'zoomIn', 'zoomOut', 'zoomReset', 'autoRotate', 'cameraMotion', 'follow',
  'favorite', 'randomize', 'info', 'share', 'nextDiagram', 'siteswapOverlay', 'passingEditor', 'fullScreen', 'help',
] as const;
export type CommandId = typeof COMMAND_IDS[number];

const COMMAND_GROUP_IDS = ['patterns', 'playback', 'view', 'panels'] as const;
export type CommandGroup = typeof COMMAND_GROUP_IDS[number];

export interface Command {
  id: CommandId;
  group: CommandGroup;
  /** KeyboardEvent.key values that run it; the first is the one shown */
  keys: string[];
}

/** The controls the quick bar can show; those not pinned to it are under More */
const QUICK_CONTROL_IDS = [
  'category', 'pattern', 'speed', 'objects', 'scene', 'view', 'mode', 'engine', 'info', 'share', 'favorite', 'randomize', 'pause',
  'diagram', 'siteswap', 'editor', 'trails', 'fullScreen', 'help', 'settings',
] as const;
export type QuickControl = typeof QUICK_CONTROL_IDS[number];

interface CommandTable {
  groups: string[];
  commands: { id: string; group: string; keys: string[]; needs?: string }[];
  quickControls: { id: string; needs?: string }[];
  defaultPinned: string[];
}

const TABLE = coreJson('jm_commands') as CommandTable;

// What the browser has of the traits a command may need: the Fullscreen API
const PLATFORM: ReadonlySet<string> = new Set(['fullScreenWindow']);
const onPlatform = (item: { needs?: string }) => item.needs === undefined || PLATFORM.has(item.needs);

const isIn = <T extends string>(ids: readonly T[]) => (id: string): id is T => (ids as readonly string[]).includes(id);
const isCommandId = isIn(COMMAND_IDS);
const isCommandGroup = isIn(COMMAND_GROUP_IDS);
const isQuickControl = isIn(QUICK_CONTROL_IDS);

export const COMMAND_GROUPS: CommandGroup[] = TABLE.groups.filter(isCommandGroup);

export const COMMANDS: Command[] = TABLE.commands.filter(onPlatform).flatMap(({ id, group, keys }) =>
  isCommandId(id) && isCommandGroup(group) ? [{ id, group, keys }] : []);

export const QUICK_CONTROLS: QuickControl[] = TABLE.quickControls.filter(onPlatform).map(q => q.id).filter(isQuickControl);
export const DEFAULT_PINNED: QuickControl[] = TABLE.defaultPinned.filter(isQuickControl);

const byKey = new Map(COMMANDS.flatMap(c => c.keys.map(k => [k, c.id] as const)));

/** The command a key press runs, or null; letters in either case */
export const commandForKey = (key: string): CommandId | null => byKey.get(key.length === 1 ? key.toLowerCase() : key) ?? byKey.get(key) ?? null;

/** The key shown for a command: Space for ' ' */
export const keyLabel = (id: CommandId, space: string): string => {
  const key = COMMANDS.find(c => c.id === id)?.keys[0] ?? '';
  return key === ' ' ? space : key.length === 1 ? key.toUpperCase() : key;
};

/** The camera preset a cameraN command chooses, in the order the presets are shown */
export const CAMERA_ORDER = [1, 0, 3, 4, 2, 5] as const;
export const CAMERA_KEYS = ['left', 'front', 'right', 'high', 'back', 'top'] as const;

/** How the camera moves, by name */
export const cameraMotionName = (LL: TranslationFunctions, motion: CameraMotion): string => ({
  still: LL.camera.motionStill, rotate: LL.camera.motionRotate, glide: LL.camera.motionGlide,
  sweep: LL.camera.motionSweep, zoom: LL.camera.motionZoom, random: LL.camera.motionRandom,
})[motion]();

/** Whom the camera follows, by name: Off, All or the juggler's letter */
export const followName = (LL: TranslationFunctions, follow: FollowSetting): string =>
  follow === 'off' ? LL.menu.off() : follow === 'all' ? LL.camera.followAll() : follow.toUpperCase();

// Speed as a multiple of the base speed (1x): the steps , and . go through, and the quick choices
export const SPEED_STEPS = [0.1, 0.25, 0.5, 0.75, 1, 1.25, 1.5, 2, 2.5, 3];
export const SPEED_CHOICES = [0.25, 0.5, 0.75, 1];
/** The Settings slider's range and step, as multiples (inside the engine's 0.1 to 10) */
export const SPEED_MULTIPLE_MIN = 0.05;
export const SPEED_MULTIPLE_MAX = 3.3;
export const SPEED_MULTIPLE_STEP = 0.05;

/** The next step up (dir 1) or down (-1) from a multiple, which may lie between steps */
export const stepSpeed = (multiple: number, dir: 1 | -1): number => {
  const EPS = 0.001;
  if (dir > 0) return SPEED_STEPS.find(s => s > multiple + EPS) ?? SPEED_STEPS[SPEED_STEPS.length - 1];
  return [...SPEED_STEPS].reverse().find(s => s < multiple - EPS) ?? SPEED_STEPS[0];
};

/** "1×", "0.5×", "1.25×" */
export const speedLabel = (multiple: number): string => `${String(Math.round(multiple * 100) / 100)}×`;
