import { useEffect, useRef, useState } from 'react';
import { nodeAt, parseDiagram, parseObjects, sameTime, stripHeight, valueColor, type Diagram, type DiagramColoring, type DiagramMode, type Point } from '@/lib/diagram/diagram';
import { layoutLadder, type LadderLayout } from '@/lib/diagram/ladder';
import { layoutCausal, type CausalLayout } from '@/lib/diagram/causal';

interface DiagramStripProps {
  module: typeof Module | null;
  isLoaded: boolean;
  mode: DiagramMode | null;
  coloring: DiagramColoring;
}

const RAIL = 'rgba(255, 255, 255, 0.45)';
const RUNG = 'rgba(255, 255, 255, 0.12)';
const THROW = 'rgba(255, 255, 255, 0.75)';
const PASS = '#7dd3fc';
const NOW = '#ff4444';
const LABEL_FONT = '11px monospace';

const toHexColor = (rgb: number) => `#${rgb.toString(16).padStart(6, '0')}`;

/** How each row is labelled (the juggler's letter in its body colour when several pass), and the throws coloured */
interface Style {
  jugglers: number;
  colors: string[];
  coloring: DiagramColoring;
}

const throwColor = (style: Style, beats: number, pass: boolean, objectColor?: string) => {
  if (style.coloring === 'throw') return valueColor(beats);
  if (style.coloring === 'object' && objectColor) return objectColor;
  return pass ? PASS : THROW;
};

const gutter = (style: Style) => (style.jugglers > 1 ? 26 : 14);

