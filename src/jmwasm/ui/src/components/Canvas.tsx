import { useEffect, useRef, useState } from 'react';
import { useJMWasm } from '../hooks/useJMWasm';
import { useSiteswapInfo } from '../hooks/useSiteswapInfo';
import { RandomizeButton } from './RandomizeButton';
import { useOrbitCamera } from '../hooks/useOrbitCamera';
import { SiteswapOverlay } from './SiteswapOverlay';
import { CameraPresets } from './CameraPresets';
import { ZoomControls } from './ZoomControls';
import { ShareButton } from './ShareButton';
import { DiagramStrip } from './DiagramStrip';
import type { DiagramColoring, DiagramMode, DiagramSide } from '../lib/diagram/diagram';
import { RenderingMode } from '../constants/jmlib';
import { useI18nContext } from '../i18n/i18n-react';
import { applyPattern } from '../lib/engine';
import type { JugglingEngine } from '../constants/jmlib';
import { bodyToEngine, objectColoringToEngine, sceneToEngine, stageToEngine, type BodySetting, type ObjectColoring, type SceneSetting, type StageSetting } from '../hooks/useUrlParams';

interface CanvasProps {
  showSiteswap: boolean;
  diagram: DiagramMode | null;
  diagramColoring: DiagramColoring;
  diagramSide: DiagramSide;
  onAutoRotateChange: (v: boolean) => void;
  initialPattern: { name: string; site: string };
  initialStyle: string;
  initialEngine: JugglingEngine | null;
  initialHr: number;
  initialDr: number;
  initialMode: RenderingMode;
  initialAutoRotate: boolean;
  initialObjectType: number;
  initialSpeed: number;
  initialColorJugglers: boolean;
  initialFloor: SceneSetting;
  initialShadows: SceneSetting;
  initialBody: BodySetting;
  initialObjectColoring: ObjectColoring;
  initialStage: StageSetting;
  initialFeedWidth: number;
  initialSmooth: boolean;
  isRandomizing: boolean;
  canRandomize: boolean;
  onRandomizeChange: (on: boolean) => void;
  randomTitle?: string;
  randomTitleShown?: boolean;
  onBeforeShare?: () => void;
}

export const Canvas = ({ showSiteswap, diagram, diagramColoring, diagramSide, onAutoRotateChange, initialPattern, initialStyle, initialEngine, initialHr, initialDr, initialMode, initialAutoRotate, initialObjectType, initialSpeed, initialColorJugglers, initialFloor, initialShadows, initialBody, initialObjectColoring, initialStage, initialFeedWidth, initialSmooth, onBeforeShare, isRandomizing, canRandomize, onRandomizeChange, randomTitle, randomTitleShown }: CanvasProps) => {
  const canvasRef = useRef<HTMLCanvasElement>(null);
  const { module, isLoaded, error, init } = useJMWasm();
  const { LL } = useI18nContext();
  const siteswapRows = useSiteswapInfo(module, isLoaded, showSiteswap);
  const orbitRef = useOrbitCamera(module, isLoaded, onAutoRotateChange);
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
      module._jm_set_feed_width(initialFeedWidth);
      module._jm_set_smooth_changes(initialSmooth ? 1 : 0);
      applyPattern(module, initialPattern.name, initialPattern.site, initialStyle, null, initialHr, initialDr, initialEngine);
      module._jm_set_render_mode(initialMode);
      module._jm_set_autorotate(initialAutoRotate ? 1 : 0);
      module._jm_set_speed(initialSpeed);
      module._jm_set_juggler_colors(initialColorJugglers ? 1 : 0);
      module._jm_set_floor(sceneToEngine(initialFloor));
      module._jm_set_shadows(sceneToEngine(initialShadows));
      module._jm_set_legs(bodyToEngine(initialBody));
      module._jm_set_object_coloring(objectColoringToEngine(initialObjectColoring));
      module._jm_set_stage(stageToEngine(initialStage));
    }
  }, [isLoaded, module, init, initialPattern.name, initialPattern.site, initialStyle, initialEngine, initialHr, initialDr, initialMode, initialAutoRotate, initialObjectType, initialSpeed, initialColorJugglers, initialFloor, initialShadows, initialBody, initialObjectColoring, initialStage, initialFeedWidth, initialSmooth]);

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
      <SiteswapOverlay rows={siteswapRows} visible={showSiteswap} title={randomTitle} titleShown={randomTitleShown} />
      <DiagramStrip module={module} isLoaded={isLoaded} mode={diagram} coloring={diagramColoring} side={diagramSide} />
      <CameraPresets module={module} isLoaded={isLoaded} onAutoRotateChange={onAutoRotateChange} />
      <div
        className="fades-when-idle fixed sm:absolute right-[10px] bottom-[10px] sm:bottom-auto sm:top-[10px] flex flex-col items-end gap-2"
        style={{ pointerEvents: 'none' }}
      >
        <ZoomControls module={module} isLoaded={isLoaded} />
        <ShareButton module={module} onBeforeShare={onBeforeShare} />
        <RandomizeButton on={isRandomizing} disabled={!canRandomize} onChange={onRandomizeChange} />
      </div>
    </div>
  );
};
