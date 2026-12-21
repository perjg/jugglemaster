package net.jugglemaster.engine

import android.content.res.AssetManager
import android.os.SystemClock
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableDoubleStateOf
import androidx.compose.runtime.mutableFloatStateOf
import androidx.compose.runtime.mutableIntStateOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.setValue
import java.io.IOException
import java.util.Locale
import kotlin.math.min
import kotlin.math.roundToLong
import kotlin.reflect.KProperty
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.Job
import kotlinx.coroutines.MainScope
import kotlinx.coroutines.delay
import kotlinx.coroutines.isActive
import kotlinx.coroutines.launch
import kotlinx.coroutines.withContext
import net.jugglemaster.kit.AppState
import net.jugglemaster.kit.CurrentPattern
import net.jugglemaster.kit.Diagram
import net.jugglemaster.kit.DiagramColoring
import net.jugglemaster.kit.DiagramMode
import net.jugglemaster.kit.DiagramSide
import net.jugglemaster.kit.EngineId
import net.jugglemaster.kit.GeneratorOptions
import net.jugglemaster.kit.GeneratorResult
import net.jugglemaster.kit.KeyValueStore
import net.jugglemaster.kit.Pattern
import net.jugglemaster.kit.PatternDefaults
import net.jugglemaster.kit.PatternLibrary
import net.jugglemaster.kit.PatternSheet
import net.jugglemaster.kit.PatternShuffler
import net.jugglemaster.kit.RecentPattern
import net.jugglemaster.kit.RecentSiteswap
import net.jugglemaster.kit.RecentStore
import net.jugglemaster.kit.VersionPlay

/** Validity of typed siteswap text: per engine syntax, and whether an engine will juggle it. */
data class SiteswapValidation(val juggleMaster: Boolean, val juggleSaver: Boolean, val isValid: Boolean)

/** What is being juggled, as the pattern info shows it. */
data class PatternInfo(
    val name: String,
    /** The library category it is browsed in, null for a typed siteswap. */
    val category: String?,
    val credits: List<String>,
    val engine: EngineType,
    val objects: Int,
    val jugglers: Int,
    /** The library version's height and dwell ratios for the engine juggling it. */
    val ratios: Pair<Double, Double>?,
    val site: String,
    val shownSite: String,
    val juggledSite: String,
    val style: String,
    /** The style's rows as a classic pattern file writes them. */
    val styleRows: List<String>,
)

/** The current pattern as a sheet, with its name and site as the engine has them. */
data class CurrentSheet(val name: String, val site: String, val sheet: PatternSheet)

/**
 * Single source of truth for the UI, driving [Engine]. Mirrors the web UI's state and rules (Menu.tsx,
 * PatternTabContent.tsx, Canvas.tsx); the engine's calls are synchronous, so state is re-read from the engine
 * right after each change. Used on the main thread only.
 */
class JugglerModel(initialState: AppState? = null, private val storage: KeyValueStore) {
    private val engine = Engine
    private val scope = MainScope()

    /** A setting kept in the link: changing it updates the state and the engine, and saves. */
    private inner class Setting<T>(initial: T, private val apply: (T) -> Unit) {
        private var stored by mutableStateOf(initial)

        operator fun getValue(thisRef: Any?, property: KProperty<*>): T = stored

        operator fun setValue(thisRef: Any?, property: KProperty<*>, value: T) {
            if (value == stored) return
            stored = value
            apply(value)
            persist()
        }

        /** Takes a value from a state that is applied to the engine as a whole. */
        fun adopt(value: T) {
            stored = value
        }
    }

    /** What a share link or the next launch restores. */
    var state: AppState by mutableStateOf(AppState.defaults)
        private set
    var library: PatternLibrary? by mutableStateOf(null)
        private set
    var libraryFailed by mutableStateOf(false)
        private set

    val recentSiteswaps = RecentStore.siteswaps(storage)
    val recentPatterns = RecentStore.patterns(storage)

    var actualEngine by mutableStateOf(EngineType.JUGGLE_MASTER)
        private set

    /** Whether both engines juggle the current pattern. */
    var canSwitchEngine by mutableStateOf(false)
        private set

    /** The engine a new pattern opens in: JuggleMaster for a siteswap it juggles, otherwise JuggleSaver. */
    var patternEngine by mutableStateOf(EngineType.JUGGLE_MASTER)
        private set

    /** The style chosen in the style picker, or the library pattern's own. */
    var selectedStyle by mutableStateOf(PatternDefaults.STYLE)
        private set

    /** The style the pattern came with, listed in the picker until another pattern is chosen. */
    var patternStyle by mutableStateOf(PatternDefaults.STYLE)
        private set

    private var renderModeState by mutableStateOf(RenderMode.THREE_D)
    var renderMode: RenderMode
        get() = renderModeState
        set(mode) {
            renderModeState = mode
            engine.setRenderMode(mode)
            state = state.copy(mode = if (mode == RenderMode.TWO_D) AppState.Mode.TWO_D else AppState.Mode.THREE_D)
            persist()
        }

    private var objectTypeState by mutableStateOf(ObjectType.DEFAULT)
    var objectType: ObjectType
        get() = objectTypeState
        set(type) {
            objectTypeState = type
            engine.objectType = type
            state = state.copy(objects = AppState.Objects.of(type.value))
            juggledKinds = engine.objectKinds
            persist()
        }

    var speed by mutableDoubleStateOf(AppState.defaultSpeed)
        private set

    private var cameraState by mutableStateOf(AppState.CameraMotion.STILL)

    /** How the camera moves on its own; a preset or orbiting stops it. */
    var camera: AppState.CameraMotion
        get() = cameraState
        set(motion) {
            if (motion == cameraState) return
            cameraState = motion
            state = state.copy(camera = motion)
            engine.cameraMotion = motion.engineValue
            if (motion.isTour) cameraPreset = null
            persist()
        }

    /** The camera turning steadily round. */
    val autoRotate: Boolean get() = camera == AppState.CameraMotion.ROTATE

    private val followSetting = Setting(AppState.Follow.OFF) {
        state = state.copy(follow = it)
        engine.follow = it.engineValue
    }

    /** Whom the camera follows; a pattern without that juggler is framed as with nobody followed. */
    var follow by followSetting

    /** Whom the camera can follow in the pattern playing. */
    val followChoices: List<AppState.Follow> get() = AppState.Follow.choices(jugglerCount)

    private var pausedStored by mutableStateOf(false)
    private var pausedState: Boolean
        get() = pausedStored
        set(paused) {
            if (paused == pausedStored) return
            pausedStored = paused
            holdRandomizer()
        }
    var isPaused: Boolean
        get() = pausedState
        set(paused) {
            engine.isPaused = paused
            pausedState = engine.isPaused
        }

    var zoom by mutableFloatStateOf(0f)
        private set

    /** One row, or one per juggler for passing patterns written per juggler (`4.5p 3 3`). */
    var siteswap: List<SiteswapDisplay> by mutableStateOf(emptyList())
        private set

    /** The last camera preset chosen, null once the camera was orbited. */
    var cameraPreset: CameraPreset? by mutableStateOf(CameraPreset.FRONT)
        private set

    private val showSiteswapSetting = Setting(false) { state = state.copy(showSiteswap = it) }
    var showSiteswap by showSiteswapSetting

