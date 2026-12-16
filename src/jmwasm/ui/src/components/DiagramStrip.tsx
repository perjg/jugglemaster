import { useEffect, useRef, useState } from 'react';
import { nodeAt, parseDiagram, parseObjects, sameTime, stripHeight, valueColor, type Diagram, type DiagramColoring, type DiagramMode, type DiagramSide, type Point } from '@/lib/diagram/diagram';
import { layoutLadder, type LadderLayout } from '@/lib/diagram/ladder';
import { layoutCausal, type CausalLayout } from '@/lib/diagram/causal';

interface DiagramStripProps {
  module: typeof Module | null;
  isLoaded: boolean;
  mode: DiagramMode | null;
  coloring: DiagramColoring;
  side: DiagramSide;
  /** It paused the engine at a throw, or played it on */
  onPausedChange?: (paused: boolean) => void;
}

const RAIL = 'rgba(255, 255, 255, 0.45)';
const RUNG = 'rgba(255, 255, 255, 0.12)';
const THROW = 'rgba(255, 255, 255, 0.75)';
const PASS = '#7dd3fc';
const NOW = '#ff4444';
const LABEL_FONT = '11px monospace';

const toHexColor = (rgb: number) => `#${rgb.toString(16).padStart(6, '0')}`;

/** How each row is labelled (the juggler's letter in its body colour when several pass), and the throws coloured.
 * Layouts run time along x and the rows along y; a vertical strip draws them with the axes swapped. */
interface Style {
  jugglers: number;
  colors: string[];
  coloring: DiagramColoring;
  vertical: boolean;
  /** Across a vertical strip, the room each row's labels have before they reach the next row's */
  labelRoom: number;
}

/** The narrowest gap between neighbouring rows, or all of `across` for a single row */
const rowGap = (ys: number[], across: number) => {
  const sorted = [...new Set(ys)].sort((a, b) => a - b);
  let gap = across;
  for (let i = 1; i < sorted.length; i++) gap = Math.min(gap, sorted[i] - sorted[i - 1]);
  return gap;
};

/** A layout point where it is drawn */
const at = (style: Style, p: Point): Point => (style.vertical ? { x: p.y, y: p.x } : p);

const throwColor = (style: Style, beats: number, pass: boolean, objectColor?: string) => {
  if (style.coloring === 'throw') return valueColor(beats);
  if (style.coloring === 'object' && objectColor) return objectColor;
  return pass ? PASS : THROW;
};

/** Room for the row labels before the rows start: at the left, or at the top of a vertical strip */
const gutter = (style: Style) => (style.vertical ? 16 : style.jugglers > 1 ? 26 : 14);

const rowLabel = (ctx: CanvasRenderingContext2D, style: Style, juggler: number, hand: string, y: number) => {
  // across the top of a vertical strip, each row's letters side by side above it
  const letter = style.jugglers > 1 ? String.fromCharCode(65 + juggler) : '';
  let x = style.vertical ? y - (letter ? 3.5 : 0) : 3;
  const top = style.vertical ? 8 : y;
  ctx.textAlign = style.vertical ? 'center' : 'start';
  if (letter) {
    ctx.fillStyle = style.colors[juggler] ?? 'white';
    ctx.fillText(letter, x, top);
    x += style.vertical ? 7 : 11;
  }
  ctx.fillStyle = RAIL;
  ctx.fillText(hand, x, top);
  ctx.textAlign = 'start';
};

const line = (ctx: CanvasRenderingContext2D, from: Point, to: Point) => {
  ctx.beginPath();
  ctx.moveTo(from.x, from.y);
  ctx.lineTo(to.x, to.y);
  ctx.stroke();
};

const curve = (ctx: CanvasRenderingContext2D, from: Point, control: Point, to: Point) => {
  ctx.beginPath();
  ctx.moveTo(from.x, from.y);
  ctx.quadraticCurveTo(control.x, control.y, to.x, to.y);
  ctx.stroke();
};

const dot = (ctx: CanvasRenderingContext2D, at: Point, radius: number) => {
  ctx.beginPath();
  ctx.arc(at.x, at.y, radius, 0, 2 * Math.PI);
  ctx.fill();
};

