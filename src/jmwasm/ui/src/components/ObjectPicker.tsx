import { Button } from '@/components/ui/button';
import { Tip } from '@/components/Tip';
import { ObjectType } from '@/constants/jmlib';
import { useI18nContext } from '@/i18n/i18n-react';
import { CLUB_DECORATIONS, KIND_ICONS, OBJECT_KINDS, decorationName, kindName, lookName, objectKind } from '@/lib/objects';
import { cn } from '@/lib/utils';

interface ObjectPickerProps {
  type: number;
  /** The kinds offered, in order; DEFAULT is the site's own objects */
  kinds: number[];
  onChoose: (type: number) => void;
  /** How clubs are decorated (ClubDecoration), offered with the club styles */
  decoration?: number;
  onDecoration?: (decoration: number) => void;
  disabled?: boolean;
  /** The looks above the kinds, so the kind is chosen nearest a bar below */
  looksFirst?: boolean;
}

/** The kinds of object as icons, and the chosen kind's looks under them (Random last); for clubs, their styles
 * and then their decorations */
export const ObjectPicker = ({ type, kinds, onChoose, decoration, onDecoration, disabled = false, looksFirst = false }: ObjectPickerProps) => {
  const { LL } = useI18nContext();
  const kind = objectKind(type);
  const looks = OBJECT_KINDS.find(k => k.kind === kind)?.looks ?? [];
  const heading = kind === ObjectType.BALL ? LL.menu.objectLookBalls() : kind === ObjectType.CLUB ? LL.menu.objectLookClubs()
    : LL.menu.objectLookRings();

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

  const lookRow = looks.length > 0 && grid('looks', heading, looks, type, look => lookName(LL, look), onChoose);
  const decorationRow = kind === ObjectType.CLUB && onDecoration
    && grid('decorations', LL.menu.objectDecoration(), CLUB_DECORATIONS, decoration, d => decorationName(LL, d), onDecoration);

  const rows = [kindRow, lookRow, decorationRow];
  return <div className="space-y-2">{looksFirst ? rows.reverse() : rows}</div>;
};
