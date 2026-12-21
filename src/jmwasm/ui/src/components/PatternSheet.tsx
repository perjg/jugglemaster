import { useEffect, useRef, useState, type ReactNode } from 'react';
import { createPortal } from 'react-dom';
import { Dialog } from '@base-ui/react/dialog';
import { IconCheck, IconCopy, IconPrinter, IconX } from '@tabler/icons-react';
import { Button } from './ui/button';
import { CausalDiagramSvg, type CausalColors } from './CausalDiagramSvg';
import { useI18nContext } from '../i18n/i18n-react';
import type { TranslationFunctions } from '../i18n/i18n-types';
import {
  beatText, jugglerLetter, usedMarks, usedWords, type PatternSheet as Sheet, type SheetBeat, type SheetSource,
  type SheetThrow,
} from '@/lib/diagram/sheet';

const COLORS: Omit<CausalColors, 'jugglers'> = { ink: '#000', rule: '#bbb', self: '#555', pass: '#0369a1' };

/** Who throws first: "A starts with the right hand", or for one juggler "Start with the right hand" */
const startText = (LL: TranslationFunctions, sheet: Sheet) => {
  const hands = (first: number) =>
    first === 3 ? LL.sheet.bothHands() : first === 2 ? LL.sheet.leftHand() : LL.sheet.rightHand();
  if (sheet.jugglers === 1) return LL.sheet.startSolo({ hand: hands(sheet.rows[0].first) });
  const groups = new Map<number, string[]>();
  sheet.rows.forEach((row, j) => {
    if (row.first) groups.set(row.first, [...(groups.get(row.first) ?? []), jugglerLetter(j)]);
  });
  return [...groups].map(([first, who]) => {
    const names = who.length === 1 ? who[0] : LL.sheet.and({ list: who.slice(0, -1).join(', '), last: who[who.length - 1] });
    return who.length === 1 ? LL.sheet.startsOne({ who: names, hand: hands(first) })
      : LL.sheet.startsMany({ who: names, hand: hands(first) });
  }).join('. ');
};

const throwNode = (t: SheetThrow) => (
  <>
    {t.value}{t.pass && 'p'}
    {(t.to || t.mark) && <sub className="text-[0.75em]">{t.to}{t.mark}</sub>}
  </>
);

const handNode = (hand: SheetThrow[]): ReactNode =>
  hand.length === 0 ? '0' : hand.length === 1 ? throwNode(hand[0]) : (
    <>[{hand.map((t, i) => <span key={i}>{i > 0 && '/'}{throwNode(t)}</span>)}]</>
  );

const beatNode = (beat: SheetBeat): ReactNode =>
  beat.length === 1 ? handNode(beat[0]) : (
    <>({beat.map((h, i) => <span key={i}>{i > 0 && ','}{handNode(h)}</span>)})</>
  );

interface SheetBodyProps {
  source: SheetSource;
  print: boolean;
}

/** The sheet's contents: on screen in the dialog, and on paper */
const SheetBody = ({ source, print }: SheetBodyProps) => {
  const { LL } = useI18nContext();
  const { sheet, diagram } = source;
  const passing = sheet.jugglers > 1;
  const words = passing ? usedWords(sheet) : [];
  const marks = usedMarks(sheet);
  const muted = print ? 'text-neutral-600' : 'text-muted-foreground';
  const size = print ? 'text-sm' : 'text-xs';
  const facts = [
    LL.sheet.objects({ count: sheet.objects }),
    ...(passing ? [LL.sheet.jugglers({ count: sheet.jugglers })] : []),
    LL.sheet.period({ count: sheet.period }),
  ].join(' · ');
  const colors: CausalColors = {
    ...COLORS,
    jugglers: source.jugglerColors.map(c => (print ? COLORS.ink : c || COLORS.ink)),
  };
  return (
    <div className="flex flex-col gap-3">
      <div className="flex items-start gap-4">
        <div className="min-w-0 flex-1">
          <h2 className={print ? 'text-xl font-semibold' : 'text-base font-semibold'}>{source.name}</h2>
          {source.site !== source.name && <p className="break-all font-mono text-xs">{source.site}</p>}
          <p className={`${size} ${muted}`}>{facts}</p>
          <p className={size}>{startText(LL, sheet)}</p>
        </div>
        {print && source.qrDataUrl !== '' && (
          <figure className="flex shrink-0 flex-col items-center gap-1">
            <img src={source.qrDataUrl} alt="" className="size-28" />
            <figcaption className="text-[10px] text-neutral-600">{LL.share.scanHint()}</figcaption>
          </figure>
        )}
      </div>

      <div className="overflow-x-auto">
        <table className={`font-mono ${size}`}>
          <thead>
            <tr className={`text-left ${muted}`}>
              {passing && <th className="pr-3 font-normal" />}
              <th className="pr-4 font-normal">{LL.sheet.start()}</th>
              <th className="pr-4 font-normal">{LL.sheet.throws()}</th>
              {passing && <th className="font-normal">{LL.sheet.words()}</th>}
            </tr>
          </thead>
          <tbody>
            {sheet.rows.map((row, j) => (
              <tr key={j} className="align-baseline">
                {passing && (
                  <th className="pr-3 text-left font-semibold" style={{ color: colors.jugglers[j] }}>{jugglerLetter(j)}</th>
                )}
                <td className="whitespace-nowrap pr-4">{row.start[0]}|{row.start[1]}</td>
                <td className="pr-4">
                  <span className="flex flex-wrap gap-x-3">
                    {row.beats.map((beat, k) => <span key={k} className="whitespace-nowrap">{beatNode(beat)}</span>)}
                  </span>
                </td>
                {passing && (
                  <td>
                    <span className="flex flex-wrap gap-x-3 font-sans">
                      {row.beats.map((beat, k) => (
                        <span key={k} className="whitespace-nowrap">{beatText(beat, t => t.word || t.value, '0')}</span>
                      ))}
                    </span>
                  </td>
                )}
              </tr>
            ))}
          </tbody>
        </table>
      </div>

      {(marks.length > 0 || words.length > 0) && (
        <dl className={`grid grid-cols-[auto_1fr] gap-x-3 ${size} ${muted}`}>
          {marks.map(m => (
            <span key={m} className="contents">
              <dt className="font-mono">{m}</dt><dd>{m === 'X' ? LL.sheet.crossing() : LL.sheet.straight()}</dd>
            </span>
          ))}
          {words.map(w => (
            <span key={w} className="contents">
              <dt>{w}</dt><dd>{LL.sheet.word[w]()}</dd>
            </span>
          ))}
        </dl>
      )}

      <CausalDiagramSvg diagram={diagram} width={print ? 680 : 640} colors={colors} />

      {print && <p className="break-all font-mono text-[10px] text-neutral-600">{source.url}</p>}
    </div>
  );
};

