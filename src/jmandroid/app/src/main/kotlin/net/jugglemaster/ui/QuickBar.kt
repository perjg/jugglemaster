package net.jugglemaster.ui

import android.content.res.Configuration
import androidx.compose.animation.AnimatedVisibility
import androidx.compose.animation.core.tween
import androidx.compose.animation.fadeIn
import androidx.compose.animation.fadeOut
import androidx.compose.foundation.background
import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.BoxWithConstraints
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.ExperimentalLayoutApi
import androidx.compose.foundation.layout.FlowRow
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.heightIn
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.layout.widthIn
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.gestures.detectDragGestures
import androidx.compose.foundation.layout.height
import androidx.compose.material.icons.filled.AddCircle
import androidx.compose.material.icons.filled.DragHandle
import androidx.compose.material.icons.filled.RemoveCircle
import androidx.compose.runtime.key
import androidx.compose.runtime.rememberUpdatedState
import androidx.compose.ui.input.pointer.pointerInput
import androidx.compose.ui.semantics.CustomAccessibilityAction
import androidx.compose.ui.semantics.customActions
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.foundation.verticalScroll
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.automirrored.filled.HelpOutline
import androidx.compose.material.icons.automirrored.filled.LastPage
import androidx.compose.material.icons.filled.BarChart
import androidx.compose.material.icons.filled.ChevronLeft
import androidx.compose.material.icons.filled.ChevronRight
import androidx.compose.material.icons.filled.Keyboard
import androidx.compose.material.icons.filled.KeyboardDoubleArrowLeft
import androidx.compose.material.icons.filled.KeyboardDoubleArrowRight
import androidx.compose.material.icons.filled.MoreHoriz
import androidx.compose.material.icons.filled.Pause
import androidx.compose.material.icons.filled.PlayArrow
import androidx.compose.material.icons.filled.RestartAlt
import androidx.compose.material.icons.filled.Share
import androidx.compose.material.icons.filled.Star
import androidx.compose.material.icons.filled.StarBorder
import androidx.compose.material.icons.filled.Shuffle
import androidx.compose.material.icons.filled.SkipNext
import androidx.compose.material.icons.filled.Timeline
import androidx.compose.material.icons.filled.ZoomIn
import androidx.compose.material.icons.filled.ZoomOut
import androidx.compose.material.icons.outlined.Info
import androidx.compose.material.icons.outlined.Settings
import androidx.compose.material.icons.outlined.TheaterComedy
import androidx.compose.material.icons.outlined.Videocam
import androidx.compose.material3.Icon
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Surface
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.alpha
import androidx.compose.ui.draw.clip
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.vector.ImageVector
import androidx.compose.ui.platform.LocalConfiguration
import androidx.compose.ui.platform.LocalDensity
import androidx.compose.ui.platform.testTag
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.semantics.Role
import androidx.compose.ui.semantics.contentDescription
import androidx.compose.ui.semantics.semantics
import androidx.compose.ui.semantics.stateDescription
import androidx.compose.ui.text.font.FontFamily
import androidx.compose.ui.unit.Dp
import androidx.compose.ui.unit.IntOffset
import androidx.compose.ui.unit.IntRect
import androidx.compose.ui.unit.IntSize
import androidx.compose.ui.unit.LayoutDirection
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import androidx.compose.ui.window.Popup
import androidx.compose.ui.window.PopupPositionProvider
import androidx.compose.ui.window.PopupProperties
import kotlin.math.abs
import kotlin.math.roundToInt
import kotlinx.coroutines.delay
import net.jugglemaster.R
import net.jugglemaster.engine.Command
import net.jugglemaster.engine.EngineType
import net.jugglemaster.engine.JugglerModel
import net.jugglemaster.engine.QuickControl
import net.jugglemaster.engine.RenderMode
import net.jugglemaster.engine.SpeedMultiple
import net.jugglemaster.kit.AppState
import net.jugglemaster.kit.KeyValueStore

private val buttonSize = 34.dp
private val speedWidth = 48.dp
private val spacing = 2.dp
private val barPadding = 3.dp
private val panelControls = listOf(QuickControl.SPEED, QuickControl.OBJECTS, QuickControl.SCENE, QuickControl.VIEW)

