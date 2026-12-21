import { useEffect, useRef, useState, type ReactNode } from 'react';
import { useJMWasm } from '../hooks/useJMWasm';
import { useSiteswapInfo } from '../hooks/useSiteswapInfo';
import { useOrbitCamera } from '../hooks/useOrbitCamera';
import { SiteswapOverlay } from './SiteswapOverlay';
import { DiagramStrip } from './DiagramStrip';
import type { DiagramColoring, DiagramMode, DiagramSide } from '../lib/diagram/diagram';
import { RenderingMode } from '../constants/jmlib';
import { useI18nContext } from '../i18n/i18n-react';
import { applyPattern } from '../lib/engine';
import type { JugglingEngine } from '../constants/jmlib';
import { STYLE_SETTING, bodyToEngine, decorationToEngine, styleToEngine, objectColoringToEngine, sceneToEngine, stageToEngine, trailsToEngine, cameraToEngine, followToEngine, type BodySetting, type DecorationParam, type ObjectColoring, type StyleSetting, type SceneSetting, type StageSetting, type TrailsSetting, type CameraMotion, type FollowSetting } from '../hooks/useUrlParams';

interface CanvasProps {
  showSiteswap: boolean;
  diagram: DiagramMode | null;
  diagramColoring: DiagramColoring;
  diagramSide: DiagramSide;
  /** The camera was turned by hand, which stops it moving on its own */
  onCameraTurned: () => void;
  /** A double-click on the stage: the camera turning round or still */
  onToggleRotate: () => void;
  initialPattern: { name: string; site: string };
  initialStyle: string;
  initialEngine: JugglingEngine | null;
  initialHr: number;
  initialDr: number;
  initialMode: RenderingMode;
  initialObjectType: number;
  initialDecoration: DecorationParam;
  initialStyles: Record<StyleSetting, string>;
  initialSpeed: number;
  initialColorJugglers: boolean;
  initialHands: boolean;
  initialFloor: SceneSetting;
  initialShadows: SceneSetting;
  initialBody: BodySetting;
  initialObjectColoring: ObjectColoring;
  initialStage: StageSetting;
  initialTrails: TrailsSetting;
  initialCamera: CameraMotion;
  initialFollow: FollowSetting;
  initialFeedWidth: number;
  initialSmooth: boolean;
  /** The link's pattern and settings are in the engine */
  onApplied?: () => void;
  /** The diagram paused the engine at a throw, or played it on */
  onPausedChange?: (paused: boolean) => void;
  patternTitle?: string;
  patternTitleShown?: boolean;
  /** The controls drawn over the stage */
  children?: ReactNode;
}