    private val diagramModeSetting = Setting<DiagramMode?>(null) {
        if (it == null && diagramPauseTarget != null) isPaused = true
        state = state.copy(diagram = it)
    }

    /** The diagram shown under the juggler, or null for none. */
    var diagramMode by diagramModeSetting

    private val diagramColoringSetting = Setting(DiagramColoring.PLAIN) { state = state.copy(diagramColoring = it) }

    /** How the diagram colours throws. */
    var diagramColoring by diagramColoringSetting

    private val diagramSideSetting = Setting(DiagramSide.BOTTOM) { state = state.copy(diagramSide = it) }

    /** Where the diagram goes. */
    var diagramSide by diagramSideSetting

    /** The current pattern as a diagram. */
    var diagram: Diagram? by mutableStateOf(null)
        private set

    /** The next diagram choice: none, ladder, causal. */
    fun cycleDiagramMode() {
        val index = diagramModes.indexOf(diagramMode).coerceAtLeast(0)
        diagramMode = diagramModes[(index + 1) % diagramModes.size]
    }

    /** Where the animation is on the diagram's clock; read every frame while the diagram is drawn. */
    val diagramTime: Double get() = engine.diagramTime

    val diagramPauseTarget: Double? get() = engine.diagramPauseTarget

    fun tapDiagram(time: Double?) {
        noteInput()
        engine.tapDiagram(time)
        pausedState = engine.isPaused
    }

    /** The objects as they are juggled now; read every frame while the diagram is coloured by object. */
    val diagramObjects: String get() = engine.diagramObjects

    /** A juggler's body colour (0xRRGGBB), or null when the jugglers are not coloured. */
    fun jugglerColor(juggler: Int): Int? = if (colorJugglers) engine.jugglerColor(juggler) else null

    /** Jugglers passing the current pattern; 1 for solo patterns. */
    var jugglerCount by mutableIntStateOf(1)
        private set

    /** A feed width as shown, e.g. "1.6 m". */
    fun feedWidthTitle(width: Int): String = String.format(Locale.getDefault(), "%.1f m", engine.feedWidthMetres(width))

    /** The camera presets offered for the current pattern. */
    val cameraPresets: List<CameraPreset> get() = CameraPreset.displayOrder

    /** Whether the current pattern is a feed (one juggler passing to several). */
    var isFeed by mutableStateOf(false)
        private set

    private val feedWidthSetting = Setting(AppState.defaultFeedWidth) {
        state = state.copy(feedWidth = it)
        engine.feedWidth = it
    }

    /** How far apart the jugglers being fed stand, 0 (narrowest) to [AppState.widestFeed]. */
    var feedWidth by feedWidthSetting

    private val smoothChangesSetting = Setting(false) {
        state = state.copy(smooth = it)
        engine.smoothChanges = it
    }

    /** Whether a new pattern is juggled into from the one playing; patterns then open in JuggleSaver, which does it. */
    var smoothChanges by smoothChangesSetting

    private val colorJugglersSetting = Setting(true) {
        state = state.copy(colorJugglers = it)
        engine.colorsJugglers = it
    }

    /** Whether several jugglers get different body colours. */
    var colorJugglers by colorJugglersSetting

    private val handsSetting = Setting(false) {
        state = state.copy(hands = it)
        engine.hands = it
    }
    var hands by handsSetting

    private val floorSetting = Setting(AppState.Scene.AUTO) {
        state = state.copy(floor = it)
        engine.floorMode = it.engineValue
    }

    /** Whether the floor is drawn. */
    var floor by floorSetting

    private val shadowsSetting = Setting(AppState.Scene.AUTO) {
        state = state.copy(shadows = it)
        engine.shadowsMode = it.engineValue
    }

    /** Whether the shadows on the floor are drawn. */
    var shadows by shadowsSetting

    private val bodySetting = Setting(AppState.Body.AUTO) {
        state = state.copy(body = it)
        engine.legsMode = it.engineValue
    }

    /** The jugglers' bodies: the torso, or the full body with legs. */
    var body by bodySetting

    private val objectColoringSetting = Setting(AppState.ObjectColoring.OBJECT) {
        state = state.copy(objectColoring = it)
        engine.objectColoring = it.engineValue
    }

    /** What colours the objects. */
    var objectColoring by objectColoringSetting

    private val ballStyleSetting = Setting(AppState.BallStyle.RANDOM) {
        state = state.copy(ballStyle = it)
        engine.setObjectStyle(it.engineValue, ObjectType.BALL)
    }

    /** How each kind of object looks, whatever chose them: random, picked again for each pattern, unless chosen. */
    var ballStyle by ballStyleSetting

    private val clubStyleSetting = Setting(AppState.ClubStyle.RANDOM) {
        state = state.copy(clubStyle = it)
        engine.setObjectStyle(it.engineValue, ObjectType.CLUB)
    }
    var clubStyle by clubStyleSetting

    private val ringStyleSetting = Setting(AppState.RingStyle.RANDOM) {
        state = state.copy(ringStyle = it)
        engine.setObjectStyle(it.engineValue, ObjectType.RING)
    }
    var ringStyle by ringStyleSetting

    /** The kinds of object juggled now, whose styles the picker offers while the site's own objects are chosen. */
    var juggledKinds: List<ObjectType> by mutableStateOf(emptyList())
        private set

    private val decorationSetting = Setting(AppState.Decoration.STANDARD) {
        state = state.copy(decoration = it)
        engine.clubDecoration = it.engineValue
    }

    /** How clubs are decorated. */
    var decoration by decorationSetting

    private val stageSetting = Setting(AppState.Stage.PLAIN) {
        state = state.copy(stage = it)
        engine.stage = it.engineValue
    }

    /** What the scene stands in. */
    var stage by stageSetting

    private val trailsSetting = Setting(AppState.Trails.OFF) {
        state = state.copy(trails = it)
        engine.trails = it.engineValue
    }

    /** A dotted line along each object's path: its flight while in the air, or on through the hand too. */
    var trails by trailsSetting

    private var generatorOptionsStored by mutableStateOf(GeneratorOptions.load(storage))

    /** The generator's choices, kept on the device. */
    var generatorOptions: GeneratorOptions
        get() = generatorOptionsStored
        set(value) {
            if (value == generatorOptionsStored) return
            generatorOptionsStored = value
            value.save(storage)
        }

    private var isApplied = false

    private class PreviewOrigin(
        val state: AppState, val objectType: ObjectType, val style: String, val generated: Boolean,
    )

    private var previewOrigin: PreviewOrigin? = null
    private var previewedPatternId: String? = null
    private var previewPlay: LibraryPlay? = null
    private var speedCommit: Job? = null

