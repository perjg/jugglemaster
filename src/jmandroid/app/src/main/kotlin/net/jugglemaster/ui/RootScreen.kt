package net.jugglemaster.ui

import androidx.activity.compose.BackHandler
import androidx.compose.animation.AnimatedVisibility
import androidx.compose.animation.expandHorizontally
import androidx.compose.animation.shrinkHorizontally
import androidx.compose.foundation.background
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.BoxWithConstraints
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.PaddingValues
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.WindowInsets
import androidx.compose.foundation.layout.WindowInsetsSides
import androidx.compose.foundation.layout.asPaddingValues
import androidx.compose.foundation.layout.calculateEndPadding
import androidx.compose.foundation.layout.calculateStartPadding
import androidx.compose.foundation.layout.fillMaxHeight
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.ime
import androidx.compose.foundation.layout.navigationBars
import androidx.compose.foundation.layout.only
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.safeDrawing
import androidx.compose.foundation.layout.union
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.layout.windowInsetsPadding
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.filled.Close
import androidx.compose.material.icons.filled.Menu
import androidx.compose.material3.BottomSheetScaffold
import androidx.compose.material3.ExperimentalMaterial3Api
import androidx.compose.material3.Icon
import androidx.compose.material3.IconButton
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.SheetValue
import androidx.compose.material3.Surface
import androidx.compose.material3.Text
import androidx.compose.material3.rememberBottomSheetScaffoldState
import androidx.compose.material3.rememberBottomSheetState
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.rememberCoroutineScope
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.hapticfeedback.HapticFeedbackType
import androidx.compose.ui.platform.LocalFocusManager
import androidx.compose.ui.platform.LocalHapticFeedback
import androidx.compose.ui.platform.LocalLayoutDirection
import androidx.compose.ui.platform.testTag
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.min
import kotlinx.coroutines.launch
import net.jugglemaster.R
import net.jugglemaster.engine.JugglerModel
import net.jugglemaster.kit.KeyValueStore

/** How much of the height the menu takes when it opens, which leaves the juggler in view above it. */
private const val MENU_FRACTION = 0.45f

/**
 * The full-screen juggler with a floating menu button. The menu is a bottom sheet on an upright phone, keeping
 * the juggler visible and usable above it until it is pulled all the way up, and a side panel where the window
 * is low or wide (a phone on its side, a tablet).
 */
@Composable
fun RootScreen(model: JugglerModel, panels: AppPanels, store: KeyValueStore) {
    val haptics = LocalHapticFeedback.current
    var feedbackArmed by remember { mutableStateOf(false) }
    LaunchedEffect(model.objectType, model.cameraPreset, model.renderMode) {
        // not for the state the app starts with, nor for the camera coming off a preset
        if (feedbackArmed && model.cameraPreset != null) haptics.performHapticFeedback(HapticFeedbackType.TextHandleMove)
        feedbackArmed = true
    }
    BackHandler(panels.isMenuOpen) { panels.isMenuOpen = false }

    BoxWithConstraints(Modifier.fillMaxSize().background(Color.Black)) {
        if (maxHeight < 480.dp || maxWidth >= 600.dp) {
            SidePanelRoot(model, panels, store, panelWidth = min(360.dp, maxWidth * MENU_FRACTION))
        } else {
            BottomSheetRoot(model, panels, store)
        }
    }
}

@Composable
private fun MenuButton(panels: AppPanels) {
    OverlayIconButton(Icons.Default.Menu, stringResource(R.string.menu_menu), { panels.isMenuOpen = true }, Modifier.testTag("menuButton"))
}