/** A head at `to`, pointing along the curve's last direction and stopping short of the node there */
const arrowHead = (ctx: CanvasRenderingContext2D, control: Point, to: Point) => {
  const angle = Math.atan2(to.y - control.y, to.x - control.x);
  const tip = { x: to.x - 4 * Math.cos(angle), y: to.y - 4 * Math.sin(angle) };
  ctx.beginPath();
  ctx.moveTo(tip.x, tip.y);
  ctx.lineTo(tip.x - 7 * Math.cos(angle - 0.4), tip.y - 7 * Math.sin(angle - 0.4));
  ctx.lineTo(tip.x - 7 * Math.cos(angle + 0.4), tip.y - 7 * Math.sin(angle + 0.4));
  ctx.closePath();
  ctx.fill();
};

const nodeWithLabel = (
  ctx: CanvasRenderingContext2D, style: Style, node: Point, label: string, current: boolean, labelSide: number,
) => {
  const p = at(style, node);
  ctx.fillStyle = current ? NOW : 'white';
  dot(ctx, p, current ? 4 : 2.5);
  ctx.textAlign = 'center';
  if (style.vertical) {
    // a vertical strip's rows are too close for labels beside them: just before the throw instead, below the
    // row labels, and inside the strip, smaller if it is wider than the strip
    const across = ctx.canvas.clientWidth;
    if (p.y - 9 < gutter(style) + 6) {
      ctx.textAlign = 'start';
      return;
    }
    const width = ctx.measureText(label).width;
    const room = Math.min(across, style.labelRoom) - 4;
    const shrink = Math.min(1, room / width);
    if (shrink < 1) ctx.font = `${String(Math.max(6, Math.floor(11 * shrink)))}px monospace`;
    const half = Math.min(width * shrink, room) / 2 + 2;
    ctx.fillText(label, Math.min(Math.max(p.x, half), across - half), p.y - 9);
    ctx.font = LABEL_FONT;
  } else {
    ctx.fillText(label, p.x, p.y + labelSide * 10);
  }
  ctx.textAlign = 'start';
};

/** A ring around the throw the animation will pause at */
const targetRing = (
  ctx: CanvasRenderingContext2D, style: Style, nodes: { at: Point; time: number }[], target: number | null,
) => {
  if (target === null) return;
  ctx.strokeStyle = NOW;
  ctx.lineWidth = 1.5;
  for (const n of nodes) {
    if (!sameTime(n.time, target)) continue;
    const p = at(style, n.at);
    ctx.beginPath();
    ctx.arc(p.x, p.y, 7, 0, 2 * Math.PI);
    ctx.stroke();
  }
};

const nowLine = (ctx: CanvasRenderingContext2D, style: Style, x: number, across: number) => {
  ctx.strokeStyle = NOW;
  ctx.lineWidth = 1.5;
  line(ctx, at(style, { x, y: 0 }), at(style, { x, y: across }));
};

/** `length` is the strip's size along time and `across` its size across the rows */
const drawLadder = (ctx: CanvasRenderingContext2D, layout: LadderLayout, length: number, across: number, base: Style) => {
  const style = { ...base, labelRoom: rowGap(layout.rails.map(r => r.y), across) };
  const p = (q: Point) => at(style, q);
  ctx.lineWidth = 1;
  ctx.strokeStyle = RUNG;
  for (let i = 0; i < layout.rails.length; i += 2) {
    const [right, left] = [layout.rails[i], layout.rails[i + 1]];
    for (const x of layout.rungs) line(ctx, p({ x, y: right.y }), p({ x, y: left.y }));
  }

  for (const rail of layout.rails) {
    ctx.strokeStyle = RAIL;
    line(ctx, p({ x: gutter(style), y: rail.y }), p({ x: length, y: rail.y }));
    rowLabel(ctx, style, rail.juggler, rail.hand === 0 ? 'R' : 'L', rail.y);
  }

  ctx.lineWidth = 1.5;
  for (const c of layout.curves) {
    ctx.strokeStyle = throwColor(style, c.beats, c.kind === 'pass', c.objectColor);
    ctx.setLineDash(c.kind === 'hold' ? [3, 3] : []);
    curve(ctx, p(c.from), p(c.control), p(c.to));
  }
  ctx.setLineDash([]);

  for (const c of layout.curves) {
    if (!c.object) continue;
    ctx.fillStyle = style.coloring === 'plain' ? 'white' : throwColor(style, c.beats, false, c.objectColor);
    dot(ctx, p(c.object), 3.5);
  }

  for (const n of layout.nodes) nodeWithLabel(ctx, style, n.at, n.label, n.current, n.labelSide);
  nowLine(ctx, style, layout.nowX, across);
};

