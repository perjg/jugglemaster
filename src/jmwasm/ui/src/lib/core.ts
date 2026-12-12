/*
 * The apps' shared logic (src/jmlib/core, jm_core.h): links, the pattern library, Randomize and the diagrams'
 * layout, the same in every port. A wasm module of its own without GL, loaded once before the app renders, so
 * calls are synchronous. Values cross as JSON text.
 */

const LOAD_TIMEOUT_MS = 20000;

export interface CoreModule {
  _malloc: (size: number) => number;
  _free: (ptr: number) => void;
  UTF8ToString: (ptr: number) => string;
  stringToUTF8: (text: string, ptr: number, maxBytes: number) => void;
  lengthBytesUTF8: (text: string) => number;
}

type CoreFunction = (...args: number[]) => number;
type CreateCore = (options: { locateFile: (file: string) => string }) => Promise<CoreModule>;

// Node scripts make the module themselves and set it on globalThis before loading code that uses it
let core: CoreModule | null = null;

export class CoreTimeoutError extends Error {}

export async function loadCore(): Promise<void> {
  if (core) return;
  let timer = 0;
  const timeout = new Promise<never>((_, reject) => {
    timer = window.setTimeout(() => { reject(new CoreTimeoutError('jmcore')); }, LOAD_TIMEOUT_MS);
  });
  // A classic script from public/ (Vite does not let source import it), which defines createJMCore
  const load = async () => {
    await new Promise<void>((resolve, reject) => {
      const script = document.createElement('script');
      script.src = `/jmcore.js?v=${__WASM_BUILD_ID__}`;
      script.onload = () => { resolve(); };
      script.onerror = () => { reject(new Error('Failed to load jmcore.js')); };
      document.head.appendChild(script);
    });
    const create = (window as { createJMCore?: CreateCore }).createJMCore;
    if (!create) throw new Error('createJMCore not found after loading jmcore.js');
    return create({ locateFile: (file: string) => `/${file}?v=${__WASM_BUILD_ID__}` });
  };
  try {
    core = await Promise.race([load(), timeout]);
  } finally {
    window.clearTimeout(timer);
  }
}

function module(): CoreModule {
  core ??= (globalThis as { __JMCORE__?: CoreModule }).__JMCORE__ ?? null;
  if (!core) throw new Error('jmcore is not loaded');
  return core;
}

// Strings are copied into the module's memory for the call and freed after it
function call(name: string, args: (string | number)[]): number {
  const m = module();
  const fn = (m as unknown as Record<string, CoreFunction | undefined>)[`_${name}`];
  if (!fn) throw new Error(`jmcore has no ${name}`);
  const allocated: number[] = [];
  try {
    const raw = args.map(arg => {
      if (typeof arg === 'number') return arg;
      const size = m.lengthBytesUTF8(arg) + 1;
      const ptr = m._malloc(size);
      allocated.push(ptr);
      m.stringToUTF8(arg, ptr, size);
      return ptr;
    });
    return fn(...raw);
  } finally {
    for (const ptr of allocated) m._free(ptr);
  }
}

export const coreNumber = (name: string, ...args: (string | number)[]): number => call(name, args);

export const coreString = (name: string, ...args: (string | number)[]): string =>
  module().UTF8ToString(call(name, args));

export const coreJson = (name: string, ...args: (string | number)[]): unknown => JSON.parse(coreString(name, ...args));
