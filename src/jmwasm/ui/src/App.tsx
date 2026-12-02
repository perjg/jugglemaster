import { useCallback, useEffect, useRef, useState } from 'react';
import { PATTERN_TITLE_MS } from './components/SiteswapOverlay';
import { Canvas } from './components/Canvas';
import { Menu } from './components/Menu';
import { useUrlParams, urlParamsToCanvas, objectTypeToParam, objectParamToType } from '@/hooks/useUrlParams';
import { useJMWasm } from '@/hooks/useJMWasm';
import { usePatternLibrary } from '@/hooks/usePatternLibrary';
import { useRandomizer } from '@/hooks/useRandomizer';
import { patternTitle, type ShufflePick } from '@/lib/patterns/shuffle';
import type { DiagramColoring, DiagramMode, DiagramSide } from '@/lib/diagram/diagram';
import { applyLibraryPattern, defineStyles, engineParam, paramToEngine, setFixedEngine, type EngineParam } from '@/lib/engine';
import { adjacentPattern, findCurrent, DR_DEF, HR_DEF, type CurrentPattern, type Pattern } from '@/lib/patterns';

// The height and dwell ratios a library pattern is juggled with, for the link
const ratios = (pattern: Pattern | null) => ({ hr: pattern?.hr ?? HR_DEF, dr: pattern?.dr ?? DR_DEF });
import { cn } from './lib/utils';
import './App.css';

function App() {
  const { initial, setParams } = useUrlParams();

  const canvasInit = urlParamsToCanvas(initial);

  const [isMenuOpen, setIsMenuOpen] = useState(false);
  const [showSiteswap, setShowSiteswap] = useState(initial.showSiteswap);
  const [autoRotate, setAutoRotate] = useState(initial.autoRotate);
  const [speed, setSpeed] = useState(initial.speed);
  const [colorJugglers, setColorJugglers] = useState(initial.colorJugglers);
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

  const { module, isLoaded } = useJMWasm();
  const { library } = usePatternLibrary();
  // Set before Canvas juggles the link's pattern, which may open in it
  const [fixedEngine, setFixedEngineParam] = useState<EngineParam>(() => {
    setFixedEngine(paramToEngine(initial.fixedEngine));
    return initial.fixedEngine;
  });
  // The pattern being juggled, for the menu and for stepping through its category
  const [current, setCurrent] = useState<CurrentPattern>({
    name: initial.name, site: initial.pattern, fromLibrary: initial.fromLibrary, categoryId: initial.categoryId,
  });

  useEffect(() => {
    if (module && isLoaded && library) defineStyles(module, library.styles);
  }, [module, isLoaded, library]);

  // Randomize applies the pick like a library choice, without adding it to recents
  const showRandomPattern = useCallback(({ pattern, object }: ShufflePick) => {
    if (!module) return;
    const style = applyLibraryPattern(module, pattern);
    module._jm_set_object_type(objectParamToType(object ?? ''));
    setCurrent({ name: pattern.name, site: pattern.data, fromLibrary: true, categoryId: pattern.categoryId });
    setParams({
      name: pattern.name, pattern: pattern.data, style, engine: engineParam(module), ...ratios(pattern),
      fromLibrary: true, categoryId: pattern.categoryId, object: object ?? '',
    });
    setEngineSync(n => n + 1);
    const title = patternTitle(pattern);
    clearTimeout(titleTimer.current);
    setRandomTitle(title ? { text: title, shown: true } : null);
    if (!title) return;
    titleTimer.current = window.setTimeout(() => {
      setRandomTitle(t => (t ? { ...t, shown: false } : t));
    }, PATTERN_TITLE_MS);
  }, [module, setParams]);

  const randomizer = useRandomizer(module, isLoaded, library, showRandomPattern, initial.randomize, randomizeInterval);

  // The previous or next pattern of the current one's category, in the engine being used (where it juggles
  // it) and its own style; not added to recents
  const stepPattern = useCallback((step: number) => {
    if (!module || !isLoaded || !library) return;
    const pattern = adjacentPattern(library, current, step);
    if (!pattern) return;
    const engine = module._jm_get_engine();
    randomizer.setRandomizing(false);
    const style = applyLibraryPattern(module, pattern);
    if (module._jm_get_engine() !== engine && module._jm_can_switch_engine() === 1) module._jm_set_engine(engine);
    setCurrent({ name: pattern.name, site: pattern.data, fromLibrary: true, categoryId: pattern.categoryId });
    setParams({
      name: pattern.name, pattern: pattern.data, style, engine: engineParam(module), ...ratios(pattern),
      fromLibrary: true, categoryId: pattern.categoryId, randomize: false,
    });
    setEngineSync(n => n + 1);
  }, [module, isLoaded, library, current, randomizer, setParams]);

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
    <div className="app">
      <Menu
        onOpenChange={setIsMenuOpen}
        showSiteswap={showSiteswap}
        onShowSiteswapChange={handleShowSiteswapChange}
        autoRotate={autoRotate}
        onAutoRotateChange={handleAutoRotateChange}
        colorJugglers={colorJugglers}
        onColorJugglersChange={handleColorJugglersChange}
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
        onPatternChange={(name, site, style, fromLibrary, categoryId) => {
          randomizer.setRandomizing(false);
          setCurrent({ name, site, fromLibrary, categoryId });
          const pattern = library ? findCurrent(library, { name, site, fromLibrary, categoryId }) : null;
          setParams({
            name, pattern: site, style, engine: module ? engineParam(module) : '', ...ratios(pattern),
            fromLibrary, categoryId, randomize: false,
          });
        }}
        onEngineChange={(engine: EngineParam) => { setParams({ engine }); }}
        fixedEngine={fixedEngine}
        onFixedEngineChange={(engine: EngineParam) => {
          setFixedEngineParam(engine);
          setParams({ fixedEngine: engine });
        }}
        engineSync={engineSync}
        onStyleChange={(style) => { setParams({ style }); }}
        onModeChange={(is3d) => { setParams({ mode: is3d ? '3d' : '2d' }); }}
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
          initialFeedWidth={canvasInit.initialFeedWidth}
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
