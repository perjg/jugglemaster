import { useEffect, useRef, useState, type ReactNode } from 'react';
import {
  IconArrowsShuffle, IconChevronLeft, IconChevronRight, IconChevronRightPipe, IconChevronsLeft, IconChevronsRight, IconDots,
  IconHelpCircle, IconInfoCircle, IconKeyboard, IconMasksTheater, IconMaximize, IconPlayerPause, IconPlayerPlay, IconPlayerTrackNext, IconRoute,
  IconShare2, IconTable, IconTimeline, IconVideo, IconZoomIn, IconZoomOut, IconZoomReset,
} from '@tabler/icons-react';
import { Popover, PopoverContent, PopoverTrigger } from './ui/popover';
import { Slider } from './ui/slider';
import { ObjectPicker } from './ObjectPicker';
import { objectIcon } from '@/lib/objects';
import { Tip } from './Tip';
import { useI18nContext } from '../i18n/i18n-react';
import {
  CAMERA_KEYS, QUICK_CONTROLS, SPEED_CHOICES, SPEED_STEPS, cameraMotionName, followName, keyLabel, speedLabel, type CommandId,
  type QuickControl,
} from '@/lib/commands';
import type { EngineState, ObjectChoices } from './Menu';
import {
  CAMERA_MOTIONS, followChoices, type BodySetting, type FollowSetting, type ObjectColoring, type SceneSetting, type StageSetting,
  type CameraMotion, type TrailsSetting,
} from '@/hooks/useUrlParams';

interface QuickBarProps {
  pinned: QuickControl[];
  onPinnedChange: (pinned: QuickControl[]) => void;
  run: (id: CommandId) => void;
  /** Speed as a multiple of the base speed */
  speed: number;
  onSpeed: (multiple: number) => void;
  objects: ObjectChoices | null;
  /** Each kind's style (jm_set_object_style), by kind */
  objectStyles: Record<number, number>;
  onObjectStyle: (kind: number, style: number) => void;
  /** How clubs are decorated (ClubDecoration) */
  decoration: number;
  onDecoration: (decoration: number) => void;
  onObject: (type: number) => void;
  canStep: boolean;
  paused: boolean;
  camera: CameraMotion;
  onCameraChange: (camera: CameraMotion) => void;
  follow: FollowSetting;
  onFollowChange: (follow: FollowSetting) => void;
  randomizing: boolean;
  canRandomize: boolean;
  /** The Randomize button turns it on or off; the randomize command always picks again */
  onRandomizeChange: (on: boolean) => void;
  showSiteswap: boolean;
  diagramOn: boolean;
  editorOpen: boolean;
  engine: EngineState | null;
  onSwitchEngine: () => void;
  trails: TrailsSetting;
  onTrailsChange: (trails: TrailsSetting) => void;
  is3D: boolean;
  onToggleMode: () => void;
  stage: StageSetting;
  onStageChange: (stage: StageSetting) => void;
  body: BodySetting;
  onBodyChange: (body: BodySetting) => void;
  floor: SceneSetting;
  onFloorChange: (floor: SceneSetting) => void;
  shadows: SceneSetting;
  onShadowsChange: (shadows: SceneSetting) => void;
  colorJugglers: boolean;
  onColorJugglersChange: (on: boolean) => void;
  /** The jugglers in the pattern playing, read when a popover opens */
  jugglerCount: () => number;
  objectColoring: ObjectColoring;
  onObjectColoringChange: (coloring: ObjectColoring) => void;
  /** A line above the bar, such as where the shortcuts are */
  hint?: string;
}

// Its children only while the pattern has several jugglers
const WithJugglers = ({ count, children }: { count: () => number; children: ReactNode }) => (count() > 1 ? children : null);

// Whom the camera can follow in the pattern playing, while it has several jugglers
const WithFollows = ({ count, children }: { count: () => number; children: (choices: FollowSetting[]) => ReactNode }) => {
  const choices = followChoices(count());
  return choices.length > 1 ? children(choices) : null;
};

const NEXT_TRAILS: Record<TrailsSetting, TrailsSetting> = { off: 'air', air: 'full', full: 'off' };

// The bar's widths, to find the pinned controls that fit (QuickBar.swift's)
const BUTTON_WIDTH = 32;
const SPEED_WIDTH = 48;
const GAP = 2;
const PADDING = 3;
const widthOf = (c: QuickControl) => (c === 'category' || c === 'pattern' ? 2 * BUTTON_WIDTH : c === 'speed' ? SPEED_WIDTH : BUTTON_WIDTH);

