package net.jugglemaster.ui

import androidx.annotation.StringRes
import androidx.compose.runtime.Composable
import androidx.compose.ui.res.stringResource
import net.jugglemaster.R
import net.jugglemaster.engine.CameraPreset
import net.jugglemaster.engine.Command
import net.jugglemaster.engine.EngineType
import net.jugglemaster.engine.ObjectType
import net.jugglemaster.engine.QuickControl
import net.jugglemaster.kit.AppState
import net.jugglemaster.kit.DiagramColoring
import net.jugglemaster.kit.DiagramMode
import net.jugglemaster.kit.DiagramSide
import net.jugglemaster.kit.GeneratorOptions
import net.jugglemaster.kit.GeneratorResult

// The app's strings for what the kit and the engine name by id; the keys are the web app's.

val Command.titleRes: Int
    @StringRes get() = when (this) {
        Command.PATTERN_BROWSER -> R.string.commands_patternBrowser
        Command.SITESWAP_ENTRY -> R.string.commands_siteswapEntry
        Command.PREVIOUS_PATTERN -> R.string.commands_previousPattern
        Command.NEXT_PATTERN -> R.string.commands_nextPattern
        Command.PREVIOUS_CATEGORY -> R.string.commands_previousCategory
        Command.NEXT_CATEGORY -> R.string.commands_nextCategory
        Command.FAVORITE -> R.string.commands_favorite
        Command.RANDOMIZE -> R.string.commands_randomize
        Command.PAUSE -> R.string.commands_pause
        Command.NEXT_THROW -> R.string.commands_nextThrow
        Command.NEXT_FRAME -> R.string.commands_nextFrame
        Command.SLOWER -> R.string.commands_slower
        Command.FASTER -> R.string.commands_faster
        Command.BASE_SPEED -> R.string.commands_baseSpeed
        Command.NEXT_OBJECT -> R.string.commands_nextObject
        Command.CAMERA1 -> R.string.commands_camera1
        Command.CAMERA2 -> R.string.commands_camera2
        Command.CAMERA3 -> R.string.commands_camera3
        Command.CAMERA4 -> R.string.commands_camera4
        Command.CAMERA5 -> R.string.commands_camera5
        Command.CAMERA6 -> R.string.commands_camera6
        Command.ZOOM_IN -> R.string.commands_zoomIn
        Command.ZOOM_OUT -> R.string.commands_zoomOut
        Command.ZOOM_RESET -> R.string.commands_zoomReset
        Command.AUTO_ROTATE -> R.string.commands_autoRotate
        Command.CAMERA_MOTION -> R.string.commands_cameraMotion
        Command.FOLLOW -> R.string.commands_follow
        Command.INFO -> R.string.commands_info
        Command.SHARE -> R.string.commands_share
        Command.NEXT_DIAGRAM -> R.string.commands_nextDiagram
        Command.SITESWAP_OVERLAY -> R.string.commands_siteswapOverlay
        Command.HELP -> R.string.commands_help
    }

val Command.Group.titleRes: Int
    @StringRes get() = when (this) {
        Command.Group.PATTERNS -> R.string.commandGroups_patterns
        Command.Group.PLAYBACK -> R.string.commandGroups_playback
        Command.Group.VIEW -> R.string.commandGroups_view
        Command.Group.PANELS -> R.string.commandGroups_panels
    }

/** The key shown for a command: Space for " ", letters in capitals. */
@Composable
fun Command.keyLabel(): String {
    val key = keys.first()
    return if (key == ' ') stringResource(R.string.quickbar_space) else key.uppercase()
}

val QuickControl.titleRes: Int
    @StringRes get() = when (this) {
        QuickControl.CATEGORY -> R.string.quickbar_category
        QuickControl.PATTERN -> R.string.quickbar_pattern
        QuickControl.SPEED -> R.string.quickbar_speed
        QuickControl.OBJECTS -> R.string.quickbar_objects
        QuickControl.SCENE -> R.string.quickbar_scene
        QuickControl.VIEW -> R.string.quickbar_view
        QuickControl.MODE -> R.string.menu_mode
        QuickControl.ENGINE -> R.string.menu_engine
        QuickControl.INFO -> R.string.commands_info
        QuickControl.SHARE -> R.string.commands_share
        QuickControl.FAVORITE -> R.string.quickbar_favorite
        QuickControl.RANDOMIZE -> R.string.quickbar_randomize
        QuickControl.PAUSE -> R.string.commands_pause
        QuickControl.DIAGRAM -> R.string.commands_nextDiagram
        QuickControl.SITESWAP -> R.string.commands_siteswapOverlay
        QuickControl.TRAILS -> R.string.menu_trails
        QuickControl.HELP -> R.string.commands_help
        QuickControl.SETTINGS -> R.string.menu_settings
    }

