package net.jugglemaster.ui

import androidx.compose.animation.AnimatedVisibility
import androidx.compose.animation.core.tween
import androidx.compose.animation.fadeIn
import androidx.compose.animation.fadeOut
import androidx.compose.foundation.background
import androidx.compose.foundation.gestures.awaitEachGesture
import androidx.compose.foundation.gestures.awaitFirstDown
import androidx.compose.foundation.gestures.calculatePan
import androidx.compose.foundation.gestures.calculateZoom
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.PaddingValues
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.heightIn
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.widthIn
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.filled.Pause
import androidx.compose.material3.Icon
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.input.pointer.PointerInputScope
import androidx.compose.ui.input.pointer.pointerInput
import androidx.compose.ui.input.pointer.positionChange
import androidx.compose.ui.layout.onSizeChanged
import androidx.compose.ui.platform.LocalDensity
import androidx.compose.ui.platform.testTag
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.unit.dp
import androidx.compose.ui.viewinterop.AndroidView
import net.jugglemaster.R
import net.jugglemaster.engine.JugglerModel
import net.jugglemaster.engine.JugglerSurface
import net.jugglemaster.kit.DiagramSide
import net.jugglemaster.kit.KeyValueStore

/**
 * The interactive juggler with the web's overlays: the siteswap on top and the quick bar at the bottom, beside
 * `menuButton`. The juggler fills the stage; the controls keep inside `safeArea`.
 */
@Composable
fun JugglerStage(
    model: JugglerModel, panels: AppPanels, store: KeyValueStore, modifier: Modifier = Modifier,
    safeArea: PaddingValues = PaddingValues(), menuButton: (@Composable () -> Unit)? = null,
) {
    // the siteswap and title across the top, which a side diagram starts below
    var topOverlayHeight by remember { mutableStateOf(0.dp) }
    var barHeight by remember { mutableStateOf(0.dp) }
    val density = LocalDensity.current
    val side = model.diagramSide

    Box(modifier.background(Color.Black)) {
        AndroidView(
            factory = { context ->
                JugglerSurface(context).apply {
                    onStart = model::engineDidStart
                    onFrame = model::frameDidRender
                }
            },
            modifier = Modifier.fillMaxSize(),
        )
        Box(Modifier.fillMaxSize().testTag("juggler").pointerInput(model) { stageGestures(model) })

        Box(Modifier.fillMaxSize().padding(safeArea)) {
            Column(
                Modifier.align(Alignment.TopCenter).padding(top = 12.dp)
                    .onSizeChanged { topOverlayHeight = with(density) { it.height.toDp() } },
                horizontalAlignment = Alignment.CenterHorizontally, verticalArrangement = Arrangement.spacedBy(6.dp),
            ) {
                if (model.showSiteswap) CurrentSiteswap(model)
                PatternTitle(model.patternTitle)
            }

            if (model.isPaused) {
                Box(
                    Modifier.align(Alignment.TopStart).padding(10.dp).size(36.dp)
                        .background(OverlayBackground, RoundedCornerShape(4.dp)),
                    contentAlignment = Alignment.Center,
                ) {
                    Icon(Icons.Default.Pause, stringResource(R.string.control_pause), tint = Color.White)
                }
            }

            // down a side, below the siteswap, the title and the paused badge, and above the quick bar
            if (side != DiagramSide.BOTTOM) {
                val left = side == DiagramSide.LEFT
                DiagramStrip(
                    model,
                    Modifier.align(if (left) Alignment.CenterStart else Alignment.CenterEnd)
                        .padding(
                            top = maxOf(topOverlayHeight + 20.dp, if (left) 58.dp else 10.dp), bottom = maxOf(60.dp, barHeight + 18.dp),
                            start = if (left) 10.dp else 0.dp, end = if (left) 0.dp else 10.dp,
                        )
                        .heightIn(max = 760.dp),
                )
            }

            Column(
                Modifier.align(Alignment.BottomCenter).padding(bottom = 10.dp),
                horizontalAlignment = Alignment.CenterHorizontally, verticalArrangement = Arrangement.spacedBy(8.dp),
            ) {
                if (side == DiagramSide.BOTTOM) {
                    DiagramStrip(model, Modifier.widthIn(max = 900.dp).padding(horizontal = 10.dp))
                }
                // faded out while Randomize runs without input
                AnimatedVisibility(!model.controlsHidden || model.isPaused, enter = fadeIn(tween(600)), exit = fadeOut(tween(600))) {
                    Row(
                        Modifier.padding(start = 10.dp, end = 6.dp), verticalAlignment = Alignment.Bottom,
                        horizontalArrangement = Arrangement.spacedBy(6.dp),
                    ) {
                        menuButton?.invoke()
                        QuickBar(model, panels, store, Modifier.weight(1f).onSizeChanged {
                            barHeight = with(density) { it.height.toDp() }
                        })
                    }
                }
            }
        }
    }

    panels.info?.let { info -> PatternInfoSheet(info) { panels.info = null } }
    panels.sheetSource?.let { source -> PatternSheetScreen(source) { panels.sheetSource = null } }
    if (panels.isHelpShown) HelpSheet { panels.isHelpShown = false }
}

/** The siteswap overlay, which alone is drawn again with every throw. */
@Composable
private fun CurrentSiteswap(model: JugglerModel) = SiteswapOverlay(model.siteswap)

/**
 * Touches on the juggler, in the web's terms: dragging orbits, dragging with two fingers pans, pinching zooms
 * and a double tap toggles auto-rotation. Drag deltas are normalized to the view size, pan deltas to its height.
 */
private suspend fun PointerInputScope.stageGestures(model: JugglerModel) {
    var lastTapTime = 0L
    var lastTapAt = Offset.Zero
    awaitEachGesture {
        val down = awaitFirstDown(requireUnconsumed = false)
        model.noteInput()
        var dragged = false
        var twoFingers = false
        var travelled = 0f
        var upTime = down.uptimeMillis
        while (true) {
            val event = awaitPointerEvent()
            val pressed = event.changes.filter { it.pressed }
            upTime = event.changes.maxOf { it.uptimeMillis }
            if (pressed.isEmpty()) break
            if (pressed.size >= 2) {
                twoFingers = true
                val pan = event.calculatePan()
                val zoom = event.calculateZoom()
                if (pan != Offset.Zero) model.pan(pan.x / size.height, pan.y / size.height)
                if (zoom != 1f) model.zoom((zoom - 1f) * 0.5f)
            } else if (!twoFingers) {
                // the finger left down after a pinch does not turn the camera
                val delta = pressed[0].positionChange()
                travelled += delta.getDistance()
                if (dragged || travelled > viewConfiguration.touchSlop) {
                    dragged = true
                    model.orbit(delta.x / size.width, delta.y / size.height)
                }
            }
            model.noteInput()
            event.changes.forEach { it.consume() }
        }
        if (dragged || twoFingers) {
            lastTapTime = 0
        } else if (upTime - lastTapTime <= viewConfiguration.doubleTapTimeoutMillis &&
            (down.position - lastTapAt).getDistance() <= viewConfiguration.touchSlop * 6
        ) {
            lastTapTime = 0
            model.toggleAutoRotate()
        } else {
            lastTapTime = upTime
            lastTapAt = down.position
        }
    }
}
