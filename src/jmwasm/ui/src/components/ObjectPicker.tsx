import { Button } from '@/components/ui/button';
import { Tip } from '@/components/Tip';
import { ObjectType } from '@/constants/jmlib';
import { useI18nContext } from '@/i18n/i18n-react';
import { CLUB_DECORATIONS, KIND_ICONS, KIND_STYLES, decorationName, kindName, objectKind, styleHeading, styleName } from '@/lib/objects';
import { cn } from '@/lib/utils';

interface ObjectPickerProps {
  type: number;
  /** The kinds offered, in order; DEFAULT is the site's own objects */
  kinds: number[];
  onChoose: (type: number) => void;
  /** The kinds juggled now, whose styles it offers while the site's own objects are chosen */
  juggled: number[];
  /** Each kind's style (jm_set_object_style), by kind */
  styles: Record<number, number>;
  onStyle: (kind: number, style: number) => void;
  /** How clubs are decorated (ClubDecoration), offered with the club styles */
  decoration?: number;
  onDecoration?: (decoration: number) => void;
  disabled?: boolean;
  /** The styles above the kinds, so the kind is chosen nearest a bar below */
  stylesFirst?: boolean;
}

/** The kinds of object as icons, and under them the styles of the kinds juggled (Random last); for clubs, then
 * their decorations */
export const ObjectPicker = ({ type, kinds, onChoose, juggled, styles, onStyle, decoration, onDecoration, disabled = false, stylesFirst = false }: ObjectPickerProps) => {
  const { LL } = useI18nContext();
  const kind = objectKind(type);
  const styled = kind === ObjectType.DEFAULT ? juggled : [kind];

  const kindRow = (
    <div key="kinds" className="flex gap-1">
      {kinds.map(k => {
        const Icon = KIND_ICONS[k];
        const label = kindName(LL, k);
        return (
          <Tip key={k} text={label} className="min-w-0 flex-1">
            <Button
              size="sm"
              variant={kind === k ? 'default' : 'outline'}
              className="h-12 w-full min-w-0 px-1 text-xs"
              disabled={disabled}
              aria-label={label}
              aria-pressed={kind === k}
              onClick={() => { onChoose(k); }}
            >
              <Icon className="size-9" />
            </Button>
          </Tip>
        );
      })}
    </div>
  );

  const grid = (key: string, title: string, items: readonly number[], chosen: number | undefined,
    name: (item: number) => string, onPick: (item: number) => void) => (
    <div key={key} className="space-y-1">
      <div className="text-xs font-medium text-muted-foreground">{title}</div>
      <div className="grid grid-cols-3 gap-1">
        {items.map(item => (
          <button
            key={item}
            type="button"
            disabled={disabled}
            aria-pressed={chosen === item}
            className={cn(
              'flex h-8 min-w-0 items-center justify-center truncate rounded-md border px-1 text-xs disabled:opacity-50',
              chosen === item ? 'border-primary bg-primary text-primary-foreground' : 'border-input hover:bg-muted',
            )}
            onClick={() => { onPick(item); }}
          >
            {name(item)}
          </button>
        ))}
      </div>
    </div>
  );

  const styleRows = styled.flatMap(k => [
    grid(`styles-${String(k)}`, styleHeading(LL, k), KIND_STYLES[k] ?? [], styles[k], s => styleName(LL, k, s),
      s => { onStyle(k, s); }),
    ...(k === ObjectType.CLUB && onDecoration
      ? [grid('decorations', LL.menu.objectDecoration(), CLUB_DECORATIONS, decoration, d => decorationName(LL, d), onDecoration)]
      : []),
  ]);

  const rows = [kindRow, ...styleRows];
  return <div className="space-y-2">{stylesFirst ? rows.reverse() : rows}</div>;
};