export const Canvas = ({ showSiteswap, diagram, diagramColoring, diagramSide, onCameraTurned, onToggleRotate, initialPattern, initialStyle, initialEngine, initialHr, initialDr, initialMode, initialObjectType, initialDecoration, initialStyles, initialSpeed, initialColorJugglers, initialHands, initialFloor, initialShadows, initialBody, initialObjectColoring, initialStage, initialTrails, initialCamera, initialFollow, initialFeedWidth, initialSmooth, onApplied, onPausedChange, patternTitle, patternTitleShown, children }: CanvasProps) => {
  const canvasRef = useRef<HTMLCanvasElement>(null);
  const { module, isLoaded, error, init } = useJMWasm();
  const { LL } = useI18nContext();
  const siteswapRows = useSiteswapInfo(module, isLoaded, showSiteswap);
  const orbitRef = useOrbitCamera(module, isLoaded, onCameraTurned, onToggleRotate);
  const [initFailed, setInitFailed] = useState(false);

  useEffect(() => {
    if (isLoaded && module && canvasRef.current) {
      const canvas = canvasRef.current;
      if (!init(canvas.width, canvas.height)) {
        // WebGL context creation failed inside the engine — a silent black
        // canvas otherwise
        const t = setTimeout(() => { setInitFailed(true); }, 0);
        return () => { clearTimeout(t); };
      }

      module._jm_set_object_type(initialObjectType);
      module._jm_set_club_decoration(decorationToEngine(initialDecoration));
      for (const [kind, setting] of Object.entries(STYLE_SETTING)) {
        module._jm_set_object_style(Number(kind), styleToEngine(Number(kind), initialStyles[setting]));
      }
      module._jm_set_feed_width(initialFeedWidth);
      module._jm_set_smooth_changes(initialSmooth ? 1 : 0);
      applyPattern(module, initialPattern.name, initialPattern.site, initialStyle, null, initialHr, initialDr, initialEngine);
      module._jm_set_render_mode(initialMode);
      module._jm_set_speed(initialSpeed);
      module._jm_set_hands(initialHands ? 1 : 0);
      module._jm_set_juggler_colors(initialColorJugglers ? 1 : 0);
      module._jm_set_floor(sceneToEngine(initialFloor));
      module._jm_set_shadows(sceneToEngine(initialShadows));
      module._jm_set_legs(bodyToEngine(initialBody));
      module._jm_set_object_coloring(objectColoringToEngine(initialObjectColoring));
      module._jm_set_stage(stageToEngine(initialStage));
      module._jm_set_trails(trailsToEngine(initialTrails));
      module._jm_set_camera_motion(cameraToEngine(initialCamera));
      module._jm_set_follow(followToEngine(initialFollow));
      onApplied?.();
    }
  }, [isLoaded, module, init, onApplied, initialPattern.name, initialPattern.site, initialStyle, initialEngine, initialHr, initialDr, initialMode, initialObjectType, initialDecoration, initialStyles, initialSpeed, initialColorJugglers, initialHands, initialFloor, initialShadows, initialBody, initialObjectColoring, initialStage, initialTrails, initialCamera, initialFollow, initialFeedWidth, initialSmooth]);

  useEffect(() => {
    if (!canvasRef.current || !module || !isLoaded) {
      return;
    }

    const canvas = canvasRef.current;

    const handleResize = () => {
      const rect = canvas.getBoundingClientRect();
      canvas.width = rect.width;
      canvas.height = rect.height;
      module._jm_resize(canvas.width, canvas.height);
    };

    window.addEventListener('resize', handleResize);

    const resizeObserver = new ResizeObserver(() => {
      handleResize();
    });

    resizeObserver.observe(canvas);
    handleResize();

    return () => {
      window.removeEventListener('resize', handleResize);
      resizeObserver.disconnect();
    };
  }, [module, isLoaded]);

  const errorText = error !== null
    ? LL.error.wasmLoadFailed({ message: error.message })
    : initFailed
      ? LL.error.initFailed()
      : null;

  if (errorText !== null) {
    return (
      <div className="flex h-full flex-col items-center justify-center gap-3 p-6 text-center">
        <p className="max-w-md text-sm text-destructive">{errorText}</p>
        <p className="max-w-md break-all font-mono text-[10px] text-muted-foreground">
          {navigator.userAgent}
        </p>
      </div>
    );
  }

  if (!isLoaded) {
    return (
      <div className="loading-container">
        <div className="spinner"></div>
      </div>
    );
  }

  return (
    <div
      ref={orbitRef}
      style={{ position: 'relative', width: '100%', height: '100%', touchAction: 'none' }}
    >
      <canvas
        id="canvas"
        ref={canvasRef}
        width={800}
        height={600}
        style={{ display: 'block', width: '100%', height: '100%' }}
      />
      <SiteswapOverlay rows={siteswapRows} visible={showSiteswap} title={patternTitle} titleShown={patternTitleShown} />
      <DiagramStrip module={module} isLoaded={isLoaded} mode={diagram} coloring={diagramColoring} side={diagramSide}
        onPausedChange={onPausedChange} />
      {children}
    </div>
  );
};