private const val PINNED_KEY = "jm_quickbar"
private const val KNOWN_KEY = "jm_quickbar_known"
private const val HINT_KEY = "jm_help_hint"

private fun width(control: QuickControl): Dp = when (control) {
    QuickControl.CATEGORY, QuickControl.PATTERN -> buttonSize * 2
    QuickControl.SPEED -> speedWidth
    else -> buttonSize
}

/** The buttons of a control that is not a panel. */
private fun commands(control: QuickControl): List<Command> = when (control) {
    QuickControl.CATEGORY -> listOf(Command.PREVIOUS_CATEGORY, Command.NEXT_CATEGORY)
    QuickControl.PATTERN -> listOf(Command.PREVIOUS_PATTERN, Command.NEXT_PATTERN)
    QuickControl.INFO -> listOf(Command.INFO)
    QuickControl.SHARE -> listOf(Command.SHARE)
    QuickControl.FAVORITE -> listOf(Command.FAVORITE)
    QuickControl.RANDOMIZE -> listOf(Command.RANDOMIZE)
    QuickControl.PAUSE -> listOf(Command.PAUSE)
    QuickControl.DIAGRAM -> listOf(Command.NEXT_DIAGRAM)
    QuickControl.SITESWAP -> listOf(Command.SITESWAP_OVERLAY)
    QuickControl.HELP -> listOf(Command.HELP)
    else -> emptyList()
}

/**
 * The controls along the bottom of the juggler, the rest of them under More (web: QuickBar.tsx). Which are in
 * the bar is kept on the device; pinned controls that do not fit the width go under More too.
 */
