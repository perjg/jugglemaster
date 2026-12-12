import { useEffect, useRef, type ReactNode } from 'react';
import { IconChevronDown, IconChevronRight, IconMinus, IconPlus, IconStar, IconStarFilled } from '@tabler/icons-react';
import { Button } from '@/components/ui/button';
import { Switch } from '@/components/ui/switch';
import { ChoiceHints, InfoTip } from '@/components/InfoTip';
import { cn } from '@/lib/utils';
import { useI18nContext } from '@/i18n/i18n-react';
import type { Generator } from '@/hooks/useGenerator';
import { GENERATOR_RANGES, type GeneratorBounce, type GeneratorKind, type GeneratorOptions } from '@/lib/generator';

interface GeneratorSectionProps {
  generator: Generator;
  /** The site being juggled when it is not a library pattern */
  playing: string | null;
  onPlay: (site: string) => void;
  /** The sites starred among the recent siteswaps */
  favorites: Set<string>;
  onToggleFavorite: (site: string) => void;
  disabled: boolean;
}

/** Lists the patterns for a number of objects, a period and a highest throw; choosing one plays it, and the star
 * makes it a favourite among the recent siteswaps */
export const GeneratorSection = ({ generator, playing, onPlay, favorites, onToggleFavorite, disabled }: GeneratorSectionProps) => {
  const { LL } = useI18nContext();
  const { options, setOptions, result, open, setOpen } = generator;
  const list = useRef<HTMLDivElement>(null);
  const playingRow = useRef<HTMLButtonElement>(null);

  // the playing row in view within the list, leaving the menu where it is
  useEffect(() => {
    const box = list.current;
    const row = playingRow.current;
    if (!box || !row) return;
    const top = row.offsetTop;
    if (top < box.scrollTop) box.scrollTop = top;
    else if (top + row.offsetHeight > box.scrollTop + box.clientHeight) {
      box.scrollTop = top + row.offsetHeight - box.clientHeight;
    }
  }, [playing, open, result]);

  const choices = <T extends string>(label: string, value: T, items: { value: T; label: string; hint?: string }[],
    onChange: (v: T) => void, rowDisabled = false) => (
    <div className="space-y-1">
      <div className="flex items-center gap-1.5">
        <span className="text-xs text-muted-foreground">{label}</span>
        {items.some(item => item.hint) && <InfoTip name={label}><ChoiceHints choices={items} /></InfoTip>}
      </div>
      <div className="flex gap-1">
        {items.map(item => (
          <Button
            key={item.value}
            size="xs"
            variant={value === item.value ? 'default' : 'outline'}
            className="min-w-0 flex-1"
            aria-pressed={value === item.value}
            disabled={disabled || rowDisabled}
            onClick={() => { onChange(item.value); }}
          >
            {item.label}
          </Button>
        ))}
      </div>
    </div>
  );

  const stepper = (key: 'objects' | 'period' | 'maxThrow', label: string) => {
    const { min, max } = GENERATOR_RANGES[key];
    const value = options[key];
    return (
      <div className="flex items-center justify-between gap-2">
        <span className="text-sm">{label}</span>
        <div className="flex items-center gap-1">
          <Button size="icon-xs" variant="outline" aria-label={LL.generator.less({ name: label })}
            disabled={disabled || value <= min} onClick={() => { setOptions({ [key]: value - 1 }); }}>
            <IconMinus />
          </Button>
          <span className="w-6 text-center font-mono text-sm tabular-nums">{value}</span>
          <Button size="icon-xs" variant="outline" aria-label={LL.generator.more({ name: label })}
            disabled={disabled || value >= max} onClick={() => { setOptions({ [key]: value + 1 }); }}>
            <IconPlus />
          </Button>
        </div>
      </div>
    );
  };

  const toggle = (key: 'prime' | 'ground' | 'no0' | 'no2', label: string, hint?: ReactNode) => (
    <div className="flex items-center justify-between gap-2">
      <div className="flex items-center gap-1.5">
        <label htmlFor={`generator-${key}`} className="text-sm">{label}</label>
        {hint && <InfoTip name={label}>{hint}</InfoTip>}
      </div>
      <Switch id={`generator-${key}`} checked={options[key]} disabled={disabled}
        onCheckedChange={(on: boolean) => { setOptions({ [key]: on } as Partial<GeneratorOptions>); }} />
    </div>
  );

  const count = result.patterns.length;
  return (
    <div className="space-y-3">
      <button
        type="button"
        className="flex w-full items-center gap-1 text-sm font-medium"
        aria-expanded={open}
        onClick={() => { setOpen(!open); }}
      >
        {open ? <IconChevronDown className="size-4" /> : <IconChevronRight className="size-4" />}
        {LL.generator.title()}
      </button>
      {open && (
        <div className="space-y-3" data-testid="generator">
          {choices<GeneratorKind>(LL.generator.kind(), options.kind, [
            { value: 'async', label: LL.generator.async() },
            { value: 'sync', label: LL.generator.sync() },
            { value: 'passing', label: LL.generator.passing() },
          ], kind => { setOptions({ kind }); })}
          <div className="space-y-1.5">
            {stepper('objects', LL.generator.objects())}
            {stepper('period', LL.generator.period())}
            {stepper('maxThrow', LL.generator.maxThrow())}
          </div>
          {choices<'off' | 'two'>(LL.generator.multiplex(), options.multiplex ? 'two' : 'off', [
            { value: 'off', label: LL.generator.off() },
            { value: 'two', label: LL.generator.multiplexTwo() },
          ], v => { setOptions({ multiplex: v === 'two' }); })}
          {choices<GeneratorBounce>(LL.generator.bounce(), options.multiplex ? 'off' : options.bounce, [
            { value: 'off', label: LL.generator.off() },
            { value: 'lift', label: LL.generator.lift(), hint: LL.generator.bounceHint() },
            { value: 'force', label: LL.generator.force(), hint: LL.generator.bounceHint() },
          ], bounce => { setOptions({ bounce }); }, options.multiplex)}
          <div className="space-y-1.5">
            {toggle('prime', LL.generator.prime(), LL.generator.primeHint())}
            {toggle('ground', LL.generator.ground(), (
              <>
                <p>{LL.generator.groundHint()}</p>
                <p><span className="font-medium">{LL.generator.excited()}:</span> {LL.generator.excitedHint()}</p>
              </>
            ))}
            {toggle('no0', LL.generator.no0())}
            {toggle('no2', LL.generator.no2())}
          </div>
          <div className="space-y-1">
            <p className="text-xs text-muted-foreground" aria-live="polite">
              {count === 0 ? (result.more ? LL.generator.timedOut() : LL.generator.none())
                : result.more ? LL.generator.first({ count }) : LL.generator.count({ count })}
            </p>
            {count > 0 && (
              <div ref={list} className="relative max-h-72 space-y-0.5 overflow-y-auto">
                {result.patterns.map(p => {
                  const current = p.site === playing;
                  const favorite = favorites.has(p.site);
                  return (
                    <div key={p.site} className="flex items-center gap-0.5">
                      <button
                        ref={current ? playingRow : undefined}
                        type="button"
                        aria-current={current || undefined}
                        disabled={disabled}
                        onClick={() => { onPlay(p.site); }}
                        className={cn(
                          'flex min-w-0 flex-1 items-center gap-2 rounded-sm px-2 py-1 text-left text-sm hover:bg-muted disabled:opacity-50',
                          current && 'bg-accent font-medium',
                        )}
                      >
                        <span className="min-w-0 flex-1 truncate font-mono">{p.site}</span>
                        {!p.ground && (
                          <span className="shrink-0 text-xs text-muted-foreground">
                            {LL.generator.excited()}
                          </span>
                        )}
                      </button>
                      <button
                        type="button"
                        onClick={() => { onToggleFavorite(p.site); }}
                        disabled={disabled}
                        className="shrink-0 rounded p-1 text-muted-foreground hover:bg-accent disabled:cursor-not-allowed disabled:opacity-50"
                        aria-label={favorite ? 'Unfavorite' : 'Favorite'}
                        aria-pressed={favorite}
                      >
                        {favorite
                          ? <IconStarFilled className="h-3.5 w-3.5 text-yellow-500" />
                          : <IconStar className="h-3.5 w-3.5" />}
                      </button>
                    </div>
                  );
                })}
              </div>
            )}
          </div>
        </div>
      )}
    </div>
  );
};
