package net.jugglemaster.ui

import androidx.compose.foundation.Canvas
import androidx.compose.foundation.background
import androidx.compose.foundation.gestures.detectTapGestures
import androidx.compose.foundation.layout.fillMaxHeight
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.produceState
import androidx.compose.runtime.withFrameNanos
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.geometry.Size
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.Path
import androidx.compose.ui.graphics.PathEffect
import androidx.compose.ui.graphics.drawscope.DrawScope
import androidx.compose.ui.graphics.drawscope.Stroke
import androidx.compose.ui.graphics.drawscope.scale
import androidx.compose.ui.input.pointer.pointerInput
import androidx.compose.ui.platform.LocalDensity
import androidx.compose.ui.platform.testTag
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.semantics.contentDescription
import androidx.compose.ui.semantics.semantics
import androidx.compose.ui.text.TextMeasurer
import androidx.compose.ui.text.TextStyle
import androidx.compose.ui.text.drawText
import androidx.compose.ui.text.font.FontFamily
import androidx.compose.ui.text.rememberTextMeasurer
import androidx.compose.ui.unit.Density
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import kotlin.math.atan2
import kotlin.math.cos
import kotlin.math.floor
import kotlin.math.max
import kotlin.math.min
import kotlin.math.sin
import net.jugglemaster.engine.JugglerModel
import net.jugglemaster.kit.CausalLayout
import net.jugglemaster.kit.Diagram
import net.jugglemaster.kit.DiagramColoring
import net.jugglemaster.kit.DiagramMode
import net.jugglemaster.kit.DiagramNode
import net.jugglemaster.kit.DiagramPoint
import net.jugglemaster.kit.DiagramSide
import net.jugglemaster.kit.LadderLayout

/**
 * The current pattern as a diagram along the bottom of the stage, or down one side, scrolling past a "now" line
 * (web: DiagramStrip.tsx). Only the stationary diagram needs a hit test.
 */
@Composable
fun DiagramStrip(model: JugglerModel, modifier: Modifier = Modifier) {
    val mode = model.diagramMode ?: return
    val diagram = model.diagram ?: return
    val vertical = model.diagramSide != DiagramSide.BOTTOM
    val thickness = diagram.stripHeight(mode).dp
    val density = LocalDensity.current.density
    val measurer = rememberTextMeasurer(cacheSize = 64)
    // read every frame, so that the strip scrolls with the animation
    val now by produceState(model.diagramTime, model) {
        while (true) withFrameNanos { value = model.diagramTime }
    }
    val title = stringResource(mode.titleRes)

    /** The canvas in the layouts' terms: points, with time along the width. */
    fun layoutSize(canvas: Size): Size {
        val points = Size(canvas.width / density, canvas.height / density)
        return if (vertical) Size(points.height, points.width) else points
    }

    Canvas(
        (if (vertical) modifier.width(thickness).fillMaxHeight() else modifier.height(thickness).fillMaxWidth())
            .clip(RoundedCornerShape(4.dp))
            .background(OverlayBackground)
            .testTag("diagramStrip")
            .semantics { contentDescription = title }
            .pointerInput(mode, diagram, vertical) {
                detectTapGestures { position ->
                    if (!model.isPaused) {
                        model.tapDiagram(null)
                        return@detectTapGestures
                    }
                    val size = layoutSize(Size(this.size.width.toFloat(), this.size.height.toFloat()))
                    val x = (if (vertical) position.y else position.x) / density
                    val y = (if (vertical) position.x else position.y) / density
                    val time = model.diagramTime
                    val nodes: List<DiagramNode> = when (mode) {
                        DiagramMode.LADDER -> diagram.ladder(time, size.width.toDouble(), size.height.toDouble())?.nodes
                        DiagramMode.CAUSAL -> diagram.causal(time, size.width.toDouble(), size.height.toDouble())?.nodes
                    } ?: emptyList()
                    model.tapDiagram(Diagram.node(nodes, x.toDouble(), y.toDouble())?.time)
                }
            },
    ) {
        val size = layoutSize(this.size)
        val objects = if (model.diagramColoring == DiagramColoring.OBJECT) model.diagramObjects else null
        val colors = (0 until diagram.jugglers).map { model.jugglerColor(it)?.let(::rgbColor) ?: Color.White }
        scale(density, pivot = Offset.Zero) {
            val drawing = StripDrawing(this, measurer, size, diagram.jugglers, model.diagramColoring, vertical, colors)
            when (mode) {
                DiagramMode.LADDER ->
                    diagram.ladder(now, size.width.toDouble(), size.height.toDouble(), objects)?.let { layout ->
                        drawing.labelRoom = StripDrawing.rowGap(layout.rails.map { it.y }, size.height)
                        drawing.draw(layout)
                        drawing.ring(layout.nodes, model.diagramPauseTarget)
                    }
                DiagramMode.CAUSAL ->
                    diagram.causal(now, size.width.toDouble(), size.height.toDouble(), objects)?.let { layout ->
                        drawing.labelRoom = StripDrawing.rowGap(layout.rows.map { it.y }, size.height)
                        drawing.draw(layout)
                        drawing.ring(layout.nodes, model.diagramPauseTarget)
                    }
            }
        }
    }
}