@Composable
fun QuickBar(model: JugglerModel, panels: AppPanels, store: KeyValueStore, modifier: Modifier = Modifier) {
    var saved by remember { mutableStateOf(store.string(PINNED_KEY) ?: QuickControl.saved(QuickControl.defaultPinned)) }
    var shownPanel by remember { mutableStateOf<QuickControl?>(null) }
    var isMoreShown by remember { mutableStateOf(false) }
    var isEditing by remember { mutableStateOf(false) }
    var isHintShown by remember { mutableStateOf(false) }
    val pinned = QuickControl.pinned(saved, store.string(KNOWN_KEY))

    // where the shortcuts are, said once on a device with a keyboard
    val configuration = LocalConfiguration.current
    val hasKeyboard = configuration.keyboard == Configuration.KEYBOARD_QWERTY &&
        configuration.hardKeyboardHidden == Configuration.HARDKEYBOARDHIDDEN_NO
    LaunchedEffect(hasKeyboard) {
        if (!hasKeyboard || store.string(HINT_KEY) != null) return@LaunchedEffect
        store.set(HINT_KEY, "1")
        isHintShown = true
        delay(8000)
        isHintShown = false
    }

    var diagramHint by remember { mutableStateOf(false) }
    val pausedDiagram = model.isPaused && model.diagramMode != null && model.diagram != null && !panels.isMenuOpen
    LaunchedEffect(pausedDiagram) {
        diagramHint = pausedDiagram && store.string("jm_diagram_advance_hint") == null
        if (diagramHint) store.set("jm_diagram_advance_hint", "1")
    }

    val bar = remember(model, panels) { QuickBarScope(model, panels) { isMoreShown = false } }
    BoxWithConstraints(modifier.fillMaxWidth(), contentAlignment = Alignment.BottomCenter) {
        // names beside the paused strip's icons where there is room
        val wide = maxWidth >= 600.dp
        // the pinned controls that fit beside More, in order
        val shown = buildList {
            var room = maxWidth - barPadding * 2 - buttonSize
            for (control in pinned) {
                room -= width(control) + spacing
                if (room < 0.dp) break
                add(control)
            }
        }
        Column(horizontalAlignment = Alignment.CenterHorizontally, verticalArrangement = Arrangement.spacedBy(4.dp)) {
            AnimatedVisibility((isHintShown && !pausedDiagram) || diagramHint, enter = fadeIn(tween(600)), exit = fadeOut(tween(600))) {
                Text(
                    stringResource(if (diagramHint) R.string.quickbar_diagramHint else R.string.quickbar_helpHint), color = Color.White, fontSize = 12.sp,
                    modifier = Modifier.background(OverlayBackground, RoundedCornerShape(4.dp))
                        .padding(horizontal = 8.dp, vertical = 2.dp),
                )
            }
            if (model.isPaused) bar.PausedStrip(showsNames = wide) { panels.run(it, model) }
            Row(
                Modifier.background(OverlayBackground, RoundedCornerShape(4.dp)).padding(barPadding).testTag("quickBar"),
                horizontalArrangement = Arrangement.spacedBy(spacing),
            ) {
                for (control in shown) {
                    if (control in panelControls) {
                        Box {
                            bar.PanelButton(control) { shownPanel = control }
                            Popover(shownPanel == control, { shownPanel = null }) {
                                // a panel taller than the window opens scrolled to its end, nearest the bar
                                Column(
                                    Modifier.heightIn(max = 520.dp).verticalScroll(rememberScrollState(Int.MAX_VALUE))
                                        .padding(16.dp),
                                    verticalArrangement = Arrangement.spacedBy(8.dp),
                                ) {
                                    ChoiceLabel(stringResource(control.titleRes))
                                    bar.Panel(control)
                                }
                            }
                        }
                    } else {
                        bar.Control(control) { command -> panels.run(command, model) }
                    }
                }
                Box {
                    BarButton(
                        stringResource(R.string.quickbar_more), "quickBarMore", icon = Icons.Default.MoreHoriz,
                    ) {
                        model.noteInput()
                        isMoreShown = true
                    }
                    Popover(
                        isMoreShown,
                        onDismiss = {
                            isMoreShown = false
                            isEditing = false
                        },
                    ) {
                        Column(
                            Modifier.width(300.dp).heightIn(max = 520.dp).verticalScroll(key(isEditing) { rememberScrollState() })
                                .padding(16.dp),
                        ) {
                            if (isEditing) {
                                QuickBarEditor(pinned, shown.size, onDone = { isEditing = false }) { next ->
                                    store.set(KNOWN_KEY, QuickControl.saved(QuickControl.available))
                                    saved = QuickControl.saved(next)
                                    store.set(PINNED_KEY, saved)
                                }
                            } else {
                                bar.More(
                                    rest = pinned.drop(shown.size) + QuickControl.available.filter { it !in pinned },
                                    onEdit = { isEditing = true },
                                ) { command ->
                                    // a command that opens a sheet closes More first
                                    if (command in listOf(Command.INFO, Command.SHARE, Command.HELP)) isMoreShown = false
                                    panels.run(command, model)
                                }
                            }
                        }
                    }
                }
            }
        }
    }
}

