import { useId } from 'react';
import { timeline, type Diagram, type Point } from '@/lib/diagram/diagram';
import { layoutCausal } from '@/lib/diagram/causal';

export interface CausalColors {
  /** Nodes, labels and the hand letters */
  ink: string;
  rule: string;
  self: string;
  pass: string;
  /** Per juggler, for its letter */
  jugglers: string[];
}

interface CausalDiagramSvgProps {
  diagram: Diagram;
  /** For the layout; the drawing scales to the width it is given */
  width: number;
  colors: CausalColors;
}

const point = (p: Point) => `${p.x.toFixed(1)},${p.y.toFixed(1)}`;

/** A head at `to`, pointing along the curve's last direction and stopping short of the node there */
const arrowHead = (control: Point, to: Point) => {
  const angle = Math.atan2(to.y - control.y, to.x - control.x);
  const tip = { x: to.x - 4 * Math.cos(angle), y: to.y - 4 * Math.sin(angle) };
  const side = (turn: number) => ({ x: tip.x - 7 * Math.cos(angle + turn), y: tip.y - 7 * Math.sin(angle + turn) });
  return [tip, side(-0.4), side(0.4)].map(point).join(' ');
};

/** The pattern's causal diagram from its first throw, still, as SVG (the strip's is a canvas that scrolls) */
export const CausalDiagramSvg = ({ diagram, width, colors }: CausalDiagramSvgProps) => {
  const clip = `causal${useId().replace(/[^a-zA-Z0-9]/g, '')}`;
  const height = 30 + 56 * (diagram.jugglers + diagram.sync.filter(Boolean).length);
  const gutter = diagram.jugglers > 1 ? 26 : 14;
  // "now" placed so that time 0 is at the left edge, then moved past the row labels
  const { before } = timeline(diagram.period, width - gutter);
  const layout = layoutCausal(diagram, before, width - gutter - 20, height);
  const shift = (p: Point) => ({ x: p.x + gutter + 16, y: p.y });
  // labels away from the arrows between jugglers: above the rows in the top half, below in the bottom half
  const labelSide = (y: number, side: number) => (diagram.jugglers > 1 ? (y < height / 2 ? -1 : 1) : side);
  const font = { fontFamily: 'monospace', fontSize: 11 };
  return (
    <svg viewBox={`0 0 ${String(width)} ${String(height)}`} style={{ width: '100%', height: 'auto' }} role="img">
      <defs>
        <clipPath id={clip}>
          <rect x={gutter} y={0} width={width - gutter} height={height} />
        </clipPath>
      </defs>
      {layout.rows.map(row => (
        <g key={`${String(row.juggler)}-${String(row.hand)}`}>
          <line x1={gutter} x2={width} y1={row.y} y2={row.y} stroke={colors.rule} />
          <text x={3} y={row.y} dominantBaseline="middle" {...font}>
            {diagram.jugglers > 1 && (
              <tspan fill={colors.jugglers[row.juggler] ?? colors.ink}>{String.fromCharCode(65 + row.juggler)}</tspan>
            )}
            {row.hand !== null && <tspan fill={colors.ink} dx={2}>{row.hand === 0 ? 'R' : 'L'}</tspan>}
          </text>
        </g>
      ))}
      <g clipPath={`url(#${clip})`}>
        {layout.arrows.map((a, i) => {
          const color = a.pass ? colors.pass : colors.self;
          const [from, control, to] = [shift(a.from), shift(a.control), shift(a.to)];
          return (
            <g key={i} stroke={color} fill={color} strokeWidth={1.5}>
              <path d={`M${point(from)} Q${point(control)} ${point(to)}`} fill="none" />
              <polygon points={arrowHead(control, to)} stroke="none" />
            </g>
          );
        })}
        {layout.nodes.map((n, i) => {
          const at = shift(n.at);
          return (
            <g key={i} fill={colors.ink}>
              <circle cx={at.x} cy={at.y} r={2.5} />
              <text x={at.x} y={at.y + labelSide(at.y, n.labelSide) * 10} textAnchor="middle" dominantBaseline="middle" {...font}>
                {n.label}
              </text>
            </g>
          );
        })}
      </g>
    </svg>
  );
};
