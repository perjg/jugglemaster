import { useState, useEffect, useMemo, useRef } from 'react';
import { SPEED_MULTIPLE_MAX, SPEED_MULTIPLE_MIN, SPEED_MULTIPLE_STEP, cameraMotionName, followName, speedLabel } from '@/lib/commands';
import type { FavoriteSource } from '@/hooks/useRandomizer';
import { IconArrowsShuffle, IconMenu2, IconInfoCircle, IconSettings, IconStar, IconStarFilled, IconTable, IconX } from '@tabler/icons-react';
import { Button } from '@/components/ui/button';
import { NotationHelp } from './NotationHelp';
import { Sheet, SheetContent, SheetHeader, SheetTitle } from '@/components/ui/sheet';
import { Tabs, TabsList, TabsTrigger, TabsContent } from '@/components/ui/tabs';
import { Input } from '@/components/ui/input';
import { NativeSelect } from '@/components/ui/native-select';
import { INTERVAL_MAX, INTERVAL_MIN, INTERVAL_STEP } from '@/lib/patterns/shuffle';
import type { DiagramColoring, DiagramMode, DiagramSide } from '@/lib/diagram/diagram';
import { Slider } from '@/components/ui/slider';
import { Switch } from '@/components/ui/switch';
import { cn, titleIfTruncated } from '@/lib/utils';
import { useJMWasm } from '@/hooks/useJMWasm';
import { useRecentItems } from '@/hooks/useRecentItems';
import { usePatternLibrary } from '@/hooks/usePatternLibrary';
import { CAMERA_MOTIONS, SPEED_DEFAULT, followChoices, objectParamToType, objectTypeToParam, type BodySetting, type FollowSetting, type ObjectColoring, type SceneSetting, type StageSetting, type CameraMotion, type TrailsSetting } from '@/hooks/useUrlParams';
import { RenderingMode, JugglingEngine, ObjectType } from '@/constants/jmlib';
import { useI18nContext } from '@/i18n/i18n-react';
import { PatternTabContent, type RecentPattern } from '@/components/PatternTabContent';
import { ObjectPicker } from '@/components/ObjectPicker';
import { AboutTabContent } from '@/components/AboutTabContent';
import { NightTuning } from '@/components/NightTuning';
import { GeneratorSection } from '@/components/GeneratorSection';
import { ChoiceHints, InfoTip } from '@/components/InfoTip';
import type { Generator } from '@/hooks/useGenerator';
import {
  categoryById, categoryLabel, findCurrent, findPattern, playOf, DR_DEF, HR_DEF, type CurrentPattern, type EngineId,
  type Pattern,
} from '@/lib/patterns';
import { kindsOfBits, kindsOffered, objectSiteName } from '@/lib/objects';
import { applyPattern, currentEngine, currentStyle, engineParam, paramToEngine, setFixedEngine, hasOwnPositions, JUGGLESAVER_STYLE, type EngineParam } from '@/lib/engine';

const STYLE_OPTIONS = ['Normal', 'Reverse', 'Shower', 'Mills Mess', 'Center', 'Windmill'] as const;

interface RecentSiteswap {
  site: string;
  style: string;
  favorite?: boolean;
}

const formatMetres = (metres: number, locale: string) =>
  `${new Intl.NumberFormat(locale === 'no' ? 'nb' : locale, { minimumFractionDigits: 1, maximumFractionDigits: 1 }).format(metres)} m`;

interface MenuProps {
  onOpenChange?: (open: boolean) => void;
  showSiteswap: boolean;
  onShowSiteswapChange: (v: boolean) => void;
  camera: CameraMotion;
  onCameraChange: (v: CameraMotion) => void;
  follow: FollowSetting;
  onFollowChange: (v: FollowSetting) => void;
  hands: boolean;
  onHandsChange: (v: boolean) => void;
  colorJugglers: boolean;
  onColorJugglersChange: (v: boolean) => void;
  floor: SceneSetting;
  onFloorChange: (v: SceneSetting) => void;
  shadows: SceneSetting;
  onShadowsChange: (v: SceneSetting) => void;
  body: BodySetting;
  onBodyChange: (v: BodySetting) => void;
  objectColoring: ObjectColoring;
  onObjectColoringChange: (v: ObjectColoring) => void;
  stage: StageSetting;
  onStageChange: (v: StageSetting) => void;
  trails: TrailsSetting;
  onTrailsChange: (v: TrailsSetting) => void;
  feedWidth: number;
  onFeedWidthChange: (v: number) => void;
  speed: number;
  onSpeedChange: (v: number) => void;
  onSpeedCommit: (v: number) => void;
  randomizeInterval: number;
  onRandomizeIntervalChange: (v: number) => void;
  diagram: DiagramMode | null;
  onDiagramChange: (v: DiagramMode | null) => void;
  diagramColoring: DiagramColoring;
  onDiagramColoringChange: (v: DiagramColoring) => void;
  diagramSide: DiagramSide;
  onDiagramSideChange: (v: DiagramSide) => void;
  initialStyle?: string;
  initialIs3D?: boolean;
  initialFromLibrary?: boolean;
  initialObjectType?: number;
  onObjectTypeChange?: (type: number) => void;
  /** Each kind's style (jm_set_object_style), by kind */
  objectStyles: Record<number, number>;
  onObjectStyleChange: (kind: number, style: number) => void;
  /** How clubs are decorated (ClubDecoration) */
  decoration: number;
  onDecorationChange: (decoration: number) => void;
  /** The pattern being juggled */
  current: CurrentPattern;
  /** Moves to the previous (-1) or next (1) pattern in the current one's category */
  onStepPattern: (step: number) => void;
  onStepCategory: (step: number) => void;
  generator: Generator;
  /** Plays one of the generator's patterns */
  onPlayGenerated: (site: string) => void;
  /** Opens the passing editor on what the site field holds */
  onOpenEditor: (typed: string) => void;
  /** Plays another version of the current library pattern with the given object type */
  onPlayLibraryPattern?: (pattern: Pattern, version: EngineId, objectType: number) => void;
  onPatternChange?: (name: string, site: string, style: string, fromLibrary: boolean, categoryId: string,
    ratios?: { hr: number; dr: number }, shuffled?: boolean) => void;
  onStyleChange?: (style: string) => void;
  onEngineChange?: (engine: EngineParam) => void;
  /** The engine every pattern opens in where it can, '' for each pattern's own */
  fixedEngine: EngineParam;
  smooth: boolean;
  onSmoothChange: (on: boolean) => void;
  onFixedEngineChange: (engine: EngineParam) => void;
  onModeChange?: (is3D: boolean) => void;
  /** Changes when the pattern was changed outside the menu */
  engineSync?: number;
  /** Something the quick bar or a shortcut asks of the menu; a new seq asks again */
  favoriteSource: FavoriteSource | null;
  onShuffle: (source: FavoriteSource | null) => void;
  onFavoriteState: (value: boolean) => void;
  onFavoriteNotice: (title: string) => void;
  request?: MenuRequest | null;
  /** The object type chosen and the ones that can be, for the quick bar */
  onObjectsChange?: (objects: ObjectChoices) => void;
  /** The engine playing and whether the pattern can switch, for the quick bar */
  onEngineStateChange?: (state: EngineState) => void;
}

