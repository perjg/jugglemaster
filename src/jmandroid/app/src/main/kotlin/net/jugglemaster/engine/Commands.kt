package net.jugglemaster.engine

import kotlin.math.roundToInt
import net.jugglemaster.kit.CommandTable

/**
 * Everything the quick bar, the keyboard and the help screen can do: the key handling, the buttons' labels and
 * the help all read it. The groups, the commands' order and keys, the quick controls and the default pins are
 * the shared core's ([CommandTable], jm_commands); the titles are the app's strings.
 */
enum class Command(val id: String) {
    PATTERN_BROWSER("patternBrowser"),
    SITESWAP_ENTRY("siteswapEntry"),
    PREVIOUS_PATTERN("previousPattern"),
    NEXT_PATTERN("nextPattern"),
    PREVIOUS_CATEGORY("previousCategory"),
    NEXT_CATEGORY("nextCategory"),
    FAVORITE("favorite"),
    RANDOMIZE("randomize"),
    PAUSE("pause"),
    NEXT_THROW("nextThrow"),
    NEXT_FRAME("nextFrame"),
    SLOWER("slower"),
    FASTER("faster"),
    BASE_SPEED("baseSpeed"),
    NEXT_OBJECT("nextObject"),
    CAMERA1("camera1"),
    CAMERA2("camera2"),
    CAMERA3("camera3"),
    CAMERA4("camera4"),
    CAMERA5("camera5"),
    CAMERA6("camera6"),
    ZOOM_IN("zoomIn"),
    ZOOM_OUT("zoomOut"),
    ZOOM_RESET("zoomReset"),
    AUTO_ROTATE("autoRotate"),
    CAMERA_MOTION("cameraMotion"),
    FOLLOW("follow"),
    INFO("info"),
    SHARE("share"),
    NEXT_DIAGRAM("nextDiagram"),
    SITESWAP_OVERLAY("siteswapOverlay"),
    HELP("help");

    enum class Group(val id: String) {
        PATTERNS("patterns"),
        PLAYBACK("playback"),
        VIEW("view"),
        PANELS("panels");

        companion object {
            /** The groups in the order they are shown. */
            val ordered: List<Group> =
                CommandTable.shared.groups.mapNotNull { id -> entries.firstOrNull { it.id == id } }
        }
    }

    private val entry: CommandTable.Command
        get() = checkNotNull(table[this]) { "jm_commands has no command $id" }

    val group: Group
        get() = checkNotNull(Group.entries.firstOrNull { it.id == entry.group }) {
            "jm_commands puts $id in an unknown group ${entry.group}"
        }

    /** The keys that run it; the first is the one shown. */
    val keys: List<Char> get() = entry.keys.mapNotNull { it.singleOrNull() }

    /** The camera preset a camera command chooses, in the order the presets are shown. */
    val cameraPreset: CameraPreset?
        get() = cameras.indexOf(this).takeIf { it >= 0 }?.let { CameraPreset.displayOrder[it] }

    companion object {
        private val cameras = listOf(CAMERA1, CAMERA2, CAMERA3, CAMERA4, CAMERA5, CAMERA6)

        private val table: Map<Command, CommandTable.Command> = CommandTable.shared.commands
            .mapNotNull { entry -> entries.firstOrNull { it.id == entry.id }?.let { it to entry } }.toMap()

        /** The commands this platform has, in the order they are shown. */
        val available: List<Command> = CommandTable.shared.commands
            .filter { onPlatform(it.needs) }
            .mapNotNull { entry -> entries.firstOrNull { it.id == entry.id } }

        private val byKey: Map<Char, Command> =
            available.asReversed().flatMap { command -> command.keys.map { it to command } }.toMap()

        /** The command a key runs, or null; letters in either case. */
        fun forKey(key: Char): Command? = byKey[key.lowercaseChar()] ?: byKey[key]

        fun camera(preset: CameraPreset): Command = cameras[CameraPreset.displayOrder.indexOf(preset)]
    }
}

/** A command or quick control that needs a trait is left out: Android has none of them. */
private fun onPlatform(needs: String?): Boolean = needs == null

/** Speed as a multiple of the base speed (1× is the default speed). */
object SpeedMultiple {
    /** The steps slower and faster go through. */
    val steps = listOf(0.1, 0.25, 0.5, 0.75, 1.0, 1.25, 1.5, 2.0, 2.5, 3.0)

    /** The quick choices. */
    val choices = listOf(0.25, 0.5, 0.75, 1.0)

    /** The Settings slider's range and step (inside the engine's speed range). */
    val sliderRange = 0.05..3.3
    const val SLIDER_STEP = 0.05

