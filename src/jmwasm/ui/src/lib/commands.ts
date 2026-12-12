/*
 * Everything the quick bar, the keyboard and the help screen can do, in one table: the keyboard
 * handler, the buttons' tooltips and the help all read it. The Apple apps keep the same commands and
 * keys (JugglerKit/Sources/Commands.swift).
 */

export type CommandId =
  | 'patternBrowser' | 'siteswapEntry' | 'previousPattern' | 'nextPattern' | 'previousCategory' | 'nextCategory'
  | 'pause' | 'slower' | 'faster' | 'baseSpeed' | 'nextObject'
  | 'camera1' | 'camera2' | 'camera3' | 'camera4' | 'camera5' | 'camera6'
  | 'zoomIn' | 'zoomOut' | 'zoomReset' | 'autoRotate'
  | 'randomize' | 'info' | 'share' | 'nextDiagram' | 'siteswapOverlay' | 'passingEditor' | 'fullScreen' | 'help';

export type CommandGroup = 'patterns' | 'playback' | 'view' | 'panels';

export interface Command {
  id: CommandId;
  group: CommandGroup;
  /** KeyboardEvent.key values that run it; the first is the one shown */
  keys: string[];
}

export const COMMANDS: Command[] = [
  { id: 'patternBrowser', group: 'patterns', keys: ['p'] },
  { id: 'siteswapEntry', group: 'patterns', keys: ['s'] },
  { id: 'previousPattern', group: 'patterns', keys: ['['] },
  { id: 'nextPattern', group: 'patterns', keys: [']'] },
  { id: 'previousCategory', group: 'patterns', keys: ['{'] },
  { id: 'nextCategory', group: 'patterns', keys: ['}'] },
  { id: 'randomize', group: 'patterns', keys: ['r'] },
  { id: 'pause', group: 'playback', keys: [' '] },
  { id: 'slower', group: 'playback', keys: [','] },
  { id: 'faster', group: 'playback', keys: ['.'] },
  { id: 'baseSpeed', group: 'playback', keys: ['/'] },
  { id: 'nextObject', group: 'playback', keys: ['o'] },
  { id: 'camera1', group: 'view', keys: ['1'] },
  { id: 'camera2', group: 'view', keys: ['2'] },
  { id: 'camera3', group: 'view', keys: ['3'] },
  { id: 'camera4', group: 'view', keys: ['4'] },
  { id: 'camera5', group: 'view', keys: ['5'] },
  { id: 'camera6', group: 'view', keys: ['6'] },
  { id: 'zoomIn', group: 'view', keys: ['+', '='] },
  { id: 'zoomOut', group: 'view', keys: ['-'] },
  { id: 'zoomReset', group: 'view', keys: ['0'] },
  { id: 'autoRotate', group: 'view', keys: ['a'] },
  { id: 'fullScreen', group: 'view', keys: ['f'] },
  { id: 'info', group: 'panels', keys: ['i'] },
  { id: 'share', group: 'panels', keys: ['l'] },
  { id: 'nextDiagram', group: 'panels', keys: ['d'] },
  { id: 'siteswapOverlay', group: 'panels', keys: ['t'] },
  { id: 'passingEditor', group: 'panels', keys: ['e'] },
  { id: 'help', group: 'panels', keys: ['?'] },
];

export const COMMAND_GROUPS: CommandGroup[] = ['patterns', 'playback', 'view', 'panels'];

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

// Speed as a multiple of the base speed (1x): the steps , and . go through, and the quick choices
export const SPEED_STEPS = [0.1, 0.25, 0.5, 0.75, 1, 1.25, 1.5, 2, 2.5, 3];
export const SPEED_CHOICES = [0.25, 0.5, 1];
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

/** The controls the quick bar can show; those not pinned to it are under More */
export type QuickControl =
  | 'category' | 'pattern' | 'speed' | 'objects' | 'view' | 'mode' | 'engine' | 'info' | 'share' | 'randomize' | 'pause'
  | 'diagram' | 'siteswap' | 'editor' | 'trails' | 'fullScreen' | 'help';

export const QUICK_CONTROLS: QuickControl[] = [
  'category', 'pattern', 'speed', 'objects', 'view', 'mode', 'engine', 'info', 'share', 'randomize', 'pause', 'diagram',
  'siteswap', 'editor', 'trails', 'fullScreen', 'help',
];
export const DEFAULT_PINNED: QuickControl[] = ['category', 'pattern', 'speed', 'objects', 'view', 'engine'];
