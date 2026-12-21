package net.jugglemaster.engine

import net.jugglemaster.kit.Diagram
import net.jugglemaster.kit.GeneratorOptions
import net.jugglemaster.kit.GeneratorResult
import net.jugglemaster.kit.PatternDefaults
import net.jugglemaster.kit.PatternSheet

enum class RenderMode(val value: Int) {
    TWO_D(1),
    THREE_D(2),
}

enum class EngineType(val value: Int) {
    JUGGLE_MASTER(0),
    JUGGLE_SAVER(1);

    companion object {
        fun of(value: Int): EngineType = if (value == JUGGLE_SAVER.value) JUGGLE_SAVER else JUGGLE_MASTER
    }
}

enum class ObjectType(val value: Int) {
    DEFAULT(0),
    BALL(1),
    CLUB(2),
    RING(3),

    /** Clubs drawn as fish, whatever the clubs' style. */
    FISH(6);

    /** The kind of this type (ball, club or ring), or default for the site's own objects. */
    val kind: ObjectType get() = if (this == FISH) CLUB else if (this in kinds) this else DEFAULT

    /** The library's name for objects of this type, whose site made for them it plays. */
    val siteName: String?
        get() = when {
            this == FISH -> "fish"
            kind == BALL -> "ball"
            kind == CLUB -> "club"
            kind == RING -> "ring"
            else -> null
        }

    companion object {
        /** The kinds of object the picker offers. */
        val kinds: List<ObjectType> = listOf(BALL, CLUB, RING)

        fun of(value: Int): ObjectType = entries.firstOrNull { it.value == value } ?: DEFAULT
    }
}

enum class CameraPreset(val value: Int) {
    FRONT(0),
    LEFT(1),
    BACK(2),
    RIGHT(3),
    HIGH(4),

    /** Straight down, for passing patterns. */
    TOP(5);

    companion object {
        /** Left to right as shown in the presets (web order). */
        val displayOrder: List<CameraPreset> = listOf(LEFT, FRONT, RIGHT, HIGH, BACK, TOP)
    }
}

/** The current siteswap with the throw being animated, `site[start, stop)`. */
data class SiteswapDisplay(
    val site: String = "",
    val range: IntRange = IntRange.EMPTY,
    /** For passing patterns written per juggler: whose row this is, and that juggler's body colour (0xRRGGBB). */
    val juggler: Int? = null,
    val color: Int? = null,
    /** In a routine: the other jugglers' throws, and the part of the routine being juggled. */
    val otherThrows: List<IntRange> = emptyList(),
    val part: IntRange? = null,
) {
    /** A piece of the site: whether it is a throw being made, and whether it is in the part. */
    data class Piece(val text: String, val thrown: Boolean, val inPart: Boolean)

    /** The site cut where a throw or the part starts or stops. */
    val pieces: List<Piece>
        get() {
            val throwsMade = listOf(range) + otherThrows
            val cuts = sortedSetOf(0, site.length)
            for (span in throwsMade + listOfNotNull(part)) {
                if (span.isEmpty()) continue
                cuts += span.first.coerceIn(0, site.length)
                cuts += (span.last + 1).coerceIn(0, site.length)
            }
            return cuts.zipWithNext { start, stop ->
                Piece(site.substring(start, stop), throwsMade.any { start in it }, part?.contains(start) ?: false)
            }
        }
}

/**
 * Kotlin face of `jm_capi.h`. There is one engine per process, and every call is made on the main thread, where
 * [GLContext] keeps the GL context current: setters may create or delete GL objects.
 */
object Engine {
    var isStarted = false
        private set

    /** Creates the engine on first use, resizes afterwards. */
    fun start(width: Int, height: Int): Boolean {
        isStarted = Native.capiInit(width, height) == 1
        return isStarted
    }

    fun resize(width: Int, height: Int) = Native.resize(width, height)

    /** Advances and draws, or only draws while paused. */
    fun frame() = Native.frame()

    fun draw() = Native.draw()

    var isPaused: Boolean
        get() = Native.getPaused() != 0
        set(value) = Native.setPaused(if (value) 1 else 0)

    /** Pauses, then plays on with each frame until the next throw has been made. */
    fun playToNextThrow() = Native.playToNextThrow()

    fun tapDiagram(time: Double?) = Native.tapDiagram(time != null, time?.toFloat() ?: 0f)
    val diagramPauseTarget: Double? get() = Native.getDiagramTarget().takeIf { it >= 0f }?.toDouble()

    /** Pauses and moves on one frame at 60 a second. */
    fun nextFrame() = Native.nextFrame()

    /** Still advancing to a throw. */
    val isStepping: Boolean get() = Native.getStepping() != 0

    /**
     * False (keeping the current pattern) if no engine juggles `site`. `hr` and `dr` are a library pattern's
     * height and dwell ratios (JuggleMaster's #HR and #DR).
     */
    fun setPattern(name: String, site: String, hr: Double = PatternDefaults.hr, dr: Double = PatternDefaults.dr) =
        Native.setPattern(name, site, hr.toFloat(), dr.toFloat()) == 1