    private fun adoptSettings(state: AppState) {
        val style = state.style
        selectedStyle = if (style == PatternDefaults.JUGGLE_SAVER_STYLE) PatternDefaults.STYLE else style
        patternStyle = selectedStyle
        renderModeState = if (state.mode == AppState.Mode.TWO_D) RenderMode.TWO_D else RenderMode.THREE_D
        objectTypeState = ObjectType.of(state.objects.engineValue)
        ballStyleSetting.adopt(state.ballStyle)
        clubStyleSetting.adopt(state.clubStyle)
        ringStyleSetting.adopt(state.ringStyle)
        decorationSetting.adopt(state.decoration)
        speed = state.speed
        cameraState = state.camera
        followSetting.adopt(state.follow)
        showSiteswapSetting.adopt(state.showSiteswap)
        colorJugglersSetting.adopt(state.colorJugglers)
        handsSetting.adopt(state.hands)
        smoothChangesSetting.adopt(state.smooth)
        floorSetting.adopt(state.floor)
        shadowsSetting.adopt(state.shadows)
        bodySetting.adopt(state.body)
        objectColoringSetting.adopt(state.objectColoring)
        stageSetting.adopt(state.stage)
        trailsSetting.adopt(state.trails)
        feedWidthSetting.adopt(state.feedWidth)
        randomizeIntervalStored = state.randomizeInterval
        diagramModeSetting.adopt(state.diagram)
        diagramColoringSetting.adopt(state.diagramColoring)
        diagramSideSetting.adopt(state.diagramSide)
    }

    // Engine lifecycle

    /** Applies the state to the engine; call once the engine has started (in Canvas.tsx order). */
    fun engineDidStart() {
        if (isApplied || !engine.isStarted) return
        isApplied = true
        applyToEngine()
        resumeRandomizing()
    }

    /** Switches to the settings of a share or deep link. */
    fun load(newState: AppState) {
        isRandomizing = false
        endPreview()
        isPlayingGenerated = false
        state = newState
        adoptSettings(newState)
        if (isApplied) {
            applyToEngine()
            persist()
            resumeRandomizing()
        }
    }

    private fun applyToEngine() {
        cameraPreset = if (camera.isTour) null else CameraPreset.FRONT
        engine.objectType = objectType
        engine.setObjectStyle(ballStyle.engineValue, ObjectType.BALL)
        engine.setObjectStyle(clubStyle.engineValue, ObjectType.CLUB)
        engine.setObjectStyle(ringStyle.engineValue, ObjectType.RING)
        engine.clubDecoration = decoration.engineValue
        engine.colorsJugglers = colorJugglers
        engine.hands = hands
        engine.smoothChanges = smoothChanges
        engine.floorMode = floor.engineValue
        engine.shadowsMode = shadows.engineValue
        engine.legsMode = body.engineValue
        engine.objectColoring = objectColoring.engineValue
        engine.stage = stage.engineValue
        engine.trails = trails.engineValue
        engine.feedWidth = feedWidth
        val style = setEnginePattern(
            state.name, state.pattern, state.style, wanted = null, hr = state.hr, dr = state.dr,
            linked = engineType(state.engine),
        )
        if (style != null) {
            selectedStyle = style
            patternStyle = selectedStyle
            applyObjectStyle()
        } else {
            val defaults = AppState.defaults
            state = state.copy(
                pattern = defaults.pattern, name = defaults.name, style = defaults.style, engine = defaults.engine,
                fromLibrary = false, categoryId = "",
            )
            selectedStyle = defaults.style
            patternStyle = selectedStyle
            engine.setPattern(state.name, state.pattern)
            engine.setStyle(state.style)
            persist()
        }
        engine.setRenderMode(renderMode)
        engine.cameraMotion = camera.engineValue
        engine.follow = follow.engineValue
        engine.speed = speed.toFloat()
        if (!keepOnlyPatternInItsEngine()) syncFromEngine()
    }

    /**
     * A pattern that plays in one engine only plays its own version there, whatever a link or the saved state
     * asked for; true if it had to be played again.
     */
    private fun keepOnlyPatternInItsEngine(): Boolean {
        val pattern = currentLibraryPattern ?: return false
        val only = pattern.only ?: return false
        if (engine.engineType == engineType(only)) return false
        playVersion(pattern, only, objectType)
        return true
    }

    /** Polls what changes while animating. */
    fun frameDidRender() {
        siteswap = engine.siteRows
        zoom = engine.zoom
    }

    private fun syncFromEngine() {
        actualEngine = engine.engineType
        // a pattern that plays in one engine stays there; one with both versions switches between them
        val pattern = currentLibraryPattern
        canSwitchEngine =
            pattern?.only == null && (engine.canSwitchEngine || (pattern?.jm != null && pattern.js != null))
        patternEngine = engine.patternEngineType
        jugglerCount = engine.jugglerCount
        juggledKinds = engine.objectKinds
        diagram = engine.diagram
        isFeed = engine.isFeed
        syncCamera()
        pausedState = engine.isPaused
        frameDidRender()
    }

    // Library

    private var libraryLoad: Job? = null

    /** Reads the pattern files in the app's assets off the main thread, once. */
    fun loadLibrary(assets: AssetManager) {
        if (library != null || libraryLoad?.isActive == true) return
        libraryLoad = scope.launch {
            val loaded = withContext(Dispatchers.IO) {
                try {
                    PatternLibrary.load(assets)
                } catch (_: IOException) {
                    null
                }
            }
            if (loaded != null) use(loaded) else libraryFailed = true
        }
    }

    /** Takes the pattern library once it has been read. */
    fun use(library: PatternLibrary) {
        this.library = library
        keys.clear()
        libraryGeneration += 1
        shuffler?.close()
        shuffler = null
        defineStyles(library)
        libraryFailed = false
        if (isApplied && !keepOnlyPatternInItsEngine()) syncFromEngine()
        resumeRandomizing()
    }

    // Same-throws keys of the library's sites, worked out on the first search by throws
    private val keys = mutableMapOf<String, String>()

    /**
     * Library patterns whose name or sites contain `text`; a site also finds the same pattern written in another
     * notation.
     */
    fun searchLibrary(text: String): List<Pattern> =
        library?.search(text) { site -> keys.getOrPut(site) { engine.patternKey(site) } } ?: emptyList()

    /** The library's styles, which `Engine.setStyle` then finds by name. */
    private fun defineStyles(library: PatternLibrary) {
        for ((name, rows) in library.styles) {
            if (rows.isNotEmpty()) engine.defineStyle(name, rows)
        }
    }

    // Patterns

    /**
     * Sets a pattern, its style and its engine: the one `linked` (a link's) asks for, else the fixed engine, else
     * JuggleSaver for smooth changes, else `wanted` (a JuggleSaver library pattern's own), else the one the engine
     * picks for the site. Style "JuggleSaver" is the older way to ask for JuggleSaver. Returns the style shown, or
     * null (nothing changes) if no engine juggles the site.
     */
    private fun setEnginePattern(
        name: String, site: String, style: String, wanted: EngineType?, hr: Double = PatternDefaults.hr,
        dr: Double = PatternDefaults.dr, linked: EngineType? = null,
    ): String? {
        if (!engine.setPattern(name, site, hr, dr)) return null
        val isOldJuggleSaver = style == PatternDefaults.JUGGLE_SAVER_STYLE
        val shown = if (isOldJuggleSaver) PatternDefaults.STYLE else style
        engine.setStyle(shown)
        val smooth = if (state.smooth) EngineType.JUGGLE_SAVER else null
        val target =
            if (isOldJuggleSaver) EngineType.JUGGLE_SAVER else linked ?: engineType(state.fixedEngine) ?: smooth ?: wanted
        if (target != null) engine.setEngine(target)
        return shown
    }