@OptIn(ExperimentalMaterial3Api::class)
@Composable
private fun BottomSheetRoot(model: JugglerModel, panels: AppPanels, store: KeyValueStore) {
    val scope = rememberCoroutineScope()
    val sheet = rememberBottomSheetState(
        SheetValue.Hidden,
        confirmValueChange = { value ->
            if (value == SheetValue.Hidden) panels.isMenuOpen = false
            true
        },
    )
    val focus = LocalFocusManager.current
    LaunchedEffect(panels.isMenuOpen) {
        if (panels.isMenuOpen) {
            // also when it was on its way down
            if (sheet.targetValue == SheetValue.Hidden || sheet.currentValue == SheetValue.Hidden) sheet.partialExpand()
        } else {
            // a text field of the menu lets go of the keyboard
            focus.clearFocus()
            sheet.hide()
        }
    }
    val safe = WindowInsets.safeDrawing.asPaddingValues()

    BoxWithConstraints(Modifier.fillMaxSize()) {
        val fullHeight = maxHeight
        val peek = fullHeight * MENU_FRACTION
        // above the sheet while it is part of the way up, so the juggler stays centred in what is visible
        val partial = panels.isMenuOpen && sheet.targetValue == SheetValue.PartiallyExpanded
        BottomSheetScaffold(
            scaffoldState = rememberBottomSheetScaffoldState(sheet),
            sheetPeekHeight = peek,
            containerColor = Color.Black,
            sheetContent = {
                MenuView(
                    model, panels, store,
                    Modifier.fillMaxWidth().height(fullHeight - safe.calculateTopPadding() - 56.dp),
                    contentPadding = WindowInsets.ime.union(WindowInsets.navigationBars).asPaddingValues(),
                    onPatternChosen = { if (sheet.currentValue == SheetValue.Expanded) panels.isMenuOpen = false },
                    onTyping = { scope.launch { sheet.expand() } },
                )
            },
        ) {
            JugglerStage(
                model, panels, store,
                Modifier.fillMaxWidth().height(if (partial) fullHeight - peek else fullHeight),
                safeArea = if (partial) PaddingValues(top = safe.calculateTopPadding()) else safe,
                menuButton = { MenuButton(panels) },
            )
        }
    }
}

@Composable
private fun SidePanelRoot(model: JugglerModel, panels: AppPanels, store: KeyValueStore, panelWidth: androidx.compose.ui.unit.Dp) {
    val direction = LocalLayoutDirection.current
    val safe = WindowInsets.safeDrawing.asPaddingValues()
    Row(Modifier.fillMaxSize()) {
        AnimatedVisibility(panels.isMenuOpen, enter = expandHorizontally(), exit = shrinkHorizontally()) {
            Surface(
                Modifier.fillMaxHeight()
                    .windowInsetsPadding(WindowInsets.safeDrawing.only(WindowInsetsSides.Start + WindowInsetsSides.Top))
                    .width(panelWidth),
                color = MaterialTheme.colorScheme.surfaceContainerLow,
            ) {
                Column {
                    Row(Modifier.padding(start = 20.dp, end = 4.dp), verticalAlignment = Alignment.CenterVertically) {
                        Text(stringResource(R.string.title), Modifier.weight(1f), style = MaterialTheme.typography.titleLarge)
                        IconButton({ panels.isMenuOpen = false }) {
                            Icon(Icons.Default.Close, stringResource(R.string.menu_close))
                        }
                    }
                    MenuView(
                        model, panels, store, Modifier.weight(1f),
                        contentPadding = WindowInsets.ime.union(WindowInsets.navigationBars).asPaddingValues(),
                    )
                }
            }
        }
        // beside the panel the stage has no edge of the screen at its start
        val stageSafe = if (panels.isMenuOpen) {
            PaddingValues(
                top = safe.calculateTopPadding(), bottom = safe.calculateBottomPadding(),
                end = safe.calculateEndPadding(direction),
            )
        } else {
            PaddingValues(
                start = safe.calculateStartPadding(direction), top = safe.calculateTopPadding(),
                end = safe.calculateEndPadding(direction), bottom = safe.calculateBottomPadding(),
            )
        }
        JugglerStage(
            model, panels, store, Modifier.weight(1f).fillMaxHeight(), safeArea = stageSafe,
            menuButton = if (panels.isMenuOpen) null else ({ MenuButton(panels) }),
        )
    }
}