    fun setStyle(style: String) = Native.setStyle(style)

    val patternName: String get() = Native.getPatternName() ?: ""
    val style: String get() = Native.getStyle() ?: ""
    val engineType: EngineType get() = EngineType.of(Native.getEngine())

    /** The engine `setPattern` picked for the current pattern. */
    val patternEngineType: EngineType get() = EngineType.of(Native.getPatternEngine())

    /** Whether both engines juggle the current pattern. */
    val canSwitchEngine: Boolean get() = Native.canSwitchEngine() == 1

    /** Juggles the current pattern with `engine` if it can, keeping the style; true if it does. */
    fun setEngine(engine: EngineType): Boolean = Native.setEngine(engine.value) == 1

    /** A pattern file's style, as rows of catch x, catch y, throw x, throw y, for `setStyle` to find by name. */
    fun defineStyle(name: String, rows: ByteArray) = Native.defineStyle(name, rows)

    var speed: Float
        get() = Native.getSpeed()
        set(value) = Native.setSpeed(value)

    /** Objects in `pattern`, 0 if no engine juggles it; changes nothing. */
    fun objectCount(pattern: String): Int = Native.getObjectCount(pattern)

    /** Whether `setPattern` would accept `pattern`. */
    fun isValidPattern(pattern: String): Boolean = Native.isValidPattern(pattern) == 1

    fun isValidJuggleMasterPattern(pattern: String): Boolean = Native.isValidJmPattern(pattern) == 1

    fun isValidJuggleSaverPattern(pattern: String): Boolean = Native.isValidJsPattern(pattern) == 1

    /** The pattern's throws as text, equal for two sites that juggle the same pattern; "" for an invalid site. */
    fun patternKey(pattern: String): String = Native.getPatternKey(pattern) ?: ""

    /** The patterns the generator lists for `options`; changes nothing. */
    fun generate(options: GeneratorOptions): GeneratorResult {
        val a = options.engineArguments
        return GeneratorResult.fromJson(
            Native.generate(a.kind, a.objects, a.maxPeriod, a.maxThrow, a.multiplex, a.bounce, a.flags, a.limit),
        )
    }

    /** Jugglers passing the current pattern (`J2:966`); 1 for solo patterns. */
    val jugglerCount: Int get() = Native.getJugglerCount()

    /** Whether the current pattern is a feed (one juggler passing to several). */
    val isFeed: Boolean get() = Native.getIsFeed() == 1

    /** How far apart the jugglers being fed stand: 0 (narrowest) to the widest. */
    var feedWidth: Int
        get() = Native.getFeedWidth()
        set(value) = Native.setFeedWidth(value)

    /** That distance in metres. */
    fun feedWidthMetres(width: Int): Double = Native.getFeedWidthMetres(width).toDouble()

    /** Whether several jugglers get different body colours. */
    var colorsJugglers: Boolean
        get() = Native.getJugglerColors() == 1
        set(value) = Native.setJugglerColors(if (value) 1 else 0)

    var hands: Boolean
        get() = Native.getHands() == 1
        set(value) = Native.setHands(if (value) 1 else 0)

    /**
     * The floor, the shadows on it and the jugglers' legs: off (0), on (1) or on for patterns that bounce on the
     * floor (2).
     */
    var floorMode: Int
        get() = Native.getFloor()
        set(value) = Native.setFloor(value)
    var shadowsMode: Int
        get() = Native.getShadows()
        set(value) = Native.setShadows(value)
    var legsMode: Int
        get() = Native.getLegs()
        set(value) = Native.setLegs(value)

    /** What colours the objects: each its own (0), the value of its throw (1) or the juggler who throws it (2). */
    var objectColoring: Int
        get() = Native.getObjectColoring()
        set(value) = Native.setObjectColoring(value)

    /** Whether a new pattern is juggled into from the one playing (JuggleSaver), not cut to. */
    var smoothChanges: Boolean
        get() = Native.getSmoothChanges() != 0
        set(value) = Native.setSmoothChanges(if (value) 1 else 0)

    /** A dotted line along each object's path: none (0), in the air (1), or on through the hand (2). */
    var trails: Int
        get() = Native.getTrails()
        set(value) = Native.setTrails(value)

    /** What the scene stands in: black (0), a studio (1), a night stage (2), a hall (3), a theatre (4), a park (5). */
    var stage: Int
        get() = Native.getStage()
        set(value) = Native.setStage(value)

    val site: String get() = Native.getSite() ?: ""

    /** A JuggleSaver site as the siteswap display shows it; unchanged for JuggleMaster. */
    fun shownSite(site: String): String = Native.shownSite(site) ?: site

