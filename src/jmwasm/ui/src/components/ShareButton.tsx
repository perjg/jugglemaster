import { useState } from 'react';
import QRCode from 'qrcode';
import { IconShare2 } from '@tabler/icons-react';
import { useI18nContext } from '../i18n/i18n-react';
import { PatternSheet } from './PatternSheet';
import { readSheetSource, type SheetSource } from '@/lib/diagram/sheet';

interface ShareButtonProps {
  module: typeof Module | null;
  /** Flushes any uncommitted state (e.g. mid-drag slider values) into the URL. */
  onBeforeShare?: () => void;
}

export const ShareButton = ({ module, onBeforeShare }: ShareButtonProps) => {
  const { LL } = useI18nContext();
  const [sheet, setSheet] = useState<SheetSource | null>(null);

  const handleOpen = () => {
    if (!module) return;
    onBeforeShare?.();
    const url = window.location.href;
    void QRCode.toDataURL(url, { width: 256, margin: 1 })
      .catch(() => '')
      .then(qr => { setSheet(readSheetSource(module, url, qr)); });
  };

  return (
    <>
      <div
        style={{
          backgroundColor: 'rgba(0, 0, 0, 0.45)',
          borderRadius: '4px',
          padding: '3px',
          pointerEvents: 'auto',
        }}
        onPointerDown={e => { e.stopPropagation(); }}
      >
        <button
          type="button"
          aria-label={LL.share.share()}
          title={LL.share.share()}
          disabled={!module}
          onClick={handleOpen}
          style={{
            background: 'transparent',
            border: 'none',
            color: 'white',
            padding: '4px',
            cursor: 'pointer',
            borderRadius: '3px',
            lineHeight: 0,
          }}
        >
          <IconShare2 size={18} />
        </button>
      </div>
      <PatternSheet source={sheet} onClose={() => { setSheet(null); }} />
    </>
  );
};
