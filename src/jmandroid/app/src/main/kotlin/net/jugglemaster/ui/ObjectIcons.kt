package net.jugglemaster.ui

import androidx.compose.foundation.Canvas
import androidx.compose.material3.LocalContentColor
import androidx.compose.runtime.Composable
import androidx.compose.ui.Modifier
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.Path
import androidx.compose.ui.graphics.PathFillType
import androidx.compose.ui.graphics.StrokeCap
import androidx.compose.ui.graphics.StrokeJoin
import androidx.compose.ui.graphics.drawscope.Stroke
import androidx.compose.ui.graphics.drawscope.scale
import androidx.compose.ui.graphics.drawscope.translate
import androidx.compose.ui.unit.dp
import net.jugglemaster.engine.ObjectType

/**
 * Outline icons for the object picker, drawn in a 24×24 box like the web's ObjectIcons.tsx: the icon of the
 * type's kind; the fish, a club look, has its own.
 */
@Composable
fun ObjectIcon(type: ObjectType, modifier: Modifier = Modifier, color: Color = LocalContentColor.current) {
    val shown = if (type == ObjectType.FISH) type else type.kind
    Canvas(modifier) {
        val unit = minOf(size.width, size.height) / 24
        val stroke = Stroke(1.5.dp.toPx() / unit, cap = StrokeCap.Round, join = StrokeJoin.Round)
        translate(size.width / 2 - 12 * unit, size.height / 2 - 12 * unit) {
            scale(unit, pivot = Offset.Zero) {
                when (shown) {
                    ObjectType.RING -> drawPath(ring(12f, 12f, 9f, 6.75f), color)
                    ObjectType.BALL -> drawPath(ball, color, style = stroke)
                    ObjectType.FISH -> drawPath(fish, color, style = stroke)
                    ObjectType.CLUB -> drawPath(club, color, style = stroke)
                    // the pattern's own objects: a club above a ball and a ring
                    else -> {
                        drawPath(mixed, color, style = stroke)
                        drawPath(ring(17.2f, 16.5f, 4.5f, 3.3f), color)
                    }
                }
            }
        }
    }
}

private fun circle(path: Path, x: Float, y: Float, radius: Float) =
    path.addOval(androidx.compose.ui.geometry.Rect(x - radius, y - radius, x + radius, y + radius))

/** A ring, filled between its two radii. */
private fun ring(x: Float, y: Float, outer: Float, inner: Float): Path = Path().apply {
    fillType = PathFillType.EvenOdd
    circle(this, x, y, outer)
    circle(this, x, y, inner)
}

private val ball: Path = Path().apply {
    circle(this, 12f, 12f, 9f)
    moveTo(7.5f, 4.2f)
    quadraticTo(10.8f, 6.6f, 14.5f, 9.5f)
    quadraticTo(16.6f, 14.8f, 16.5f, 19.8f)
    moveTo(4.2f, 16.5f)
    quadraticTo(9.2f, 14.5f, 14.5f, 9.5f)
    quadraticTo(17.3f, 8.1f, 19.8f, 7.5f)
}

private val fish: Path = Path().apply {
    moveTo(3f, 12f)
    cubicTo(6f, 7.5f, 12.5f, 7.5f, 16.5f, 11.2f)
    lineTo(21f, 8.5f)
    cubicTo(20f, 10.5f, 20f, 13.5f, 21f, 15.5f)
    lineTo(16.5f, 12.8f)
    cubicTo(12.5f, 16.5f, 6f, 16.5f, 3f, 12f)
    close()
    circle(this, 6.8f, 11.2f, 0.75f)
}

private fun clubOutline(path: Path, dy: Float) = path.apply {
    circle(this, 2.6f, 12f + dy, 1.3f)
    moveTo(4.4f, 11.5f + dy)
    lineTo(9.5f, 11f + dy)
    cubicTo(11.5f, 9.8f + dy, 14.5f, 9.3f + dy, 16.5f, 9.3f + dy)
    cubicTo(19.9f, 9.3f + dy, 22.4f, 10.4f + dy, 22.4f, 12f + dy)
    cubicTo(22.4f, 13.6f + dy, 19.9f, 14.7f + dy, 16.5f, 14.7f + dy)
    cubicTo(14.5f, 14.7f + dy, 11.5f, 14.2f + dy, 9.5f, 13f + dy)
    lineTo(4.4f, 12.5f + dy)
}

private val club: Path = clubOutline(Path(), 0f)

private val mixed: Path = clubOutline(Path(), -5.5f).apply {
    circle(this, 6.8f, 16.5f, 4.5f)
    moveTo(4f, 13f)
    quadraticTo(7.6f, 15.2f, 8.6f, 20.6f)
}
