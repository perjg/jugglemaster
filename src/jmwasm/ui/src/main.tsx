import { StrictMode, type ReactNode } from 'react';
import { createRoot } from 'react-dom/client';
import './index.css';
import { LoadError } from './components/LoadError';
import { loadCore } from './lib/core';
import TypesafeI18n from './i18n/i18n-react';
import { loadAllLocales } from './i18n/i18n-util.sync';
import { baseLocale } from './i18n/i18n-util';

// Load all locales synchronously
loadAllLocales();

const rootElement = document.getElementById('root');
if (!rootElement) {
  throw new Error('Root element not found');
}

const root = createRoot(rootElement);
const render = (node: ReactNode) => {
  root.render(
    <StrictMode>
      <TypesafeI18n locale={baseLocale}>{node}</TypesafeI18n>
    </StrictMode>,
  );
};

// The app's modules read jmcore as they load (defaults, ranges), so they are imported once it is ready
loadCore().then(
  () => import('./App.tsx').then(
    ({ default: App }) => { render(<App />); },
    (error: unknown) => { render(<LoadError error={error} stage="app" />); },
  ),
  (error: unknown) => { render(<LoadError error={error} stage="core" />); },
);