    /**
     * The engine for links: left out only when it is the one picked for the site and the fixed engine (if any),
     * so the link opens in it either way.
     */
    private val engineParam: AppState.Engine
        get() {
            val current = engine.engineType
            if (current == engine.patternEngineType && (engineType(state.fixedEngine) ?: current) == current) {
                return AppState.Engine.PICKED
            }
            return if (current == EngineType.JUGGLE_SAVER) AppState.Engine.JUGGLE_SAVER else AppState.Engine.JUGGLE_MASTER
        }

    fun validate(text: String): SiteswapValidation? {
        val site = text.trim()
        if (site.isEmpty()) return null
        return SiteswapValidation(
            juggleMaster = engine.isValidJuggleMasterPattern(site),
            juggleSaver = engine.isValidJuggleSaverPattern(site), isValid = engine.isValidPattern(site),
        )
    }

    /** Juggles typed text if either engine accepts it. */
    fun submitSiteswap(text: String): Boolean {
        val site = text.trim()
        isRandomizing = false
        endPreview()
        if (site.isEmpty()) return false
        val style = setEnginePattern(site, site, selectedStyle, wanted = null) ?: return false
        selectedStyle = style
        patternStyle = selectedStyle
        patternDidChange(site, site, style, fromLibrary = false, categoryId = "")
        recentSiteswaps.push(RecentSiteswap(site, style))
        return true
    }

    fun applyRecent(item: RecentSiteswap): Boolean {
        isRandomizing = false
        return playRecent(item)
    }

    private fun playRecent(item: RecentSiteswap): Boolean {
        endPreview()
        val style = setEnginePattern(item.site, item.site, item.style, wanted = null) ?: return false
        selectedStyle = style
        patternStyle = selectedStyle
        patternDidChange(item.site, item.site, style, fromLibrary = false, categoryId = "")
        if (favoriteSource == null) recentSiteswaps.push(item)
        return true
    }

    fun applyRecent(item: RecentPattern): Boolean {
        isRandomizing = false
        return playRecent(item)
    }

    private fun playRecent(item: RecentPattern): Boolean {
        // a favourite comes back with its objects, and with the site its JuggleSaver version has for them
        val pattern = library?.findPattern(item.data, item.name, item.categoryId)
        val category = pattern?.let {
            library?.category(if (item.categoryId in it.categories) item.categoryId else it.categories[0])
        }
        val objects = item.objects?.let { saved -> AppState.Objects.entries.firstOrNull { it.value == saved } }
        val objectSite = if (item.isJuggleSaver) objects?.value?.let { pattern?.js?.sites?.get(it) } else null
        val applied = endingPreview {
            apply(
                item.name, objectSite ?: item.data, item.style,
                wanted = if (item.isJuggleSaver) EngineType.JUGGLE_SAVER else null,
                categoryId = category?.id ?: item.categoryId, hr = item.hr ?: PatternDefaults.hr,
                dr = item.dr ?: PatternDefaults.dr, linked = pattern?.only?.let(::engineType),
            )
        }
        if (!applied) return false
        if (objects != null) objectType = ObjectType.of(objects.engineValue)
        if (favoriteSource == null) recentPatterns.push(
            if (category != null) item.copy(categoryId = category.id, categoryName = category.label) else item,
        )
        return true
    }

    private val currentFavorite: RecentPattern?
        get() {
            val pattern = currentLibraryPattern ?: return null
            return recentPatterns.items.firstOrNull {
                it.isFavorite && (it.data == state.pattern && it.style == state.style ||
                    library?.findPattern(it.data, it.name, it.categoryId) == pattern)
            }
        }

    val isCurrentFavorite: Boolean
        get() = if (currentLibraryPattern == null) isFavoriteSiteswap(state.pattern) else currentFavorite != null

    fun toggleCurrentFavorite() {
        if (state.pattern.isEmpty()) return
        val entry = currentFavorite
        val pattern = currentLibraryPattern
        val removing = isCurrentFavorite
        when {
            entry != null -> toggleFavorite(entry)
            pattern == null -> toggleFavoriteSiteswap(state.pattern)
            else -> recentPatterns.push(
                RecentPattern(
                    name = pattern.name, data = state.pattern, style = state.style, categoryId = state.categoryId,
                    categoryName = library?.category(state.categoryId)?.label ?: "",
                    engine = if (actualEngine == EngineType.JUGGLE_SAVER) "js" else null,
                    hr = state.hr, dr = state.dr, isFavorite = true, objects = state.objects.value,
                ),
            )
        }
        showTitle(if (removing) "☆" else "★")
    }

    /** Stars or unstars a recent pattern; a favourite keeps the objects chosen for the pattern being juggled. */
    fun toggleFavorite(item: RecentPattern) {
        val current = currentLibraryPattern
        val isCurrent = item.data == state.pattern ||
            (current != null && library?.findPattern(item.data, item.name, item.categoryId) == current)
        val objects = state.objects.value
        recentPatterns.toggleFavorite(item) { entry, favorite ->
            if (!favorite) entry.copy(objects = null) else if (isCurrent) entry.copy(objects = objects) else entry
        }
    }

    /** The library's category label for a recent pattern, or the one it was saved with. */
    fun categoryLabel(item: RecentPattern): String {
        val key = listOf(item.data, item.name, item.categoryId, libraryGeneration.toString())
        return recentLabels.getOrPut(key) {
            val pattern = library?.findPattern(item.data, item.name, item.categoryId)
            val category = pattern?.let {
                library?.category(if (item.categoryId in it.categories) item.categoryId else it.categories[0])
            }
            category?.label ?: item.categoryName
        }
    }

    // Recent patterns' category labels, worked out once each
    private val recentLabels = mutableMapOf<List<String>, String>()

    /**
     * Juggles a library pattern, browsed in `categoryId` (its home by default), and adds it to recents; false
     * (and nothing changes) if no engine accepts it.
     */
    fun apply(pattern: Pattern, categoryId: String? = null): Boolean {
        isRandomizing = false
        var played: LibraryPlay? = null
        val applied = endingPreview {
            played = juggle(pattern, categoryId = categoryId)
            played != null
        }
        if (!applied) return false
        pushRecent(pattern, played)
        return true
    }

    private fun pushRecent(pattern: Pattern, played: LibraryPlay?) {
        if (played == null) return
        val item = RecentPattern(pattern, played.play, played.version, library?.category(played.categoryId))
        // a favourite keeps the objects it was saved with
        recentPatterns.push(item.copy(objects = recentPatterns.items.firstOrNull { it.isSameEntry(item) }?.objects))
    }

    /** The library pattern being juggled, or null for a typed siteswap. */
    val currentLibraryPattern: Pattern?
        get() {
            val library = library ?: return null
            val state = state
            if (!state.fromLibrary) return null
            val key = listOf(state.pattern, state.name, state.categoryId, state.style, libraryGeneration.toString())
            currentCache?.let { if (it.first == key) return it.second }
            return library.findCurrent(current).also { currentCache = key to it }
        }

    /** Gives the pattern being juggled its library pattern's own object style. */
    private fun applyObjectStyle() = engine.setPatternObjectStyle(currentLibraryPattern?.objectStyle)

    /** The pattern being juggled, as the link records it. */
    private val current: CurrentPattern
        get() = CurrentPattern(state.name, state.pattern, state.categoryId, state.style, state.fromLibrary)