val CameraPreset.titleRes: Int
    @StringRes get() = when (this) {
        CameraPreset.LEFT -> R.string.camera_left
        CameraPreset.BACK -> R.string.camera_back
        CameraPreset.FRONT -> R.string.camera_front
        CameraPreset.HIGH -> R.string.camera_high
        CameraPreset.RIGHT -> R.string.camera_right
        CameraPreset.TOP -> R.string.camera_top
    }

val EngineType.titleRes: Int
    @StringRes get() = when (this) {
        EngineType.JUGGLE_MASTER -> R.string.menu_engineJuggleMaster
        EngineType.JUGGLE_SAVER -> R.string.menu_engineJuggleSaver
    }

/** The name of the type's kind. */
val ObjectType.kindTitleRes: Int
    @StringRes get() = when (kind) {
        ObjectType.BALL -> R.string.menu_objectBalls
        ObjectType.CLUB -> R.string.menu_objectClubs
        ObjectType.RING -> R.string.menu_objectRings
        else -> R.string.menu_objectDefault
    }

/** The heading over the styles of the type's kind. */
val ObjectType.stylesTitleRes: Int
    @StringRes get() = when (kind) {
        ObjectType.CLUB -> R.string.menu_objectLookClubs
        ObjectType.RING -> R.string.menu_objectLookRings
        else -> R.string.menu_objectLookBalls
    }

val AppState.BallStyle.titleRes: Int
    @StringRes get() = when (this) {
        AppState.BallStyle.RANDOM -> R.string.menu_lookRandom
        AppState.BallStyle.SOLID -> R.string.menu_lookSolid
        AppState.BallStyle.BEANBAG -> R.string.menu_lookBeanbag
        AppState.BallStyle.STAGE -> R.string.menu_lookStage
        AppState.BallStyle.SILICONE -> R.string.menu_lookSilicone
    }

val AppState.ClubStyle.titleRes: Int
    @StringRes get() = when (this) {
        AppState.ClubStyle.RANDOM -> R.string.menu_lookRandom
        AppState.ClubStyle.STANDARD -> R.string.menu_lookStandard
        AppState.ClubStyle.SLIM -> R.string.menu_lookSlim
        AppState.ClubStyle.FISH -> R.string.menu_lookFish
    }

val AppState.RingStyle.titleRes: Int
    @StringRes get() = when (this) {
        AppState.RingStyle.RANDOM -> R.string.menu_lookRandom
        AppState.RingStyle.STANDARD -> R.string.menu_lookStandard
        AppState.RingStyle.TWO_TONE -> R.string.menu_lookTwoTone
    }

val AppState.Decoration.titleRes: Int
    @StringRes get() = when (this) {
        AppState.Decoration.STANDARD -> R.string.menu_lookStandard
        AppState.Decoration.WHITE_HANDLE -> R.string.menu_decorationWhiteHandle
        AppState.Decoration.STRIPES -> R.string.menu_decorationStripes
        AppState.Decoration.BANDS -> R.string.menu_decorationBands
        AppState.Decoration.SINGLE -> R.string.menu_decorationSingle
        AppState.Decoration.SPIRAL -> R.string.menu_decorationSpiral
        AppState.Decoration.GLITTER -> R.string.menu_decorationGlitter
        AppState.Decoration.RANDOM -> R.string.menu_lookRandom
    }

val AppState.Stage.titleRes: Int
    @StringRes get() = when (this) {
        AppState.Stage.PLAIN -> R.string.menu_stagePlain
        AppState.Stage.STUDIO -> R.string.menu_stageStudio
        AppState.Stage.NIGHT -> R.string.menu_stageNight
        AppState.Stage.HALL -> R.string.menu_stageHall
        AppState.Stage.THEATRE -> R.string.menu_stageTheatre
        AppState.Stage.PARK -> R.string.menu_stagePark
    }

