import { useMemo, type ReactNode } from 'react';
import { Dialog } from '@base-ui/react/dialog';
import { IconX } from '@tabler/icons-react';
import { Button } from './ui/button';
import { useI18nContext } from '../i18n/i18n-react';
import { usePatternLibrary } from '@/hooks/usePatternLibrary';
import { categoryById, categoryLabel, findCurrent, DR_DEF, type CurrentPattern, type PatternLibrary } from '@/lib/patterns';
import { NORMAL_ROWS, styleBlock } from '@/lib/patterns/export';
import { currentEngine, currentStyle } from '@/lib/engine';
import { JugglingEngine } from '@/constants/jmlib';

interface PatternInfoProps {
  module: typeof Module | null;
  current: CurrentPattern;
  open: boolean;
  onOpenChange: (open: boolean) => void;
}

interface Details {
  name: string;
  category: string;
  credits: string[];
  engine: string;
  objects: number;
  jugglers: number;
  site: string;
  shown: string;
  juggled: string;
  style: string;
  styleRows: string[];
  ratios: { hr: number; dr: number } | null;
}

// What is being juggled, read from the engine when the dialog opens
const readDetails = (module: typeof Module, current: CurrentPattern, library: PatternLibrary | null): Details => {
  const pattern = library ? findCurrent(library, current) : null;
  const category = library && pattern ? categoryById(library, current.categoryId) : null;
  const engine = currentEngine(module);
  const style = currentStyle(module);
  // JuggleSaver places its own throws unless a style other than Normal is chosen
  const rows = style !== 'Normal' ? library?.styles[style] : engine === JugglingEngine.JUGGLEMASTER ? NORMAL_ROWS : undefined;
  const version = engine === JugglingEngine.JUGGLESAVER ? pattern?.js : pattern?.jm;
  return {
    name: current.name,
    category: category ? categoryLabel(category) : '',
    credits: pattern?.credits ?? [],
    engine: engine === JugglingEngine.JUGGLESAVER ? 'JuggleSaver' : 'JuggleMaster',
    objects: module.ccall('jm_get_object_count', 'number', ['string'], [current.site]) as number,
    jugglers: module._jm_get_juggler_count(),
    site: current.site,
    shown: module.ccall('jm_shown_site', 'string', ['string'], [current.site]) as string,
    juggled: module.ccall('jm_get_site', 'string', [], []) as string,
    style,
    styleRows: rows ? styleBlock(style, rows).slice(1) : [],
    ratios: version?.hr !== undefined ? { hr: version.hr, dr: 'dr' in version ? version.dr : DR_DEF } : null,
  };
};

const Row = ({ label, children }: { label: string; children: ReactNode }) => (
  <div className="space-y-0.5">
    <div className="text-xs font-medium text-muted-foreground">{label}</div>
    <div>{children}</div>
  </div>
);

const Code = ({ text }: { text: string }) => (
  <pre className="max-h-40 overflow-auto rounded-md bg-muted px-2 py-1 font-mono text-xs whitespace-pre-wrap break-all select-all">
    {text}
  </pre>
);

/** The details of the pattern being juggled: its site as written and as juggled, and its style */
export const PatternInfo = ({ module, current, open, onOpenChange }: PatternInfoProps) => {
  const { LL } = useI18nContext();
  const { library } = usePatternLibrary();
  const details = useMemo(
    () => (open && module ? readDetails(module, current, library) : null),
    [open, module, current, library],
  );

  return (
    <Dialog.Root open={details !== null} onOpenChange={onOpenChange}>
      <Dialog.Portal>
        <Dialog.Backdrop className="fixed inset-0 z-50 bg-black/40 supports-backdrop-filter:backdrop-blur-xs" />
        <Dialog.Popup
          data-testid="pattern-info"
          className="bg-popover text-popover-foreground ring-foreground/10 fixed top-1/2 left-1/2 z-50 flex max-h-[calc(100dvh-2rem)] w-[calc(100vw-2rem)] max-w-xl -translate-x-1/2 -translate-y-1/2 flex-col gap-3 overflow-y-auto rounded-lg p-4 text-sm shadow-lg ring-1"
          onPointerDown={e => { e.stopPropagation(); }}
        >
          <Dialog.Title className="pr-8 text-base font-medium">{details?.name}</Dialog.Title>
          <Dialog.Close
            render={<Button variant="ghost" size="icon-sm" className="absolute top-3 right-3" aria-label={LL.sheet.close()} />}
          >
            <IconX />
          </Dialog.Close>
          {details && (
            <>
              {details.category && <Row label={LL.info.category()}>{details.category}</Row>}
              {details.credits.length > 0 && <Row label={LL.info.credits()}>{details.credits.join(', ')}</Row>}
              <div className="flex flex-wrap gap-x-6 gap-y-3">
                <Row label={LL.info.engine()}>{details.engine}</Row>
                {details.objects > 0 && <Row label={LL.info.objects()}>{details.objects}</Row>}
                <Row label={LL.info.jugglers()}>{details.jugglers}</Row>
                {details.ratios && (
                  <Row label={LL.info.ratios()}>{`${String(details.ratios.hr)} / ${String(details.ratios.dr)}`}</Row>
                )}
              </div>
              <Row label={LL.info.site()}><Code text={details.site} /></Row>
              {details.shown !== details.site && <Row label={LL.info.shownSite()}><Code text={details.shown} /></Row>}
              {details.juggled !== details.site && details.juggled !== details.shown && (
                <Row label={LL.info.juggledSite()}><Code text={details.juggled} /></Row>
              )}
              <Row label={LL.info.style()}>{details.style}</Row>
              {details.styleRows.length > 0 && (
                <Row label={LL.info.styleData()}><Code text={details.styleRows.join('\n')} /></Row>
              )}
            </>
          )}
        </Dialog.Popup>
      </Dialog.Portal>
    </Dialog.Root>
  );
};