    // The library pattern found for the state it was found for; a new library starts over
    private var currentCache: Pair<List<String>, Pattern?>? = null
    private var libraryGeneration by mutableIntStateOf(0)

    /** The category the current pattern is browsed in: the link's when the pattern is in it, else its home. */
    val currentCategoryId: String?
        get() {
            val pattern = currentLibraryPattern ?: return null
            return library?.currentCategory(pattern, current)
        }

    /** What the generator lists for its choices, made when they change. */
    val generated: GeneratorResult
        get() {
            val options = generatorOptions
            generatedCache?.let { if (it.first == options) return it.second }
            return engine.generate(options).also { generatedCache = options to it }
        }

    private var generatedCache: Pair<GeneratorOptions, GeneratorResult>? = null

    /** Whether the pattern being juggled was chosen from the generator's list. */
    var isPlayingGenerated by mutableStateOf(false)
        private set

    /** Where the generated pattern being juggled is in the list, which [stepPattern] then steps through. */
    val generatedIndex: Int?
        get() = if (isPlayingGenerated && !state.fromLibrary) {
            generated.sites.indexOf(state.pattern).takeIf { it >= 0 }
        } else {
            null
        }

    /** Juggles one of the generator's patterns in the current style, like a typed siteswap; not added to recents. */
    fun playGenerated(site: String): Boolean {
        isRandomizing = false
        endPreview()
        return juggleGenerated(site, selectedStyle)
    }

    /** Juggles a generated pattern chosen from the list, and adds it to the recent siteswaps. */
    fun chooseGenerated(site: String): Boolean {
        if (!playGenerated(site)) return false
        recentSiteswaps.push(RecentSiteswap(site, selectedStyle))
        return true
    }

    /** Whether `site` is a starred recent siteswap. */
    fun isFavoriteSiteswap(site: String): Boolean = recentSiteswaps.items.any { it.site == site && it.isFavorite }

    /** Stars `site` among the recent siteswaps (adding it in the current style), or unstars it. */
    fun toggleFavoriteSiteswap(site: String) {
        val item = recentSiteswaps.items.firstOrNull { it.site == site }
        if (item != null) {
            recentSiteswaps.toggleFavorite(item)
        } else {
            recentSiteswaps.push(RecentSiteswap(site, selectedStyle, isFavorite = true))
        }
    }

    private fun juggleGenerated(site: String, style: String): Boolean {
        val shown = setEnginePattern(site, site, style, wanted = null) ?: return false
        selectedStyle = shown
        patternStyle = selectedStyle
        patternDidChange(site, site, shown, fromLibrary = false, categoryId = "")
        isPlayingGenerated = true
        return true
    }

    /** Whether [stepPattern] has a category, or the generator's list, to step through. */
    val canStepPattern: Boolean get() = currentLibraryPattern != null || generatedIndex != null

    /**
     * Juggles the pattern `step` places on in the current one's category, wrapping at either end, in the engine
     * being used (where it juggles it) and its own style; not added to recents. A generated pattern steps through
     * the generator's list.
     */
    fun stepPattern(step: Int): Boolean {
        generatedIndex?.let { index ->
            val sites = generated.sites
            return playGenerated(sites[Math.floorMod(index + step, sites.size)])
        }
        val library = library ?: return false
        if (currentLibraryPattern == null) return false
        val categoryId = currentCategoryId ?: return false
        val next = library.adjacentPattern(current, step) ?: return false
        return playStepped(next, categoryId)
    }

    /**
     * Juggles the first pattern of the category `step` places on from the current pattern's, in the order the
     * menu lists them (those with patterns, wrapping); from a typed siteswap, the first or last category. Like
     * [stepPattern], in the engine being used and not added to recents.
     */
    fun stepCategory(step: Int): Boolean {
        val (categoryId, pattern) = library?.adjacentCategory(current, step) ?: return false
        return playStepped(pattern, categoryId)
    }

    private fun playStepped(next: Pattern, categoryId: String): Boolean {
        val engineBefore = engine.engineType
        val version = engineId(engineBefore).takeIf { next.hasVersion(it) && next.only == null }
        isRandomizing = false
        // the object chosen stays, with the site JuggleSaver has for it
        val objects = state.objects.value.ifEmpty { null }
        val chosenType = objectType
        if (!endingPreview { juggle(next, version, objects, categoryId) != null }) return false
        objectType = chosenType
        if (engine.engineType != engineBefore && next.only == null && engine.canSwitchEngine) {
            setEngine(engineBefore)
        }
        return true
    }

    /**
     * Plays `version` of the current library pattern (the engine switch, the fixed engine, or a site made for
     * the chosen object), keeping the object type and every other setting.
     */
    private fun playVersion(pattern: Pattern, version: EngineId, type: ObjectType) {
        val objects = AppState.Objects.of(type.value).value.ifEmpty { null }
        if (juggle(pattern, version, objects, currentCategoryId) == null) return
        objectType = type
    }

    /** Runs `change` outside of any preview; a rejected change leaves the preview as it was. */
    private fun endingPreview(change: () -> Boolean): Boolean {
        val origin = previewOrigin
        val previewed = previewedPatternId
        endPreview()
        if (change()) return true
        previewOrigin = origin
        previewedPatternId = previewed
        return false
    }

    // Preview

    /**
     * Juggles `pattern` while browsing, without touching recents. Each preview starts from the object type
     * chosen before browsing, which [cancelPreview] restores along with the pattern and style.
     */
    fun preview(pattern: Pattern, categoryId: String? = null) {
        isRandomizing = false
        if (previewOrigin == null) previewOrigin = PreviewOrigin(state, objectType, selectedStyle, isPlayingGenerated)
        restoreOriginObjectType()
        previewPlay = juggle(pattern, categoryId = categoryId)
        previewedPatternId = if (previewPlay != null) pattern.id else null
    }

    /**
     * Keeps `pattern` (re-applied unless it is the one being previewed) and adds it to recents; false if no
     * engine accepts it, in which case the preview continues.
     */
    fun commitPreview(pattern: Pattern, categoryId: String? = null): Boolean {
        isRandomizing = false
        if (previewedPatternId == pattern.id) {
            val played = previewPlay
            endPreview()
            pushRecent(pattern, played)
            persist()
            return true
        }
        restoreOriginObjectType()
        return apply(pattern, categoryId)
    }

    /** Returns to the pattern, style and object type from before the first preview. */
    fun cancelPreview() {
        val origin = previewOrigin ?: return
        endPreview()
        setEnginePattern(
            origin.state.name, origin.state.pattern, origin.state.style, wanted = null, hr = origin.state.hr,
            dr = origin.state.dr, linked = engineType(origin.state.engine),
        )
        engine.objectType = origin.objectType
        objectTypeState = origin.objectType
        selectedStyle = origin.style
        patternStyle = selectedStyle
        cameraPreset = if (camera.isTour) null else CameraPreset.FRONT
        state = origin.state
        applyObjectStyle()
        isPlayingGenerated = origin.generated
        syncFromEngine()
        persist()
    }

    val isPreviewing: Boolean get() = previewOrigin != null

    private fun endPreview() {
        previewOrigin = null
        previewedPatternId = null
    }

    private fun restoreOriginObjectType() {
        val origin = previewOrigin ?: return
        if (objectType == origin.objectType) return
        objectTypeState = origin.objectType
        engine.objectType = origin.objectType
        state = state.copy(objects = AppState.Objects.of(origin.objectType.value))
    }

