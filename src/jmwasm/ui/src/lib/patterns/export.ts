/*
 * The library in the classic file formats (jm_library_export_* in jm_core.h): JuggleMaster's patterns.jm
 * (patterns with a JuggleMaster version) and JuggleSaver's pattern list (patterns with a JuggleSaver
 * version). A pattern in several categories is listed in each. parseJm and parseJs read both back
 * (scripts/check-export.mjs).
 */
import { coreJson, coreString } from '../core';
import type { PatternLibrary } from './types';

// JuggleMaster's built-in Normal (jmlib.cpp), which a classic file defines like any other style
export const NORMAL_ROWS = coreJson('jm_library_style_rows', 0, 'Normal') as number[];

/** A style as a classic file writes it: %name, then {catch x, catch y}{throw x, throw y} a row */
export const styleBlock = (name: string, rows: number[]): string[] =>
  coreJson('jm_style_block', name, JSON.stringify(rows)) as string[];

export const exportJuggleMaster = (library: PatternLibrary): string => coreString('jm_library_export_jm', library.handle);

export const exportJuggleSaver = (library: PatternLibrary): string => coreString('jm_library_export_js', library.handle);
