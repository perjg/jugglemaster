import { useCallback, useEffect, useMemo, useRef, useState } from 'react';
import { PATTERN_TITLE_MS } from './components/SiteswapOverlay';
import { Canvas } from './components/Canvas';
import { Menu, type EngineState, type MenuRequest, type ObjectChoices } from './components/Menu';
import { QuickBar } from './components/QuickBar';
import { HelpOverlay } from './components/HelpOverlay';
import { PatternInfo } from './components/PatternInfo';
import { PassingEditor } from './components/PassingEditor';
import { useShareSheet } from './components/ShareSheet';
import { CAMERA_ORDER, DEFAULT_PINNED, QUICK_CONTROLS, commandForKey, stepSpeed, type CommandId, type QuickControl } from '@/lib/commands';
import { zoomIn, zoomOut } from '@/lib/zoom';
import { BLANK_SITE, checkPassing } from '@/lib/passingGrid';
import { useI18nContext } from '@/i18n/i18n-react';
import { SPEED_DEFAULT, SPEED_MAX, SPEED_MIN, useUrlParams, urlParamsToCanvas, objectTypeToParam, objectParamToType, bodyToEngine, objectColoringToEngine, sceneToEngine, stageToEngine, decorationToEngine, engineToDecoration, engineToStyle, styleToEngine, STYLE_SETTING, type StyleSetting, type BodySetting, type DecorationParam, type ObjectColoring, type SceneSetting, trailsToEngine, type StageSetting, type TrailsSetting, CAMERA_MOTIONS, followChoices, cameraToEngine, followToEngine, type CameraMotion, type FollowSetting } from '@/hooks/useUrlParams';
import { useJMWasm } from '@/hooks/useJMWasm';
import { usePatternLibrary } from '@/hooks/usePatternLibrary';
import { useRandomizer, type FavoriteSource } from '@/hooks/useRandomizer';
import { useIdle } from '@/hooks/useIdle';
import { useScreenWakeLock } from '@/hooks/useScreenWakeLock';
import { useGenerator } from '@/hooks/useGenerator';
import { patternTitle, type ShufflePick } from '@/lib/patterns/shuffle';
import type { DiagramColoring, DiagramMode, DiagramSide } from '@/lib/diagram/diagram';
import { applyLibraryPattern, applyObjectStyle, applyPattern, defineStyles, engineParam, idToEngine, paramToEngine, setFixedEngine, setSmoothChanges, JUGGLESAVER_STYLE, type EngineParam } from '@/lib/engine';
import { JugglingEngine, ObjectType, RenderingMode } from '@/constants/jmlib';
import {
  adjacentCategory, adjacentPattern, currentCategory, findCurrent, playOf, versionOfSite, DR_DEF, HR_DEF, type CurrentPattern,
  type EngineId, type Pattern,
} from '@/lib/patterns';
import { objectKind, objectSiteName } from '@/lib/objects';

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
  const { initial, opensAtRandom, setParams } = useUrlParams();
  const { LL } = useI18nContext();

  const canvasInit = useMemo(() => urlParamsToCanvas(initial), [initial]);

  const [isMenuOpen, setIsMenuOpen] = useState(false);
  const [showSiteswap, setShowSiteswap] = useState(initial.showSiteswap);
  const [camera, setCamera] = useState(initial.camera);
  const [follow, setFollow] = useState(initial.follow);
  const [speed, setSpeed] = useState(initial.speed);
  const [hands, setHands] = useState(initial.hands);
  const [colorJugglers, setColorJugglers] = useState(initial.colorJugglers);
  const [floor, setFloor] = useState(initial.floor);
  const [shadows, setShadows] = useState(initial.shadows);
  const [body, setBody] = useState(initial.body);
  const [objectColoring, setObjectColoring] = useState(initial.objectColoring);
  const [stage, setStage] = useState(initial.stage);
  const [decoration, setDecoration] = useState(initial.decoration);
  const [objectStyles, setObjectStyles] = useState<Record<StyleSetting, string>>({
    ballStyle: initial.ballStyle, clubStyle: initial.clubStyle, ringStyle: initial.ringStyle,
  });
  // by kind, as jm_set_object_style takes them
  const objectStyleNumbers = useMemo(
    () => Object.fromEntries(Object.entries(STYLE_SETTING).map(([kind, setting]) =>
      [kind, styleToEngine(Number(kind), objectStyles[setting])])) as Record<number, number>,
    [objectStyles]);
  const [trails, setTrails] = useState(initial.trails);
  const [feedWidth, setFeedWidth] = useState(initial.feedWidth);
  const [randomizeInterval, setRandomizeInterval] = useState(initial.randomizeInterval);
  const [diagram, setDiagram] = useState(initial.diagram);
  const [diagramColoring, setDiagramColoring] = useState(initial.diagramColoring);
  const [diagramSide, setDiagramSide] = useState(initial.diagramSide);
  // Bumped when something other than the menu changes the pattern, so the menu re-reads the engine
  const [engineSync, setEngineSync] = useState(0);
  const [started, setStarted] = useState(false);
  // The menu reads the pattern again once the canvas has put the link's in the engine
  const handleCanvasApplied = useCallback(() => {
    setEngineSync(n => n + 1);
    setStarted(true);
  }, []);

  // The name of the pattern just switched to, faded out after PATTERN_TITLE_MS
  const [patternTitleShown, setPatternTitleShown] = useState<{ text: string; shown: boolean } | null>(null);
  const titleTimer = useRef(0);
  // The mode chosen in the menu; Randomize shows some patterns in 2D without changing it
  const modeRef = useRef(initial.mode);
  const [is3D, setIs3D] = useState(initial.mode !== '2d');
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
    } else applyObjectStyle(module, pattern);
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
  }, [module, setParams]);

  // Every switch to another pattern shows its name for a while (not the one the page opens with)
  const shownPattern = useRef(current);
  useEffect(() => {
    if (shownPattern.current.name === current.name && shownPattern.current.site === current.site) return;
    shownPattern.current = current;
    const title = patternTitle(current.name, current.site);
    clearTimeout(titleTimer.current);
    const t = setTimeout(() => { setPatternTitleShown(title ? { text: title, shown: true } : null); }, 0);
    if (title) {
      titleTimer.current = window.setTimeout(() => {
        setPatternTitleShown(p => (p ? { ...p, shown: false } : p));
      }, PATTERN_TITLE_MS);
    }
    return () => { clearTimeout(t); };
  }, [current]);

  const [paused, setPaused] = useState(false);
  const [menuRequest, setMenuRequest] = useState<MenuRequest | null>(null);
  const showFavorite = useCallback((source: FavoriteSource) => {
    setMenuRequest(r => ({ kind: 'shuffle', source, seq: (r?.seq ?? 0) + 1 }));
  }, []);
  const randomizer = useRandomizer(module, isLoaded, library, showRandomPattern, initial.randomize, randomizeInterval, showFavorite, paused);
  // A link that asks for nothing opens on a random pattern, unless one was chosen before the library was there
  const { showOne, canRandomize } = randomizer;
  const atRandom = useRef(opensAtRandom);
  useEffect(() => {
    if (!atRandom.current || !canRandomize) return;
    atRandom.current = false;
    if (current.site === initial.pattern && current.name === initial.name) showOne();
  }, [canRandomize, showOne, current, initial]);

  useScreenWakeLock(randomizer.isRandomizing && !paused);
  // While Randomize runs, the controls fade out until the next input
  const idle = useIdle(randomizer.isRandomizing && !isMenuOpen && !paused, CONTROLS_IDLE_MS);

  // Leaving Randomize puts back the menu's mode
  useEffect(() => {
    if ((randomizer.isRandomizing && !randomizer.favoriteSource) || !module || !randomTwoD.current) return;
    randomTwoD.current = false;
    module._jm_set_render_mode(modeRef.current === '2d' ? RenderingMode.OPENGL_2D : RenderingMode.OPENGL_3D);
  }, [randomizer.isRandomizing, randomizer.favoriteSource, module]);

  // The previous or next pattern of the current one's category, in the engine being used (where it juggles
  // it) and its own style; not added to recents
  const playStepped = useCallback((pattern: Pattern, categoryId: string) => {
    if (!module || !isLoaded) return;
    const engine = module._jm_get_engine();
    const version: EngineId = engine === 1 ? 'js' : 'jm';
    randomizer.setRandomizing(false);
    // the object chosen stays, with the site JuggleSaver has for it
    const play = applyLibraryPattern(module, pattern, pattern[version] && !pattern.only ? version : undefined,
      objectSiteName(module._jm_get_object_type()));
    if (module._jm_get_engine() !== engine && !pattern.only && module._jm_can_switch_engine() === 1) {
      module._jm_set_engine(engine);
    }
    setCurrent({ name: pattern.name, site: play.site, fromLibrary: true, categoryId, style: play.style });
    setParams({
      name: pattern.name, pattern: play.site, style: play.style, engine: engineParam(module), hr: play.hr,
      dr: play.dr, fromLibrary: true, categoryId, randomize: false,
    });
    setEngineSync(n => n + 1);
  }, [module, isLoaded, randomizer, setParams]);

  const generator = useGenerator(module, isLoaded, current.generated === true);
  const generatedSites = useMemo(() => generator.result.patterns.map(p => p.site), [generator.result]);
  // Where the generated pattern being juggled is in the generator's list, which [ and ] then step through
  const generatedAt = current.generated ? generatedSites.indexOf(current.site) : -1;

  // A pattern from the generator or the passing editor, in the current style; not added to recents
  const playSite = useCallback((site: string, generated: boolean) => {
    if (!module || !isLoaded) return;
    randomizer.setRandomizing(false);
    const style = applyPattern(module, site, site,
      current.style && current.style !== JUGGLESAVER_STYLE ? current.style : 'Normal', null);
    // JuggleSaver's sites have their objects, as for a typed siteswap
    const juggleSaver = module._jm_get_engine() === JugglingEngine.JUGGLESAVER;
    if (juggleSaver) module._jm_set_object_type(ObjectType.DEFAULT);
    setCurrent({ name: site, site, fromLibrary: false, categoryId: '', style, ...(generated ? { generated } : {}) });
    setParams({
      name: site, pattern: site, style, engine: engineParam(module), hr: HR_DEF, dr: DR_DEF, fromLibrary: false,
      categoryId: '', randomize: false, ...(juggleSaver ? { object: '' } : {}),
    });
    setEngineSync(n => n + 1);
  }, [module, isLoaded, randomizer, current.style, setParams]);
  const playGenerated = useCallback((site: string) => { playSite(site, true); }, [playSite]);
  const playEdited = useCallback((site: string) => { playSite(site, false); }, [playSite]);

  // The passing editor, on the pattern it opened on; the pattern it played last goes into Recent when it closes
  const [editorSite, setEditorSite] = useState<string | null>(null);
  const [editorCloseRequest, setEditorCloseRequest] = useState(0);
  // a passing pattern as typed, a solo one shared by two jugglers, else the pattern playing if it is a passing one
  const editorStart = (m: typeof Module, typed: string): string => {
    const isPassing = (site: string) => {
      const grid = checkPassing(m, site);
      return grid.bars || grid.interleaved
        || m.ccall('jm_get_pattern_juggler_count', 'number', ['string'], [site]) as number > 1;
    };
    const text = typed.trim();
    if (text !== '') {
      if (isPassing(text)) return text;
      if (m.ccall('jm_is_valid_pattern', 'number', ['string'], [`J2:${text}`]) === 1) return `J2:${text}`;
    } else if (isPassing(current.site)) {
      return current.site;
    }
    return BLANK_SITE;
  };
  const openEditor = (typed: string) => {
    if (!module) return;
    randomizer.setRandomizing(false);
    setEditorSite(editorStart(module, typed));
  };
  const toggleEditor = () => {
    if (editorSite !== null) setEditorCloseRequest(n => n + 1);
    else openEditor('');
  };
  const closeEditor = (site: string | null) => {
    setEditorSite(null);
    if (site !== null) setMenuRequest(r => ({ kind: 'recent', site, style: current.style ?? 'Normal', seq: (r?.seq ?? 0) + 1 }));
  };

  const stepPattern = useCallback((step: number) => {
    if (generatedAt >= 0) {
      const n = generatedSites.length;
      playGenerated(generatedSites[(generatedAt + step + n) % n]);
      return;
    }
    if (!library) return;
    const here = findCurrent(library, current);
    const pattern = adjacentPattern(library, current, step);
    if (here && pattern) playStepped(pattern, currentCategory(library, here, current));
  }, [library, current, playStepped, generatedAt, generatedSites, playGenerated]);

  // The first pattern of the previous or next category
  const stepCategory = useCallback((step: number) => {
    if (!library) return;
    const next = adjacentCategory(library, current, step);
    if (next) playStepped(next.pattern, next.categoryId);
  }, [library, current, playStepped]);

  // Plays another version of the current library pattern (the engine switch, or a site made for the
  // chosen object), keeping the object type and every other setting
  const playLibraryPattern = useCallback((pattern: Pattern, version: EngineId, objectType: number) => {
    if (!module || !isLoaded) return;
    const play = applyLibraryPattern(module, pattern, version, objectSiteName(objectType));
    module._jm_set_object_type(objectType);
    setCurrent(c => ({ ...c, name: pattern.name, site: play.site, fromLibrary: true, style: play.style }));
    setParams({
      name: pattern.name, pattern: play.site, style: play.style, engine: engineParam(module), hr: play.hr, dr: play.dr,
      fromLibrary: true,
    });
    setEngineSync(n => n + 1);
  }, [module, isLoaded, setParams]);

  const handleRandomizeChange = (on: boolean) => {
    randomizer.setRandomizing(on);
    setParams({ randomize: on });
  };

  const handleShowSiteswapChange = (v: boolean) => {
    setShowSiteswap(v);
    setParams({ showSiteswap: v });
  };

  const handleCameraChange = (v: CameraMotion) => {
    module?._jm_set_camera_motion(cameraToEngine(v));
    setCamera(v);
    setParams({ camera: v });
  };

  // A preset or turning the camera by hand stops it moving (jm_set_camera_motion)
  const cameraStopped = () => {
    if (camera === 'still') return;
    setCamera('still');
    setParams({ camera: 'still' });
  };

  // Auto-rotate: the camera turning round, or still whatever it did
  const toggleRotate = () => { handleCameraChange(camera === 'still' ? 'rotate' : 'still'); };

  const handleFollowChange = (v: FollowSetting) => {
    module?._jm_set_follow(followToEngine(v));
    setFollow(v);
    setParams({ follow: v });
  };

  const handleHandsChange = (v: boolean) => {
    module?._jm_set_hands(v ? 1 : 0);
    setHands(v);
    setParams({ hands: v });
  };

  const handleColorJugglersChange = (v: boolean) => {
    module?._jm_set_juggler_colors(v ? 1 : 0);
    setColorJugglers(v);
    setParams({ colorJugglers: v });
  };

  const handleFloorChange = (v: SceneSetting) => {
    module?._jm_set_floor(sceneToEngine(v));
    setFloor(v);
    setParams({ floor: v });
  };

  const handleShadowsChange = (v: SceneSetting) => {
    module?._jm_set_shadows(sceneToEngine(v));
    setShadows(v);
    setParams({ shadows: v });
  };

  const handleBodyChange = (v: BodySetting) => {
    module?._jm_set_legs(bodyToEngine(v));
    setBody(v);
    setParams({ body: v });
  };

  const handleObjectColoringChange = (v: ObjectColoring) => {
    module?._jm_set_object_coloring(objectColoringToEngine(v));
    setObjectColoring(v);
    setParams({ objectColoring: v });
  };

  const handleTrailsChange = (v: TrailsSetting) => {
    module?._jm_set_trails(trailsToEngine(v));
    setTrails(v);
    setParams({ trails: v });
  };
  const handleStageChange = (v: StageSetting) => {
    module?._jm_set_stage(stageToEngine(v));
    setStage(v);
    setParams({ stage: v });
  };
  const handleObjectStyleChange = (kind: number, style: number) => {
    const setting = STYLE_SETTING[kind as keyof typeof STYLE_SETTING];
    const value = engineToStyle(kind, style);
    module?._jm_set_object_style(kind, style);
    setObjectStyles(s => ({ ...s, [setting]: value }));
    setParams({ [setting]: value });
  };
  const handleDecorationChange = (v: DecorationParam) => {
    module?._jm_set_club_decoration(decorationToEngine(v));
    setDecoration(v);
    setParams({ decoration: v });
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

  // The quick bar's controls and what they show, kept on this device
  // A control added since the pins were saved is pinned if it is by default; pins saved before the
  // controls they knew were kept knew all but Scene
  const [pinned, setPinned] = useState<QuickControl[]>(() => {
    try {
      const saved = JSON.parse(localStorage.getItem('jm_quickbar') ?? 'null') as unknown;
      const known = JSON.parse(localStorage.getItem('jm_quickbar_known') ?? 'null') as unknown;
      const knew = (c: QuickControl) => (Array.isArray(known) ? known.includes(c) : c !== 'scene');
      if (Array.isArray(saved)) {
        const order = saved.filter((id): id is QuickControl => QUICK_CONTROLS.some(c => c === id));
        return Array.from(new Set([...order, ...DEFAULT_PINNED.filter(c => !knew(c))]));
      }
    } catch { /* storage unavailable */ }
    return DEFAULT_PINNED;
  });
  const handlePinnedChange = (next: QuickControl[]) => {
    setPinned(next);
    try {
      localStorage.setItem('jm_quickbar', JSON.stringify(next));
      localStorage.setItem('jm_quickbar_known', JSON.stringify(QUICK_CONTROLS));
    } catch { /* storage unavailable */ }
  };
  const [objects, setObjects] = useState<ObjectChoices | null>(null);
  const [favorite, setFavorite] = useState(false);
  const [engineState, setEngineState] = useState<EngineState | null>(null);
  const [infoOpen, setInfoOpen] = useState(false);
  const [helpOpen, setHelpOpen] = useState(false);
  const share = useShareSheet(module, current.site, handleBeforeShare);
  const [diagramHint, setDiagramHint] = useState(false);
  const pausedDiagram = paused && diagram !== null && !isMenuOpen;
  useEffect(() => {
    if (!pausedDiagram) return;
    const show = window.setTimeout(() => {
      try {
        if (localStorage.getItem('jm_diagram_advance_hint')) return;
        localStorage.setItem('jm_diagram_advance_hint', '1');
        setDiagramHint(true);
      } catch { /* storage unavailable */ }
    }, 0);
    return () => {
      clearTimeout(show);
      setDiagramHint(false);
    };
  }, [pausedDiagram]);
  // Where the shortcuts are, said once on a device with a keyboard
  const [hintShown, setHintShown] = useState(() => {
    try {
      if (localStorage.getItem('jm_help_hint') || !window.matchMedia('(hover: hover)').matches) return false;
      localStorage.setItem('jm_help_hint', '1');
      return true;
    } catch { return false; }
  });
  useEffect(() => {
    if (!hintShown) return;
    const t = setTimeout(() => { setHintShown(false); }, 8000);
    return () => { clearTimeout(t); };
  }, [hintShown]);

  const speedMultiple = speed / SPEED_DEFAULT;
  const applySpeed = (multiple: number) => {
    const v = Math.min(SPEED_MAX, Math.max(SPEED_MIN, Math.round(multiple * SPEED_DEFAULT * 100) / 100));
    module?._jm_set_speed(v);
    handleSpeedCommit(v);
  };
  const chooseObject = (type: number) => {
    setMenuRequest(r => ({ kind: 'object', type, seq: (r?.seq ?? 0) + 1 }));
  };
  const openMenu = (tab: 'pattern' | 'site' | 'settings') => {
    setMenuRequest(r => ({ kind: 'open', tab, seq: (r?.seq ?? 0) + 1 }));
  };
  const runCommand = (id: CommandId) => {
    if (!module || !isLoaded) return;
    switch (id) {
      case 'patternBrowser': openMenu('pattern'); break;
      case 'siteswapEntry': openMenu('site'); break;
      case 'previousPattern': stepPattern(-1); break;
      case 'nextPattern': stepPattern(1); break;
      case 'previousCategory': stepCategory(-1); break;
      case 'nextCategory': stepCategory(1); break;
      case 'pause': {
        const on = module._jm_get_paused() === 0;
        module._jm_set_paused(on ? 1 : 0);
        setPaused(on);
        break;
      }
      case 'nextThrow':
        module._jm_play_to_next_throw();
        setPaused(true);
        break;
      case 'nextFrame':
        module._jm_next_frame();
        setPaused(true);
        break;
      case 'slower': applySpeed(stepSpeed(speedMultiple, -1)); break;
      case 'faster': applySpeed(stepSpeed(speedMultiple, 1)); break;
      case 'baseSpeed': applySpeed(1); break;
      case 'nextObject':
        if (objects) chooseObject(objects.choices[(objects.choices.indexOf(objectKind(objects.type)) + 1) % objects.choices.length]);
        break;
      case 'camera1': case 'camera2': case 'camera3': case 'camera4': case 'camera5': case 'camera6':
        module._jm_set_camera_preset(CAMERA_ORDER[Number(id.slice(-1)) - 1]);
        cameraStopped();
        break;
      case 'zoomIn': zoomIn(module); break;
      case 'zoomOut': zoomOut(module); break;
      case 'zoomReset': module._jm_reset_zoom(); break;
      case 'autoRotate': toggleRotate(); break;
      case 'cameraMotion': handleCameraChange(CAMERA_MOTIONS[(CAMERA_MOTIONS.indexOf(camera) + 1) % CAMERA_MOTIONS.length]); break;
      case 'follow': {
        const choices = followChoices(module._jm_get_juggler_count());
        if (choices.length > 1) handleFollowChange(choices[(choices.indexOf(follow) + 1) % choices.length]);
        break;
      }
      case 'favorite':
        setMenuRequest(r => ({ kind: 'favorite', seq: (r?.seq ?? 0) + 1 }));
        break;
      case 'randomize':
        if (randomizer.canRandomize) {
          randomizer.next();
          setParams({ randomize: !randomizer.favoriteSource });
        }
        break;
      case 'info': setInfoOpen(true); break;
      case 'share': share.open(); break;
      case 'nextDiagram': handleDiagramChange(diagram === null ? 'ladder' : diagram === 'ladder' ? 'causal' : null); break;
      case 'siteswapOverlay': handleShowSiteswapChange(!showSiteswap); break;
      case 'passingEditor': toggleEditor(); break;
      case 'fullScreen':
        if (document.fullscreenElement) void document.exitFullscreen();
        else void document.documentElement.requestFullscreen().catch(() => undefined);
        break;
      case 'help': setHelpOpen(true); break;
    }
  };
  const runRef = useRef(runCommand);
  useEffect(() => { runRef.current = runCommand; });

  // The command table's keys, unless typing or with a modifier other than Shift
  useEffect(() => {
    const onKey = (e: KeyboardEvent) => {
      if (e.metaKey || e.ctrlKey || e.altKey || e.isComposing) return;
      const target = e.target as HTMLElement | null;
      if (target && (target.isContentEditable || ['INPUT', 'TEXTAREA', 'SELECT'].includes(target.tagName))) return;
      const id = commandForKey(e.key);
      // a focused button takes Space itself
      if (!id || (id === 'pause' && target?.tagName === 'BUTTON')) return;
      e.preventDefault();
      runRef.current(id);
    };
    window.addEventListener('keydown', onKey);
    return () => { window.removeEventListener('keydown', onKey); };
  }, []);

  return (
    <div className="app" data-idle={idle || undefined}>
      <Menu
        onOpenChange={setIsMenuOpen}
        showSiteswap={showSiteswap}
        onShowSiteswapChange={handleShowSiteswapChange}
        camera={camera}
        onCameraChange={handleCameraChange}
        follow={follow}
        onFollowChange={handleFollowChange}
        colorJugglers={colorJugglers}
        onColorJugglersChange={handleColorJugglersChange}
        hands={hands}
        onHandsChange={handleHandsChange}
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
        trails={trails}
        onTrailsChange={handleTrailsChange}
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
        objectStyles={objectStyleNumbers}
        onObjectStyleChange={handleObjectStyleChange}
        decoration={decorationToEngine(decoration)}
        onDecorationChange={(d) => { handleDecorationChange(engineToDecoration(d)); }}
        current={current}
        onStepPattern={stepPattern}
        onStepCategory={stepCategory}
        generator={generator}
        onPlayGenerated={playGenerated}
        onOpenEditor={openEditor}
        onPlayLibraryPattern={playLibraryPattern}
        favoriteSource={randomizer.favoriteSource}
        onShuffle={source => {
          randomizer.setFavoriteSource(source);
          setParams({ randomize: false });
        }}
        onPatternChange={(name, site, style, fromLibrary, categoryId, played, shuffled) => {
          if (!shuffled) randomizer.setRandomizing(false);
          setCurrent({ name, site, fromLibrary, categoryId, style });
          const pattern = library ? findCurrent(library, { name, site, fromLibrary, categoryId, style }) : null;
          if (module) applyObjectStyle(module, pattern);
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
        onFavoriteState={setFavorite}
        onFavoriteNotice={text => {
          clearTimeout(titleTimer.current);
          setPatternTitleShown({ text, shown: true });
          titleTimer.current = window.setTimeout(() => { setPatternTitleShown(null); }, PATTERN_TITLE_MS);
        }}
        request={menuRequest}
        onObjectsChange={setObjects}
        onEngineStateChange={setEngineState}
        onStyleChange={(style) => { setParams({ style }); }}
        onModeChange={(is3d) => {
          modeRef.current = is3d ? '3d' : '2d';
          setIs3D(is3d);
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
          onApplied={handleCanvasApplied}
          onPausedChange={setPaused}
          showSiteswap={showSiteswap}
          diagram={diagram}
          diagramColoring={diagramColoring}
          diagramSide={diagramSide}
          onCameraTurned={cameraStopped}
          onToggleRotate={toggleRotate}
          initialPattern={canvasInit.initialPattern}
          initialStyle={canvasInit.initialStyle}
          initialEngine={canvasInit.initialEngine}
          initialHr={canvasInit.initialHr}
          initialDr={canvasInit.initialDr}
          initialMode={canvasInit.initialMode}
          initialObjectType={canvasInit.initialObjectType}
          initialDecoration={canvasInit.initialDecoration}
          initialStyles={canvasInit.initialStyles}
          initialSpeed={canvasInit.initialSpeed}
          initialHands={canvasInit.initialHands}
          initialColorJugglers={canvasInit.initialColorJugglers}
          initialFloor={canvasInit.initialFloor}
          initialShadows={canvasInit.initialShadows}
          initialBody={canvasInit.initialBody}
          initialObjectColoring={canvasInit.initialObjectColoring}
          initialStage={canvasInit.initialStage}
          initialTrails={canvasInit.initialTrails}
          initialCamera={canvasInit.initialCamera}
          initialFollow={canvasInit.initialFollow}
          initialFeedWidth={canvasInit.initialFeedWidth}
          initialSmooth={canvasInit.initialSmooth}
          patternTitle={patternTitleShown?.text}
          patternTitleShown={patternTitleShown?.shown ?? false}
        >
          {editorSite !== null && module && (
            <PassingEditor key={editorSite} module={module} initialSite={editorSite} playingSite={current.site}
              closeRequest={editorCloseRequest}
              onPlay={playEdited} onClose={closeEditor} />
          )}
          {/* Not before the engine has started: its keys would do nothing */}
          {started && module && (
            <QuickBar
              pinned={pinned}
              onPinnedChange={handlePinnedChange}
              run={runCommand}
              onSettings={() => { openMenu('settings'); }}
              speed={speedMultiple}
              onSpeed={applySpeed}
              objects={objects}
              onObject={chooseObject}
              objectStyles={objectStyleNumbers}
              onObjectStyle={handleObjectStyleChange}
              decoration={decorationToEngine(decoration)}
              onDecoration={(d) => { handleDecorationChange(engineToDecoration(d)); }}
              canStep={generatedAt >= 0 || (library !== null && findCurrent(library, current) !== null)}
              paused={paused}
              camera={camera}
              onCameraChange={handleCameraChange}
              follow={follow}
              onFollowChange={handleFollowChange}
              favorite={favorite}
              randomizing={randomizer.isRandomizing}
              canRandomize={randomizer.canRandomize}
              onRandomizeChange={handleRandomizeChange}
              showSiteswap={showSiteswap}
              diagramOn={diagram !== null}
              editorOpen={editorSite !== null}
              engine={engineState}
              onSwitchEngine={() => { setMenuRequest(r => ({ kind: 'switchEngine', seq: (r?.seq ?? 0) + 1 })); }}
              trails={trails}
              onTrailsChange={handleTrailsChange}
              is3D={is3D}
              onToggleMode={() => { setMenuRequest(r => ({ kind: 'toggleMode', seq: (r?.seq ?? 0) + 1 })); }}
              stage={stage}
              onStageChange={handleStageChange}
              body={body}
              onBodyChange={handleBodyChange}
              floor={floor}
              onFloorChange={handleFloorChange}
              shadows={shadows}
              onShadowsChange={handleShadowsChange}
              colorJugglers={colorJugglers}
              onColorJugglersChange={handleColorJugglersChange}
              hands={hands}
              onHandsChange={handleHandsChange}
              jugglerCount={() => module._jm_get_juggler_count()}
              objectColoring={objectColoring}
              onObjectColoringChange={handleObjectColoringChange}
              hint={pausedDiagram ? (diagramHint ? LL.quickbar.diagramHint() : undefined) : hintShown ? LL.quickbar.helpHint() : undefined}
            />
          )}
        </Canvas>
        <PatternInfo module={module} current={current} open={infoOpen} onOpenChange={setInfoOpen} />
        <HelpOverlay open={helpOpen} onOpenChange={setHelpOpen} />
        {share.element}
      </div>
    </div>
  );
}

export default App;