    /** What [juggle] played: the version, its site, style and ratios, and the category it is browsed in. */
    private class LibraryPlay(val version: EngineId, val play: VersionPlay, val categoryId: String)

    /**
     * A library pattern: `version` (by default the one it opens in, which follows the fixed engine) in its own
     * engine and style, with JuggleSaver's site for `objects` when it has one. A pattern that plays in one engine
     * only stays in it whatever the fixed engine. Null (nothing changes) if no engine juggles it.
     */
    private fun juggle(
        pattern: Pattern, version: EngineId? = null, objects: String? = null, categoryId: String? = null,
    ): LibraryPlay? {
        val chosen = version ?: pattern.openVersion(fixedEngine?.let(::engineId))
        val play = pattern.play(chosen, objects) ?: pattern.play(pattern.openVersion(), objects) ?: return null
        val category = categoryId ?: pattern.categories.firstOrNull() ?: ""
        // a version asked for plays in its own engine, whatever the fixed engine
        val applied = apply(
            pattern.name, play.site, play.style, wanted = engineType(chosen), categoryId = category, hr = play.hr,
            dr = play.dr, linked = (pattern.only ?: version)?.let(::engineType),
        )
        return if (applied) LibraryPlay(chosen, play, category) else null
    }

    private fun apply(
        name: String, data: String, style: String, wanted: EngineType?, categoryId: String,
        hr: Double = PatternDefaults.hr, dr: Double = PatternDefaults.dr, linked: EngineType? = null,
    ): Boolean {
        val shown = setEnginePattern(name, data, style, wanted, hr, dr, linked) ?: return false
        selectedStyle = shown
        patternStyle = selectedStyle
        patternDidChange(name, data, shown, fromLibrary = true, categoryId = categoryId)
        state = state.copy(hr = hr, dr = dr)
        persist()
        return true
    }

    private fun patternDidChange(name: String, site: String, style: String, fromLibrary: Boolean, categoryId: String) {
        isPlayingGenerated = false
        if (name != state.name || site != state.pattern) {
            fun squeezed(text: String) = text.filterNot { it.isWhitespace() }.lowercase()
            showTitle(if (squeezed(name) == squeezed(site)) null else name)
        }
        actualEngine = engine.engineType
        // Setting a pattern re-centers the camera
        cameraPreset = if (camera.isTour) null else CameraPreset.FRONT
        // JuggleSaver patterns carry their own object types
        if (actualEngine == EngineType.JUGGLE_SAVER) {
            objectTypeState = ObjectType.DEFAULT
            engine.objectType = ObjectType.DEFAULT
            state = state.copy(objects = AppState.Objects.DEFAULT)
        }
        state = state.copy(
            name = name, pattern = site, style = style, engine = engineParam, hr = PatternDefaults.hr,
            dr = PatternDefaults.dr, fromLibrary = fromLibrary, categoryId = categoryId,
        )
        applyObjectStyle()
        syncFromEngine()
        persist()
    }

    // Settings

    /** The style picker's choices: the built-in styles, after the library pattern's own. */
    val styleChoices: List<String> get() = if (patternStyle in styles) styles else listOf(patternStyle) + styles

    /** Whether the picker shows Normal as "As written": a JuggleSaver site that places its own throws. */
    fun isStyleAsWritten(style: String): Boolean {
        val ownThrows = "@(" in state.pattern || ">(" in state.pattern
        return style == PatternDefaults.STYLE && actualEngine == EngineType.JUGGLE_SAVER && ownThrows
    }

    fun setStyle(style: String) {
        selectedStyle = style
        engine.setStyle(style)
        syncFromEngine()
        state = state.copy(style = style)
        persist()
    }

    /** Opens every pattern in `fixed` where it can (null: each pattern's own), starting with this one. */
    fun setFixedEngine(fixed: EngineType?) {
        state = state.copy(
            fixedEngine = when (fixed) {
                null -> AppState.Engine.PICKED
                EngineType.JUGGLE_MASTER -> AppState.Engine.JUGGLE_MASTER
                EngineType.JUGGLE_SAVER -> AppState.Engine.JUGGLE_SAVER
            },
        )
        val pattern = currentLibraryPattern
        if (fixed != null && pattern != null && pattern.only == null && pattern.hasVersion(engineId(fixed))) {
            playVersion(pattern, engineId(fixed), objectType)
        } else {
            if (fixed != null && canSwitchEngine) {
                engine.setEngine(fixed)
                syncFromEngine()
            }
            state = state.copy(engine = engineParam)
        }
        persist()
    }

    val fixedEngine: EngineType? get() = engineType(state.fixedEngine)

    /**
     * Juggles the current pattern with `target`: its own version for that engine when the library has one, else
     * the same site in the other engine, when both engines juggle it.
     */
    fun setEngine(target: EngineType) {
        val pattern = currentLibraryPattern
        val version = engineId(target)
        if (pattern != null && pattern.hasVersion(version) && (pattern.only == null || pattern.only == version) &&
            engine.engineType != target
        ) {
            playVersion(pattern, version, objectType)
            return
        }
        engine.setEngine(target)
        syncFromEngine()
        state = state.copy(engine = engineParam)
        persist()
    }

    // Randomize

    /**
     * Juggles a random library pattern every [randomizeInterval] seconds, like the screensaver, until it is
     * turned off or the user picks a pattern. Camera, speed and the other settings stay usable.
     */
    private var randomizingState by mutableStateOf(false)
    var isRandomizing: Boolean
        get() = randomizingState
        set(on) = randomize(on)

    private var randomizeIntervalStored by mutableIntStateOf(PatternShuffler.defaultInterval)

    /** Seconds per Randomize pattern, within [PatternShuffler.intervalRange]. */
    var randomizeInterval: Int
        get() = randomizeIntervalStored
        set(value) {
            if (value == randomizeIntervalStored) return
            randomizeIntervalStored = value
            state = state.copy(randomizeInterval = value)
            persist()
            if (isRandomizing) startRandomizer(showingNow = false)
        }

    /** The name of the pattern just switched to, for [TITLE_DURATION_MS]. */
    var patternTitle: String? by mutableStateOf(null)
        private set
    private var randomizer: Job? = null
    private var titleTimer: Job? = null
    private var shuffler: PatternShuffler? = null

    /**
     * While Randomize runs, the on-screen controls hide after [controlsIdleDelayMs] without input ([noteInput]),
     * and come back with the next input.
     */
    var controlsHidden by mutableStateOf(false)
        private set
    var controlsIdleDelayMs = 4000L
    private var lastInput = SystemClock.elapsedRealtime()
    private var idleWatch: Job? = null

    /** Touch or keyboard input on the juggler: shows the controls again. */
    fun noteInput() {
        lastInput = SystemClock.elapsedRealtime()
        if (controlsHidden) controlsHidden = false
    }

    /**
     * Whether the app is in view. Out of view, Randomize and the idle watch wait: Android keeps a process in the
     * background running.
     */
    var isInView = true
        set(value) {
            if (field == value) return
            field = value
            if (value && isRandomizing) {
                startRandomizer(showingNow = false)
                watchForIdle()
            } else if (!value) {
                randomizer?.cancel()
                idleWatch?.cancel()
            }
        }

