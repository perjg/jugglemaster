import { useI18nContext } from '@/i18n/i18n-react';
import { CoreTimeoutError } from '@/lib/core';

/** Shown instead of the app when the shared logic (jmcore, `stage` 'core') or the app's own code could not be
 * loaded */
export function LoadError({ error, stage }: { error: unknown; stage: 'core' | 'app' }) {
  const { LL } = useI18nContext();
  const message = error instanceof Error ? error.message : String(error);
  const text = stage === 'app'
    ? LL.error.appLoadFailed({ message })
    : typeof WebAssembly === 'undefined'
      ? LL.error.wasmUnavailable()
      : error instanceof CoreTimeoutError
        ? LL.error.loadTimeout()
        : LL.error.wasmLoadFailed({ message });
  return (
    <div className="flex h-full flex-col items-center justify-center gap-3 p-6 text-center">
      <p className="max-w-md text-sm text-destructive">{text}</p>
      <p className="max-w-md break-all font-mono text-[10px] text-muted-foreground">{navigator.userAgent}</p>
    </div>
  );
}