export type MenuRequest =
  | { kind: 'open'; tab: 'pattern' | 'site' | 'settings'; seq: number }
  | { kind: 'object'; type: number; seq: number }
  | { kind: 'switchEngine'; seq: number }
  | { kind: 'toggleMode'; seq: number }
  | { kind: 'shuffle'; source: FavoriteSource; seq: number }
  | { kind: 'favorite'; seq: number }
  | { kind: 'recent'; site: string; style: string; seq: number };

export interface ObjectChoices {
  type: number;
  /** The kinds, in the order the menu shows them; DEFAULT is the site's own objects */
  choices: number[];
  /** The kinds juggled now */
  juggled: number[];
}

export interface EngineState {
  juggleSaver: boolean;
  switchable: boolean;
}

export const Menu = ({ onOpenChange, showSiteswap, onShowSiteswapChange, camera, onCameraChange, follow, onFollowChange, colorJugglers, onColorJugglersChange, hands, onHandsChange, floor, onFloorChange, shadows, onShadowsChange, body, onBodyChange, objectColoring, onObjectColoringChange, stage, onStageChange, trails, onTrailsChange, feedWidth, onFeedWidthChange, speed, onSpeedChange, onSpeedCommit, randomizeInterval, onRandomizeIntervalChange, diagram, onDiagramChange, diagramColoring, onDiagramColoringChange, diagramSide, onDiagramSideChange, initialStyle, initialIs3D, initialFromLibrary, initialObjectType, onObjectTypeChange, objectStyles, onObjectStyleChange, decoration, onDecorationChange, current, onStepPattern, onStepCategory, generator, onPlayGenerated, onOpenEditor, onPlayLibraryPattern, onPatternChange, onStyleChange, onEngineChange, fixedEngine, onFixedEngineChange, smooth, onSmoothChange, onModeChange, engineSync, request, favoriteSource, onShuffle, onFavoriteState, onFavoriteNotice, onObjectsChange, onEngineStateChange }: MenuProps) => {
  const { LL, locale } = useI18nContext();
  const [isOpen, setIsOpen] = useState(false);
  const [isDesktop, setIsDesktop] = useState(false);

  useEffect(() => {
    const checkDesktop = () => {
      setIsDesktop(window.matchMedia('(min-width: 640px)').matches);
    };

    checkDesktop();
    window.addEventListener('resize', checkDesktop);
    return () => { window.removeEventListener('resize', checkDesktop); };
  }, []);

  const handleClose = () => {
    setIsOpen(false);
    onOpenChange?.(false);
  };

  const handleOpenChange = (open: boolean) => {
    if (!open && isDesktop) {
      return;
    }

    if (open) syncEngineFromModule();
    setIsOpen(open);
    onOpenChange?.(open);
  };
  const [siteswap, setSiteswap] = useState('');
  const [siteswapValid, setSiteswapValid] = useState<boolean | null>(null);
  const [validForJm, setValidForJm] = useState(false);
  const [validForJs, setValidForJs] = useState(false);
  const [is3D, setIs3D] = useState(initialIs3D ?? true);
  const [actualEngine, setActualEngine] = useState<JugglingEngine>(JugglingEngine.JUGGLEMASTER);
  const [canSwitchEngine, setCanSwitchEngine] = useState(false);
  // The engine a new pattern opens in; JuggleSaver's sites have objects of their own
  const [patternEngine, setPatternEngine] = useState<JugglingEngine>(JugglingEngine.JUGGLEMASTER);
  const [jugglerCount, setJugglerCount] = useState(1);
  const [isFeed, setIsFeed] = useState(false);
  const [selectedStyle, setSelectedStyle] = useState<string>(
    initialStyle && initialStyle !== JUGGLESAVER_STYLE ? initialStyle : 'Normal'
  );
  // The style the pattern came with, listed until another pattern is chosen
  const [patternStyle, setPatternStyle] = useState(selectedStyle);
  const { module, isLoaded } = useJMWasm();
  const { items: recentSiteswaps, push: pushRecentSiteswap, remove: removeRecentSiteswap, toggleFavorite: toggleRecentSiteswapFavorite } = useRecentItems<RecentSiteswap>(
    'jm_recent_siteswaps',
    (a, b) => a.site === b.site,
  );
  const { items: recentPatterns, push: pushRecentPattern, remove: removeRecentPattern, toggleFavorite: toggleRecentPatternFavorite } = useRecentItems<RecentPattern>(
    'jm_recent_patterns',
    (a, b) => a.data === b.data && a.style === b.style,
  );
  const [activeTab, setActiveTab] = useState(initialFromLibrary ? 'pattern' : 'site');
  const [objectType, setObjectType] = useState<number>(initialObjectType ?? ObjectType.DEFAULT);
  const { library } = usePatternLibrary();
  // The library pattern being juggled, whose other versions the engine switch and objects play
  const libraryPattern = useMemo(() => (library ? findCurrent(library, current) : null), [library, current]);

  const handleObjectTypeChange = (type: number) => {
    if (!module || !isLoaded) return;
    setObjectType(type);
    onObjectTypeChange?.(type);
    // a JuggleSaver site made for this object, or back from one
    const site = libraryPattern?.js?.sites && module._jm_get_engine() === 1
      ? playOf(libraryPattern, 'js', objectSiteName(type))?.site
      : undefined;
    if (libraryPattern && site !== undefined && site !== current.site && onPlayLibraryPattern) {
      onPlayLibraryPattern(libraryPattern, 'js', type);
      return;
    }
    module._jm_set_object_type(type);
  };

  const syncEngineFromModule = () => {
    if (!module || !isLoaded) return;
    setActualEngine(currentEngine(module));
    setCanSwitchEngine(module._jm_can_switch_engine() === 1);
    setPatternEngine(module._jm_get_pattern_engine() === 1 ? JugglingEngine.JUGGLESAVER : JugglingEngine.JUGGLEMASTER);
    setJugglerCount(module._jm_get_juggler_count());
    setIsFeed(module._jm_get_is_feed() === 1);
  };

  // Randomize sets patterns without the menu: follow the engine and its object type
  useEffect(() => {
    if (!module || !isLoaded || !engineSync) return;
    const t = setTimeout(() => {
      setActualEngine(currentEngine(module));
      setCanSwitchEngine(module._jm_can_switch_engine() === 1);
      setPatternEngine(module._jm_get_pattern_engine() === 1 ? JugglingEngine.JUGGLESAVER : JugglingEngine.JUGGLEMASTER);
      const style = currentStyle(module);
      setSelectedStyle(style);
      setPatternStyle(style);
      setJugglerCount(module._jm_get_juggler_count());
      setIsFeed(module._jm_get_is_feed() === 1);
      setObjectType(module._jm_get_object_type());
    }, 0);
    return () => { clearTimeout(t); };
  }, [engineSync, module, isLoaded]);

  // JuggleSaver patterns embed their own object types, so selecting one goes
  // back to the pattern default; JuggleMaster patterns keep the user's choice
  const resetObjectTypeIfJuggleSaver = () => {
    if (!module || !isLoaded) return;
    if (module._jm_get_engine() !== 1) return;
    setObjectType(ObjectType.DEFAULT);
    module._jm_set_object_type(ObjectType.DEFAULT);
    onObjectTypeChange?.(ObjectType.DEFAULT);
  };

  const reportPatternChange = (name: string, site: string, style: string, fromLibrary: boolean, categoryId: string,
    ratios?: { hr: number; dr: number }, shuffled?: boolean) => {
    setSelectedStyle(style);
    setPatternStyle(style);
    syncEngineFromModule();
    resetObjectTypeIfJuggleSaver();
    onPatternChange?.(name, site, style, fromLibrary, categoryId, ratios, shuffled);
  };

  useEffect(() => {
    if (!module || !isLoaded || !siteswap.trim()) {
      setTimeout(() => {
        setSiteswapValid(null);
        setValidForJm(false);
        setValidForJs(false);
      }, 0);
      return;
    }
    const trimmed = siteswap.trim();
    const valid = module.ccall('jm_is_valid_pattern', 'number', ['string'], [trimmed]) as number;
    const jm = module.ccall('jm_is_valid_jm_pattern', 'number', ['string'], [trimmed]) as number;
    const js = module.ccall('jm_is_valid_js_pattern', 'number', ['string'], [trimmed]) as number;
    setTimeout(() => {
      setSiteswapValid(valid === 1);
      setValidForJm(jm === 1);
      setValidForJs(js === 1);
    }, 0);
  }, [siteswap, module, isLoaded]);

  // Canvas applies the URL pattern once the module is loaded; read the engine after it
  useEffect(() => {
    if (module && isLoaded) {
      setTimeout(() => {
        setActualEngine(currentEngine(module));
        setCanSwitchEngine(module._jm_can_switch_engine() === 1);
        setPatternEngine(module._jm_get_pattern_engine() === 1 ? JugglingEngine.JUGGLESAVER : JugglingEngine.JUGGLEMASTER);
        setJugglerCount(module._jm_get_juggler_count());
        setIsFeed(module._jm_get_is_feed() === 1);
      }, 0);
    }
  }, [module, isLoaded]);

  const handleSiteswapSubmit = (e: React.FormEvent<HTMLFormElement>) => {
    e.preventDefault();
    if (!module || !isLoaded || !siteswap.trim()) {
      return;
    }

    const trimmedSiteswap = siteswap.trim();

    // siteswapValid state can lag a keystroke behind; ask the engine directly
    const valid = module.ccall('jm_is_valid_pattern', 'number', ['string'], [trimmedSiteswap]) as number;
    if (valid !== 1) {
      return;
    }

    const style = applyPattern(module, trimmedSiteswap, trimmedSiteswap, selectedStyle, null);
    reportPatternChange(trimmedSiteswap, trimmedSiteswap, style, false, '');
    pushRecentSiteswap({ site: trimmedSiteswap, style });
    setSiteswap('');
    if (!isDesktop) handleClose();
  };

  const handleRecentSiteswap = (item: RecentSiteswap, shuffled = false) => {
    if (!module || !isLoaded) return;
    const style = applyPattern(module, item.site, item.site, item.style, null);
    reportPatternChange(item.site, item.site, style, false, '', undefined, shuffled);
    if (shuffled) return;
    pushRecentSiteswap(item);
    if (!isDesktop) handleClose();
  };

  // The style a generated pattern plays in (App's playSite)
  const generatedStyle = current.style && current.style !== JUGGLESAVER_STYLE ? current.style : 'Normal';

  const handleGenerated = (site: string) => {
    onPlayGenerated(site);
    pushRecentSiteswap({ site, style: generatedStyle });
    if (!isDesktop) handleClose();
  };

  const toggleGeneratedFavorite = (site: string) => {
    const item = recentSiteswaps.find(r => r.site === site);
    if (item) toggleRecentSiteswapFavorite(item);
    else pushRecentSiteswap({ site, style: generatedStyle, favorite: true });
  };

  // The library's category for a recent pattern (saved before the library had its categories, perhaps)
  const recentCategory = (item: RecentPattern) => {
    const pattern = library ? findPattern(library, item.data, item.name, item.categoryId) : null;
    if (!library || !pattern) return null;
    return categoryById(library, pattern.categories.includes(item.categoryId) ? item.categoryId : pattern.categories[0]);
  };

  // Whether a recent entry is the pattern being juggled, whichever of its sites plays
  const isCurrentRecent = (item: RecentPattern) =>
    item.data === current.site ||
    (libraryPattern !== null && library !== null && findPattern(library, item.data, item.name, item.categoryId) === libraryPattern);

  // The library's category labels for the recent patterns, worked out once per change
  const recentLabels = useMemo(() => {
    const labels = new Map<RecentPattern, string>();
    for (const item of recentPatterns) {
      const c = recentCategory(item);
      if (c) labels.set(item, categoryLabel(c));
    }
    return labels;
    // eslint-disable-next-line react-hooks/exhaustive-deps -- recentCategory reads only the library
  }, [recentPatterns, library]);

  const handleRecentPattern = (item: RecentPattern, shuffled = false) => {
    if (!module || !isLoaded) return;
    // a favourite saved with an object its JuggleSaver version has a site of its own for plays that site
    const pattern = library ? findPattern(library, item.data, item.name, item.categoryId) : null;
    const siteName = item.object ? objectSiteName(objectParamToType(item.object)) : null;
    const objectSite = item.engine === 'js' && siteName ? pattern?.js?.sites?.[siteName] : undefined;
    const style = applyPattern(module, item.name, objectSite ?? item.data, item.style,
      item.engine === 'js' ? JugglingEngine.JUGGLESAVER : null, item.hr, item.dr,
      pattern?.only ? (pattern.only === 'js' ? JugglingEngine.JUGGLESAVER : JugglingEngine.JUGGLEMASTER) : null);
    const category = recentCategory(item);
    reportPatternChange(item.name, objectSite ?? item.data, style, true, category?.id ?? item.categoryId,
      { hr: item.hr ?? HR_DEF, dr: item.dr ?? DR_DEF }, shuffled);
    // a favourite comes back with the objects it was saved with
    if (item.object !== undefined) {
      const type = objectParamToType(item.object);
      setObjectType(type);
      module._jm_set_object_type(type);
      onObjectTypeChange?.(type);
    }
    if (shuffled) return;
    pushRecentPattern(category ? { ...item, categoryId: category.id, categoryName: categoryLabel(category) } : item);
    if (!isDesktop) handleClose();
  };

  const handleModeToggle = (checked: boolean) => {
    if (!module || !isLoaded) {
      return;
    }

    setIs3D(checked);
    module._jm_set_render_mode(
      checked ? RenderingMode.OPENGL_3D : RenderingMode.OPENGL_2D
    );
    onModeChange?.(checked);
  };

  // The slider moves the speed as a multiple of the base speed
  const sliderSpeed = (value: number | readonly number[]) =>
    Math.round((typeof value === 'number' ? value : value[0]) * SPEED_DEFAULT * 100) / 100;

  const handleSpeedChange = (value: number | readonly number[]) => {
    if (!module || !isLoaded) return;
    const v = sliderSpeed(value);
    module._jm_set_speed(v);
    onSpeedChange(v);
  };

  const handleSpeedCommit = (value: number | readonly number[]) => {
    onSpeedCommit(sliderSpeed(value));
  };

  const handleEngineToggle = (checked: boolean) => {
    if (!module || !isLoaded) return;
    // the pattern's own version for that engine, if the library has one
    const version: EngineId = checked ? 'js' : 'jm';
    if (libraryPattern?.[version] && onPlayLibraryPattern) {
      onPlayLibraryPattern(libraryPattern, version, objectType);
      return;
    }
    module._jm_set_engine(checked ? JugglingEngine.JUGGLESAVER : JugglingEngine.JUGGLEMASTER);
    syncEngineFromModule();
    onEngineChange?.(engineParam(module));
  };

  // Opens every pattern in one engine where it can, starting with this one
  const handleFixedEngineChange = (param: EngineParam) => {
    if (!module || !isLoaded) return;
    const engine = paramToEngine(param);
    setFixedEngine(engine);
    onFixedEngineChange(param);
    if (param !== '' && libraryPattern?.[param] && !libraryPattern.only && onPlayLibraryPattern) {
      onPlayLibraryPattern(libraryPattern, param, objectType);
    }
    else {
      if (engine !== null && switchable) {
        module._jm_set_engine(engine);
        syncEngineFromModule();
      }
      onEngineChange?.(engineParam(module));
    }
  };

  // A pattern that plays in one engine stays there; one with both versions switches between them
  const switchable = !libraryPattern?.only &&
    (canSwitchEngine || (libraryPattern?.jm !== undefined && libraryPattern.js !== undefined));

  // A pattern's own style (from the library) is listed with the built-in ones
  const styleOptions: readonly string[] = (STYLE_OPTIONS as readonly string[]).includes(patternStyle)
    ? STYLE_OPTIONS
    : [patternStyle, ...STYLE_OPTIONS];
  const normalLabel = actualEngine === JugglingEngine.JUGGLESAVER && hasOwnPositions(current.site)
    ? LL.menu.styleAsWritten()
    : 'Normal';

  // Shown on the siteswap and pattern tabs; each copy needs its own id
  const styleRow = (id: string) => (
    <div className="space-y-1.5">
      <label htmlFor={id} className="text-sm font-medium">
        {LL.menu.style()}
      </label>
      <NativeSelect
        id={id}
        value={selectedStyle}
        onChange={(e) => {
          const v = e.target.value;
          setSelectedStyle(v);
          if (module && isLoaded) {
            module.ccall('jm_set_style', null, ['string'], [v]);
          }
          onStyleChange?.(v);
        }}
        disabled={!isLoaded}
      >
        {styleOptions.map((s) => (
          <option key={s} value={s}>
            {s === 'Normal' ? normalLabel : s}
          </option>
        ))}
      </NativeSelect>
    </div>
  );

  const engineRow = (id: string) => (
    <div className="flex items-center justify-between">
      <div className="space-y-0.5 flex-1">
        <div className="flex items-center gap-1.5">
          <label htmlFor={id} className="text-sm font-medium">
            {LL.menu.engine()}
          </label>
          {!switchable && <InfoTip name={LL.menu.engine()}>{LL.menu.engineFixed()}</InfoTip>}
        </div>
        <p className="text-xs text-muted-foreground">
          {actualEngine === JugglingEngine.JUGGLESAVER ? LL.menu.engineJuggleSaver() : LL.menu.engineJuggleMaster()}
        </p>
      </div>
      <Switch
        id={id}
        checked={actualEngine === JugglingEngine.JUGGLESAVER}
        onCheckedChange={(checked) => {
          handleEngineToggle(checked);
        }}
        disabled={!isLoaded || !switchable}
      />
    </div>
  );

  const modeRow = (
    <div className="flex items-center justify-between">
      <div className="space-y-0.5">
        <label htmlFor="mode" className="text-sm font-medium">
          {LL.menu.mode()}
        </label>
        <p className="text-xs text-muted-foreground">
          {is3D ? LL.menu.mode3D() : LL.menu.mode2D()}
        </p>
      </div>
      <Switch
        id="mode"
        checked={is3D}
        onCheckedChange={(checked) => {
          handleModeToggle(checked);
        }}
        disabled={!isLoaded}
      />
    </div>
  );

  // One of a few values, as a row of buttons; the choices' hints are under the label's ⓘ
  const choiceRow = <T extends string>(label: string, value: T, choices: { value: T; label: string; hint?: string }[],
    onChange: (v: T) => void) => (
    <div className="space-y-1.5">
      <div className="flex items-center gap-1.5">
        <label className="text-sm font-medium">
          {label}
        </label>
        {choices.some(c => c.hint) && <InfoTip name={label}><ChoiceHints choices={choices} /></InfoTip>}
      </div>
      <div className={choices.length > 4 ? 'grid grid-cols-3 gap-1' : 'flex gap-1'}>
        {choices.map(choice => (
          <Button
            key={choice.value}
            size="sm"
            variant={value === choice.value ? 'default' : 'outline'}
            className="min-w-0 flex-1 text-xs"
            aria-pressed={value === choice.value}
            disabled={!isLoaded}
            onClick={() => { onChange(choice.value); }}
          >
            {choice.label}
          </Button>
        ))}
      </div>
    </div>
  );

  const sceneChoices = (hint: string): { value: SceneSetting; label: string; hint?: string }[] => [
    { value: 'auto', label: LL.menu.auto(), hint },
    { value: 'on', label: LL.menu.on() },
    { value: 'off', label: LL.menu.off() },
  ];

  const hasOwnObjects = actualEngine === JugglingEngine.JUGGLESAVER || patternEngine === JugglingEngine.JUGGLESAVER;

  // a JuggleMaster site has no objects of its own; DEFAULT renders as balls
  const shownObjectType = !hasOwnObjects && objectType === ObjectType.DEFAULT ? ObjectType.BALL : objectType;
  // the kinds juggled, read again whenever the pattern or the objects change
  const [juggledKinds, setJuggledKinds] = useState<number[]>([]);
  useEffect(() => {
    if (!module || !isLoaded) return;
    const t = setTimeout(() => {
      const kinds = kindsOfBits(module._jm_get_object_kinds());
      setJuggledKinds(k => (k.join() === kinds.join() ? k : kinds));
    }, 0);
    return () => { clearTimeout(t); };
  }, [module, isLoaded, current, objectType, actualEngine, engineSync]);
  useEffect(() => {
    onObjectsChange?.({
      type: shownObjectType,
      choices: kindsOffered(hasOwnObjects),
      juggled: juggledKinds,
    });
  }, [shownObjectType, hasOwnObjects, juggledKinds, onObjectsChange]);

  const juggleSaver = actualEngine === JugglingEngine.JUGGLESAVER;
  useEffect(() => {
    onEngineStateChange?.({ juggleSaver, switchable });
  }, [juggleSaver, switchable, onEngineStateChange]);

  const favoritePattern = libraryPattern && recentPatterns.find(r => r.favorite &&
    ((r.data === current.site && r.style === current.style) ||
      (library && findPattern(library, r.data, r.name, r.categoryId) === libraryPattern)));
  const isFavorite = libraryPattern ? !!favoritePattern : recentSiteswaps.some(r => r.favorite && r.site === current.site);
  useEffect(() => { onFavoriteState(isFavorite); }, [isFavorite, onFavoriteState]);

  const toggleCurrentFavorite = () => {
    if (!current.site || !module) return;
    if (favoritePattern) {
      toggleRecentPatternFavorite(favoritePattern, {}, { object: undefined });
    } else if (library && libraryPattern) {
      const category = categoryById(library, current.categoryId);
      const play = playOf(libraryPattern, juggleSaver ? 'js' : 'jm');
      pushRecentPattern({
        name: current.name, data: current.site, style: current.style ?? 'Normal',
        categoryId: current.categoryId, categoryName: category ? categoryLabel(category) : '',
        engine: juggleSaver ? 'js' : undefined, hr: play?.hr, dr: play?.dr,
        favorite: true, object: objectTypeToParam(objectType),
      });
    } else {
      toggleGeneratedFavorite(current.site);
    }
    onFavoriteNotice(isFavorite ? LL.quickbar.removed() : LL.quickbar.saved());
  };

  const handledRequest = useRef(0);
  useEffect(() => {
    if (!request || request.seq === handledRequest.current) return;
    handledRequest.current = request.seq;
    if (request.kind === 'object') {
      handleObjectTypeChange(request.type);
      return;
    }
    if (request.kind === 'switchEngine') {
      if (switchable) handleEngineToggle(!juggleSaver);
      return;
    }
    if (request.kind === 'toggleMode') {
      handleModeToggle(!is3D);
      return;
    }
    if (request.kind === 'shuffle') {
      if (request.source !== favoriteSource) return;
      if (request.source === 'site') {
        const items = recentSiteswaps.filter(r => r.favorite);
        const picks = items.filter(r => r.site !== current.site);
        if (items.length > 1 && picks.length) handleRecentSiteswap(picks[Math.floor(Math.random() * picks.length)], true);
        else onShuffle(null);
      } else {
        const items = recentPatterns.filter(r => r.favorite);
        const picks = items.filter(r => r !== favoritePattern);
        if (items.length > 1 && picks.length) handleRecentPattern(picks[Math.floor(Math.random() * picks.length)], true);
        else onShuffle(null);
      }
      return;
    }
    if (request.kind === 'favorite') {
      toggleCurrentFavorite();
      return;
    }
    if (request.kind === 'recent') {
      pushRecentSiteswap({ site: request.site, style: request.style });
      return;
    }
    const t = setTimeout(() => {
      handleOpenChange(true);
      setActiveTab(request.tab);
      if (request.tab === 'settings') return;
      // the field once the sheet has opened on the tab
      setTimeout(() => { document.getElementById(request.tab === 'site' ? 'siteswap' : 'pattern-search')?.focus(); }, 50);
    }, 0);
    return () => { clearTimeout(t); };
    // eslint-disable-next-line react-hooks/exhaustive-deps -- once a request
  }, [request]);

  const recentHeader = (source: FavoriteSource, count: number) => {
    const active = favoriteSource === source;
    return (
      <div className="flex items-center justify-between">
        <p className="text-xs font-medium text-muted-foreground">{LL.quickbar.recent()}</p>
        {(active || count > 1) && (
          <Button variant="ghost" size="sm" disabled={!isLoaded || !library} aria-pressed={active}
            onClick={() => { onShuffle(active ? null : source); if (!active) handleClose(); }}>
            <IconArrowsShuffle size={16} />
            {active ? LL.quickbar.stopShuffle() : LL.quickbar.shuffleFavorites()}
          </Button>
        )}
      </div>
    );
  };

  const objectsRow = (
    <div className="space-y-1.5">
      <label className="text-sm font-medium">
        {LL.menu.objects()}
      </label>
      <ObjectPicker
        type={shownObjectType}
        kinds={kindsOffered(hasOwnObjects)}
        disabled={!isLoaded}
        onChoose={handleObjectTypeChange}
        juggled={juggledKinds}
        styles={objectStyles}
        onStyle={onObjectStyleChange}
        decoration={decoration}
        onDecoration={onDecorationChange}
      />
    </div>
  );

  return (
    <>
      <Button
        variant="outline"
        size="icon"
        className={cn(
          'fades-when-idle fixed z-50 left-[10px] bottom-[10px] sm:bottom-auto sm:top-[10px]'
        )}
        aria-label={LL.menu.menu()}
        onClick={() => { handleOpenChange(true); }}
      >
        <IconMenu2 className="h-5 w-5" />
      </Button>

      <Sheet
        open={isOpen}
        onOpenChange={handleOpenChange}
        modal={false}
      >
        <SheetContent
          side="left"
          hideOverlayOnDesktop={true}
          onClose={handleClose}
          className={cn(
            'data-[side=left]:w-full data-[side=left]:max-w-none h-full sm:data-[side=left]:w-80 sm:data-[side=left]:max-w-none'
          )}
        >
          <SheetHeader>
            <SheetTitle>{LL.title()}</SheetTitle>
          </SheetHeader>

          <div className="mt-6 min-h-0 flex-1 space-y-6 overflow-y-auto px-4 pb-6">
            <Tabs value={activeTab} onValueChange={setActiveTab} className="w-full">
              <TabsList variant="line" className="w-full">
                <TabsTrigger value="site">{LL.menu.tabSite()}</TabsTrigger>
                <TabsTrigger value="pattern">{LL.menu.tabPattern()}</TabsTrigger>
                <TabsTrigger value="settings" className="flex-none px-3" aria-label={LL.menu.settings()} title={LL.menu.settings()}>
                  <IconSettings />
                </TabsTrigger>
                <TabsTrigger value="about" className="flex-none px-3" aria-label={LL.about.about()} title={LL.about.about()}>
                  <IconInfoCircle />
                </TabsTrigger>
              </TabsList>
              <TabsContent value="site" className="space-y-4 mt-4">
                <div className="space-y-2">
                  <div className="flex items-center justify-between w-full gap-2">
                    <div className="flex items-center gap-1">
                      <label htmlFor="siteswap" className="text-sm font-medium">{LL.menu.enterSiteswap()}</label>
                      <NotationHelp />
                    </div>
                    {siteswapValid === true && (
                      <div className="flex items-center gap-1.5 shrink-0">
                        {validForJm && (
                          <span
                            className="inline-flex items-center rounded px-1.5 py-0.5 text-[10px] font-medium bg-muted text-muted-foreground"
                            title={LL.menu.engineJuggleMaster()}
                          >
                            JM
                          </span>
                        )}
                        {validForJs && (
                          <span
                            className="inline-flex items-center rounded px-1.5 py-0.5 text-[10px] font-medium bg-muted text-muted-foreground"
                            title={LL.menu.engineJuggleSaver()}
                          >
                            JS
                          </span>
                        )}
                      </div>
                    )}
                  </div>
                  <form onSubmit={handleSiteswapSubmit}>
                    <Input
                      id="siteswap"
                      type="text"
                      placeholder={LL.menu.siteswapPlaceholder()}
                      value={siteswap}
                      onChange={(e) => { setSiteswap(e.target.value); }}
                      disabled={!isLoaded}
                      className={cn(
                        siteswapValid === true && 'bg-green-100 dark:bg-green-950/30 border-green-500 dark:border-green-600',
                        siteswapValid === false && 'bg-red-100 dark:bg-red-950/30 border-red-500 dark:border-red-600'
                      )}
                    />
                  </form>
                  <Button size="sm" variant="outline" className="w-full" disabled={!isLoaded}
                    onClick={() => { onOpenEditor(siteswap); setSiteswap(''); if (!isDesktop) handleClose(); }}>
                    <IconTable />
                    {LL.editor.open()}
                  </Button>
                </div>
                {styleRow('style')}
                {engineRow('engine')}
                <GeneratorSection
                  generator={generator}
                  playing={current.generated ? current.site : null}
                  onPlay={handleGenerated}
                  favorites={new Set(recentSiteswaps.filter(r => r.favorite).map(r => r.site))}
                  onToggleFavorite={toggleGeneratedFavorite}
                  disabled={!isLoaded}
                />
              </TabsContent>
              <TabsContent value="pattern" className="mt-4">
                <PatternTabContent
                  onPatternChange={(...args) => { reportPatternChange(...args); if (!isDesktop) handleClose(); }}
                  onPushRecent={pushRecentPattern}
                  current={current}
                  onStep={onStepPattern}
                  onStepCategory={onStepCategory}
                />
                <div className="space-y-4 mt-4">
                  {styleRow('pattern-style')}
                  {engineRow('pattern-engine')}
                </div>
              </TabsContent>
              <TabsContent value="settings" className="space-y-6 mt-4">
                {modeRow}

                <div className="space-y-1.5">
                  <label htmlFor="fixengine" className="text-sm font-medium">
                    {LL.menu.fixEngine()}
                  </label>
                  <NativeSelect
                    id="fixengine"
                    value={fixedEngine}
                    onChange={(e) => { handleFixedEngineChange(e.target.value as EngineParam); }}
                    disabled={!isLoaded}
                  >
                    <option value="">{LL.menu.fixEngineOwn()}</option>
                    <option value="js">{LL.menu.fixEngineJuggleSaver()}</option>
                    <option value="jm">{LL.menu.fixEngineJuggleMaster()}</option>
                  </NativeSelect>
                </div>

                {choiceRow(LL.camera.motion(), camera, CAMERA_MOTIONS.map(m => ({ value: m, label: cameraMotionName(LL, m) })),
                  onCameraChange)}

                {jugglerCount > 1 && choiceRow(LL.camera.follow(), follow,
                  followChoices(jugglerCount).map(f => ({ value: f, label: followName(LL, f) })), onFollowChange)}

                <div className="flex items-center justify-between">
                  <div className="space-y-0.5">
                    <label htmlFor="showsiteswap" className="text-sm font-medium">
                      {LL.menu.showSiteswap()}
                    </label>
                    <p className="text-xs text-muted-foreground">
                      {showSiteswap ? LL.menu.on() : LL.menu.off()}
                    </p>
                  </div>
                  <Switch
                    id="showsiteswap"
                    checked={showSiteswap}
                    onCheckedChange={onShowSiteswapChange}
                    disabled={!isLoaded}
                  />
                </div>

                {choiceRow(LL.menu.body(), body, [
                  { value: 'auto', label: LL.menu.auto(), hint: LL.menu.bodyAutoHint() },
                  { value: 'torso', label: LL.menu.bodyTorso() },
                  { value: 'full', label: LL.menu.bodyFull() },
                ], onBodyChange)}

                <div className="flex items-center justify-between">
                  <label id="hands-label" htmlFor="hands" className="text-sm font-medium">{LL.menu.hands()}</label>
                  <Switch id="hands" aria-labelledby="hands-label" checked={hands} onCheckedChange={onHandsChange} disabled={!isLoaded} />
                </div>

                {choiceRow(LL.menu.stage(), stage, [
                  { value: 'plain', label: LL.menu.stagePlain(), hint: LL.menu.stagePlainHint() },
                  { value: 'studio', label: LL.menu.stageStudio(), hint: LL.menu.stageStudioHint() },
                  { value: 'night', label: LL.menu.stageNight(), hint: LL.menu.stageNightHint() },
                  { value: 'hall', label: LL.menu.stageHall(), hint: LL.menu.stageHallHint() },
                  { value: 'theatre', label: LL.menu.stageTheatre(), hint: LL.menu.stageTheatreHint() },
                  { value: 'park', label: LL.menu.stagePark(), hint: LL.menu.stageParkHint() },
                ], onStageChange)}

                {stage === 'night' && module && <NightTuning />}

                {choiceRow(LL.menu.trails(), trails, [
                  { value: 'off', label: LL.menu.off() },
                  { value: 'air', label: LL.menu.trailsAir(), hint: LL.menu.trailsAirHint() },
                  { value: 'full', label: LL.menu.trailsFull(), hint: LL.menu.trailsFullHint() },
                ], onTrailsChange)}

                {choiceRow(LL.menu.floor(), floor, sceneChoices(LL.menu.sceneAutoHint()), onFloorChange)}

                {choiceRow(LL.menu.shadows(), shadows, sceneChoices(LL.menu.shadowsAutoHint()), onShadowsChange)}

                {choiceRow(LL.menu.objectColors(), objectColoring, [
                  { value: 'object', label: LL.menu.objectColorObject() },
                  { value: 'throw', label: LL.menu.objectColorThrow(), hint: LL.menu.objectColorThrowHint() },
                  { value: 'thrower', label: LL.menu.objectColorThrower(), hint: LL.menu.objectColorThrowerHint() },
                ], onObjectColoringChange)}

                {jugglerCount > 1 && (
                  <div className="flex items-center justify-between">
                    <div className="space-y-0.5">
                      <label htmlFor="colorjugglers" className="text-sm font-medium">
                        {LL.menu.colorJugglers()}
                      </label>
                      <p className="text-xs text-muted-foreground">
                        {colorJugglers ? LL.menu.on() : LL.menu.off()}
                      </p>
                    </div>
                    <Switch
                      id="colorjugglers"
                      checked={colorJugglers}
                      onCheckedChange={onColorJugglersChange}
                      disabled={!isLoaded}
                    />
                  </div>
                )}

                {isFeed && module && (
                  <div className="space-y-1.5">
                    <div className="flex items-center justify-between">
                      <label htmlFor="feedwidth" className="text-sm font-medium">
                        {LL.menu.feedWidth()}
                      </label>
                      <p className="text-xs text-muted-foreground tabular-nums">
                        {formatMetres(module._jm_get_feed_width_metres(feedWidth), locale)}
                      </p>
                    </div>
                    <Slider
                      id="feedwidth"
                      min={0}
                      max={module._jm_get_feed_width_count() - 1}
                      step={1}
                      value={[feedWidth]}
                      onValueChange={(value: number | readonly number[]) => {
                        const v = typeof value === 'number' ? value : value[0];
                        if (v === feedWidth) return;
                        module._jm_set_feed_width(v);
                        onFeedWidthChange(v);
                      }}
                      disabled={!isLoaded}
                      aria-label={LL.menu.feedWidth()}
                    />
                  </div>
                )}

                <div className="space-y-1.5">
                  <div className="flex items-center justify-between">
                    <label htmlFor="speed" className="text-sm font-medium">
                      {LL.menu.speed()}
                    </label>
                    <p className="text-xs text-muted-foreground tabular-nums">
                      {speedLabel(speed / SPEED_DEFAULT)}
                    </p>
                  </div>
                  <Slider
                    id="speed"
                    min={SPEED_MULTIPLE_MIN}
                    max={SPEED_MULTIPLE_MAX}
                    step={SPEED_MULTIPLE_STEP}
                    value={[Math.round(speed / SPEED_DEFAULT / SPEED_MULTIPLE_STEP) * SPEED_MULTIPLE_STEP]}
                    onValueChange={handleSpeedChange}
                    onValueCommitted={handleSpeedCommit}
                    disabled={!isLoaded}
                    aria-label={LL.menu.speed()}
                  />
                </div>

                <div className="space-y-1.5">
                  <div className="flex items-center justify-between">
                    <div className="flex items-center gap-1.5">
                      <label htmlFor="randomize-interval" className="text-sm font-medium">
                        {LL.menu.randomizeInterval()}
                      </label>
                      <InfoTip name={LL.menu.randomizeInterval()}>{LL.menu.randomizeIntervalHint()}</InfoTip>
                    </div>
                    <p className="text-xs text-muted-foreground tabular-nums">
                      {LL.menu.seconds({ seconds: randomizeInterval })}
                    </p>
                  </div>
                  <Slider
                    id="randomize-interval"
                    min={INTERVAL_MIN}
                    max={INTERVAL_MAX}
                    step={INTERVAL_STEP}
                    value={[randomizeInterval]}
                    onValueChange={(value: number | readonly number[]) => {
                      const v = typeof value === 'number' ? value : value[0];
                      if (v !== randomizeInterval) onRandomizeIntervalChange(v);
                    }}
                    aria-label={LL.menu.randomizeInterval()}
                  />
                </div>

                <div className="space-y-1.5">
                  <label className="text-sm font-medium">
                    {LL.menu.diagram()}
                  </label>
                  <div className="flex gap-1">
                    {[
                      { value: null, label: LL.menu.off() },
                      { value: 'ladder' as const, label: LL.menu.diagramLadder() },
                      { value: 'causal' as const, label: LL.menu.diagramCausal() },
                    ].map(({ value, label }) => (
                      <Button
                        key={label}
                        size="sm"
                        variant={diagram === value ? 'default' : 'outline'}
                        className="min-w-0 flex-1 text-xs"
                        aria-pressed={diagram === value}
                        onClick={() => { onDiagramChange(value); }}
                      >
                        {label}
                      </Button>
                    ))}
                  </div>
                </div>

                {diagram && (
                  <div className="space-y-1.5">
                    <label className="text-sm font-medium">
                      {LL.menu.diagramColors()}
                    </label>
                    <div className="flex gap-1">
                      {[
                        { value: 'plain' as const, label: LL.menu.diagramColorPlain() },
                        { value: 'throw' as const, label: LL.menu.diagramColorThrow() },
                        { value: 'object' as const, label: LL.menu.diagramColorObject() },
                      ].map(({ value, label }) => (
                        <Button
                          key={value}
                          size="sm"
                          variant={diagramColoring === value ? 'default' : 'outline'}
                          className="min-w-0 flex-1 text-xs"
                          aria-pressed={diagramColoring === value}
                          onClick={() => { onDiagramColoringChange(value); }}
                        >
                          {label}
                        </Button>
                      ))}
                    </div>
                  </div>
                )}

                {diagram && (
                  <div className="space-y-1.5">
                    <label className="text-sm font-medium">
                      {LL.menu.diagramSide()}
                    </label>
                    <div className="flex gap-1">
                      {[
                        { value: 'left' as const, label: LL.menu.diagramSideLeft() },
                        { value: 'bottom' as const, label: LL.menu.diagramSideBottom() },
                        { value: 'right' as const, label: LL.menu.diagramSideRight() },
                      ].map(({ value, label }) => (
                        <Button
                          key={value}
                          size="sm"
                          variant={diagramSide === value ? 'default' : 'outline'}
                          className="min-w-0 flex-1 text-xs"
                          aria-pressed={diagramSide === value}
                          onClick={() => { onDiagramSideChange(value); }}
                        >
                          {label}
                        </Button>
                      ))}
                    </div>
                  </div>
                )}

                {objectsRow}

                <div className="space-y-4">
                  <hr className="border-border" />
                  <p className="text-xs font-medium text-muted-foreground">{LL.menu.experimental()}</p>
                  <div className="flex items-center justify-between gap-4">
                    <div className="space-y-0.5">
                      <label htmlFor="smooth" className="text-sm font-medium">
                        {LL.menu.smoothChanges()}
                      </label>
                      <p className="text-xs text-muted-foreground">{LL.menu.smoothChangesHint()}</p>
                    </div>
                    <Switch
                      id="smooth"
                      checked={smooth}
                      onCheckedChange={(checked) => {
                        module?._jm_set_smooth_changes(checked ? 1 : 0);
                        onSmoothChange(checked);
                      }}
                      disabled={!isLoaded}
                    />
                  </div>
                </div>
              </TabsContent>
              <TabsContent value="about" className="mt-4">
                <AboutTabContent />
              </TabsContent>
            </Tabs>

            {(activeTab === 'site' || activeTab === 'pattern') && (
              <>
                {modeRow}
                {objectsRow}
              </>
            )}

            {activeTab === 'site' && recentSiteswaps.length > 0 && (
              <div className="space-y-1">
                <hr className="border-border" />
                {recentHeader('site', recentSiteswaps.filter(r => r.favorite).length)}
                <div className="space-y-0.5">
                  {recentSiteswaps.map((item, i) => (
                    <div key={i} className="flex items-center gap-0.5">
                      <button
                        onClick={() => { handleRecentSiteswap(item); }}
                        disabled={!isLoaded}
                        className="flex-1 min-w-0 text-left px-2 py-1 rounded text-sm hover:bg-accent disabled:opacity-50 disabled:cursor-not-allowed flex items-center gap-2"
                      >
                        <span className="flex-1 truncate font-mono" onMouseEnter={titleIfTruncated}>{item.site}</span>
                        <span className="text-xs text-muted-foreground shrink-0">{item.style}</span>
                      </button>
                      <button
                        onClick={() => { toggleRecentSiteswapFavorite(item); }}
                        disabled={!isLoaded}
                        className="shrink-0 p-1 rounded hover:bg-accent disabled:opacity-50 disabled:cursor-not-allowed text-muted-foreground"
                        aria-label={item.favorite ? 'Unfavorite' : 'Favorite'}
                      >
                        {item.favorite
                          ? <IconStarFilled className="h-3.5 w-3.5 text-yellow-500" />
                          : <IconStar className="h-3.5 w-3.5" />
                        }
                      </button>
                      <button
                        onClick={() => { removeRecentSiteswap(item); }}
                        disabled={!isLoaded}
                        className="shrink-0 p-1 rounded hover:bg-accent disabled:opacity-50 disabled:cursor-not-allowed text-muted-foreground"
                        aria-label={LL.menu.remove()}
                      >
                        <IconX className="h-3.5 w-3.5" />
                      </button>
                    </div>
                  ))}
                </div>
              </div>
            )}

            {activeTab === 'pattern' && recentPatterns.length > 0 && (
              <div className="space-y-1">
                <hr className="border-border" />
                {recentHeader('pattern', recentPatterns.filter(r => r.favorite).length)}
                <div className="space-y-0.5">
                  {recentPatterns.map((item, i) => (
                    <div key={i} className="flex items-center gap-0.5">
                      <button
                        onClick={() => { handleRecentPattern(item); }}
                        disabled={!isLoaded}
                        className="flex-1 min-w-0 text-left px-2 py-1 rounded text-sm hover:bg-accent disabled:opacity-50 disabled:cursor-not-allowed"
                      >
                        <div className="truncate" onMouseEnter={titleIfTruncated}>{item.name}{item.name !== item.data && item.data.length <= 24 && !/[@>]\(/.test(item.data) ? ` (${item.data})` : ''}</div>
                        <div className="text-xs text-muted-foreground truncate" onMouseEnter={titleIfTruncated}>
                          {recentLabels.get(item) ?? item.categoryName}
                        </div>
                      </button>
                      <button
                        // a favourite keeps the objects chosen for it
                        onClick={() => {
                          toggleRecentPatternFavorite(item,
                            isCurrentRecent(item) ? { object: objectTypeToParam(objectType) } : {}, { object: undefined });
                        }}
                        disabled={!isLoaded}
                        className="shrink-0 p-1 rounded hover:bg-accent disabled:opacity-50 disabled:cursor-not-allowed text-muted-foreground"
                        aria-label={item.favorite ? 'Unfavorite' : 'Favorite'}
                      >
                        {item.favorite
                          ? <IconStarFilled className="h-3.5 w-3.5 text-yellow-500" />
                          : <IconStar className="h-3.5 w-3.5" />
                        }
                      </button>
                      <button
                        onClick={() => { removeRecentPattern(item); }}
                        disabled={!isLoaded}
                        className="shrink-0 p-1 rounded hover:bg-accent disabled:opacity-50 disabled:cursor-not-allowed text-muted-foreground"
                        aria-label={LL.menu.remove()}
                      >
                        <IconX className="h-3.5 w-3.5" />
                      </button>
                    </div>
                  ))}
                </div>
              </div>
            )}
          </div>
        </SheetContent>
      </Sheet>
    </>
  );
};