const drawCausal = (ctx: CanvasRenderingContext2D, layout: CausalLayout, length: number, across: number, base: Style) => {
  const style = { ...base, labelRoom: rowGap(layout.rows.map(r => r.y), across) };
  const p = (q: Point) => at(style, q);
  ctx.lineWidth = 1;
  for (const row of layout.rows) {
    ctx.strokeStyle = RUNG;
    line(ctx, p({ x: gutter(style), y: row.y }), p({ x: length, y: row.y }));
    rowLabel(ctx, style, row.juggler, row.hand === null ? '' : row.hand === 0 ? 'R' : 'L', row.y);
  }

  ctx.lineWidth = 1.5;
  for (const a of layout.arrows) {
    const color = a.current ? NOW : throwColor(style, a.beats, a.pass, a.objectColor);
    ctx.strokeStyle = color;
    ctx.fillStyle = color;
    curve(ctx, p(a.from), p(a.control), p(a.to));
    arrowHead(ctx, p(a.control), p(a.to));
  }

  for (const n of layout.nodes) nodeWithLabel(ctx, style, n.at, n.label, n.current, n.labelSide);
  nowLine(ctx, style, layout.nowX, across);
};

/** Where each side's strip goes, clear of the menu button, the zoom buttons and the camera presets; a side
 * strip's top is worked out as it is drawn (sideTop) */
const PLACEMENT: Record<DiagramSide, string> = {
  bottom: 'left-[10px] right-[10px] mx-auto max-w-[900px]',
  left: 'left-[10px] my-auto max-h-[760px]',
  right: 'right-[62px] sm:right-[56px] my-auto max-h-[760px]',
};

/** The strip gets at least this much height even when the siteswap above it is tall */
const MIN_SIDE_HEIGHT = 160;

/** The top of a side strip: below the menu button on the left of a wide screen, and below the siteswap and
 * title boxes across the top (data-overlay-box) where they reach over the strip, leaving it MIN_SIDE_HEIGHT */
const sideTop = (strip: HTMLElement, side: DiagramSide, bottom: number) => {
  const base = side === 'left' && window.matchMedia('(min-width: 640px)').matches ? 56 : 10;
  let top = base;
  const box = strip.getBoundingClientRect();
  const parent = strip.offsetParent?.getBoundingClientRect();
  const origin = parent?.top ?? 0;
  for (const overlay of document.querySelectorAll('[data-overlay-box]')) {
    const r = overlay.getBoundingClientRect();
    if (r.right > box.left && r.left < box.right) top = Math.max(top, r.bottom - origin + 8);
  }
  const limit = (parent?.height ?? window.innerHeight) - bottom - MIN_SIDE_HEIGHT;
  return Math.round(Math.max(base, Math.min(top, limit)));
};

/** Room kept below a side strip: above the camera presets, and on the left above the menu button on phones */
const sideBottom = (side: DiagramSide) => (side === 'left' ? 56 : 46);

/** The current pattern as a diagram along the bottom of the stage, or down one side, scrolling past a "now"
 * line. Clicking a throw pauses the animation when it is made; clicking again resumes. */
