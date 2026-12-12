import type { SiteSpan, SiteswapRow } from '../hooks/useSiteswapInfo';

// How long a picked pattern's name stays before it fades out
export const PATTERN_TITLE_MS = 5000;

const inside = (i: number, span?: SiteSpan) => !!span && span.start <= i && i < span.stop;

// The row cut where a throw or the part starts or stops: throws in red, the part on a faint red ground
const pieces = ({ site, throws, part }: SiteswapRow) => {
  const cuts = new Set([0, site.length]);
  for (const s of [...throws, ...(part ? [part] : [])]) {
    cuts.add(Math.min(Math.max(s.start, 0), site.length));
    cuts.add(Math.min(Math.max(s.stop, 0), site.length));
  }
  const at = [...cuts].sort((a, b) => a - b);
  return at.slice(0, -1).map((start, k) => ({
    text: site.slice(start, at[k + 1]),
    thrown: throws.some(t => inside(start, t)),
    inPart: inside(start, part),
  }));
};

interface SiteswapOverlayProps {
  rows: SiteswapRow[];
  visible: boolean;
  /** The name of the pattern just switched to; shown while titleShown, then faded out */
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
        {rows.map((row, i) => (
          <div key={i}>
            {row.color && <span style={{ color: row.color, fontWeight: 'bold' }}>{String.fromCharCode(65 + i)} </span>}
            {pieces(row).map(({ text, thrown, inPart }, k) => (
              <span
                key={k}
                style={{
                  color: thrown ? '#ff4444' : 'white',
                  backgroundColor: inPart ? 'rgba(255, 68, 68, 0.22)' : undefined,
                }}
              >
                {text}
              </span>
            ))}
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