    private fun watchForIdle() {
        idleWatch?.cancel()
        controlsHidden = false
        if (!isRandomizing || !isInView) return
        lastInput = SystemClock.elapsedRealtime()
        idleWatch = scope.launch {
            while (isActive) {
                val due = lastInput + controlsIdleDelayMs
                val now = SystemClock.elapsedRealtime()
                if (now >= due) {
                    controlsHidden = true
                    // until the next input moves `lastInput` on
                    delay(250)
                } else {
                    delay(due - now)
                }
            }
        }
    }

    /** Turning it on before the library loads or the engine starts takes effect once both are ready. */
    enum class FavoriteSource { PATTERNS, SITESWAPS }

    var favoriteSource by mutableStateOf<FavoriteSource?>(null)
        private set

    fun shuffleFavorites(source: FavoriteSource) {
        if (favoriteSource == source) randomize(false) else randomize(true, source)
    }

    private fun randomize(on: Boolean, source: FavoriteSource? = null) {
        val all = on && source == null
        if (state.randomize != all) {
            state = state.copy(randomize = all)
            persist()
        }
        if (on == isRandomizing && source == favoriteSource) return
        if (isRandomizing) engine.setRenderMode(renderMode)
        favoriteSource = if (on && library != null) source else null
        randomizer?.cancel()
        randomizer = null
        titleTimer?.cancel()
        patternTitle = null
        randomizingState = on && library != null
        watchForIdle()
        if (isRandomizing) {
            startRandomizer(showingNow = true)
        } else {
            // the mode Randomize may have left for a pick in 2D
            engine.setRenderMode(renderMode)
        }
    }

    private fun resumeRandomizing() {
        if (state.randomize && isApplied) isRandomizing = true
    }

    private fun startRandomizer(showingNow: Boolean) {
        if (!isRandomizing) return
        randomizer?.cancel()
        if (!isInView) return
        randomizer = scope.launch {
            var show = showingNow
            while (isActive) {
                if (show && !isPaused) showRandomPattern()
                if (isPaused) return@launch
                show = true
                delay(randomizeInterval * 1000L)
            }
        }
    }

    /** Randomize waits while paused: the next pick comes a full interval after playing on. */
    private fun holdRandomizer() {
        if (!isRandomizing) return
        if (isPaused) {
            randomizer?.cancel()
            randomizer = null
        } else {
            startRandomizer(showingNow = false)
        }
    }

    private fun showTitle(title: String?) {
        patternTitle = title
        titleTimer?.cancel()
        if (title == null) return
        titleTimer = scope.launch {
            delay(TITLE_DURATION_MS)
            patternTitle = null
        }
    }

    fun toggleRandomizing() {
        isRandomizing = !isRandomizing
    }

    /**
     * Shows a new random pattern now and keeps Randomize on (turning it on if it is off), the next pick a full
     * [randomizeInterval] later.
     */
    fun nextRandomPattern() {
        if (library == null) return
        if (!isRandomizing) {
            isRandomizing = true
            return
        }
        showRandomPattern()
        startRandomizer(showingNow = false)
    }

    /**
     * Applies the shuffler's next pick (skipping any the engine refuses), with its object type, engine and 2D;
     * with a fixed engine, every pick plays in it where it can. 2D leaves [renderMode] alone.
     */
    private fun showRandomPattern() {
        val library = library ?: return
        when (favoriteSource) {
            FavoriteSource.PATTERNS -> {
                val favorites = recentPatterns.items.filter { it.isFavorite }
                val current = currentFavorite
                if (favorites.size > 1 && favorites.shuffled().any { it != current && playRecent(it) }) return
                randomize(false)
                return
            }
            FavoriteSource.SITESWAPS -> {
                val favorites = recentSiteswaps.items.filter { it.isFavorite }
                if (favorites.size > 1 && favorites.shuffled().any { it.site != state.pattern && playRecent(it) }) return
                randomize(false)
                return
            }
            null -> Unit
        }
        val shuffler = shuffler ?: PatternShuffler(library).also { shuffler = it }
        val fixed = fixedEngine?.let(::engineId)
        repeat(5) {
            val pick = shuffler.next() ?: return
            val pattern = pick.pattern
            val version = if (fixed != null) pattern.openVersion(fixed) else pick.version
            var played: LibraryPlay? = null
            val applied = endingPreview {
                played = juggle(pattern, version, pick.objects?.value?.ifEmpty { null })
                played != null
            }
            if (!applied) return@repeat
            if (fixed == null && pick.switchEngine && engine.canSwitchEngine) {
                engine.setEngine(if (version == EngineId.JS) EngineType.JUGGLE_MASTER else EngineType.JUGGLE_SAVER)
                syncFromEngine()
                state = state.copy(engine = engineParam)
                persist()
            }
            objectType = pick.objects?.let { ObjectType.of(it.engineValue) } ?: ObjectType.DEFAULT
            val twoD = pick.twoD && engine.engineType == EngineType.JUGGLE_MASTER
            engine.setRenderMode(if (twoD) RenderMode.TWO_D else renderMode)
            showTitle(played?.let { pattern.title(it.play.site) })
            return
        }
    }

    /** The camera turning round, or still whatever it did. */
    fun toggleAutoRotate() {
        val still = camera == AppState.CameraMotion.STILL
        camera = if (still) AppState.CameraMotion.ROTATE else AppState.CameraMotion.STILL
    }

    fun cycleCameraMotion() {
        val motions = AppState.CameraMotion.entries
        camera = motions[(motions.indexOf(camera) + 1) % motions.size]
    }

    /** Follows the next juggler in the pattern playing, after nobody and all of them; nothing for a solo. */
    fun cycleFollow() {
        val choices = followChoices
        if (choices.size < 2) return
        follow = choices[(choices.indexOf(follow) + 1) % choices.size]
    }

    /** The camera's motion as the engine has it, which a preset or orbiting stops. */
    private fun syncCamera() {
        camera = AppState.CameraMotion.of(engine.cameraMotion)
    }

    /** The speed as a multiple of the base speed, [AppState.defaultSpeed] (web: speed / SPEED_DEFAULT). */
    val speedMultiple: Double get() = speed / AppState.defaultSpeed

    /**
     * Sets the speed to a multiple of the base speed, to the hundredth. Without `commit` (slider drags) it is
     * saved once it stops changing for [SPEED_COMMIT_DELAY_MS].
     */
    fun setSpeedMultiple(multiple: Double, commit: Boolean = true) =
        applySpeed((multiple * AppState.defaultSpeed * 100).roundToLong() / 100.0, commit)

    /** The next speed step up (`direction` 1) or down (-1), [SpeedMultiple.steps]. */
    fun stepSpeed(direction: Int) = setSpeedMultiple(SpeedMultiple.step(speedMultiple, direction))

    private fun applySpeed(value: Double, commit: Boolean) {
        val clamped = value.coerceIn(AppState.speedRange)
        speed = clamped
        engine.speed = clamped.toFloat()
        speedCommit?.cancel()
        if (commit) {
            state = state.copy(speed = clamped)
            persist()
        } else {
            speedCommit = scope.launch {
                delay(SPEED_COMMIT_DELAY_MS)
                state = state.copy(speed = speed)
                persist()
            }
        }
    }

