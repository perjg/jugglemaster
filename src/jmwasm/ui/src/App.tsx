import { useCallback, useEffect, useRef, useState } from 'react';
import { PATTERN_TITLE_MS } from './components/SiteswapOverlay';
import { Canvas } from './components/Canvas';
import { Menu } from './components/Menu';
import { useUrlParams, urlParamsToCanvas, objectTypeToParam, objectParamToType, type BodySetting, type ObjectColoring, type SceneSetting, type StageSetting } from '@/hooks/useUrlParams';
import { useJMWasm } from '@/hooks/useJMWasm';
import { usePatternLibrary } from '@/hooks/usePatternLibrary';
import { useRandomizer } from '@/hooks/useRandomizer';
import { useIdle } from '@/hooks/useIdle';
import { patternTitle, type ShufflePick } from '@/lib/patterns/shuffle';
import type { DiagramColoring, DiagramMode, DiagramSide } from '@/lib/diagram/diagram';
import { applyLibraryPattern, defineStyles, engineParam, idToEngine, paramToEngine, setFixedEngine, setSmoothChanges, type EngineParam } from '@/lib/engine';
import { JugglingEngine, RenderingMode } from '@/constants/jmlib';
import {
  adjacentPattern, currentCategory, findCurrent, playOf, versionOfSite, DR_DEF, HR_DEF, type CurrentPattern,
  type EngineId, type ObjectName, type Pattern,
} from '@/lib/patterns';

// The height and dwell ratios a library pattern's site is juggled with, for the link
const ratios = (pattern: Pattern | null, site: string) => {
  const version = pattern ? versionOfSite(pattern, site) : null;
  const play = pattern && version ? playOf(pattern, version) : null;
  return { hr: play?.hr ?? HR_DEF, dr: play?.dr ?? DR_DEF };
};
import { cn } from './lib/utils';
import './App.css';

// How long the controls stay after the last input while Randomize runs
const CONTROLS_IDLE_MS = 4000;

