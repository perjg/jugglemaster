import { useEffect, useMemo, useRef, useState, type KeyboardEvent, type ReactNode } from 'react';
import {
  IconArrowBackUp, IconArrowForwardUp, IconColumnInsertRight, IconColumnRemove, IconMinus, IconPlus, IconUserMinus,
  IconUserPlus, IconX,
} from '@tabler/icons-react';
import { cn } from '@/lib/utils';
import { useI18nContext } from '@/i18n/i18n-react';
import {
  BLANK_SITE, addJuggler, checkPassing, insertBeat, jugglerLetter, passingEditor, removeBeat, removeJuggler, setThrow,
  valueText, valueTo, isKnockOn, passType, type GridProblem, type PassType, type PassingGrid,
} from '@/lib/passingGrid';
import { cellLabel, makePassType, suggestFixes, type Fix } from '@/lib/passingFix';

const PLAY_DELAY_MS = 300;
const FIX_DELAY_MS = 250;
const COLORS = ['#f97316', '#38bdf8', '#a3e635', '#f472b6', '#facc15', '#a78bfa', '#2dd4bf', '#fb7185'];

interface PassingEditorProps {
  module: typeof Module;
  /** The pattern it opens on */
  initialSite: string;
  /** The pattern being juggled when it opens */
  playingSite: string;
  /** Plays a pattern the checks pass */
  onPlay: (site: string) => void;
  /** Set when the app asks it to close */
  closeRequest: number;
  /** Closes it; site is the pattern played last when it was edited, otherwise null */
  onClose: (site: string | null) => void;
}

interface Cell { j: number; k: number }

const IconButton = ({ label, icon, onClick, disabled = false }: {
  label: string; icon: ReactNode; onClick: () => void; disabled?: boolean;
}) => (
  <button type="button" aria-label={label} title={label} disabled={disabled} onClick={onClick}
    className="flex size-7 items-center justify-center rounded hover:bg-white/15 disabled:opacity-35">
    {icon}
  </button>
);

/** The body colours of the jugglers juggling now; none when they all look the same */
const jugglerColors = (module: typeof Module): string[] =>
  module._jm_get_juggler_colors() === 0 ? []
    : Array.from({ length: module._jm_get_juggler_count() },
      (_, j) => `#${module._jm_get_juggler_color(j).toString(16).padStart(6, '0')}`);

const gcd = (a: number, b: number): number => (b === 0 ? a : gcd(b, a % b));

/** Beats until every row starts over */
const beatsOf = (grid: PassingGrid) => grid.rows.reduce((n, r) => n / gcd(n, r.beats.length) * r.beats.length, 1);

/** A passing pattern as a grid docked above the quick bar: one row per juggler and one column per beat, checked as
 * it is edited and played whenever the checks pass */