export const DiagramStrip = ({ module, isLoaded, mode, coloring, side, onPausedChange }: DiagramStripProps) => {
  const canvasRef = useRef<HTMLCanvasElement>(null);
  const stripRef = useRef<HTMLDivElement>(null);
  const [top, setTop] = useState(10);
  // across the rows: the strip's height, or its width when vertical
  const [thickness, setThickness] = useState(0);
  const clickRef = useRef<(at: Point) => void>(() => undefined);
  // The throw to pause at, on the diagram's clock (past the period until the clock wraps to it), kept when the
  // strip moves
  const pause = useRef<{ target: number | null; previous: number }>({ target: null, previous: 0 });
  const onPausedChangeRef = useRef(onPausedChange);
  useEffect(() => { onPausedChangeRef.current = onPausedChange; }, [onPausedChange]);

  useEffect(() => {
    // a throw picked before the diagram was turned off is not waited for after it is turned back on
    if (!mode) pause.current.target = null;
    if (!module || !isLoaded || !mode) return;
    let frame = 0;
    let key = '';
    let diagram: Diagram | null = null;
    let nodes: { at: Point; time: number }[] = [];
    const p = pause.current;

    clickRef.current = (at) => {
      if (!diagram) return;
      if (module._jm_get_paused()) {
        module._jm_set_paused(0);
        p.target = null;
        onPausedChangeRef.current?.(false);
        return;
      }
      const node = nodeAt(nodes, at);
      if (!node) return;
      const now = module._jm_get_diagram_time();
      p.target = node.time < now ? node.time + Math.ceil((now - node.time) / diagram.period) * diagram.period : node.time;
      p.previous = now;
    };

    const draw = () => {
      frame = requestAnimationFrame(draw);
      const nextKey = `${String(module._jm_get_engine())}|${module.ccall('jm_get_site', 'string', [], []) as string}`;
      if (nextKey !== key) {
        key = nextKey;
        diagram = parseDiagram(module.ccall('jm_get_diagram', 'string', [], []) as string);
        setThickness(diagram ? stripHeight(mode, diagram) : 0);
      }
      const canvas = canvasRef.current;
      const ctx = canvas?.getContext('2d');
      if (!canvas || !ctx || !diagram) return;
      if (side !== 'bottom' && stripRef.current) setTop(sideTop(stripRef.current, side, sideBottom(side)));

      const colored = module._jm_get_juggler_colors() !== 0;
      const style: Style = {
        coloring,
        vertical: side !== 'bottom',
        labelRoom: Infinity,
        jugglers: diagram.jugglers,
        colors: Array.from({ length: diagram.jugglers }, (_, j) =>
          colored ? toHexColor(module._jm_get_juggler_color(j)) : 'white'),
      };

      const scale = window.devicePixelRatio || 1;
      const width = canvas.clientWidth;
      const height = canvas.clientHeight;
      if (canvas.width !== Math.round(width * scale) || canvas.height !== Math.round(height * scale)) {
        canvas.width = Math.round(width * scale);
        canvas.height = Math.round(height * scale);
      }
      ctx.setTransform(scale, 0, 0, scale, 0, 0);
      ctx.clearRect(0, 0, width, height);
      ctx.font = LABEL_FONT;
      ctx.textBaseline = 'middle';
      const now = module._jm_get_diagram_time();
      if (p.target !== null) {
        if (now < p.previous) p.target -= diagram.period;
        if (now >= p.target) {
          module._jm_set_paused(1);
          p.target = null;
          onPausedChangeRef.current?.(true);
        }
      }
      p.previous = now;
      const objects = coloring === 'object'
        ? parseObjects(module.ccall('jm_get_diagram_objects', 'string', [], []) as string)
        : undefined;
      const [length, across] = style.vertical ? [height, width] : [width, height];
      if (mode === 'causal') {
        const layout = layoutCausal(diagram, now, length, across, objects);
        drawCausal(ctx, layout, length, across, style);
        nodes = layout.nodes;
      } else {
        const layout = layoutLadder(diagram, now, length, across, objects);
        drawLadder(ctx, layout, length, across, style);
        nodes = layout.nodes;
      }
      targetRing(ctx, style, nodes, p.target);
    };
    frame = requestAnimationFrame(draw);
    return () => { cancelAnimationFrame(frame); };
  }, [module, isLoaded, mode, coloring, side]);

  if (!mode || thickness === 0) return null;

  const vertical = side !== 'bottom';
  return (
    <div
      ref={stripRef}
      data-testid="diagram-strip"
      className={`fixed sm:absolute ${PLACEMENT[side]}`}
      style={{
        ...(vertical ? { top } : {}),
        bottom: `calc(${String(side === 'bottom' ? 46 : sideBottom(side))}px + var(--dock-height, 0px) + env(safe-area-inset-bottom, 0px))`,
        ...(vertical ? { width: thickness } : { height: thickness }),
        backgroundColor: 'rgba(0, 0, 0, 0.45)',
        borderRadius: '4px',
      }}
      onPointerDown={(e) => {
        e.stopPropagation();
        const box = e.currentTarget.getBoundingClientRect();
        const x = e.clientX - box.left, y = e.clientY - box.top;
        clickRef.current(vertical ? { x: y, y: x } : { x, y });
      }}
    >
      <canvas ref={canvasRef} style={{ display: 'block', width: '100%', height: '100%', cursor: 'pointer' }} />
    </div>
  );
};