/** The quick bar's controls for a model, in the bar or under More. */
private class QuickBarScope(
    private val model: JugglerModel,
    private val appPanels: AppPanels,
    private val closeMore: () -> Unit,
) {
    /** A control's buttons; `perform` runs a command. */
    @Composable
    fun Control(control: QuickControl, perform: (Command) -> Unit) {
        when (control) {
            QuickControl.MODE -> ModeButton()
            QuickControl.ENGINE -> EngineButton()
            QuickControl.TRAILS -> TrailsButton()
            QuickControl.SETTINGS -> SettingsButton()
            else -> Row { commands(control).forEach { CommandButton(it, perform) } }
        }
    }

    @Composable
    private fun SettingsButton() {
        BarButton(stringResource(R.string.menu_settings), QuickControl.SETTINGS.id, icon = Icons.Outlined.Settings) {
            model.noteInput()
            closeMore()
            appPanels.openMenu(AppPanels.MenuField.SETTINGS)
        }
    }

    @Composable
    fun CommandButton(command: Command, perform: (Command) -> Unit) {
        val label = stringResource(command.titleRes)
        val run = { perform(command) }
        when (command) {
            Command.PREVIOUS_CATEGORY -> BarButton(label, command.id, icon = Icons.Default.KeyboardDoubleArrowLeft, onClick = run)
            Command.NEXT_CATEGORY -> BarButton(label, command.id, icon = Icons.Default.KeyboardDoubleArrowRight, onClick = run)
            Command.PREVIOUS_PATTERN ->
                BarButton(label, command.id, icon = Icons.Default.ChevronLeft, enabled = model.canStepPattern, onClick = run)
            Command.NEXT_PATTERN ->
                BarButton(label, command.id, icon = Icons.Default.ChevronRight, enabled = model.canStepPattern, onClick = run)
            Command.INFO -> BarButton(label, "patternInfoButton", icon = Icons.Outlined.Info, onClick = run)
            Command.SHARE -> BarButton(label, command.id, icon = Icons.Default.Share, onClick = run)
            Command.FAVORITE -> BarButton(
                label, command.id, icon = if (model.isCurrentFavorite) Icons.Default.Star else Icons.Default.StarBorder,
                on = model.isCurrentFavorite, onClick = run,
            )
            // an on/off toggle, unlike the command, which always picks again
            Command.RANDOMIZE -> BarButton(
                stringResource(R.string.quickbar_randomize), command.id, icon = Icons.Default.Shuffle,
                on = model.isRandomizing, enabled = model.library != null,
            ) {
                model.noteInput()
                model.toggleRandomizing()
            }
            Command.PAUSE -> BarButton(
                label, command.id, icon = if (model.isPaused) Icons.Default.PlayArrow else Icons.Default.Pause,
                on = model.isPaused, onClick = run,
            )
            Command.NEXT_DIAGRAM ->
                BarButton(label, command.id, icon = Icons.Default.BarChart, on = model.diagramMode != null, onClick = run)
            Command.SITESWAP_OVERLAY ->
                BarButton(label, command.id, icon = Icons.Default.Keyboard, on = model.showSiteswap, onClick = run)
            Command.HELP -> BarButton(label, command.id, icon = Icons.AutoMirrored.Filled.HelpOutline, onClick = run)
            else -> Unit
        }
    }

    @Composable
    fun ModeButton() {
        val name = if (model.renderMode == RenderMode.THREE_D) "3D" else "2D"
        BarButton(stringResource(R.string.menu_mode), QuickControl.MODE.id, text = name, value = name) {
            model.noteInput()
            model.renderMode = if (model.renderMode == RenderMode.THREE_D) RenderMode.TWO_D else RenderMode.THREE_D
        }
    }

    @Composable
    fun EngineButton() {
        val name = stringResource(model.actualEngine.titleRes)
        BarButton(
            stringResource(R.string.menu_engine), QuickControl.ENGINE.id,
            text = if (model.actualEngine == EngineType.JUGGLE_SAVER) "JS" else "JM",
            value = if (model.canSwitchEngine) name else stringResource(R.string.menu_engineOnly, name),
            enabled = model.canSwitchEngine,
        ) {
            model.noteInput()
            model.setEngine(
                if (model.actualEngine == EngineType.JUGGLE_SAVER) EngineType.JUGGLE_MASTER else EngineType.JUGGLE_SAVER,
            )
        }
    }

    @Composable
    fun TrailsButton() {
        BarButton(
            stringResource(R.string.menu_trails), QuickControl.TRAILS.id, icon = Icons.Default.Timeline,
            on = model.trails != AppState.Trails.OFF, value = stringResource(model.trails.titleRes),
        ) {
            model.noteInput()
            val all = AppState.Trails.entries
            model.trails = all[(all.indexOf(model.trails) + 1) % all.size]
        }
    }

    /** A control whose choices open above it. */
    @Composable
    fun PanelButton(control: QuickControl, onClick: () -> Unit) {
        val open = {
            model.noteInput()
            onClick()
        }
        val label = stringResource(control.titleRes)
        when (control) {
            QuickControl.SPEED -> {
                val speed = SpeedMultiple.label(model.speedMultiple)
                BarButton(label, control.id, text = speed, value = speed, width = speedWidth, onClick = open)
            }
            QuickControl.OBJECTS -> BarButton(
                label, control.id, content = { ObjectIcon(model.displayedObjectType, Modifier.size(22.dp), Color.White) },
                onClick = open,
            )
            QuickControl.SCENE -> BarButton(label, control.id, icon = Icons.Outlined.TheaterComedy, onClick = open)
            else -> BarButton(label, control.id, icon = Icons.Outlined.Videocam, onClick = open)
        }
    }

    @Composable
    fun Panel(control: QuickControl) {
        when (control) {
            QuickControl.SPEED -> SpeedPanel()
            QuickControl.OBJECTS -> ObjectsPanel()
            QuickControl.SCENE -> ScenePanel()
            QuickControl.VIEW -> ViewPanel()
            else -> Unit
        }
    }

    @Composable
    private fun SpeedPanel() {
        val steps = SpeedMultiple.steps
        Column(Modifier.width(268.dp), verticalArrangement = Arrangement.spacedBy(8.dp)) {
            Row(horizontalArrangement = Arrangement.spacedBy(4.dp)) {
                for (multiple in SpeedMultiple.choices) {
                    ChoiceButton(
                        SpeedMultiple.label(multiple), { model.setSpeedMultiple(multiple) }, Modifier.weight(1f),
                        selected = abs(model.speedMultiple - multiple) < 0.001,
                    )
                }
            }
            Row(horizontalArrangement = Arrangement.spacedBy(8.dp), verticalAlignment = Alignment.CenterVertically) {
                val speed = stringResource(R.string.quickbar_speed)
                val value = SpeedMultiple.label(model.speedMultiple)
                val slower = stringResource(R.string.commands_slower)
                val faster = stringResource(R.string.commands_faster)
                ChoiceButton("−", { model.stepSpeed(-1) }, Modifier.width(44.dp).semantics {
                    contentDescription = slower
                })
                ValueSlider(
                    SpeedMultiple.index(model.speedMultiple).toFloat(), 0f..(steps.size - 1).toFloat(),
                    steps = steps.size - 2,
                    onChange = { model.setSpeedMultiple(steps[it.roundToInt().coerceIn(steps.indices)]) },
                    modifier = Modifier.weight(1f).semantics {
                        contentDescription = speed
                        stateDescription = value
                    },
                )
                ChoiceButton("+", { model.stepSpeed(1) }, Modifier.width(44.dp).semantics {
                    contentDescription = faster
                })
            }
        }
    }

    /** The objects and how they are coloured. */
    @Composable
    private fun ObjectsPanel() {
        Column(Modifier.width(284.dp), verticalArrangement = Arrangement.spacedBy(12.dp)) {
            ChoiceRow(
                R.string.menu_objectColors, model.objectColoring, AppState.ObjectColoring.entries, { it.titleRes },
            ) { model.objectColoring = it }
            ObjectTypePicker(model, stylesFirst = true)
        }
    }

    /** What the juggling is shown in: the stage nearest the bar. */
    @Composable
    private fun ScenePanel() {
        Column(Modifier.width(284.dp), verticalArrangement = Arrangement.spacedBy(12.dp)) {
            ChoiceRow(R.string.menu_trails, model.trails, AppState.Trails.entries, { it.titleRes }) {
                model.trails = it
            }
            if (model.jugglerCount > 1) {
                ChoiceRow(
                    R.string.menu_colorJugglers, model.colorJugglers, listOf(true, false),
                    { if (it) R.string.menu_on else R.string.menu_off },
                ) { model.colorJugglers = it }
            }
            ChoiceRow(R.string.menu_body, model.body, AppState.Body.entries, { it.titleRes }) { model.body = it }
            ChoiceRow(
                R.string.menu_hands, model.hands, listOf(true, false),
                { if (it) R.string.menu_on else R.string.menu_off },
            ) { model.hands = it }
            ChoiceRow(R.string.menu_shadows, model.shadows, AppState.Scene.entries, { it.titleRes }) {
                model.shadows = it
            }
            ChoiceRow(R.string.menu_floor, model.floor, AppState.Scene.entries, { it.titleRes }) { model.floor = it }
            ChoiceRow(R.string.menu_stage, model.stage, AppState.Stage.entries, { it.titleRes }) { model.stage = it }
        }
    }

    /** One of a few values, as a row of buttons under its label. */
    @Composable
    private fun <T> ChoiceRow(label: Int, value: T, choices: List<T>, title: (T) -> Int, choose: (T) -> Unit) =
        ChoiceTextRow(label, value, choices, { stringResource(title(it)) }, choose)

    @Composable
    private fun <T> ChoiceTextRow(
        label: Int, value: T, choices: List<T>, title: @Composable (T) -> String, choose: (T) -> Unit,
    ) {
        Column(verticalArrangement = Arrangement.spacedBy(4.dp)) {
            ChoiceLabel(stringResource(label))
            ChoiceGrid(choices.size, columns = if (choices.size > 4) 3 else choices.size) { index, modifier ->
                val choice = choices[index]
                ChoiceButton(title(choice), { choose(choice) }, modifier, selected = value == choice)
            }
        }
    }

    @Composable
    private fun ViewPanel() {
        Column(Modifier.width(272.dp), verticalArrangement = Arrangement.spacedBy(8.dp)) {
            ChoiceRow(
                R.string.menu_mode, model.renderMode, listOf(RenderMode.TWO_D, RenderMode.THREE_D),
                { if (it == RenderMode.THREE_D) R.string.menu_mode3D else R.string.menu_mode2D },
            ) { model.renderMode = it }
            val presets = model.cameraPresets
            ChoiceGrid(presets.size, columns = 3) { index, modifier ->
                val preset = presets[index]
                ChoiceButton(
                    stringResource(preset.titleRes), { appPanels.run(Command.camera(preset), model) }, modifier,
                    selected = model.cameraPreset == preset,
                )
            }
            Row(horizontalArrangement = Arrangement.spacedBy(4.dp)) {
                ChoiceButton(
                    stringResource(R.string.commands_zoomOut), { model.zoomOut() }, Modifier.weight(1f),
                    enabled = model.canZoomOut, icon = Icons.Default.ZoomOut,
                )
                ChoiceButton(
                    stringResource(R.string.commands_zoomIn), { model.zoomIn() }, Modifier.weight(1f),
                    enabled = model.canZoomIn, icon = Icons.Default.ZoomIn,
                )
                ChoiceButton(
                    stringResource(R.string.commands_zoomReset), { model.resetZoom() }, Modifier.weight(1f),
                    icon = Icons.Default.RestartAlt,
                )
            }
            ChoiceRow(R.string.camera_motion, model.camera, AppState.CameraMotion.entries, { it.titleRes }) {
                model.camera = it
            }
            if (model.jugglerCount > 1) {
                ChoiceTextRow(R.string.camera_follow, model.follow, model.followChoices, { it.title() }) {
                    model.follow = it
                }
            }
        }
    }

    /** Shown while paused, however it was paused: play on, or step to the next throw or frame (web: QuickBar.tsx). */
    @Composable
    fun PausedStrip(showsNames: Boolean, perform: (Command) -> Unit) {
        Row(
            Modifier.background(OverlayBackground, RoundedCornerShape(4.dp)).padding(barPadding).testTag("pausedStrip"),
            horizontalArrangement = Arrangement.spacedBy(spacing), verticalAlignment = Alignment.CenterVertically,
        ) {
            Text(
                stringResource(R.string.quickbar_paused), color = Color.White.copy(alpha = 0.7f), fontSize = 12.sp,
                modifier = Modifier.padding(horizontal = 6.dp),
            )
            StepButton(stringResource(R.string.control_play), "pausedPlay", Icons.Default.PlayArrow, showsNames) {
                perform(Command.PAUSE)
            }
            for ((command, icon) in listOf(
                Command.NEXT_THROW to Icons.Default.SkipNext, Command.NEXT_FRAME to Icons.AutoMirrored.Filled.LastPage,
            )) {
                StepButton(stringResource(command.titleRes), command.id, icon, showsNames) { perform(command) }
            }
        }
    }

    /** A button of the paused strip, with its name beside the icon where there is room. */
    @Composable
    private fun StepButton(label: String, tag: String, icon: ImageVector, showsName: Boolean, onClick: () -> Unit) {
        Row(
            Modifier.heightIn(min = buttonSize).widthIn(min = buttonSize).clip(RoundedCornerShape(3.dp))
                .clickable(role = Role.Button) {
                    model.noteInput()
                    onClick()
                }
                .semantics { contentDescription = label }
                .padding(horizontal = 6.dp)
                .testTag(tag),
            horizontalArrangement = Arrangement.spacedBy(4.dp, Alignment.CenterHorizontally),
            verticalAlignment = Alignment.CenterVertically,
        ) {
            Icon(icon, null, Modifier.size(18.dp), tint = Color.White)
            if (showsName) Text(label, color = Color.White, fontSize = 12.sp)
        }
    }

    /** The controls not in the bar: buttons together, then the panels' choices. */
    @OptIn(ExperimentalLayoutApi::class)
    @Composable
    fun More(rest: List<QuickControl>, onEdit: () -> Unit, perform: (Command) -> Unit) {
        val buttons = rest.filter { it !in panelControls }
        Column(verticalArrangement = Arrangement.spacedBy(12.dp)) {
            if (buttons.isNotEmpty()) {
                FlowRow(
                    Modifier.background(Color.Black.copy(alpha = 0.75f), RoundedCornerShape(4.dp)).padding(4.dp),
                    horizontalArrangement = Arrangement.spacedBy(4.dp), verticalArrangement = Arrangement.spacedBy(4.dp),
                ) {
                    buttons.flatMap(::commands).forEach { CommandButton(it, perform) }
                    if (QuickControl.MODE in buttons) ModeButton()
                    if (QuickControl.ENGINE in buttons) EngineButton()
                    if (QuickControl.TRAILS in buttons) TrailsButton()
                    if (QuickControl.SETTINGS in buttons) SettingsButton()
                }
            }
            ChoiceButton(stringResource(R.string.quickbar_edit), onEdit, Modifier.testTag("editQuickBar"))
            for (control in rest.filter { it in panelControls }) {
                Column(verticalArrangement = Arrangement.spacedBy(8.dp)) {
                    ChoiceLabel(stringResource(control.titleRes))
                    Panel(control)
                }
            }
        }
    }
}

