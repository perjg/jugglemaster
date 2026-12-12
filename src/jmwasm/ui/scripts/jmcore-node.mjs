// Loads public/jmcore.js for src/lib/core.ts in node: import it before app code that calls the core.
import { readFileSync } from 'node:fs';
import { createRequire } from 'node:module';
import { dirname, resolve } from 'node:path';
import { fileURLToPath } from 'node:url';

const pub = resolve(dirname(fileURLToPath(import.meta.url)), '../public');
const file = resolve(pub, 'jmcore.js');
// A classic script (it defines createJMCore), while this package's .js files are ES modules
const createJMCore = new Function('require', '__dirname', '__filename', `${readFileSync(file, 'utf8')}; return createJMCore;`)(
  createRequire(file), pub, file);
globalThis.__JMCORE__ = await createJMCore();
