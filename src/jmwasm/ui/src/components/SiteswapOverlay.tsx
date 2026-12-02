import type { SiteswapRow } from '../hooks/useSiteswapInfo';

// How long a picked pattern's name stays before it fades out
export const PATTERN_TITLE_MS = 5000;

interface SiteswapOverlayProps {
  rows: SiteswapRow[];
  visible: boolean;
  /** The name of the pattern Randomize just picked; shown while titleShown, then faded out */
  title?: string;
  titleShown?: boolean;
}

export const SiteswapOverlay = ({ rows, visible, title, titleShown = false }: SiteswapOverlayProps) => {
  const showRows = visible && rows.length > 0 && Boolean(rows[0].site);
  if (!showRows && !title) return null;

  return (
    <div
      style={{
        position: 'absolute',
        top: 0,
        left: 0,
        right: 0,
        pointerEvents: 'none',
        display: 'flex',
        flexDirection: 'column',
        alignItems: 'center',
        gap: '6px',
        paddingTop: '12px',
      }}
    >
      {showRows && <div
        data-overlay-box
        style={{
          backgroundColor: 'rgba(0, 0, 0, 0.45)',
          padding: '4px 12px',
          borderRadius: '4px',
          fontFamily: 'monospace',
          fontSize: '16px',
          lineHeight: 1.4,
        }}
      >
        {rows.map(({ site, start, stop, color }, i) => (
          <div key={i}>
            {color && <span style={{ color, fontWeight: 'bold' }}>{String.fromCharCode(65 + i)} </span>}
            <span style={{ color: 'white' }}>{site.slice(0, start)}</span>
            <span style={{ color: '#ff4444' }}>{site.slice(start, stop)}</span>
            <span style={{ color: 'white' }}>{site.slice(stop)}</span>
          </div>
        ))}
      </div>}
      {title && (
        <div
          data-testid="pattern-title"
          data-overlay-box
          style={{
            backgroundColor: 'rgba(0, 0, 0, 0.45)',
            padding: '2px 12px',
            borderRadius: '4px',
            color: 'white',
            fontSize: '14px',
            opacity: titleShown ? 1 : 0,
            transition: 'opacity 1s ease-in-out',
          }}
        >
          {title}
        </div>
      )}
    </div>
  );
};