const barButton = (on = false) =>
  `flex h-8 min-w-8 items-center justify-center gap-1 rounded-[3px] px-1.5 text-white disabled:opacity-35 ` +
  `hover:bg-white/15 ${on ? 'bg-purple-600/85 hover:bg-purple-600' : ''}`;

const choiceButton = (on: boolean) =>
  `flex h-8 min-w-0 flex-1 items-center justify-center rounded-md border px-2 text-xs ` +
  (on ? 'border-primary bg-primary text-primary-foreground' : 'border-input hover:bg-muted');

/** The controls along the bottom of the stage, the rest of them under More, each with its shortcut */
export const QuickBar = (props: QuickBarProps) => {
  const { LL } = useI18nContext();
  const { pinned, onPinnedChange, run, speed, onSpeed, objects, onObject, canStep, paused } = props;
  const [editing, setEditing] = useState(false);
  const outer = useRef<HTMLDivElement>(null);
  const [room, setRoom] = useState(Infinity);
  useEffect(() => {
    const el = outer.current;
    if (!el) return;
    const observer = new ResizeObserver(() => {
      const style = getComputedStyle(el);
      setRoom(el.clientWidth - parseFloat(style.paddingLeft) - parseFloat(style.paddingRight));
    });
    observer.observe(el);
    return () => { observer.disconnect(); };
  }, []);
  const tip = (id: CommandId) => `${LL.commands[id]()} (${keyLabel(id, LL.quickbar.space())})`;

  const button = (id: CommandId, icon: ReactNode, opts: { on?: boolean; disabled?: boolean; onClick?: () => void; label?: string } = {}) => (
    <Tip key={id} text={opts.label ?? tip(id)}>
      <button
        type="button"
        className={barButton(opts.on)}
        aria-label={opts.label ?? LL.commands[id]()}
        aria-pressed={opts.on}
        disabled={opts.disabled}
        onClick={opts.onClick ?? (() => { run(id); })}
      >
        {icon}
      </button>
    </Tip>
  );

  const popover = (label: string, trigger: ReactNode, content: ReactNode, title?: string) => (
    <Tip text={title ?? label}>
      <Popover>
        <PopoverTrigger className={barButton()} aria-label={label}>
          {trigger}
        </PopoverTrigger>
        <PopoverContent side="top" sideOffset={8} className="w-auto max-w-[calc(100vw-1rem)] rounded-md">
          <div className="text-xs font-medium text-muted-foreground">{label}</div>
          {content}
        </PopoverContent>
      </Popover>
    </Tip>
  );

  // A button of the strip shown while paused: its icon, and its name where there is room
  const stepButton = (id: CommandId, icon: ReactNode, label: string) => (
    <Tip key={id} text={`${label} (${keyLabel(id, LL.quickbar.space())})`}>
      <button type="button" className={barButton()} aria-label={label} onClick={() => { run(id); }}>
        {icon}
        <span className="text-xs max-sm:hidden">{label}</span>
      </button>
    </Tip>
  );

  const trailsLabel: Record<TrailsSetting, string> = {
    off: LL.menu.off(), air: LL.menu.trailsAir(), full: LL.menu.trailsFull(),
  };

  // One of a few values, as a row of buttons under its label
  const choiceRow = <T extends string>(label: string, value: T, choices: [T, string][], onChange: (v: T) => void) => (
    <div className="space-y-1">
      <div className="text-xs font-medium text-muted-foreground">{label}</div>
      <div className={choices.length > 4 ? 'grid grid-cols-3 gap-1' : 'flex gap-1'}>
        {choices.map(([v, text]) => (
          <button key={v} type="button" className={choiceButton(value === v)} aria-pressed={value === v}
            onClick={() => { onChange(v); }}>
            {text}
          </button>
        ))}
      </div>
    </div>
  );

  const speedIndex = SPEED_STEPS.findIndex(s => s >= speed - 0.001);

  const controls: Record<QuickControl, () => ReactNode> = {
    category: () => (
      <div key="category" className="flex">
        {button('previousCategory', <IconChevronsLeft size={18} />)}
        {button('nextCategory', <IconChevronsRight size={18} />)}
      </div>
    ),
    pattern: () => (
      <div key="pattern" className="flex">
        {button('previousPattern', <IconChevronLeft size={18} />, { disabled: !canStep })}
        {button('nextPattern', <IconChevronRight size={18} />, { disabled: !canStep })}
      </div>
    ),
    speed: () => (
      <div key="speed">
        {popover(LL.quickbar.speed(), <span className="font-mono text-xs tabular-nums">{speedLabel(speed)}</span>, (
          <div className="w-64 space-y-3">
            <div className="flex gap-1">
              {SPEED_CHOICES.map(m => (
                <button key={m} type="button" className={choiceButton(Math.abs(speed - m) < 0.001)}
                  title={m === 1 ? tip('baseSpeed') : undefined} onClick={() => { onSpeed(m); }}>
                  {speedLabel(m)}
                </button>
              ))}
            </div>
            <div className="flex items-center gap-2">
              <button type="button" className={choiceButton(false)} title={tip('slower')} onClick={() => { run('slower'); }}>−</button>
              <Slider
                className="flex-[4]"
                min={0}
                max={SPEED_STEPS.length - 1}
                step={1}
                value={[speedIndex < 0 ? SPEED_STEPS.length - 1 : speedIndex]}
                onValueChange={(v: number | readonly number[]) => { onSpeed(SPEED_STEPS[typeof v === 'number' ? v : v[0]]); }}
                aria-label={LL.quickbar.speed()}
              />
              <button type="button" className={choiceButton(false)} title={tip('faster')} onClick={() => { run('faster'); }}>+</button>
            </div>
          </div>
        ), `${LL.quickbar.speed()} ${speedLabel(speed)}`)}
      </div>
    ),
    objects: () => (
      <div key="objects">
        {popover(LL.quickbar.objects(), objects ? objectIcon(objects.type, 'size-5') : null, (
          <div className="w-72 space-y-3">
            {choiceRow(LL.menu.objectColors(), props.objectColoring, [
              ['object', LL.menu.objectColorObject()], ['throw', LL.menu.objectColorThrow()],
              ['thrower', LL.menu.objectColorThrower()],
            ], props.onObjectColoringChange)}
            {objects && <ObjectPicker type={objects.type} kinds={objects.choices} onChoose={onObject}
              juggled={objects.juggled} styles={props.objectStyles} onStyle={props.onObjectStyle}
              decoration={props.decoration} onDecoration={props.onDecoration} stylesFirst />}
          </div>
        ), `${LL.quickbar.objects()} (${keyLabel('nextObject', '')})`)}
      </div>
    ),
    scene: () => (
      <div key="scene">
        {popover(LL.quickbar.scene(), <IconMasksTheater size={18} />, (
          <div className="w-72 space-y-3">
            {choiceRow(LL.menu.trails(), props.trails, [
              ['off', LL.menu.off()], ['air', LL.menu.trailsAir()], ['full', LL.menu.trailsFull()],
            ], props.onTrailsChange)}
            <WithJugglers count={props.jugglerCount}>
              {choiceRow(LL.menu.colorJugglers(), props.colorJugglers ? 'on' : 'off', [
                ['on', LL.menu.on()], ['off', LL.menu.off()],
              ], v => { props.onColorJugglersChange(v === 'on'); })}
            </WithJugglers>
            {choiceRow(LL.menu.body(), props.body, [
              ['auto', LL.menu.auto()], ['torso', LL.menu.bodyTorso()], ['full', LL.menu.bodyFull()],
            ], props.onBodyChange)}
            {choiceRow(LL.menu.shadows(), props.shadows, [
              ['auto', LL.menu.auto()], ['on', LL.menu.on()], ['off', LL.menu.off()],
            ], props.onShadowsChange)}
            {choiceRow(LL.menu.floor(), props.floor, [
              ['auto', LL.menu.auto()], ['on', LL.menu.on()], ['off', LL.menu.off()],
            ], props.onFloorChange)}
            {choiceRow(LL.menu.stage(), props.stage, [
              ['plain', LL.menu.stagePlain()], ['studio', LL.menu.stageStudio()], ['night', LL.menu.stageNight()],
              ['hall', LL.menu.stageHall()], ['theatre', LL.menu.stageTheatre()], ['park', LL.menu.stagePark()],
            ], props.onStageChange)}
          </div>
        ))}
      </div>
    ),
    view: () => (
      <div key="view">
        {popover(LL.quickbar.view(), <IconVideo size={18} />, (
          <div className="w-72 space-y-2">
            {choiceRow(LL.menu.mode(), props.is3D ? '3d' : '2d', [
              ['2d', LL.menu.mode2D()], ['3d', LL.menu.mode3D()],
            ], v => { if ((v === '3d') !== props.is3D) props.onToggleMode(); })}
            <div className="grid grid-cols-3 gap-1">
              {CAMERA_KEYS.map((key, i) => {
                const id = `camera${String(i + 1)}` as CommandId;
                return (
                  <button key={key} type="button" className={choiceButton(false)} title={tip(id)} onClick={() => { run(id); }}>
                    {LL.camera[key]()}
                  </button>
                );
              })}
            </div>
            <div className="flex gap-1">
              {([['zoomOut', IconZoomOut], ['zoomIn', IconZoomIn], ['zoomReset', IconZoomReset]] as const).map(([id, Icon]) => (
                <button key={id} type="button" className={choiceButton(false)} aria-label={LL.commands[id]()} title={tip(id)}
                  onClick={() => { run(id); }}>
                  <Icon size={16} />
                </button>
              ))}
            </div>
            {choiceRow(LL.camera.motion(), props.camera, CAMERA_MOTIONS.map(m => [m, cameraMotionName(LL, m)] as [CameraMotion, string]),
              props.onCameraChange)}
            <WithFollows count={props.jugglerCount}>
              {choices => choiceRow(LL.camera.follow(), props.follow,
                choices.map(f => [f, followName(LL, f)] as [FollowSetting, string]), props.onFollowChange)}
            </WithFollows>
          </div>
        ))}
      </div>
    ),
    mode: () => {
      const name = props.is3D ? LL.menu.mode3D() : LL.menu.mode2D();
      return (
        <Tip key="mode" text={`${LL.menu.mode()}: ${name}`}>
          <button type="button" className={barButton()} aria-label={`${LL.menu.mode()}: ${name}`} onClick={props.onToggleMode}>
            <span className="font-mono text-xs">{name}</span>
          </button>
        </Tip>
      );
    },
    engine: () => {
      const name = props.engine?.juggleSaver ? LL.menu.engineJuggleSaver() : LL.menu.engineJuggleMaster();
      const switchable = props.engine?.switchable ?? false;
      return (
        <Tip key="engine" text={`${LL.menu.engine()}: ${switchable ? name : LL.menu.engineOnly({ name })}`}>
          <button type="button" className={barButton()} aria-label={`${LL.menu.engine()}: ${name}`}
            disabled={!switchable} onClick={props.onSwitchEngine}>
            <span className="font-mono text-xs">{props.engine?.juggleSaver ? 'JS' : 'JM'}</span>
          </button>
        </Tip>
      );
    },
    info: () => button('info', <IconInfoCircle size={18} />),
    share: () => button('share', <IconShare2 size={18} />),
    randomize: () => button('randomize', <IconArrowsShuffle size={18} />, {
      on: props.randomizing, disabled: !props.canRandomize, label: LL.quickbar.randomize(),
      onClick: () => { props.onRandomizeChange(!props.randomizing); },
    }),
    pause: () => button('pause', paused ? <IconPlayerPlay size={18} /> : <IconPlayerPause size={18} />, { on: paused }),
    diagram: () => button('nextDiagram', <IconTimeline size={18} />, { on: props.diagramOn }),
    siteswap: () => button('siteswapOverlay', <IconKeyboard size={18} />, { on: props.showSiteswap }),
    editor: () => button('passingEditor', <IconTable size={18} />, { on: props.editorOpen }),
    trails: () => (
      <Tip key="trails" text={`${LL.menu.trails()}: ${trailsLabel[props.trails]}`}>
        <button type="button" className={barButton(props.trails !== 'off')} aria-label={LL.menu.trails()}
          aria-pressed={props.trails !== 'off'} onClick={() => { props.onTrailsChange(NEXT_TRAILS[props.trails]); }}>
          <IconRoute size={18} />
        </button>
      </Tip>
    ),
    fullScreen: () => button('fullScreen', <IconMaximize size={18} />),
    help: () => button('help', <IconHelpCircle size={18} />),
  };

  const controlLabel: Record<QuickControl, string> = {
    category: LL.quickbar.category(), pattern: LL.quickbar.pattern(), speed: LL.quickbar.speed(),
    objects: LL.quickbar.objects(), scene: LL.quickbar.scene(), view: LL.quickbar.view(), mode: LL.menu.mode(), engine: LL.menu.engine(), info: LL.commands.info(), share: LL.commands.share(),
    randomize: LL.quickbar.randomize(), pause: LL.commands.pause(), diagram: LL.commands.nextDiagram(),
    siteswap: LL.commands.siteswapOverlay(), editor: LL.commands.passingEditor(), trails: LL.menu.trails(), fullScreen: LL.commands.fullScreen(), help: LL.commands.help(),
  };

  // The pinned controls that fit beside More, in order; the others go under it
  const shown: QuickControl[] = [];
  let left = room - 2 * PADDING - BUTTON_WIDTH;
  for (const c of QUICK_CONTROLS.filter(q => pinned.includes(q))) {
    left -= widthOf(c) + GAP;
    if (left < 0) break;
    shown.push(c);
  }
  const rest = QUICK_CONTROLS.filter(c => !shown.includes(c));
  const togglePinned = (c: QuickControl) => {
    onPinnedChange(QUICK_CONTROLS.filter(q => (q === c ? !pinned.includes(c) : pinned.includes(q))));
  };

  return (
    <div
      ref={outer}
      className="fades-when-idle fixed sm:absolute left-0 right-0 flex flex-col items-center gap-1 pl-[56px] pr-[6px] sm:px-0"
      style={{ bottom: 'calc(6px + env(safe-area-inset-bottom, 0px))', pointerEvents: 'none' }}
    >
      {props.hint && (
        <div className="rounded px-2 py-0.5 text-xs text-white" style={{ backgroundColor: 'rgba(0, 0, 0, 0.45)' }}>
          {props.hint}
        </div>
      )}
      {paused && (
        <div
          className="flex max-w-full items-center gap-0.5 rounded p-[3px]"
          style={{ backgroundColor: 'rgba(0, 0, 0, 0.45)', pointerEvents: 'auto' }}
          onPointerDown={e => { e.stopPropagation(); }}
        >
          <span className="px-1.5 text-xs text-white/70">{LL.quickbar.paused()}</span>
          {stepButton('pause', <IconPlayerPlay size={16} />, LL.quickbar.play())}
          {stepButton('nextThrow', <IconPlayerTrackNext size={16} />, LL.commands.nextThrow())}
          {stepButton('nextFrame', <IconChevronRightPipe size={16} />, LL.commands.nextFrame())}
        </div>
      )}
      <div
        className="flex max-w-full items-center gap-0.5 rounded p-[3px]"
        style={{ backgroundColor: 'rgba(0, 0, 0, 0.45)', pointerEvents: 'auto' }}
        onPointerDown={e => { e.stopPropagation(); }}
      >
        {shown.map(c => controls[c]())}
        <Tip text={LL.quickbar.more()}>
          <Popover onOpenChange={open => { if (!open) setEditing(false); }}>
            <PopoverTrigger className={barButton()} aria-label={LL.quickbar.more()}>
              <IconDots size={18} />
            </PopoverTrigger>
            <PopoverContent side="top" sideOffset={8} align="end" className="w-64 rounded-md">
              {editing ? (
                <div className="space-y-1">
                  <p className="text-xs text-muted-foreground">{LL.quickbar.editHint()}</p>
                  {QUICK_CONTROLS.map(c => (
                    <label key={c} className="flex items-center gap-2 py-0.5 text-sm">
                      <input type="checkbox" checked={pinned.includes(c)} onChange={() => { togglePinned(c); }} />
                      {controlLabel[c]}
                    </label>
                  ))}
                  <button type="button" className={choiceButton(true)} onClick={() => { setEditing(false); }}>
                    {LL.quickbar.done()}
                  </button>
                </div>
              ) : (
                <div className="space-y-2">
                  {rest.length > 0 && (
                    <div className="flex flex-wrap gap-1 rounded bg-black/75 p-1">
                      {rest.map(c => controls[c]())}
                    </div>
                  )}
                  <button type="button" className={choiceButton(false)} onClick={() => { setEditing(true); }}>
                    {LL.quickbar.edit()}
                  </button>
                </div>
              )}
            </PopoverContent>
          </Popover>
        </Tip>
      </div>
    </div>
  );
};