    /** Sets the object type; a JuggleSaver site made for that object (or back from one) is played too. */
    fun chooseObjectType(type: ObjectType) {
        val pattern = currentLibraryPattern
        val js = pattern?.js
        if (pattern != null && js != null && js.sites.isNotEmpty() && actualEngine == EngineType.JUGGLE_SAVER) {
            if (pattern.play(EngineId.JS, type.siteName)?.site != state.pattern) {
                playVersion(pattern, EngineId.JS, type)
                return
            }
        }
        objectType = type
    }

    /** The kind of object after the one shown, round the ones offered. */
    fun nextObjectType() {
        val types = availableObjectTypes
        chooseObjectType(types[(types.indexOf(displayedObjectType.kind) + 1) % types.size])
    }

    /**
     * The kinds of object offered; Default, the pattern's own objects, is a choice for a JuggleSaver site, in
     * either engine.
     */
    val availableObjectTypes: List<ObjectType>
        get() = if (hasOwnObjects) listOf(ObjectType.DEFAULT) + ObjectType.kinds else ObjectType.kinds

    /** A JuggleMaster site has no objects of its own, so Default shows as Balls. */
    val displayedObjectType: ObjectType
        get() = if (!hasOwnObjects && objectType == ObjectType.DEFAULT) ObjectType.BALL else objectType

    private val hasOwnObjects: Boolean
        get() = actualEngine == EngineType.JUGGLE_SAVER || patternEngine == EngineType.JUGGLE_SAVER

    fun togglePause() {
        isPaused = !isPaused
    }

    /** Pauses, then plays on until the pattern's next throw has been made. */
    fun playToNextThrow() {
        engine.playToNextThrow()
        pausedState = engine.isPaused
    }

    /** Pauses and moves on one frame. */
    fun nextFrame() {
        engine.nextFrame()
        pausedState = engine.isPaused
    }

    // Camera

    /** Rotates by a drag delta normalized to the view size; dragging stops the camera moving on its own. */
    fun orbit(dx: Float, dy: Float) {
        cameraPreset = null
        engine.orbit(dx, dy)
        syncCamera()
    }

    /** Slides the scene by a drag delta normalized to the view height; a preset centres it again. */
    fun pan(dx: Float, dy: Float) {
        cameraPreset = null
        engine.pan(dx, dy)
    }

    /** Moves the camera to a preset. */
    fun chooseCameraPreset(preset: CameraPreset) {
        cameraPreset = preset
        engine.setCameraPreset(preset)
        syncCamera()
        persist()
    }

    val canZoomIn: Boolean get() = zoom < ZOOM_MAX - 0.005f
    val canZoomOut: Boolean get() = zoom > ZOOM_MIN + 0.005f

    // A step towards the framed view never passes it, so out then in comes back to it
    fun zoomIn() = zoom(if (zoom < -0.005f) min(ZOOM_OUT_STEP, -zoom) else ZOOM_STEP)

    fun zoomOut() = zoom(-(if (zoom > 0.005f) min(ZOOM_STEP, zoom) else ZOOM_OUT_STEP))

    fun zoom(delta: Float) {
        engine.zoom(delta)
        zoom = engine.zoom
    }

    fun resetZoom() {
        engine.resetZoom()
        zoom = engine.zoom
    }

    // Persistence

    /** Saves the state; while previewing, the pattern from before browsing stands in for the preview. */
    fun persist() {
        val origin = previewOrigin?.state
        val saved = if (origin == null) {
            state
        } else {
            state.copy(
                name = origin.name, pattern = origin.pattern, style = origin.style, engine = origin.engine,
                hr = origin.hr, dr = origin.dr, fromLibrary = origin.fromLibrary, categoryId = origin.categoryId,
                objects = origin.objects,
            )
        }
        storage.set(STATE_KEY, saved.query)
    }

    /** The current pattern as a sheet, with its name and site as the engine has them; read when shown. */
    val patternSheet: CurrentSheet?
        get() = engine.patternSheet?.let { CurrentSheet(engine.patternName, engine.site, it) }

    /** What is being juggled, as the pattern info shows it; read when shown. */
    val patternInfo: PatternInfo
        get() {
            val pattern = currentLibraryPattern
            val engineType = engine.engineType
            val style = engine.style
            // JuggleSaver places its own throws unless a style other than Normal is chosen
            val rows = when {
                style != PatternDefaults.STYLE -> library?.styles?.get(style)?.map { it.toInt() }
                engineType == EngineType.JUGGLE_MASTER -> PatternLibrary.normalRows
                else -> null
            }
            val ratios = when (engineType) {
                EngineType.JUGGLE_MASTER -> pattern?.jm?.let { it.hr to it.dr }
                EngineType.JUGGLE_SAVER -> pattern?.js?.hr?.let { it to PatternDefaults.dr }
            }
            return PatternInfo(
                name = state.name.ifEmpty { engine.patternName },
                category = pattern?.let { library?.category(currentCategoryId ?: "")?.label },
                credits = pattern?.credits ?: emptyList(),
                engine = engineType,
                objects = engine.objectCount(state.pattern),
                jugglers = engine.jugglerCount,
                ratios = ratios,
                site = state.pattern,
                shownSite = engine.shownSite(state.pattern),
                juggledSite = engine.site,
                style = style,
                styleRows = rows?.let { PatternLibrary.styleBlock(style, it).drop(1) } ?: emptyList(),
            )
        }

    /**
     * Link to the web app with the current settings, including an uncommitted speed; it opens the pattern, not
     * Randomize.
     */
    val shareUrl: String get() = state.copy(speed = speed, randomize = false).webLink

    init {
        // an initial state (a deep link's) wins over the state saved by the previous launch
        state = initialState ?: storage.string(STATE_KEY)?.let { AppState.fromQuery(it) } ?: AppState.defaults
        adoptSettings(state)
    }

    companion object {
        val styles = listOf("Normal", "Reverse", "Shower", "Mills Mess", "Center", "Windmill")
        const val SPEED_COMMIT_DELAY_MS = 500L

        /** How long the name of a pattern just switched to is shown. */
        const val TITLE_DURATION_MS = 5000L

        /** Zoom steps in from the framed view (0), and out from it in larger ones (the engine bounds it). */
        const val ZOOM_STEP = 0.05f
        const val ZOOM_OUT_STEP = 0.2f
        const val ZOOM_MIN = -0.8f
        const val ZOOM_MAX = 0.9f

        /** Query string of the last state. */
        const val STATE_KEY = "jm_last_state"

        /** The diagram choices in settings order: none, then each mode. */
        val diagramModes: List<DiagramMode?> = listOf(null) + DiagramMode.entries

        fun engineType(id: EngineId): EngineType =
            if (id == EngineId.JS) EngineType.JUGGLE_SAVER else EngineType.JUGGLE_MASTER

        fun engineId(type: EngineType): EngineId = if (type == EngineType.JUGGLE_SAVER) EngineId.JS else EngineId.JM

        fun engineType(param: AppState.Engine): EngineType? = when (param) {
            AppState.Engine.PICKED -> null
            AppState.Engine.JUGGLE_MASTER -> EngineType.JUGGLE_MASTER
            AppState.Engine.JUGGLE_SAVER -> EngineType.JUGGLE_SAVER
        }
    }
}
