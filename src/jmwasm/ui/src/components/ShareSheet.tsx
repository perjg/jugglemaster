import { useCallback, useState } from 'react';
import QRCode from 'qrcode';
import { PatternSheet } from './PatternSheet';
import { readSheetSource, type SheetSource } from '@/lib/diagram/sheet';

/**
 * The share sheet (the link, its QR code and the pattern sheet): open() shows it for the page as it
 * is, after onBeforeShare flushes any uncommitted state (e.g. mid-drag slider values) into the URL.
 */
export const useShareSheet = (module: typeof Module | null, notation: string, onBeforeShare?: () => void) => {
  const [sheet, setSheet] = useState<SheetSource | null>(null);

  const open = useCallback(() => {
    if (!module) return;
    onBeforeShare?.();
    // a shared link opens the pattern, not Randomize
    const link = new URL(window.location.href);
    link.searchParams.delete('random');
    const url = link.toString();
    const source = readSheetSource(module, notation, url, '');
    if (!source) return;
    void QRCode.toDataURL(url, { width: 256, margin: 1 })
      .catch(() => '')
      .then(qr => { setSheet({ ...source, qrDataUrl: qr }); });
  }, [module, notation, onBeforeShare]);

  const element = <PatternSheet source={sheet} onClose={() => { setSheet(null); }} />;
  return { open, element };
};
