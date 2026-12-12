import { useState, type ReactNode } from 'react';
import {
  IconArrowsShuffle, IconChevronLeft, IconChevronRight, IconChevronsLeft, IconChevronsRight, IconDots,
  IconHelpCircle, IconInfoCircle, IconKeyboard, IconMaximize, IconPlayerPause, IconPlayerPlay, IconRotate360, IconRoute,
  IconShare2, IconTable, IconTimeline, IconVideo, IconZoomIn, IconZoomOut, IconZoomReset,
} from '@tabler/icons-react';
import { Popover, PopoverContent, PopoverTrigger } from './ui/popover';
import { Slider } from './ui/slider';
import { IconBallSegmented, IconClub, IconFish, IconRing } from './ObjectIcons';
import { useI18nContext } from '../i18n/i18n-react';
import { ObjectType } from '../constants/jmlib';
import {
  CAMERA_KEYS, QUICK_CONTROLS, SPEED_CHOICES, SPEED_STEPS, keyLabel, speedLabel, type CommandId, type QuickControl,
} from '@/lib/commands';
import type { EngineState, ObjectChoices } from './Menu';
import type { TrailsSetting } from '@/hooks/useUrlParams';

interface QuickBarProps {
  pinned: QuickControl[];
  onPinnedChange: (pinned: QuickControl[]) => void;
  run: (id: CommandId) => void;
  /** Speed as a multiple of the base speed */
  speed: number;
  onSpeed: (multiple: number) => void;
  objects: ObjectChoices | null;
  onObject: (type: number) => void;
  canStep: boolean;
  paused: boolean;
  autoRotate: boolean;
  randomizing: boolean;
  canRandomize: boolean;
  showSiteswap: boolean;
  diagramOn: boolean;
  editorOpen: boolean;
  engine: EngineState | null;
  onSwitchEngine: () => void;
  trails: TrailsSetting;
  onTrailsChange: (trails: TrailsSetting) => void;
  /** A line above the bar, such as where the shortcuts are */
  hint?: string;
}

const OBJECT_ICONS: Record<number, ((p: { className?: string }) => ReactNode) | undefined> = {
  [ObjectType.BALL]: IconBallSegmented,
  [ObjectType.CLUB]: IconClub,
  [ObjectType.RING]: IconRing,
  [ObjectType.FISH]: IconFish,
};

const NEXT_TRAILS: Record<TrailsSetting, TrailsSetting> = { off: 'air', air: 'full', full: 'off' };

const barButton = (on = false) =>
  `flex h-8 min-w-8 items-center justify-center gap-1 rounded-[3px] px-1.5 text-white disabled:opacity-35 ` +
  `hover:bg-white/15 ${on ? 'bg-purple-600/85 hover:bg-purple-600' : ''}`;

const choiceButton = (on: boolean) =>
  `flex h-8 min-w-0 flex-1 items-center justify-center rounded-md border px-2 text-xs ` +
  (on ? 'border-primary bg-primary text-primary-foreground' : 'border-input hover:bg-muted');

/** A label over a control while the pointer rests on it (not while its popover is open) */
const Tip = ({ text, children }: { text: string; children: ReactNode }) => (
  <span className="group relative flex">
    {children}
    <span
      role="tooltip"
      className="pointer-events-none absolute bottom-full left-1/2 z-10 mb-1.5 -translate-x-1/2 whitespace-nowrap rounded bg-black/85 px-1.5 py-0.5 text-[11px] text-white opacity-0 transition-opacity group-hover:opacity-100 group-hover:delay-300 group-has-[[data-popup-open]]:hidden"
    >
      {text}
    </span>
  </span>
);