function App() {
  const { initial, setParams } = useUrlParams();

  const canvasInit = urlParamsToCanvas(initial);

  const [isMenuOpen, setIsMenuOpen] = useState(false);
  const [showSiteswap, setShowSiteswap] = useState(initial.showSiteswap);
  const [autoRotate, setAutoRotate] = useState(initial.autoRotate);
  const [speed, setSpeed] = useState(initial.speed);
  const [colorJugglers, setColorJugglers] = useState(initial.colorJugglers);
  const [floor, setFloor] = useState(initial.floor);
  const [shadows, setShadows] = useState(initial.shadows);
  const [body, setBody] = useState(initial.body);
  const [objectColoring, setObjectColoring] = useState(initial.objectColoring);
  const [stage, setStage] = useState(initial.stage);
  const [feedWidth, setFeedWidth] = useState(initial.feedWidth);
  const [randomizeInterval, setRandomizeInterval] = useState(initial.randomizeInterval);
  const [diagram, setDiagram] = useState(initial.diagram);
  const [diagramColoring, setDiagramColoring] = useState(initial.diagramColoring);
  const [diagramSide, setDiagramSide] = useState(initial.diagramSide);
  // Bumped when something other than the menu changes the pattern, so the menu re-reads the engine
  const [engineSync, setEngineSync] = useState(0);

  // The name of the pattern Randomize just picked, faded out after PATTERN_TITLE_MS
  const [randomTitle, setRandomTitle] = useState<{ text: string; shown: boolean } | null>(null);
  const titleTimer = useRef(0);
  // The mode chosen in the menu; Randomize shows some patterns in 2D without changing it
  const modeRef = useRef(initial.mode);
  const randomTwoD = useRef(false);

  const { module, isLoaded } = useJMWasm();
  const { library } = usePatternLibrary();
  // Set before Canvas juggles the link's pattern, which may open in it
  const [fixedEngine, setFixedEngineParam] = useState<EngineParam>(() => {
    setFixedEngine(paramToEngine(initial.fixedEngine));
    return initial.fixedEngine;
  });
  const [smooth, setSmooth] = useState(() => {
    setSmoothChanges(initial.smooth);
    return initial.smooth;
  });
  // The pattern being juggled, for the menu and for stepping through its category
  const [current, setCurrent] = useState<CurrentPattern>({
    name: initial.name, site: initial.pattern, fromLibrary: initial.fromLibrary, categoryId: initial.categoryId,
    style: initial.style,
  });

  useEffect(() => {
    if (!module || !isLoaded || !library) return;
    defineStyles(module, library.styles);
    // a pattern that plays in one engine only plays its own version there, whatever the link asked for
    const pattern = findCurrent(library, current);
    if (pattern?.only && module._jm_get_engine() !== idToEngine(pattern.only)) {
      const object = objectTypeToParam(module._jm_get_object_type());
      const play = applyLibraryPattern(module, pattern, pattern.only);
      module._jm_set_object_type(objectParamToType(object));
      setCurrent(c => ({ ...c, site: play.site, style: play.style }));
      setParams({ pattern: play.site, style: play.style, hr: play.hr, dr: play.dr, engine: engineParam(module) });
      setEngineSync(n => n + 1);
    }
    // eslint-disable-next-line react-hooks/exhaustive-deps -- once the library and the engine are there
  }, [module, isLoaded, library]);

  // Randomize applies the pick like a library choice, without adding it to recents
  const showRandomPattern = useCallback(({ pattern, version, switchEngine, object, twoD }: ShufflePick) => {
    if (!module) return;
    const play = applyLibraryPattern(module, pattern, version, object);
    if (switchEngine && module._jm_can_switch_engine() === 1) {
      module._jm_set_engine(version === 'js' ? JugglingEngine.JUGGLEMASTER : JugglingEngine.JUGGLESAVER);
    }
    module._jm_set_object_type(objectParamToType(object ?? ''));
    randomTwoD.current = twoD && module._jm_get_engine() === JugglingEngine.JUGGLEMASTER;
    module._jm_set_render_mode(randomTwoD.current || modeRef.current === '2d' ? RenderingMode.OPENGL_2D : RenderingMode.OPENGL_3D);
    const categoryId = pattern.categories[0];
    setCurrent({ name: pattern.name, site: play.site, fromLibrary: true, categoryId, style: play.style });
    setParams({
      name: pattern.name, pattern: play.site, style: play.style, engine: engineParam(module), hr: play.hr,
      dr: play.dr, fromLibrary: true, categoryId, object: object ?? '',
    });
    setEngineSync(n => n + 1);
    const title = patternTitle(pattern.name, play.site);
    clearTimeout(titleTimer.current);
    setRandomTitle(title ? { text: title, shown: true } : null);
    if (!title) return;
    titleTimer.current = window.setTimeout(() => {
      setRandomTitle(t => (t ? { ...t, shown: false } : t));
    }, PATTERN_TITLE_MS);
  }, [module, setParams]);

  const randomizer = useRandomizer(module, isLoaded, library, showRandomPattern, initial.randomize, randomizeInterval);
  // While Randomize runs, the controls fade out until the next input
  const idle = useIdle(randomizer.isRandomizing && !isMenuOpen, CONTROLS_IDLE_MS);

  // Leaving Randomize puts back the menu's mode
  useEffect(() => {
    if (randomizer.isRandomizing || !module || !randomTwoD.current) return;
    randomTwoD.current = false;
    module._jm_set_render_mode(modeRef.current === '2d' ? RenderingMode.OPENGL_2D : RenderingMode.OPENGL_3D);
  }, [randomizer.isRandomizing, module]);

  // The previous or next pattern of the current one's category, in the engine being used (where it juggles
  // it) and its own style; not added to recents
  const stepPattern = useCallback((step: number) => {
    if (!module || !isLoaded || !library) return;
    const here = findCurrent(library, current);
    const pattern = adjacentPattern(library, current, step);
    if (!here || !pattern) return;
    const categoryId = currentCategory(here, current);
    const engine = module._jm_get_engine();
    const version: EngineId = engine === 1 ? 'js' : 'jm';
    randomizer.setRandomizing(false);
    // the object chosen stays, with the site JuggleSaver has for it
    const object = objectTypeToParam(module._jm_get_object_type());
    const play = applyLibraryPattern(module, pattern, pattern[version] && !pattern.only ? version : undefined,
      object === '' ? null : object);
    if (module._jm_get_engine() !== engine && !pattern.only && module._jm_can_switch_engine() === 1) {
      module._jm_set_engine(engine);
    }
    setCurrent({ name: pattern.name, site: play.site, fromLibrary: true, categoryId, style: play.style });
    setParams({
      name: pattern.name, pattern: play.site, style: play.style, engine: engineParam(module), hr: play.hr,
      dr: play.dr, fromLibrary: true, categoryId, randomize: false,
    });
    setEngineSync(n => n + 1);
  }, [module, isLoaded, library, current, randomizer, setParams]);

  // Plays another version of the current library pattern (the engine switch, or a site made for the
  // chosen object), keeping the object type and every other setting
  const playLibraryPattern = useCallback((pattern: Pattern, version: EngineId, objectType: number) => {
    if (!module || !isLoaded) return;
    const object = objectTypeToParam(objectType);
    const play = applyLibraryPattern(module, pattern, version, object === '' ? null : object as ObjectName);
    module._jm_set_object_type(objectType);
    setCurrent(c => ({ ...c, name: pattern.name, site: play.site, fromLibrary: true, style: play.style }));
    setParams({
      name: pattern.name, pattern: play.site, style: play.style, engine: engineParam(module), hr: play.hr, dr: play.dr,
      fromLibrary: true,
    });
    setEngineSync(n => n + 1);
  }, [module, isLoaded, setParams]);

  // [ and ] step through the category, unless typing
  useEffect(() => {
    const onKey = (e: KeyboardEvent) => {
      if (e.metaKey || e.ctrlKey || e.altKey || (e.key !== '[' && e.key !== ']')) return;
      const target = e.target as HTMLElement | null;
      if (target && (target.isContentEditable || ['INPUT', 'TEXTAREA', 'SELECT'].includes(target.tagName))) return;
      e.preventDefault();
      stepPattern(e.key === '[' ? -1 : 1);
    };
    window.addEventListener('keydown', onKey);
    return () => { window.removeEventListener('keydown', onKey); };
  }, [stepPattern]);

  const handleRandomizeChange = (on: boolean) => {
    randomizer.setRandomizing(on);
    setParams({ randomize: on });
    if (!on) setRandomTitle(null);
  };

  const handleShowSiteswapChange = (v: boolean) => {
    setShowSiteswap(v);
    setParams({ showSiteswap: v });
  };

  const handleAutoRotateChange = (v: boolean) => {
    setAutoRotate(v);
    setParams({ autoRotate: v });
  };

  const handleColorJugglersChange = (v: boolean) => {
    setColorJugglers(v);
    setParams({ colorJugglers: v });
  };

  const handleFloorChange = (v: SceneSetting) => {
    setFloor(v);
    setParams({ floor: v });
  };

  const handleShadowsChange = (v: SceneSetting) => {
    setShadows(v);
    setParams({ shadows: v });
  };

  const handleBodyChange = (v: BodySetting) => {
    setBody(v);
    setParams({ body: v });
  };

  const handleObjectColoringChange = (v: ObjectColoring) => {
    setObjectColoring(v);
    setParams({ objectColoring: v });
  };

  const handleStageChange = (v: StageSetting) => {
    setStage(v);
    setParams({ stage: v });
  };

  const handleRandomizeIntervalChange = (v: number) => {
    setRandomizeInterval(v);
    setParams({ randomizeInterval: v });
  };

  const handleDiagramChange = (v: DiagramMode | null) => {
    setDiagram(v);
    setParams({ diagram: v });
  };

  const handleDiagramColoringChange = (v: DiagramColoring) => {
    setDiagramColoring(v);
    setParams({ diagramColoring: v });
  };

  const handleDiagramSideChange = (v: DiagramSide) => {
    setDiagramSide(v);
    setParams({ diagramSide: v });
  };

  const handleFeedWidthChange = (v: number) => {
    setFeedWidth(v);
    setParams({ feedWidth: v });
  };

  // URL writes only on commit: browsers throttle history.replaceState, and a
  // slider drag fires a change per step
  const handleSpeedChange = (v: number) => {
    setSpeed(v);
  };

  const handleSpeedCommit = (v: number) => {
    setSpeed(v);
    setParams({ speed: v });
  };

  // Everything else writes the URL on change; speed commits on slider release,
  // so flush it before a share link is built
  const handleBeforeShare = () => {
    setParams({ speed });
  };

  return (
    <div className="app" data-idle={idle || undefined}>
      <Menu
        onOpenChange={setIsMenuOpen}
        showSiteswap={showSiteswap}
        onShowSiteswapChange={handleShowSiteswapChange}
        autoRotate={autoRotate}
        onAutoRotateChange={handleAutoRotateChange}
        colorJugglers={colorJugglers}
        onColorJugglersChange={handleColorJugglersChange}
        floor={floor}
        onFloorChange={handleFloorChange}
        shadows={shadows}
        onShadowsChange={handleShadowsChange}
        body={body}
        onBodyChange={handleBodyChange}
        objectColoring={objectColoring}
        onObjectColoringChange={handleObjectColoringChange}
        stage={stage}
        onStageChange={handleStageChange}
        feedWidth={feedWidth}
        onFeedWidthChange={handleFeedWidthChange}
        speed={speed}
        onSpeedChange={handleSpeedChange}
        onSpeedCommit={handleSpeedCommit}
        randomizeInterval={randomizeInterval}
        diagram={diagram}
        onDiagramChange={handleDiagramChange}
        diagramColoring={diagramColoring}
        onDiagramColoringChange={handleDiagramColoringChange}
        diagramSide={diagramSide}
        onDiagramSideChange={handleDiagramSideChange}
        onRandomizeIntervalChange={handleRandomizeIntervalChange}
        initialStyle={initial.style}
        initialIs3D={initial.mode === '3d'}
        initialFromLibrary={initial.fromLibrary}
        initialObjectType={canvasInit.initialObjectType}
        onObjectTypeChange={(t) => { setParams({ object: objectTypeToParam(t) }); }}
        current={current}
        onStepPattern={stepPattern}
        onPlayLibraryPattern={playLibraryPattern}
        onPatternChange={(name, site, style, fromLibrary, categoryId, played) => {
          randomizer.setRandomizing(false);
          setCurrent({ name, site, fromLibrary, categoryId, style });
          const pattern = library ? findCurrent(library, { name, site, fromLibrary, categoryId, style }) : null;
          setParams({
            name, pattern: site, style, engine: module ? engineParam(module) : '', ...(played ?? ratios(pattern, site)),
            fromLibrary, categoryId, randomize: false,
          });
        }}
        onEngineChange={(engine: EngineParam) => { setParams({ engine }); }}
        fixedEngine={fixedEngine}
        onFixedEngineChange={(engine: EngineParam) => {
          setFixedEngineParam(engine);
          setParams({ fixedEngine: engine });
        }}
        smooth={smooth}
        onSmoothChange={(on: boolean) => {
          setSmoothChanges(on);
          setSmooth(on);
          setParams({ smooth: on });
        }}
        engineSync={engineSync}
        onStyleChange={(style) => { setParams({ style }); }}
        onModeChange={(is3d) => {
          modeRef.current = is3d ? '3d' : '2d';
          randomTwoD.current = false;
          setParams({ mode: modeRef.current });
        }}
      />
      <div
        className={cn(
          'flex-1 h-full transition-all duration-200 ease-in-out',
          isMenuOpen && 'sm:ml-80'
        )}
      >
        <Canvas
          showSiteswap={showSiteswap}
          diagram={diagram}
          diagramColoring={diagramColoring}
          diagramSide={diagramSide}
          onAutoRotateChange={handleAutoRotateChange}
          initialPattern={canvasInit.initialPattern}
          initialStyle={canvasInit.initialStyle}
          initialEngine={canvasInit.initialEngine}
          initialHr={canvasInit.initialHr}
          initialDr={canvasInit.initialDr}
          initialMode={canvasInit.initialMode}
          initialAutoRotate={initial.autoRotate}
          initialObjectType={canvasInit.initialObjectType}
          initialSpeed={canvasInit.initialSpeed}
          initialColorJugglers={canvasInit.initialColorJugglers}
          initialFloor={canvasInit.initialFloor}
          initialShadows={canvasInit.initialShadows}
          initialBody={canvasInit.initialBody}
          initialObjectColoring={canvasInit.initialObjectColoring}
          initialStage={canvasInit.initialStage}
          initialFeedWidth={canvasInit.initialFeedWidth}
          initialSmooth={canvasInit.initialSmooth}
          onBeforeShare={handleBeforeShare}
          isRandomizing={randomizer.isRandomizing}
          canRandomize={randomizer.canRandomize}
          onRandomizeChange={handleRandomizeChange}
          randomTitle={randomizer.isRandomizing ? randomTitle?.text : undefined}
          randomTitleShown={randomTitle?.shown ?? false}
        />
      </div>
    </div>
  );
}

export default App;
