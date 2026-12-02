import { parseLibrary, type LibraryIndexJson, type PatternFileJson } from './library';
import type { PatternLibrary } from './types';

const fetchJson = async <T,>(path: string): Promise<T> => {
  const response = await fetch(path);
  if (!response.ok) throw new Error(`Failed to load ${path}: ${String(response.status)} ${response.statusText}`);
  return response.json() as Promise<T>;
};

let loading: Promise<PatternLibrary> | null = null;

/** The library in public/library (copied from data/library), loaded once */
export function loadPatternLibrary(): Promise<PatternLibrary> {
  loading ??= (async () => {
    const index = await fetchJson<LibraryIndexJson>('/library/index.json');
    const files = await Promise.all(index.files.map(f => fetchJson<PatternFileJson>(`/library/${f}`)));
    return parseLibrary(index, files);
  })();
  loading.catch(() => { loading = null; });
  return loading;
}