export const PassingEditor = ({ module, initialSite, playingSite, closeRequest, onPlay, onClose }: PassingEditorProps) => {
  const { LL } = useI18nContext();
  const [site, setSite] = useState(initialSite);
  const [past, setPast] = useState<string[]>([]);
  const [future, setFuture] = useState<string[]>([]);
  const [selected, setSelected] = useState<Cell>({ j: 0, k: 0 });
  const [hovered, setHovered] = useState<GridProblem | null>(null);
  const [fixes, setFixes] = useState<{ site: string; fixes: Fix[] }>({ site: '', fixes: [] });
  const typing = useRef(false);
  const [openedOn] = useState(playingSite);
  const [played, setPlayed] = useState(playingSite);
  const [bodyColors, setBodyColors] = useState(() => jugglerColors(module));
  const panel = useRef<HTMLDivElement>(null);
  const gridBox = useRef<HTMLDivElement>(null);
  const grid = useMemo(() => checkPassing(module, site), [module, site]);
  const info = useMemo(() => passingEditor(module, site), [module, site]);
  const ok = grid.readable && grid.problems.length === 0;

  // undo or typing can leave fewer jugglers than the selection was made with
  const sj = Math.max(0, Math.min(selected.j, grid.rows.length - 1));
  const row = grid.rows.at(sj);
  const k = row ? Math.min(selected.k, row.beats.length - 1) : 0;
  const beat = row?.beats[k];
  const editable = info.editable.at(sj)?.at(k) ?? false;
  const thrown = beat?.throws.at(0);

  useEffect(() => {
    if (!ok || site === played) return;
    const t = setTimeout(() => {
      setPlayed(site);
      onPlay(site);
    }, PLAY_DELAY_MS);
    return () => { clearTimeout(t); };
  }, [ok, site, played, onPlay]);

  // what to try, worked out once the edits pause
  useEffect(() => {
    if (ok || !grid.readable) return;
    const t = setTimeout(() => { setFixes({ site, fixes: suggestFixes(module, site) }); }, FIX_DELAY_MS);
    return () => { clearTimeout(t); };
  }, [module, ok, site, grid]);
  const tries = fixes.site === site ? fixes.fixes : [];

  // the jugglers whose colours the grid shows change once the engine has drawn a new pattern
  useEffect(() => {
    const t = setTimeout(() => { setBodyColors(jugglerColors(module)); }, 200);
    return () => { clearTimeout(t); };
  }, [module, played]);

  // the diagram strip and the side strips stay above the panel
  useEffect(() => {
    const box = panel.current;
    if (!box) return;
    const root = document.documentElement;
    const observer = new ResizeObserver(() => { root.style.setProperty('--dock-height', `${String(box.offsetHeight + 6)}px`); });
    observer.observe(box);
    return () => {
      observer.disconnect();
      root.style.removeProperty('--dock-height');
    };
  }, []);

  const change = (next: string, fromTyping = false) => {
    if (next === site) return;
    if (!(fromTyping && typing.current)) setPast(p => [...p, site]);
    typing.current = fromTyping;
    setFuture([]);
    setSite(next);
  };
  const undo = () => {
    const prev = past.at(-1);
    if (prev === undefined) return;
    typing.current = false;
    setPast(past.slice(0, -1));
    setFuture(f => [site, ...f]);
    setSite(prev);
  };
  const redo = () => {
    const next = future.at(0);
    if (next === undefined) return;
    typing.current = false;
    setFuture(future.slice(1));
    setPast(p => [...p, site]);
    setSite(next);
  };
  const close = () => { onClose(played !== openedOn && played !== initialSite ? played : null); };

  const closeSeen = useRef(closeRequest);
  useEffect(() => {
    if (closeRequest === closeSeen.current) return;
    closeSeen.current = closeRequest;
    close();
  });

  const setCell = (patch: { value?: number; to?: number; cross?: boolean }) => {
    if (!editable) return;
    if (grid.interleaved) {
      // the value says who catches
      const value = patch.to === undefined ? patch.value ?? 0 : valueTo(module, site, sj, thrown?.value ?? 0, patch.to);
      change(setThrow(module, site, sj, k, { value, to: (sj + value) % grid.jugglers, cross: false }));
      return;
    }
    const value = patch.value ?? thrown?.value ?? 0;
    const to = patch.to ?? thrown?.to ?? sj;
    change(setThrow(module, site, sj, k, { value, to, cross: value > 0 && (patch.cross ?? thrown?.cross ?? false) }));
  };
  // self, then each other juggler after the thrower
  const nextReceiver = () => {
    const to = thrown?.to ?? sj;
    return (to + 1) % grid.jugglers;
  };

  const move = (dj: number, dk: number) => {
    const j = Math.max(0, Math.min(grid.rows.length - 1, sj + dj));
    const n = grid.rows[j].beats.length;
    setSelected({ j, k: Math.max(0, Math.min(n - 1, k + dk)) });
  };

  const onGridKey = (e: KeyboardEvent<HTMLDivElement>) => {
    const mod = e.metaKey || e.ctrlKey;
    let handled = true;
    if (mod && e.key.toLowerCase() === 'z') {
      if (e.shiftKey) redo();
      else undo();
    } else if (mod && e.key.toLowerCase() === 'y') redo();
    else if (mod || e.altKey) handled = false;
    else if (e.key === 'ArrowLeft') move(0, -1);
    else if (e.key === 'ArrowRight') move(0, 1);
    else if (e.key === 'ArrowUp') move(-1, 0);
    else if (e.key === 'ArrowDown') move(1, 0);
    else if (/^[0-9]$/.test(e.key)) setCell({ value: Number(e.key) });
    else if (/^[A-Z]$/.test(e.key) && e.key.charCodeAt(0) - 55 <= info.maxValue) setCell({ value: e.key.charCodeAt(0) - 55 });
    else if (e.key === 'p') { if (thrown) setCell({ to: nextReceiver() }); }
    else if (e.key === 'x') { if (thrown) setCell({ cross: !thrown.cross }); }
    else if (e.key === 'Backspace' || e.key === 'Delete') setCell({ value: 0 });
    else if (e.key === 'Escape') close();
    else handled = e.key.length === 1 && e.key !== ' ';
    if (handled) {
      e.preventDefault();
      e.stopPropagation();
    }
  };

  // cells a problem is about, and the one the selected throw lands in
  const keyOf = (j: number, b: number) => `${String(j)}:${String(b)}`;
  const problemCells = (p: GridProblem) => [keyOf(p.juggler, p.beat), ...p.throws.map(t => keyOf(t[0], t[1]))];
  const bad = new Set(grid.problems.flatMap(problemCells));
  const shown = hovered && grid.problems.find(p =>
    p.kind === hovered.kind && p.juggler === hovered.juggler && p.beat === hovered.beat);
  const lit = new Set(shown ? problemCells(shown) : []);
  const landing = thrown?.caught ? keyOf(thrown.to, thrown.landBeat) : null;
  const isPass = editable && thrown !== undefined && thrown.to !== sj;
  const kind = isPass && beat && thrown.caught ? passType(beat, thrown) : null;
  // the checks run a few times for each, so only when the selected throw changes
  const [toStraight, toDiagonal] = useMemo(() => {
    const toType = (want: PassType) => (isPass && kind !== want ? makePassType(module, site, sj, k, want) : null);
    return [toType('straight'), toType('diagonal')];
  }, [module, site, sj, k, isPass, kind]);
  // "x" only matters to a sync row, which catches with both hands on a beat
  const showCross = editable && thrown !== undefined && (thrown.cross || grid.rows[thrown.to].sync);

  // the jugglers' body colours while a pattern with as many plays, otherwise a palette
  const colorOf = (j: number) => (bodyColors.length === grid.jugglers ? bodyColors[j] : COLORS[j % COLORS.length]);
  const hand = (h: number) => (h === 1 ? LL.editor.left() : LL.editor.right());
  const throwText = (j: number, b: number) => {
    const at = grid.rows.at(j)?.beats.at(b);
    return at ? site.slice(at.start, at.stop) : '';
  };
  const problemText = (p: GridProblem) => {
    const args = { juggler: jugglerLetter(p.juggler), hand: hand(p.hand), beat: p.beat + 1 };
    switch (p.kind) {
      case 'engine': return LL.editor.problems.engine();
      case 'hands': return LL.editor.problems.hands(args);
      case 'collide': return LL.editor.problems.collide({
        ...args, throws: p.throws.map(t => `${cellLabel(t[0], t[1])} ${throwText(t[0], t[1])}`).join(', '),
      });
      case 'offbeat': {
        const t = grid.rows[p.juggler].beats[p.beat].throws.at(0);
        if (!t) break;
        const where = { ...args, throw: throwText(p.juggler, p.beat), receiver: jugglerLetter(t.to) };
        return t.landBeat < 0 ? LL.editor.problems.between(where)
          : LL.editor.problems.offbeat({
            ...where, landHand: hand(t.landHand), other: hand(t.landHand ^ 1), landBeat: t.landBeat + 1,
          });
      }
    }
    return LL.editor.problems[p.kind as 'empty' | 'self' | 'high' | 'bounce' | 'short' | 'zero'](args);
  };
  const causes = grid.problems.filter(p => !isKnockOn(p));
  const knockOns = grid.problems.filter(isKnockOn);
  const problemItem = (p: GridProblem, i: number) => (
    <li key={i} onPointerEnter={() => { setHovered(p); }} onPointerLeave={() => { setHovered(null); }}>
      ✗ {problemText(p)}
    </li>
  );

  const cellText = (j: number, b: number) => {
    const cellBeat = grid.rows[j].beats[b];
    if (!(info.editable.at(j)?.at(b) ?? false)) return <span className="text-white/70">{site.slice(cellBeat.start, cellBeat.stop)}</span>;
    const t = cellBeat.throws.at(0);
    if (!t) return <span>0</span>;
    return (
      <>
        <span>{valueText(t.value)}{t.cross ? 'x' : ''}</span>
        {t.to !== j && <span className="ml-0.5 text-[11px]" style={{ color: colorOf(t.to) }}>→{jugglerLetter(t.to)}</span>}
      </>
    );
  };

  return (
    <div
      ref={panel}
      data-testid="passing-editor"
      className="fixed sm:absolute left-[10px] right-[10px] mx-auto flex max-h-[45vh] max-w-[900px] flex-col gap-2 overflow-y-auto rounded p-2 text-white"
      style={{ bottom: 'calc(46px + env(safe-area-inset-bottom, 0px))', backgroundColor: 'rgba(0, 0, 0, 0.6)' }}
      onPointerDown={e => { e.stopPropagation(); }}
      onKeyDown={e => { if (e.key === 'Escape') { e.stopPropagation(); close(); } }}
    >
      <div className="flex items-center gap-1">
        <span className="mr-auto text-sm font-medium">{LL.editor.title()}</span>
        <IconButton label={LL.editor.addJuggler()} icon={<IconUserPlus size={16} />}
          onClick={() => { change(addJuggler(module, site)); }} disabled={!info.canChangeJugglers || grid.jugglers >= info.maxJugglers} />
        <IconButton label={LL.editor.removeJuggler({ juggler: jugglerLetter(sj) })} icon={<IconUserMinus size={16} />}
          onClick={() => {
            change(removeJuggler(module, site, sj));
            setSelected({ j: Math.max(0, sj - 1), k });
          }}
          disabled={!info.canChangeJugglers || grid.jugglers <= 2} />
        <IconButton label={LL.editor.addBeat()} icon={<IconColumnInsertRight size={16} />}
          onClick={() => {
            change(insertBeat(module, site, k));
            setSelected({ j: sj, k: k + 1 });
          }}
          disabled={!grid.readable} />
        <IconButton label={LL.editor.removeBeat({ beat: k + 1 })} icon={<IconColumnRemove size={16} />}
          onClick={() => { change(removeBeat(module, site, k)); }}
          disabled={!grid.readable || grid.rows.every(r => r.beats.length <= 1)} />
        <IconButton label={LL.editor.undo()} icon={<IconArrowBackUp size={16} />} onClick={undo} disabled={past.length === 0} />
        <IconButton label={LL.editor.redo()} icon={<IconArrowForwardUp size={16} />} onClick={redo} disabled={future.length === 0} />
        <IconButton label={LL.editor.close()} icon={<IconX size={16} />} onClick={close} />
      </div>

      <input
        type="text"
        aria-label={LL.editor.text()}
        spellCheck={false}
        value={site}
        onChange={e => { change(e.target.value, true); }}
        className={cn(
          'w-full rounded border bg-black/40 px-2 py-1 font-mono text-[16px] sm:text-xs outline-none',
          ok ? 'border-white/20' : 'border-red-500/70',
        )}
      />

      {grid.readable ? (
        <>
          <div
            ref={gridBox}
            role="grid"
            tabIndex={0}
            aria-label={LL.editor.title()}
            onKeyDown={onGridKey}
            className="overflow-x-auto rounded outline-none focus-visible:ring-1 focus-visible:ring-white/50"
          >
            <table className="border-separate border-spacing-1 font-mono text-sm">
              <thead>
                <tr>
                  <th />
                  {Array.from({ length: Math.max(...grid.rows.map(r => r.beats.length)) }, (_, b) => (
                    <th key={b} className="text-[10px] font-normal text-white/50">{b + 1}</th>
                  ))}
                </tr>
              </thead>
              <tbody>
                {grid.rows.map((r, j) => (
                  <tr key={j}>
                    <th className="pr-1 text-xs" style={{ color: colorOf(j) }}>{jugglerLetter(j)}</th>
                    {r.beats.map((_, b) => {
                      const key = keyOf(j, b);
                      const isSelected = j === sj && b === k;
                      return (
                        <td key={b} role="gridcell" aria-selected={isSelected}>
                          <button
                            type="button"
                            tabIndex={-1}
                            onClick={() => { setSelected({ j, k: b }); gridBox.current?.focus(); }}
                            className={cn(
                              'flex h-9 min-w-11 items-center justify-center whitespace-nowrap rounded border px-1.5 sm:h-7 sm:min-w-9',
                              'border-white/15 bg-white/5 hover:bg-white/15',
                              bad.has(key) && 'border-red-500 bg-red-500/15',
                              lit.has(key) && 'bg-red-500/40',
                              key === landing && 'outline outline-1 outline-dashed outline-white/80',
                              isSelected && 'ring-2 ring-white',
                            )}
                          >
                            {cellText(j, b)}
                          </button>
                        </td>
                      );
                    })}
                  </tr>
                ))}
              </tbody>
            </table>
          </div>

          {beat && (
            <div className="flex flex-wrap items-center gap-2 text-xs">
              <span style={{ color: colorOf(sj) }}>{jugglerLetter(sj)}</span>
              <span className="text-white/70">{LL.editor.beat({ beat: k + 1 })}</span>
              {editable ? (
                <>
                  <span className="flex items-center gap-0.5">
                    <IconButton label={LL.generator.less({ name: LL.editor.throwValue() })} icon={<IconMinus size={14} />}
                      onClick={() => { setCell({ value: (thrown?.value ?? 0) - 1 }); }} disabled={(thrown?.value ?? 0) <= 0} />
                    <span className="w-5 text-center font-mono text-sm">{valueText(thrown?.value ?? 0)}</span>
                    <IconButton label={LL.generator.more({ name: LL.editor.throwValue() })} icon={<IconPlus size={14} />}
                      onClick={() => { setCell({ value: (thrown?.value ?? 0) + 1 }); }} disabled={(thrown?.value ?? 0) >= info.maxValue} />
                  </span>
                  <span className="flex items-center gap-0.5">
                    {Array.from({ length: grid.jugglers }, (_, to) => (
                      <button key={to} type="button" disabled={!thrown} aria-pressed={(thrown?.to ?? sj) === to}
                        onClick={() => { setCell({ to }); }}
                        className={cn('h-7 min-w-7 rounded border border-white/20 px-1.5 disabled:opacity-35',
                          (thrown?.to ?? sj) === to && 'bg-white/25')}
                        style={to === sj ? undefined : { color: colorOf(to) }}>
                        {to === sj ? LL.editor.self() : jugglerLetter(to)}
                      </button>
                    ))}
                  </span>
                  {isPass && (
                    <span className="flex items-center gap-0.5">
                      {(['straight', 'diagonal'] as const).map(want => {
                        const to = want === 'straight' ? toStraight : toDiagonal;
                        return (
                          <button key={want} type="button" aria-pressed={kind === want}
                            disabled={kind !== want && to === null}
                            title={kind === want || to !== null ? LL.editor[`${want}Hint`]() : LL.editor.noType({ type: LL.editor[want]().toLowerCase() })}
                            onClick={() => { if (to !== null) change(to); }}
                            className={cn('h-7 rounded border border-white/20 px-1.5 disabled:opacity-35',
                              kind === want && 'bg-white/25')}>
                            {LL.editor[want]()}
                          </button>
                        );
                      })}
                    </span>
                  )}
                  {showCross && (
                    <button type="button" aria-pressed={thrown.cross} title={LL.editor.crossHint()}
                      onClick={() => { setCell({ cross: !thrown.cross }); }}
                      className={cn('h-7 min-w-7 rounded border border-white/20 px-1.5 font-mono',
                        thrown.cross && 'bg-white/25')}>
                      {LL.editor.cross()}
                    </button>
                  )}
                  {thrown && (
                    <span className="text-white/70">
                      {thrown.caught
                        ? LL.editor.lands({ juggler: jugglerLetter(thrown.to), hand: hand(thrown.landHand), beat: thrown.landBeat + 1 })
                        : LL.editor.landsNowhere({ juggler: jugglerLetter(thrown.to) })}
                      {kind && ` · ${LL.editor[`${kind}Pass`]()}`}
                    </span>
                  )}
                </>
              ) : (
                <span className="text-white/70">{LL.editor.readOnly()}</span>
              )}
            </div>
          )}

          {ok ? (
            <p className="text-xs text-white/80">
              ✓ {LL.editor.ok({ objects: Math.round(grid.objects), jugglers: grid.jugglers, beats: beatsOf(grid) })}
            </p>
          ) : (
            <div className="space-y-1 text-xs">
              <ul className="space-y-0.5 text-red-300">{(causes.length > 0 ? causes : knockOns).map(problemItem)}</ul>
              {causes.length > 0 && knockOns.length > 0 && (
                <details className="text-red-300/70">
                  <summary className="cursor-pointer">{LL.editor.knockOn({ count: knockOns.length })}</summary>
                  <ul className="mt-0.5 space-y-0.5 pl-3">{knockOns.map(problemItem)}</ul>
                </details>
              )}
              {tries.length > 0 && (
                <div className="flex flex-wrap items-center gap-1">
                  <span className="text-white/70">{LL.editor.tryFix()}</span>
                  {tries.map(f => (
                    <button key={f.site} type="button" title={f.site}
                      className="rounded border border-white/30 px-1.5 py-0.5 font-mono hover:bg-white/15"
                      onClick={() => { change(f.site); }}>
                      {f.changes.map(c => `${cellLabel(c.j, c.k)} → ${c.text}`).join(', ')}
                    </button>
                  ))}
                </div>
              )}
            </div>
          )}
          <p className="hidden text-[10px] text-white/50 sm:block">{LL.editor.keys()}</p>
        </>
      ) : (
        <div className="flex items-center gap-2 text-xs">
          <span className="text-white/80">{grid.bars ? LL.editor.unreadable() : LL.editor.notBars()}</span>
          <button type="button" className="rounded border border-white/30 px-2 py-1 hover:bg-white/15"
            onClick={() => { change(BLANK_SITE); }}>
            {LL.editor.newGrid()}
          </button>
        </div>
      )}
    </div>
  );
};