/** Text measured in points, for drawing in a canvas scaled to them. */
internal fun TextMeasurer.points(text: String, size: Float, color: Color) = measure(
    text, TextStyle(color = color, fontSize = size.sp, fontFamily = FontFamily.Monospace), maxLines = 1,
    density = Density(1f),
)

/** A head at `to`, pointing along the curve's last direction and stopping short of the node there. */
internal fun arrowHead(control: Offset, to: Offset): Path {
    val angle = atan2(to.y - control.y, to.x - control.x)
    val tip = Offset(to.x - 4 * cos(angle), to.y - 4 * sin(angle))
    return Path().apply {
        moveTo(tip.x, tip.y)
        for (side in listOf(-0.4f, 0.4f)) lineTo(tip.x - 7 * cos(angle + side), tip.y - 7 * sin(angle + side))
        close()
    }
}

/**
 * Draws a layout into the strip's canvas, in points. Layouts run time along x and the rows along y, in `size`;
 * a vertical strip draws them with the axes swapped.
 */
private class StripDrawing(
    private val scope: DrawScope,
    private val measurer: TextMeasurer,
    private val size: Size,
    private val jugglers: Int,
    private val coloring: DiagramColoring,
    private val vertical: Boolean,
    /** The jugglers' letters are drawn in these when several pass. */
    private val colors: List<Color>,
) {
    /** Across a vertical strip, the room each row's labels have before they reach the next row's. */
    var labelRoom = Float.POSITIVE_INFINITY

    /** Room for the row labels before the rows start: at the left, or at the top of a vertical strip. */
    private val gutter: Float = if (vertical) 16f else if (jugglers > 1) 26f else 14f

    /** A layout point where it is drawn. */
    private fun at(x: Double, y: Double): Offset =
        if (vertical) Offset(y.toFloat(), x.toFloat()) else Offset(x.toFloat(), y.toFloat())

    private fun at(point: DiagramPoint): Offset = at(point.x, point.y)

    private fun quadCurve(from: DiagramPoint, control: DiagramPoint, to: DiagramPoint): Path = Path().apply {
        val (a, c, b) = Triple(at(from), at(control), at(to))
        moveTo(a.x, a.y)
        quadraticTo(c.x, c.y, b.x, b.y)
    }

    private fun throwColor(beats: Double, pass: Boolean, objectColor: Int? = null): Color = when {
        coloring == DiagramColoring.THROW -> rgbColor(Diagram.valueColor(beats))
        coloring == DiagramColoring.OBJECT && objectColor != null -> rgbColor(objectColor)
        pass -> PASS
        else -> PLAIN_THROW
    }

    fun draw(layout: LadderLayout) {
        for (i in 0 until layout.rails.size - 1 step 2) {
            val (right, left) = layout.rails[i] to layout.rails[i + 1]
            for (x in layout.rungs) scope.drawLine(RUNG, at(x, right.y), at(x, left.y), 1f)
        }
        for (rail in layout.rails) {
            scope.drawLine(RAIL, at(gutter.toDouble(), rail.y), at(size.width.toDouble(), rail.y), 1f)
            rowLabel(rail.juggler, if (rail.hand == 0) "R" else "L", rail.y.toFloat())
        }
        for (curve in layout.curves) {
            val dash = if (curve.kind == "hold") PathEffect.dashPathEffect(floatArrayOf(3f, 3f)) else null
            scope.drawPath(
                quadCurve(curve.from, curve.control, curve.to),
                throwColor(curve.beats, curve.kind == "pass", curve.objectColor), style = Stroke(1.5f, pathEffect = dash),
            )
        }
        for (curve in layout.curves) {
            val position = curve.objectAt ?: continue
            val color =
                if (coloring == DiagramColoring.PLAIN) Color.White else throwColor(curve.beats, false, curve.objectColor)
            scope.drawCircle(color, 3.5f, at(position))
        }
        layout.nodes.forEach(::node)
        nowLine(layout.nowX)
    }

    fun draw(layout: CausalLayout) {
        for (row in layout.rows) {
            scope.drawLine(RUNG, at(gutter.toDouble(), row.y), at(size.width.toDouble(), row.y), 1f)
            rowLabel(row.juggler, row.hand?.let { if (it == 0) "R" else "L" } ?: "", row.y.toFloat())
        }
        for (arrow in layout.arrows) {
            val color = if (arrow.current) ActiveThrowColor else throwColor(arrow.beats, arrow.pass, arrow.objectColor)
            scope.drawPath(quadCurve(arrow.from, arrow.control, arrow.to), color, style = Stroke(1.5f))
            scope.drawPath(arrowHead(at(arrow.control), at(arrow.to)), color)
        }
        layout.nodes.forEach(::node)
        nowLine(layout.nowX)
    }

    /** A ring around the throw the animation will pause at. */
    fun ring(nodes: List<DiagramNode>, target: Double?) {
        if (target == null) return
        for (node in nodes) {
            if (Diagram.sameTime(node.time, target)) scope.drawCircle(ActiveThrowColor, 7f, at(node.at), style = Stroke(1.5f))
        }
    }

    /** The row's letters: at the left of a row, or across the top of a vertical strip above it. */
    private fun rowLabel(juggler: Int, hand: String, y: Float) {
        val letter = if (jugglers > 1) ('A' + juggler).toString() else null
        var x = if (vertical) y - (if (letter == null) 0f else 3.5f) else 3f
        val top = if (vertical) 8f else y
        if (letter != null) {
            text(letter, colors.getOrElse(juggler) { Color.White }, x, top, centered = vertical)
            x += if (vertical) 7f else 11f
        }
        text(hand, RAIL, x, top, centered = vertical)
    }

    /** Text with its middle at (x, y), or its leading edge at x. */
    private fun text(text: String, color: Color, x: Float, y: Float, centered: Boolean, fontSize: Float = 11f) {
        if (text.isEmpty()) return
        val measured = measurer.points(text, fontSize, color)
        val left = if (centered) x - measured.size.width / 2f else x
        scope.drawText(measured, topLeft = Offset(left, y - measured.size.height / 2f))
    }

    /**
     * A vertical strip's rows are too close for labels beside them, so its labels go just before the throw,
     * below the row labels and inside the strip, smaller if wider than it.
     */
    private fun node(node: DiagramNode) {
        val point = at(node.at)
        val color = if (node.current) ActiveThrowColor else Color.White
        scope.drawCircle(color, if (node.current) 4f else 2.5f, point)
        if (!vertical) {
            text(node.label, color, point.x, point.y + node.labelSide.toFloat() * 10, centered = true)
            return
        }
        if (point.y - 9 < gutter + 6) return
        val across = size.height
        val room = min(across, labelRoom) - 4
        var fontSize = 11f
        var width = measurer.points(node.label, fontSize, color).size.width.toFloat()
        if (width > room) {
            fontSize = max(6f, floor(11 * room / width))
            width = measurer.points(node.label, fontSize, color).size.width.toFloat()
        }
        val half = min(width, room) / 2 + 2
        text(node.label, color, point.x.coerceIn(half, max(half, across - half)), point.y - 9, centered = true, fontSize)
    }

    private fun nowLine(x: Double) = scope.drawLine(ActiveThrowColor, at(x, 0.0), at(x, size.height.toDouble()), 1.5f)

    companion object {
        val RAIL = Color.White.copy(alpha = 0.45f)
        val RUNG = Color.White.copy(alpha = 0.12f)
        val PLAIN_THROW = Color.White.copy(alpha = 0.75f)
        val PASS = Color(0xFF7DD3FC)

        /** The narrowest gap between neighbouring rows, or all of `across` for a single row. */
        fun rowGap(ys: List<Double>, across: Float): Float =
            ys.toSortedSet().zipWithNext { a, b -> (b - a).toFloat() }.fold(across, ::min)
    }
}