    /**
     * The siteswap display: the site with the throw being made (in a routine, each juggler's throw in the part
     * being juggled), or one row per juggler for passing patterns written per juggler, each as [shownSite] shows
     * it.
     */
    val siteRows: List<SiteswapDisplay>
        get() {
            val count = Native.getSiteRows()
            if (count > 1) {
                return (0 until count).map { row ->
                    shown(Native.getRowSite(row) ?: "", Native.getRowSiteposStart(row), Native.getRowSiteposStop(row))
                        .copy(juggler = row, color = Native.getJugglerColor(row))
                }
            }
            val site = site
            val partStart = Native.getPartStart()
            val partStop = Native.getPartStop()
            if (partStop <= partStart) return listOf(shown(site, Native.getSiteposStart(), Native.getSiteposStop()))
            // each juggler's throw in the part, or the part itself where there are none
            val throwsMade = (0 until Native.getJugglerCount())
                .map { Native.getPartThrowStart(it) to Native.getPartThrowStop(it) }
                .filter { it.second > it.first }
            val first = throwsMade.firstOrNull() ?: return listOf(shown(site, partStart, partStop))
            return listOf(
                shown(site, first.first, first.second).copy(
                    otherThrows = throwsMade.drop(1).map { shownRange(site, it.first, it.second) },
                    part = shownRange(site, partStart, partStop),
                ),
            )
        }

    /** A site as shown, with where its positions fall in it; worked out once a site (rows are read every frame). */
    private class ShownSite(val text: String, val positions: MutableMap<Int, Int> = mutableMapOf())

    private val shownSites = mutableMapOf<String, ShownSite>()

    private fun shownSiteOf(site: String): ShownSite {
        // JuggleMaster shows its sites as they are
        val key = "${Native.getEngine()}|$site"
        shownSites[key]?.let { return it }
        if (shownSites.size > 32) shownSites.clear()
        return ShownSite(shownSite(site)).also { shownSites[key] = it }
    }

    private fun shown(site: String, start: Int, stop: Int) =
        SiteswapDisplay(site = shownSiteOf(site).text, range = shownRange(site, start, stop))

    /** Where site[start, stop) is in the site as shown, always inside it. */
    private fun shownRange(site: String, start: Int, stop: Int): IntRange {
        val shown = shownSiteOf(site)
        fun position(pos: Int) = shown.positions.getOrPut(pos) { Native.shownSitePos(site, pos) }
        val from = position(start).coerceIn(0, shown.text.length)
        return from until position(stop).coerceIn(from, shown.text.length)
    }

    /** Body colour of a juggler as 0xRRGGBB. */
    fun jugglerColor(juggler: Int): Int = Native.getJugglerColor(juggler)

    /** The current pattern as a ladder/causal diagram, or null when nothing is juggled. */
    val diagram: Diagram? get() = Diagram.fromJson(Native.getDiagram())

    /** The current pattern as a sheet to read and print, or null when nothing is juggled. */
    val patternSheet: PatternSheet? get() = PatternSheet.fromJson(Native.getPatternSheet())

    /** Where the animation is on the diagram's clock: beats into the period. */
    val diagramTime: Double get() = Native.getDiagramTime().toDouble()

    /** The objects as they are juggled now, as jm_layout_diagram takes them, for colouring the diagram by object. */
    val diagramObjects: String get() = Native.getDiagramObjects() ?: "[]"

    fun setRenderMode(mode: RenderMode) = Native.setRenderMode(mode.value)

    var objectType: ObjectType
        get() = ObjectType.of(Native.getObjectType())
        set(value) = Native.setObjectType(value.value)

    /** How the objects of a kind look: 0 random (picked again for each pattern), else one of the kind's styles. */
    fun setObjectStyle(style: Int, kind: ObjectType) = Native.setObjectStyle(kind.value, style)

    /** The style a library pattern gives its objects while their kind's style is random; null for none. */
    fun setPatternObjectStyle(style: String?) = Native.setPatternObjectStyle(style ?: "")

    /** The kinds of object juggled now. */
    val objectKinds: List<ObjectType>
        get() {
            val bits = Native.getObjectKinds()
            return ObjectType.kinds.filter { bits and (1 shl it.value) != 0 }
        }

    /** How clubs are decorated, whatever chose them (AppState.Decoration's engine values). */
    var clubDecoration: Int
        get() = Native.getClubDecoration()
        set(value) = Native.setClubDecoration(value)

    /** Rotates the camera by a drag delta normalized to the view size. */
    fun orbit(dx: Float, dy: Float) = Native.orbitCamera(dx, dy)

    /** Slides the scene by a drag delta normalized to the view height, keeping the camera's angle. */
    fun pan(dx: Float, dy: Float) = Native.panCamera(dx, dy)

    fun setCameraPreset(preset: CameraPreset) = Native.setCameraPreset(preset.value)

    /**
     * How the camera moves (jm_set_camera_motion, AppState.CameraMotion's engine values); a preset and orbiting
     * stop it.
     */
    var cameraMotion: Int
        get() = Native.getCameraMotion()
        set(value) = Native.setCameraMotion(value)

    /** Whom the camera follows (jm_set_follow, AppState.Follow's engine values). */
    var follow: Int
        get() = Native.getFollow()
        set(value) = Native.setFollow(value)

    fun zoom(delta: Float) = Native.zoom(delta)

    fun resetZoom() = Native.resetZoom()

    val zoom: Float get() = Native.getZoom()
}
