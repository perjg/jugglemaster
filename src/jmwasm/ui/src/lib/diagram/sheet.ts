// The current pattern as a sheet to read and print (jm_get_pattern_sheet, PatternSheetToJson in
// src/jmlib/diagram.h): each juggler's start, throws and the passers' names for them
import { parseDiagram, type Diagram } from './diagram';

export interface SheetThrow {
  /** Beats in the air: "4.5", "3", "4x" */
  value: string;
  pass: boolean;
  /** The catcher's letter, with more than two jugglers */
  to: string;
  /** "X" to the partner's same hand, "||" to the other hand, "" for a self */
  mark: string;
  /** The passers' name: "zap", "single", "heff"; "" when it has none */
  word: string;
}

/** The throws a juggler makes at one moment: one hand, or two for a juggler whose hands throw together;
 * several throws from a hand are a multiplex, none a 0 */
export type SheetBeat = SheetThrow[][];

export interface SheetRow {
  /** Objects in the left and right hand before the first throw */
  start: [number, number];
  /** Hands that make the pattern's first throw: 1 right, 2 left, 3 both */
  first: number;
  beats: SheetBeat[];
}

export interface PatternSheet {
  jugglers: number;
  objects: number;
  period: number;
  rows: SheetRow[];
}

interface ThrowJson { v: string; p: number; to: string; m: string; w: string }

export const parseSheet = (json: string): PatternSheet | null => {
  const raw = JSON.parse(json) as {
    jugglers?: number; objects?: number; period?: number;
    rows?: { start: [number, number]; first: number; beats: ThrowJson[][][] }[];
  };
  if (!raw.rows?.length || !raw.jugglers) return null;
  return {
    jugglers: raw.jugglers,
    objects: raw.objects ?? 0,
    period: raw.period ?? 0,
    rows: raw.rows.map(r => ({
      start: r.start,
      first: r.first,
      beats: r.beats.map(b => b.map(h => h.map(t => ({ value: t.v, pass: t.p !== 0, to: t.to, mark: t.m, word: t.w })))),
    })),
  };
};

export const jugglerLetter = (juggler: number) => String.fromCharCode(65 + juggler);

/** The words in the order passers learn them, for the legend */
export const SHEET_WORDS = ['zip', 'flip', 'zap', 'self', 'single', 'heff', 'double', 'trelf', 'triple'] as const;
export type SheetWord = (typeof SHEET_WORDS)[number];

/** The words a sheet uses, in legend order */
export const usedWords = (sheet: PatternSheet): SheetWord[] => {
  const used = new Set<string>();
  for (const row of sheet.rows) for (const beat of row.beats) for (const hand of beat) for (const t of hand) used.add(t.word);
  return SHEET_WORDS.filter(w => used.has(w));
};

/** The pass marks a sheet uses, "X" before "||" */
export const usedMarks = (sheet: PatternSheet) =>
  ['X', '||'].filter(m => sheet.rows.some(r => r.beats.some(b => b.some(h => h.some(t => t.mark === m)))));

/** A hand's throws as one piece of text, each from `part`: "3", "[3/3p]", and "0" for none */
const handText = (hand: SheetThrow[], part: (t: SheetThrow) => string, empty: string) =>
  hand.length === 0 ? empty : hand.length === 1 ? part(hand[0]) : `[${hand.map(part).join('/')}]`;

/** A beat's throws as one piece of text: one hand's, or "(a,b)" for both hands together */
export const beatText = (beat: SheetBeat, part: (t: SheetThrow) => string, empty: string) =>
  beat.length === 1 ? handText(beat[0], part, empty) : `(${beat.map(h => handText(h, part, empty)).join(',')})`;

/** What the sheet shows, read from the engine when it opens */
export interface SheetSource {
  name: string;
  site: string;
  notation: string;
  url: string;
  qrDataUrl: string;
  sheet: PatternSheet;
  diagram: Diagram;
  /** Per juggler, the colour its body is drawn in */
  jugglerColors: string[];
}

export const readSheetSource = (module: typeof Module, notation: string, url: string, qrDataUrl: string): SheetSource | null => {
  const sheet = parseSheet(module.ccall('jm_get_pattern_sheet', 'string', [], []) as string);
  const diagram = parseDiagram(module.ccall('jm_get_diagram', 'string', [], []) as string);
  if (!sheet || !diagram) return null;
  const colored = module._jm_get_juggler_colors() !== 0;
  return {
    name: module.ccall('jm_get_pattern_name', 'string', [], []) as string,
    site: module.ccall('jm_get_site', 'string', [], []) as string,
    notation,
    url,
    qrDataUrl,
    sheet,
    diagram,
    jugglerColors: Array.from({ length: sheet.jugglers }, (_, j) =>
      colored ? `#${module._jm_get_juggler_color(j).toString(16).padStart(6, '0')}` : ''),
  };
};