const rowLabel = (ctx: CanvasRenderingContext2D, style: Style, juggler: number, hand: string, y: number) => {
  let x = 3;
  if (style.jugglers > 1) {
    ctx.fillStyle = style.colors[juggler] ?? 'white';
    ctx.fillText(String.fromCharCode(65 + juggler), x, y);
    x += 11;
  }
  ctx.fillStyle = RAIL;
  ctx.fillText(hand, x, y);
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

const nodeWithLabel = (ctx: CanvasRenderingContext2D, at: Point, label: string, current: boolean, labelSide: number) => {
  ctx.fillStyle = current ? NOW : 'white';
  dot(ctx, at, current ? 4 : 2.5);
  ctx.textAlign = 'center';
  ctx.fillText(label, at.x, at.y + labelSide * 10);
  ctx.textAlign = 'start';
};

/** A ring around the throw the animation will pause at */
const targetRing = (ctx: CanvasRenderingContext2D, nodes: { at: Point; time: number }[], target: number | null) => {
  if (target === null) return;
  ctx.strokeStyle = NOW;
  ctx.lineWidth = 1.5;
  for (const n of nodes) {
    if (!sameTime(n.time, target)) continue;
    ctx.beginPath();
    ctx.arc(n.at.x, n.at.y, 7, 0, 2 * Math.PI);
    ctx.stroke();
  }
};

const nowLine = (ctx: CanvasRenderingContext2D, x: number, height: number) => {
  ctx.strokeStyle = NOW;
  ctx.lineWidth = 1.5;
  line(ctx, { x, y: 0 }, { x, y: height });
};

const drawLadder = (ctx: CanvasRenderingContext2D, layout: LadderLayout, width: number, height: number, style: Style) => {
  ctx.lineWidth = 1;
  ctx.strokeStyle = RUNG;
  for (let i = 0; i < layout.rails.length; i += 2) {
    const [right, left] = [layout.rails[i], layout.rails[i + 1]];
    for (const x of layout.rungs) line(ctx, { x, y: right.y }, { x, y: left.y });
  }

  for (const rail of layout.rails) {
    ctx.strokeStyle = RAIL;
    line(ctx, { x: gutter(style), y: rail.y }, { x: width, y: rail.y });
    rowLabel(ctx, style, rail.juggler, rail.hand === 0 ? 'R' : 'L', rail.y);
  }

  ctx.lineWidth = 1.5;
  for (const c of layout.curves) {
    ctx.strokeStyle = throwColor(style, c.beats, c.kind === 'pass', c.objectColor);
    ctx.setLineDash(c.kind === 'hold' ? [3, 3] : []);
    curve(ctx, c.from, c.control, c.to);
  }
  ctx.setLineDash([]);

  for (const c of layout.curves) {
    if (!c.object) continue;
    ctx.fillStyle = style.coloring === 'plain' ? 'white' : throwColor(style, c.beats, false, c.objectColor);
    dot(ctx, c.object, 3.5);
  }

  for (const n of layout.nodes) nodeWithLabel(ctx, n.at, n.label, n.current, n.labelSide);
  nowLine(ctx, layout.nowX, height);
};

const drawCausal = (ctx: CanvasRenderingContext2D, layout: CausalLayout, width: number, height: number, style: Style) => {
  ctx.lineWidth = 1;
  for (const row of layout.rows) {
    ctx.strokeStyle = RUNG;
    line(ctx, { x: gutter(style), y: row.y }, { x: width, y: row.y });
    rowLabel(ctx, style, row.juggler, row.hand === null ? '' : row.hand === 0 ? 'R' : 'L', row.y);
  }

  ctx.lineWidth = 1.5;
  for (const a of layout.arrows) {
    const color = a.current ? NOW : throwColor(style, a.beats, a.pass, a.objectColor);
    ctx.strokeStyle = color;
    ctx.fillStyle = color;
    curve(ctx, a.from, a.control, a.to);
    arrowHead(ctx, a.control, a.to);
  }

  for (const n of layout.nodes) nodeWithLabel(ctx, n.at, n.label, n.current, n.labelSide);
  nowLine(ctx, layout.nowX, height);
};

/** The current pattern as a diagram along the bottom of the stage, scrolling past a "now" line. Clicking a
 * throw pauses the animation when it is made; clicking again resumes. */
export const DiagramStrip = ({ module, isLoaded, mode, coloring }: DiagramStripProps) => {
  const canvasRef = useRef<HTMLCanvasElement>(null);
  const [height, setHeight] = useState(0);
  const clickRef = useRef<(at: Point) => void>(() => undefined);

  useEffect(() => {
    if (!module || !isLoaded || !mode) return;
    let frame = 0;
    let key = '';
    let diagram: Diagram | null = null;
    let nodes: { at: Point; time: number }[] = [];
    // The throw to pause at, on the diagram's clock: past the period until the clock wraps to it
    let target: number | null = null;
    let previous = 0;

    clickRef.current = (at) => {
      if (!diagram) return;
      if (module._jm_get_paused()) {
        module._jm_set_paused(0);
        target = null;
        return;
      }
      const node = nodeAt(nodes, at);
      if (!node) return;
      const now = module._jm_get_diagram_time();
      target = node.time < now ? node.time + Math.ceil((now - node.time) / diagram.period) * diagram.period : node.time;
      previous = now;
    };

    const draw = () => {
      frame = requestAnimationFrame(draw);
      const nextKey = `${String(module._jm_get_engine())}|${module.ccall('jm_get_site', 'string', [], []) as string}`;
      if (nextKey !== key) {
        key = nextKey;
        diagram = parseDiagram(module.ccall('jm_get_diagram', 'string', [], []) as string);
        setHeight(diagram ? stripHeight(mode, diagram) : 0);
      }
      const canvas = canvasRef.current;
      const ctx = canvas?.getContext('2d');
      if (!canvas || !ctx || !diagram) return;

      const colored = module._jm_get_juggler_colors() !== 0;
      const style: Style = {
        coloring,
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
      if (target !== null) {
        if (now < previous) target -= diagram.period;
        if (now >= target) {
          module._jm_set_paused(1);
          target = null;
        }
      }
      previous = now;
      const objects = coloring === 'object'
        ? parseObjects(module.ccall('jm_get_diagram_objects', 'string', [], []) as string)
        : undefined;
      if (mode === 'causal') {
        const layout = layoutCausal(diagram, now, width, height, objects);
        drawCausal(ctx, layout, width, height, style);
        nodes = layout.nodes;
      } else {
        const layout = layoutLadder(diagram, now, width, height, objects);
        drawLadder(ctx, layout, width, height, style);
        nodes = layout.nodes;
      }
      targetRing(ctx, nodes, target);
    };
    frame = requestAnimationFrame(draw);
    return () => { cancelAnimationFrame(frame); };
  }, [module, isLoaded, mode, coloring]);

  if (!mode || height === 0) return null;

  return (
    <div
      data-testid="diagram-strip"
      className="fixed sm:absolute left-[10px] right-[62px] sm:right-[10px] mx-auto max-w-[900px]"
      style={{
        bottom: 'calc(46px + env(safe-area-inset-bottom, 0px))',
        height,
        backgroundColor: 'rgba(0, 0, 0, 0.45)',
        borderRadius: '4px',
      }}
      onPointerDown={(e) => {
        e.stopPropagation();
        const box = e.currentTarget.getBoundingClientRect();
        clickRef.current({ x: e.clientX - box.left, y: e.clientY - box.top });
      }}
    >
      <canvas ref={canvasRef} style={{ display: 'block', width: '100%', height: '100%', cursor: 'pointer' }} />
    </div>
  );
};