interface PatternSheetProps {
  source: SheetSource | null;
  onClose: () => void;
}

/** The pattern's start, throws, passing names and causal diagram, with its link and QR code; prints on paper */
export const PatternSheet = ({ source, onClose }: PatternSheetProps) => {
  const { LL } = useI18nContext();
  const [feedback, setFeedback] = useState<'site' | 'url' | 'error' | null>(null);
  const timer = useRef(0);
  useEffect(() => () => { clearTimeout(timer.current); }, []);

  const copy = async (key: 'site' | 'url') => {
    if (!source) return;
    try {
      await navigator.clipboard.writeText(key === 'site' ? source.notation : source.url);
      setFeedback(key);
    } catch {
      setFeedback('error');
    }
    clearTimeout(timer.current);
    timer.current = window.setTimeout(() => { setFeedback(null); }, 1500);
  };

  return (
    <Dialog.Root open={source !== null} onOpenChange={open => { if (!open) onClose(); }}>
      <Dialog.Portal>
        <Dialog.Backdrop className="fixed inset-0 z-50 bg-black/40 supports-backdrop-filter:backdrop-blur-xs" />
        <Dialog.Popup
          data-testid="pattern-sheet"
          className="bg-popover text-popover-foreground ring-foreground/10 fixed top-1/2 left-1/2 z-50 flex max-h-[calc(100dvh-2rem)] w-[calc(100vw-2rem)] max-w-2xl -translate-x-1/2 -translate-y-1/2 flex-col gap-3 overflow-y-auto rounded-lg p-4 shadow-lg ring-1"
          onPointerDown={e => { e.stopPropagation(); }}
        >
          <Dialog.Title className="sr-only">{LL.sheet.title()}</Dialog.Title>
          <Dialog.Close
            render={<Button variant="ghost" size="icon-sm" className="absolute top-3 right-3" aria-label={LL.sheet.close()} />}
          >
            <IconX />
          </Dialog.Close>
          {source && <SheetBody source={source} print={false} />}
          {source && (
            <div className="flex flex-wrap items-center gap-3 border-t pt-3">
              {source.qrDataUrl !== '' && (
                <img src={source.qrDataUrl} alt={LL.share.scanHint()} className="size-20 rounded-sm bg-white" />
              )}
              <p className="min-w-0 flex-1 break-all font-mono text-[10px] leading-tight text-muted-foreground">
                {source.url}
              </p>
              <div className="flex flex-wrap gap-2" aria-live="polite">
                {feedback === 'error' && <span role="alert">{LL.share.copyFailed()}</span>}
                {(['url', 'site'] as const).map(key => (
                  <Button key={key} size="sm" variant="outline" onClick={() => { void copy(key); }}>
                    {feedback === key ? <IconCheck size={14} /> : <IconCopy size={14} />}
                    {feedback === key ? LL.share.copied() : key === 'url' ? LL.share.copyLink() : LL.share.copySite()}
                  </Button>
                ))}
                <Button size="sm" onClick={() => { window.print(); }}>
                  <IconPrinter size={14} />
                  {LL.sheet.print()}
                </Button>
              </div>
            </div>
          )}
        </Dialog.Popup>
      </Dialog.Portal>
      {source && createPortal(
        <div className="pattern-sheet-print">
          <SheetBody source={source} print />
        </div>,
        document.body,
      )}
    </Dialog.Root>
  );
};