val AppState.Stage.hintRes: Int
    @StringRes get() = when (this) {
        AppState.Stage.PLAIN -> R.string.menu_stagePlainHint
        AppState.Stage.STUDIO -> R.string.menu_stageStudioHint
        AppState.Stage.NIGHT -> R.string.menu_stageNightHint
        AppState.Stage.HALL -> R.string.menu_stageHallHint
        AppState.Stage.THEATRE -> R.string.menu_stageTheatreHint
        AppState.Stage.PARK -> R.string.menu_stageParkHint
    }

val AppState.Trails.titleRes: Int
    @StringRes get() = when (this) {
        AppState.Trails.OFF -> R.string.menu_off
        AppState.Trails.AIR -> R.string.menu_trailsAir
        AppState.Trails.FULL -> R.string.menu_trailsFull
    }

val AppState.Scene.titleRes: Int
    @StringRes get() = when (this) {
        AppState.Scene.AUTO -> R.string.menu_auto
        AppState.Scene.ON -> R.string.menu_on
        AppState.Scene.OFF -> R.string.menu_off
    }

val AppState.ObjectColoring.titleRes: Int
    @StringRes get() = when (this) {
        AppState.ObjectColoring.OBJECT -> R.string.menu_objectColorObject
        AppState.ObjectColoring.THROW -> R.string.menu_objectColorThrow
        AppState.ObjectColoring.THROWER -> R.string.menu_objectColorThrower
    }

val AppState.Body.titleRes: Int
    @StringRes get() = when (this) {
        AppState.Body.AUTO -> R.string.menu_auto
        AppState.Body.TORSO -> R.string.menu_bodyTorso
        AppState.Body.FULL -> R.string.menu_bodyFull
    }

val AppState.CameraMotion.titleRes: Int
    @StringRes get() = when (this) {
        AppState.CameraMotion.STILL -> R.string.camera_motionStill
        AppState.CameraMotion.ROTATE -> R.string.camera_motionRotate
        AppState.CameraMotion.GLIDE -> R.string.camera_motionGlide
        AppState.CameraMotion.SWEEP -> R.string.camera_motionSweep
        AppState.CameraMotion.ZOOM -> R.string.camera_motionZoom
        AppState.CameraMotion.RANDOM -> R.string.camera_motionRandom
    }

/** Off, All or the juggler's letter. */
@Composable
fun AppState.Follow.title(): String = when (this) {
    AppState.Follow.OFF -> stringResource(R.string.menu_off)
    AppState.Follow.ALL -> stringResource(R.string.camera_followAll)
    else -> value.uppercase()
}

val DiagramMode?.titleRes: Int
    @StringRes get() = when (this) {
        null -> R.string.menu_off
        DiagramMode.LADDER -> R.string.menu_diagramLadder
        DiagramMode.CAUSAL -> R.string.menu_diagramCausal
    }

val DiagramColoring.titleRes: Int
    @StringRes get() = when (this) {
        DiagramColoring.PLAIN -> R.string.menu_diagramColorPlain
        DiagramColoring.THROW -> R.string.menu_diagramColorThrow
        DiagramColoring.OBJECT -> R.string.menu_diagramColorObject
    }

val DiagramSide.titleRes: Int
    @StringRes get() = when (this) {
        DiagramSide.LEFT -> R.string.menu_diagramSideLeft
        DiagramSide.BOTTOM -> R.string.menu_diagramSideBottom
        DiagramSide.RIGHT -> R.string.menu_diagramSideRight
    }

val GeneratorOptions.Kind.titleRes: Int
    @StringRes get() = when (this) {
        GeneratorOptions.Kind.ASYNC -> R.string.generator_async
        GeneratorOptions.Kind.SYNC -> R.string.generator_sync
        GeneratorOptions.Kind.PASSING -> R.string.generator_passing
    }

val GeneratorOptions.Bounce.titleRes: Int
    @StringRes get() = when (this) {
        GeneratorOptions.Bounce.OFF -> R.string.generator_off
        GeneratorOptions.Bounce.LIFT -> R.string.generator_lift
        GeneratorOptions.Bounce.FORCE -> R.string.generator_force
    }

/** "93 patterns", or "The first 500 patterns" when the list stops short. */
@Composable
fun GeneratorResult.countText(): String {
    val count = patterns.size
    return when {
        count == 0 -> stringResource(if (more) R.string.generator_timedOut else R.string.generator_none)
        more -> stringResource(R.string.generator_first, count)
        count == 1 -> stringResource(R.string.generator_countOne)
        else -> stringResource(R.string.generator_count, count)
    }
}