    /** The next step up (`direction` 1) or down (-1) from a multiple, which may lie between steps. */
    fun step(from: Double, direction: Int): Double {
        val epsilon = 0.001
        return if (direction > 0) {
            steps.firstOrNull { it > from + epsilon } ?: steps.last()
        } else {
            steps.lastOrNull { it < from - epsilon } ?: steps.first()
        }
    }

    /** The index of the step at or above a multiple, for a stepped slider. */
    fun index(multiple: Double): Int = steps.indexOfFirst { it >= multiple - 0.001 }.takeIf { it >= 0 } ?: steps.lastIndex

    /** "1×", "0.5×", "1.25×". */
    fun label(multiple: Double): String {
        val hundredths = (multiple * 100).roundToInt()
        val number = when {
            hundredths % 100 == 0 -> (hundredths / 100).toString()
            hundredths % 10 == 0 -> "${hundredths / 100}.${hundredths % 100 / 10}"
            else -> "${hundredths / 100}.${(hundredths % 100).toString().padStart(2, '0')}"
        }
        return "$number×"
    }
}

/** The controls the quick bar can show; those not pinned to it are under More. */
enum class QuickControl(val id: String) {
    CATEGORY("category"),
    PATTERN("pattern"),
    SPEED("speed"),
    OBJECTS("objects"),
    SCENE("scene"),
    VIEW("view"),
    MODE("mode"),
    ENGINE("engine"),
    INFO("info"),
    SHARE("share"),
    FAVORITE("favorite"),
    RANDOMIZE("randomize"),
    PAUSE("pause"),
    DIAGRAM("diagram"),
    SITESWAP("siteswap"),
    TRAILS("trails"),
    HELP("help"),
    SETTINGS("settings");

    companion object {
        /** The controls this platform has, in the order they are shown. */
        val available: List<QuickControl> = CommandTable.shared.quickControls
            .filter { onPlatform(it.needs) }
            .mapNotNull { entry -> entries.firstOrNull { it.id == entry.id } }

        /** The controls pinned to the quick bar at first. */
        val defaultPinned: List<QuickControl> =
            CommandTable.shared.defaultPinned.mapNotNull { id -> entries.firstOrNull { it.id == id } }

        /**
         * The pinned controls as saved: their ids, comma-separated. A control the app did not have when they were
         * saved (`known`, saved the same way; pins saved without it knew all but Scene) is pinned if it is by
         * default.
         */
        fun pinned(saved: String, known: String? = null): List<QuickControl> {
            val knew = known?.split(",")?.toSet()
            val byId = available.associateBy { it.id }
            val pins = saved.split(",").mapNotNull(byId::get)
            val added = defaultPinned.filter { !(knew?.contains(it.id) ?: (it != SCENE)) && it in available }
            return (pins + added).distinct()
        }

        fun saved(pinned: List<QuickControl>): String = pinned.joinToString(",") { it.id }
    }
}

/**
 * Runs a command that changes the juggler; false for those that open a panel, which the app handles.
 */
fun JugglerModel.run(command: Command): Boolean {
    when (command) {
        Command.PREVIOUS_PATTERN -> stepPattern(-1)
        Command.NEXT_PATTERN -> stepPattern(1)
        Command.PREVIOUS_CATEGORY -> stepCategory(-1)
        Command.NEXT_CATEGORY -> stepCategory(1)
        Command.FAVORITE -> toggleCurrentFavorite()
        Command.RANDOMIZE -> nextRandomPattern()
        Command.PAUSE -> togglePause()
        Command.NEXT_THROW -> playToNextThrow()
        Command.NEXT_FRAME -> nextFrame()
        Command.SLOWER -> stepSpeed(-1)
        Command.FASTER -> stepSpeed(1)
        Command.BASE_SPEED -> setSpeedMultiple(1.0)
        Command.NEXT_OBJECT -> nextObjectType()
        Command.CAMERA1, Command.CAMERA2, Command.CAMERA3, Command.CAMERA4, Command.CAMERA5, Command.CAMERA6 ->
            command.cameraPreset?.let { chooseCameraPreset(it) }
        Command.ZOOM_IN -> zoomIn()
        Command.ZOOM_OUT -> zoomOut()
        Command.ZOOM_RESET -> resetZoom()
        Command.AUTO_ROTATE -> toggleAutoRotate()
        Command.CAMERA_MOTION -> cycleCameraMotion()
        Command.FOLLOW -> cycleFollow()
        Command.NEXT_DIAGRAM -> cycleDiagramMode()
        Command.SITESWAP_OVERLAY -> showSiteswap = !showSiteswap
        Command.PATTERN_BROWSER, Command.SITESWAP_ENTRY, Command.INFO, Command.SHARE, Command.HELP -> return false
    }
    return true
}
