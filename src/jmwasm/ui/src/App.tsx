import { useCallback, useRef, useState } from 'react';
import { PATTERN_TITLE_MS } from './components/SiteswapOverlay';
import { Canvas } from './components/Canvas';
import { Menu } from './components/Menu';
import { useUrlParams, urlParamsToCanvas, objectTypeToParam, objectParamToType } from '@/hooks/useUrlParams';
import { useJMWasm } from '@/hooks/useJMWasm';
import { usePatternLibrary } from '@/hooks/usePatternLibrary';
import { useRandomizer } from '@/hooks/useRandomizer';
import { patternTitle, type ShufflePick } from '@/lib/patterns/shuffle';
import type { DiagramColoring, DiagramMode } from '@/lib/diagram/diagram';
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
  // Bumped when something other than the menu changes the pattern, so the menu re-reads the engine
  const [engineSync, setEngineSync] = useState(0);

  // The name of the pattern Randomize just picked, faded out after PATTERN_TITLE_MS
  const [randomTitle, setRandomTitle] = useState<{ text: string; shown: boolean } | null>(null);
  const titleTimer = useRef(0);

  const { module, isLoaded } = useJMWasm();
  const { library } = usePatternLibrary();

  // Randomize applies the pick like a library choice, without adding it to recents
  const showRandomPattern = useCallback(({ pattern, object }: ShufflePick) => {
    if (!module) return;
    const isJuggleSaver = pattern.source === 'js' || pattern.categoryName.includes('JuggleSaver');
    const style = isJuggleSaver ? 'JuggleSaver' : pattern.style;
    module.ccall('jm_set_pattern', null, ['string', 'string'], [pattern.name, pattern.data]);
    module.ccall('jm_set_style', null, ['string'], [style]);
    module._jm_set_object_type(objectParamToType(object ?? ''));
    setParams({
      name: pattern.name, pattern: pattern.data, style, fromLibrary: true, categoryId: pattern.categoryId,
      object: object ?? '',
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
        onRandomizeIntervalChange={handleRandomizeIntervalChange}
        initialStyle={initial.style}
        initialIs3D={initial.mode === '3d'}
        initialPatternSite={initial.pattern}
        initialFromLibrary={initial.fromLibrary}
        initialCategoryId={initial.categoryId}
        initialObjectType={canvasInit.initialObjectType}
        onObjectTypeChange={(t) => { setParams({ object: objectTypeToParam(t) }); }}
        onPatternChange={(name, site, style, fromLibrary, categoryId) => {
          randomizer.setRandomizing(false);
          setParams({ name, pattern: site, style, fromLibrary, categoryId, randomize: false });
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
          onAutoRotateChange={handleAutoRotateChange}
          initialPattern={canvasInit.initialPattern}
          initialStyle={canvasInit.initialStyle}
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