@Composable
private fun QuickBarEditor(
    pinned: List<QuickControl>, visible: Int, onDone: () -> Unit, onChange: (List<QuickControl>) -> Unit,
) {
    val up = stringResource(R.string.quickbar_moveUp)
    val down = stringResource(R.string.quickbar_moveDown)
    val latest by rememberUpdatedState(pinned)
    val save by rememberUpdatedState(onChange)
    var moving by remember { mutableStateOf<QuickControl?>(null) }
    val rowHeight = with(LocalDensity.current) { 48.dp.toPx() }
    fun move(control: QuickControl, delta: Int): Int {
        val order = latest.toMutableList()
        val from = order.indexOf(control)
        if (from < 0) return 0
        val to = (from + delta).coerceIn(order.indices)
        if (from != to) {
            order.add(to, order.removeAt(from))
            save(order)
        }
        return to - from
    }
    Column {
        Text(stringResource(R.string.quickbar_onBar), style = MaterialTheme.typography.titleSmall)
        Text(stringResource(R.string.quickbar_editHint), style = MaterialTheme.typography.bodySmall)
        val all = pinned + QuickControl.available.filter { it !in pinned }
        all.forEachIndexed { index, control ->
            val isPinned = index < pinned.size
            if (index == pinned.size) Text(stringResource(R.string.quickbar_more), style = MaterialTheme.typography.titleSmall)
            if (index == visible && isPinned) Text(
                stringResource(R.string.quickbar_overflow), style = MaterialTheme.typography.bodySmall,
            )
            key(control) {
                Row(
                    Modifier.fillMaxWidth().height(48.dp)
                        .background(if (moving == control) MaterialTheme.colorScheme.primaryContainer else Color.Transparent),
                    verticalAlignment = Alignment.CenterVertically,
                ) {
                    Row(
                        Modifier.weight(1f).height(48.dp).clickable(role = Role.Button) {
                            onChange(if (isPinned) pinned - control else pinned + control)
                        }.testTag("pin-${control.id}").semantics {
                            if (isPinned) customActions = listOf(
                                CustomAccessibilityAction(up) { move(control, -1) != 0 },
                                CustomAccessibilityAction(down) { move(control, 1) != 0 },
                            )
                        },
                        verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(8.dp),
                    ) {
                        Icon(if (isPinned) Icons.Default.RemoveCircle else Icons.Default.AddCircle, null)
                        Text(stringResource(control.titleRes))
                    }
                    if (isPinned) Icon(
                        Icons.Default.DragHandle, stringResource(R.string.quickbar_editHint),
                        Modifier.size(48.dp).testTag("move-${control.id}").pointerInput(control, rowHeight) {
                            var distance = 0f
                            detectDragGestures(
                                onDragStart = { moving = control; distance = 0f },
                                onDragEnd = { moving = null }, onDragCancel = { moving = null },
                            ) { change, amount ->
                                change.consume()
                                distance += amount.y
                                if (kotlin.math.abs(distance) > rowHeight * 0.55f) {
                                    val rows = kotlin.math.round(distance / rowHeight).toInt()
                                    val moved = move(control, rows)
                                    distance = if (moved == rows) distance - moved * rowHeight else 0f
                                }
                            }
                        }.padding(12.dp),
                    )
                }
            }
        }
        Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
            ChoiceButton(stringResource(R.string.quickbar_resetOrder), { onChange(QuickControl.defaultPinned) })
            ChoiceButton(stringResource(R.string.quickbar_done), onDone, selected = true)
        }
    }
}