/** The controls along the bottom of the stage, the rest of them under More, each with its shortcut */
export const QuickBar = (props: QuickBarProps) => {
  const { LL } = useI18nContext();
  const { pinned, onPinnedChange, run, speed, onSpeed, objects, onObject, canStep, paused } = props;
  const [editing, setEditing] = useState(false);
  const tip = (id: CommandId) => `${LL.commands[id]()} (${keyLabel(id, LL.quickbar.space())})`;

  const button = (id: CommandId, icon: ReactNode, opts: { on?: boolean; disabled?: boolean } = {}) => (
    <Tip key={id} text={tip(id)}>
      <button
        type="button"
        className={barButton(opts.on)}
        aria-label={LL.commands[id]()}
        aria-pressed={opts.on}
        disabled={opts.disabled}
        onClick={() => { run(id); }}
      >
        {icon}
      </button>
    </Tip>
  );

  const objectIcon = (type: number, className: string) => {
    const Icon = OBJECT_ICONS[type];
    return Icon ? <Icon className={className} /> : <span className="text-xs">{LL.menu.objectDefault()}</span>;
  };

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

  const trailsLabel: Record<TrailsSetting, string> = {
    off: LL.menu.off(), air: LL.menu.trailsAir(), full: LL.menu.trailsFull(),
  };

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
          <div className="flex gap-1">
            {objects?.choices.map(type => (
              <button key={type} type="button" className={`${choiceButton(objects.type === type)} h-12 w-12 flex-none`}
                onClick={() => { onObject(type); }}>
                {objectIcon(type, 'size-9')}
              </button>
            ))}
          </div>
        ), `${LL.quickbar.objects()} (${keyLabel('nextObject', '')})`)}
      </div>
    ),
    view: () => (
      <div key="view">
        {popover(LL.quickbar.view(), <IconVideo size={18} />, (
          <div className="space-y-2">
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
              <button type="button" className={choiceButton(props.autoRotate)} aria-label={LL.commands.autoRotate()}
                aria-pressed={props.autoRotate} title={tip('autoRotate')} onClick={() => { run('autoRotate'); }}>
                <IconRotate360 size={16} />
              </button>
            </div>
          </div>
        ))}
      </div>
    ),
    engine: () => {
      const name = props.engine?.juggleSaver ? LL.menu.engineJuggleSaver() : LL.menu.engineJuggleMaster();
      const switchable = props.engine?.switchable ?? false;
      return (
        <Tip key="engine" text={`${LL.menu.engine()}: ${name}${switchable ? '' : ` (${LL.menu.engineFixed()})`}`}>
          <button type="button" className={barButton()} aria-label={`${LL.menu.engine()}: ${name}`}
            disabled={!switchable} onClick={props.onSwitchEngine}>
            <span className="font-mono text-xs">{props.engine?.juggleSaver ? 'JS' : 'JM'}</span>
          </button>
        </Tip>
      );
    },
    info: () => button('info', <IconInfoCircle size={18} />),
    share: () => button('share', <IconShare2 size={18} />),
    randomize: () => button('randomize', <IconArrowsShuffle size={18} />, { on: props.randomizing, disabled: !props.canRandomize }),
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
    objects: LL.quickbar.objects(), view: LL.quickbar.view(), engine: LL.menu.engine(), info: LL.commands.info(), share: LL.commands.share(),
    randomize: LL.commands.randomize(), pause: LL.commands.pause(), diagram: LL.commands.nextDiagram(),
    siteswap: LL.commands.siteswapOverlay(), editor: LL.commands.passingEditor(), trails: LL.menu.trails(), fullScreen: LL.commands.fullScreen(), help: LL.commands.help(),
  };

  const rest = QUICK_CONTROLS.filter(c => !pinned.includes(c));
  const togglePinned = (c: QuickControl) => {
    onPinnedChange(QUICK_CONTROLS.filter(q => (q === c ? !pinned.includes(c) : pinned.includes(q))));
  };

  return (
    <div
      className="fades-when-idle fixed sm:absolute left-0 right-0 flex flex-col items-center gap-1 pl-[56px] pr-[6px] sm:px-0"
      style={{ bottom: 'calc(6px + env(safe-area-inset-bottom, 0px))', pointerEvents: 'none' }}
    >
      {props.hint && (
        <div className="rounded px-2 py-0.5 text-xs text-white" style={{ backgroundColor: 'rgba(0, 0, 0, 0.45)' }}>
          {props.hint}
        </div>
      )}
      <div
        className="flex max-w-full items-center gap-0.5 rounded p-[3px]"
        style={{ backgroundColor: 'rgba(0, 0, 0, 0.45)', pointerEvents: 'auto' }}
        onPointerDown={e => { e.stopPropagation(); }}
      >
        {QUICK_CONTROLS.filter(c => pinned.includes(c)).map(c => controls[c]())}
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