/** A button of the quick bar: an icon, a short text or its own content, on purple when it is on. */
@Composable
private fun BarButton(
    label: String, tag: String, icon: ImageVector? = null, text: String? = null, value: String? = null,
    on: Boolean = false, enabled: Boolean = true, width: Dp = buttonSize,
    content: (@Composable () -> Unit)? = null, onClick: () -> Unit,
) {
    val onText = stringResource(R.string.menu_on)
    Box(
        Modifier.size(width, buttonSize).clip(RoundedCornerShape(3.dp))
            .background(if (on) OverlayOnColor else Color.Transparent)
            .clickable(enabled, role = Role.Button, onClick = onClick)
            .alpha(if (enabled) 1f else 0.35f)
            .semantics {
                contentDescription = label
                (value ?: if (on) onText else null)?.let { stateDescription = it }
            }
            .testTag(tag),
        contentAlignment = Alignment.Center,
    ) {
        when {
            content != null -> content()
            icon != null -> Icon(icon, null, Modifier.size(20.dp), tint = Color.White)
            text != null -> Text(text, color = Color.White, fontSize = 12.sp, fontFamily = FontFamily.Monospace)
        }
    }
}

/** A panel that opens above what it belongs to, and closes on a tap outside it or going back. */
@Composable
private fun Popover(shown: Boolean, onDismiss: () -> Unit, content: @Composable () -> Unit) {
    if (!shown) return
    val gap = with(LocalDensity.current) { 8.dp.roundToPx() }
    val position = remember(gap) {
        object : PopupPositionProvider {
            override fun calculatePosition(
                anchorBounds: IntRect, windowSize: IntSize, layoutDirection: LayoutDirection, popupContentSize: IntSize,
            ): IntOffset {
                val x = anchorBounds.left + (anchorBounds.width - popupContentSize.width) / 2
                val y = anchorBounds.top - popupContentSize.height - gap
                return IntOffset(
                    x.coerceIn(gap, maxOf(gap, windowSize.width - popupContentSize.width - gap)),
                    y.coerceAtLeast(gap),
                )
            }
        }
    }
    Popup(position, onDismiss, PopupProperties(focusable = true)) {
        Surface(
            shape = RoundedCornerShape(16.dp), color = MaterialTheme.colorScheme.surfaceContainer, shadowElevation = 6.dp,
            tonalElevation = 3.dp, content = content,
        )
    }
}
