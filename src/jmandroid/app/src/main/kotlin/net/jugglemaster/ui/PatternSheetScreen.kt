package net.jugglemaster.ui

import android.content.ClipData
import android.content.ClipboardManager
import android.content.Context
import android.content.Intent
import android.content.res.Resources
import androidx.compose.foundation.Canvas
import androidx.compose.foundation.background
import androidx.compose.foundation.horizontalScroll
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.BoxWithConstraints
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.PaddingValues
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.text.selection.SelectionContainer
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.filled.Check
import androidx.compose.material.icons.filled.ContentCopy
import androidx.compose.material.icons.filled.Print
import androidx.compose.material.icons.filled.Share
import androidx.compose.material3.Button
import androidx.compose.material3.ButtonDefaults
import androidx.compose.material3.HorizontalDivider
import androidx.compose.material3.Icon
import androidx.compose.material3.LocalContentColor
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.OutlinedButton
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.geometry.Size
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.Path
import androidx.compose.ui.graphics.drawscope.Stroke
import androidx.compose.ui.graphics.drawscope.clipRect
import androidx.compose.ui.graphics.drawscope.scale
import androidx.compose.ui.layout.Layout
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.platform.LocalDensity
import androidx.compose.ui.platform.LocalResources
import androidx.compose.ui.platform.testTag
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.semantics.clearAndSetSemantics
import androidx.compose.ui.semantics.contentDescription
import androidx.compose.ui.semantics.semantics
import androidx.compose.ui.text.AnnotatedString
import androidx.compose.ui.text.SpanStyle
import androidx.compose.ui.text.buildAnnotatedString
import androidx.compose.ui.text.drawText
import androidx.compose.ui.text.font.FontFamily
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.rememberTextMeasurer
import androidx.compose.ui.text.style.BaselineShift
import androidx.compose.ui.text.withStyle
import androidx.compose.ui.unit.Dp
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.em
import androidx.compose.ui.unit.sp
import com.google.zxing.BarcodeFormat
import com.google.zxing.EncodeHintType
import com.google.zxing.WriterException
import com.google.zxing.common.BitMatrix
import com.google.zxing.qrcode.QRCodeWriter
import com.google.zxing.qrcode.decoder.ErrorCorrectionLevel
import kotlin.math.max
import net.jugglemaster.R
import net.jugglemaster.kit.CausalLayout
import net.jugglemaster.kit.Diagram
import net.jugglemaster.kit.PatternSheet

/** The sheet's lines of text, the same on screen and on paper. */
internal class SheetText(private val resources: Resources, private val sheet: PatternSheet) {
    val passing: Boolean get() = sheet.jugglers > 1

    /** "5 objects · 2 jugglers · period 3" */
    val facts: String
        get() = buildList {
            add(
                if (sheet.objects == 1) {
                    resources.getString(R.string.sheet_objectsOne)
                } else {
                    resources.getString(R.string.sheet_objects, sheet.objects)
                },
            )
            if (passing) add(resources.getString(R.string.sheet_jugglers, sheet.jugglers))
            add(resources.getString(R.string.sheet_period, sheet.period))
        }.joinToString(" · ")

    private fun hands(first: Int): String = resources.getString(
        when (first) {
            3 -> R.string.sheet_bothHands
            2 -> R.string.sheet_leftHand
            else -> R.string.sheet_rightHand
        },
    )

    /** Who throws first: "A starts with the right hand", or for one juggler "Start with the right hand". */
    val start: String
        get() {
            if (!passing) return resources.getString(R.string.sheet_startSolo, hands(sheet.rows[0].first))
            val groups = linkedMapOf<Int, MutableList<String>>()
            sheet.rows.forEachIndexed { j, row ->
                if (row.first != 0) groups.getOrPut(row.first) { mutableListOf() } += PatternSheet.letter(j)
            }
            return groups.entries.joinToString(". ") { (first, who) ->
                if (who.size == 1) {
                    resources.getString(R.string.sheet_startsOne, who[0], hands(first))
                } else {
                    val all = resources.getString(R.string.sheet_and, who.dropLast(1).joinToString(", "), who.last())
                    resources.getString(R.string.sheet_startsMany, all, hands(first))
                }
            }
        }

    /** A juggler's start: the objects in the left and right hand. */
    fun start(row: PatternSheet.Row): String = "${row.start[0]}|${row.start[1]}"

    /** A beat's throws as pieces of text, the pass marks ("X", "||", the catcher's letter) to be lowered. */
    fun pieces(beat: List<List<PatternSheet.Throw>>): List<Pair<String, Boolean>> {
        fun one(t: PatternSheet.Throw) = buildList {
            add(t.value + (if (t.pass) "p" else "") to false)
            if (t.to.isNotEmpty() || t.mark.isNotEmpty()) add(t.to + t.mark to true)
        }
        fun hand(list: List<PatternSheet.Throw>): List<Pair<String, Boolean>> = when (list.size) {
            0 -> listOf("0" to false)
            1 -> one(list[0])
            else -> buildList {
                add("[" to false)
                list.forEachIndexed { i, t ->
                    if (i > 0) add("/" to false)
                    addAll(one(t))
                }
                add("]" to false)
            }
        }
        if (beat.size <= 1) return hand(beat.firstOrNull() ?: emptyList())
        return buildList {
            add("(" to false)
            beat.forEachIndexed { i, h ->
                if (i > 0) add("," to false)
                addAll(hand(h))
            }
            add(")" to false)
        }
    }

    /** The passers' names for a juggler's throws. */
    fun words(row: PatternSheet.Row): String =
        row.beats.joinToString("  ") { beat -> PatternSheet.text(beat) { it.word.ifEmpty { it.value } } }

    /** What the marks and words used mean, in legend order. */
    val legend: List<Pair<String, String>>
        get() = sheet.usedMarks.map {
            it to resources.getString(if (it == "X") R.string.sheet_crossing else R.string.sheet_straight)
        } + (if (passing) sheet.usedWords else emptyList()).map { it to resources.getString(wordRes(it)) }

    private fun wordRes(word: String): Int = when (word) {
        "zip" -> R.string.sheet_word_zip
        "flip" -> R.string.sheet_word_flip
        "zap" -> R.string.sheet_word_zap
        "self" -> R.string.sheet_word_self
        "single" -> R.string.sheet_word_single
        "heff" -> R.string.sheet_word_heff
        "double" -> R.string.sheet_word_double
        "trelf" -> R.string.sheet_word_trelf
        else -> R.string.sheet_word_triple
    }
}

/** The pattern's start, throws, passing names and causal diagram (web: PatternSheet.tsx). */
@Composable
fun PatternSheetContent(source: PatternSheetSource, modifier: Modifier = Modifier) {
    val sheet = source.sheet
    val resources = LocalResources.current
    val text = remember(source, resources) { SheetText(resources, sheet) }
    val mono = MaterialTheme.typography.bodySmall.copy(fontFamily = FontFamily.Monospace)
    val secondary = MaterialTheme.colorScheme.onSurfaceVariant
    val ink = LocalContentColor.current
    fun jugglerColor(juggler: Int): Color = source.jugglerColors.getOrNull(juggler)?.let(::rgbColor) ?: ink

    Column(modifier, verticalArrangement = Arrangement.spacedBy(12.dp)) {
        Column(verticalArrangement = Arrangement.spacedBy(3.dp)) {
            Text(source.name, style = MaterialTheme.typography.titleMedium, fontWeight = FontWeight.Bold)
            if (source.site != source.name) Text(source.site, style = mono)
            Text(text.facts, style = mono, color = secondary)
            Text(text.start, style = mono)
        }
        Row(Modifier.horizontalScroll(rememberScrollState())) {
            SheetGrid(columns = if (text.passing) 4 else 2) {
                if (text.passing) Text("")
                Text(stringResource(R.string.sheet_start), style = mono, color = secondary)
                Text(stringResource(R.string.sheet_throws), style = mono, color = secondary)
                if (text.passing) Text(stringResource(R.string.sheet_words), style = mono, color = secondary)
                sheet.rows.forEachIndexed { j, row ->
                    if (text.passing) {
                        Text(PatternSheet.letter(j), style = mono, fontWeight = FontWeight.Bold, color = jugglerColor(j))
                    }
                    Text(text.start(row), style = mono)
                    Text(throwsText(text, row), style = mono, softWrap = false)
                    if (text.passing) Text(text.words(row), style = MaterialTheme.typography.bodySmall, softWrap = false)
                }
            }
        }
        val legend = text.legend
        if (legend.isNotEmpty()) {
            SheetGrid(columns = 2) {
                for ((mark, meaning) in legend) {
                    Text(mark, style = mono, color = secondary)
                    Text(meaning, style = MaterialTheme.typography.bodySmall, color = secondary)
                }
            }
        }
        // narrow screens scroll the diagram rather than crowd its labels
        BoxWithConstraints {
            val width = max(maxWidth.value, SheetCausalDiagram.minWidth(source.diagram)).dp
            Row(Modifier.horizontalScroll(rememberScrollState())) {
                SheetCausalDiagram(
                    source.diagram, ink = ink, rule = secondary.copy(alpha = 0.5f), single = secondary,
                    pass = Color(0xFF0284C7), jugglers = (0 until sheet.jugglers).map(::jugglerColor), width = width,
                )
            }
        }
    }
}

/** The throws with their pass marks lowered: "4.5pₓ" */
private fun throwsText(text: SheetText, row: PatternSheet.Row): AnnotatedString = buildAnnotatedString {
    row.beats.forEachIndexed { k, beat ->
        if (k > 0) append("  ")
        for ((piece, lowered) in text.pieces(beat)) {
            if (lowered) {
                withStyle(SpanStyle(fontSize = 0.75.em, baselineShift = BaselineShift(-0.25f))) { append(piece) }
            } else {
                append(piece)
            }
        }
    }
}

/** Cells in rows of `columns`, each column as wide as its widest cell. */
@Composable
private fun SheetGrid(columns: Int, horizontalGap: Dp = 14.dp, verticalGap: Dp = 2.dp, content: @Composable () -> Unit) {
    Layout(content) { measurables, constraints ->
        val cells = measurables.map { it.measure(constraints.copy(minWidth = 0, minHeight = 0)) }
        val rows = cells.chunked(columns)
        val widths = (0 until columns).map { c -> rows.maxOfOrNull { it.getOrNull(c)?.width ?: 0 } ?: 0 }
        val heights = rows.map { row -> row.maxOf { it.height } }
        val gapX = horizontalGap.roundToPx()
        val gapY = verticalGap.roundToPx()
        val width = widths.sum() + gapX * (columns - 1)
        val height = heights.sum() + gapY * max(0, rows.size - 1)
        layout(width, height) {
            var y = 0
            rows.forEachIndexed { r, row ->
                var x = 0
                row.forEachIndexed { c, cell ->
                    cell.placeRelative(x, y + (heights[r] - cell.height))
                    x += widths[c] + gapX
                }
                y += heights[r] + gapY
            }
        }
    }
}

/** The pattern's causal diagram from its first throw, still (the strip's scrolls past "now"). */
internal object SheetCausalDiagram {
    private fun rows(diagram: Diagram): Int = diagram.jugglers + diagram.sync.count { it }

    /** Its height in points. */
    fun height(diagram: Diagram): Float = 30f + 56f * rows(diagram)

    /** Room for each beat's label, over the beats the timeline shows. */
    fun minWidth(diagram: Diagram): Float {
        val timeline = Diagram.timeline(diagram.period, 1.0)
        return (42 + 40 * (timeline.before + timeline.after)).toFloat()
    }

    /** Where the row labels end and the diagram starts, in points. */
    fun gutter(diagram: Diagram): Float = if (diagram.jugglers > 1) 26f else 14f

    /** The layout for a diagram `width` points wide, with time 0 just past the row labels. */
    fun layout(diagram: Diagram, width: Float): CausalLayout? {
        val inner = width - (gutter(diagram) + 16) - 4
        val before = Diagram.timeline(diagram.period, inner.toDouble()).before
        return diagram.causal(before, inner.toDouble(), height(diagram).toDouble())
    }

    /** Which side of its row a throw's label goes: away from the arrows between jugglers. */
    fun labelSide(diagram: Diagram, node: CausalLayout.Node): Double =
        if (diagram.jugglers > 1) (if (node.at.y < height(diagram) / 2) -1.0 else 1.0) else node.labelSide
}

@Composable
private fun SheetCausalDiagram(
    diagram: Diagram, ink: Color, rule: Color, single: Color, pass: Color, jugglers: List<Color>, width: Dp,
) {
    val measurer = rememberTextMeasurer(cacheSize = 64)
    val density = LocalDensity.current.density
    Canvas(Modifier.width(width).height(SheetCausalDiagram.height(diagram).dp).clearAndSetSemantics {}) {
        val points = Size(size.width / density, size.height / density)
        val layout = SheetCausalDiagram.layout(diagram, points.width) ?: return@Canvas
        val gutter = SheetCausalDiagram.gutter(diagram)
        val inset = gutter + 16
        fun at(x: Double, y: Double) = Offset(x.toFloat() + inset, y.toFloat())
        scale(density, pivot = Offset.Zero) {
            for (row in layout.rows) {
                val y = row.y.toFloat()
                drawLine(rule, Offset(gutter, y), Offset(points.width, y), 1f)
                var x = 3f
                if (diagram.jugglers > 1) {
                    val letter = measurer.points(PatternSheet.letter(row.juggler), 11f, jugglers.getOrElse(row.juggler) { ink })
                    drawText(letter, topLeft = Offset(x, y - letter.size.height / 2f))
                    x += 9f
                }
                row.hand?.let { hand ->
                    val label = measurer.points(if (hand == 0) "R" else "L", 11f, ink)
                    drawText(label, topLeft = Offset(x, y - label.size.height / 2f))
                }
            }
            clipRect(left = gutter, top = 0f, right = points.width, bottom = points.height) {
                for (arrow in layout.arrows) {
                    val color = if (arrow.pass) pass else single
                    val from = at(arrow.from.x, arrow.from.y)
                    val control = at(arrow.control.x, arrow.control.y)
                    val to = at(arrow.to.x, arrow.to.y)
                    val path = Path().apply {
                        moveTo(from.x, from.y)
                        quadraticTo(control.x, control.y, to.x, to.y)
                    }
                    drawPath(path, color, style = Stroke(1.5f))
                    drawPath(arrowHead(control, to), color)
                }
                for (node in layout.nodes) {
                    val point = at(node.at.x, node.at.y)
                    drawCircle(ink, 2.5f, point)
                    val label = measurer.points(node.label, 11f, ink)
                    val side = SheetCausalDiagram.labelSide(diagram, node).toFloat()
                    drawText(
                        label,
                        topLeft = Offset(point.x - label.size.width / 2f, point.y + side * 10 - label.size.height / 2f),
                    )
                }
            }
        }
    }
}

/** The link as a QR code: its dark modules, or null if the link does not fit one. */
internal fun qrCode(url: String): BitMatrix? = try {
    QRCodeWriter().encode(
        url, BarcodeFormat.QR_CODE, 0, 0,
        mapOf(EncodeHintType.ERROR_CORRECTION to ErrorCorrectionLevel.M, EncodeHintType.MARGIN to 0),
    )
} catch (_: WriterException) {
    null
}

/** QR code for `url`, black on white. */
@Composable
fun ShareQRCode(url: String, modifier: Modifier = Modifier) {
    val code = remember(url) { qrCode(url) }
    val hint = stringResource(R.string.share_scanHint)
    Canvas(modifier.background(Color.White).padding(8.dp).semantics { contentDescription = hint }.testTag("shareQR")) {
        val matrix = code ?: return@Canvas
        val module = minOf(size.width / matrix.width, size.height / matrix.height)
        for (y in 0 until matrix.height) {
            for (x in 0 until matrix.width) {
                if (matrix[x, y]) drawRect(Color.Black, Offset(x * module, y * module), Size(module + 0.5f, module + 0.5f))
            }
        }
    }
}

/** The pattern sheet with the link, QR code, copy, share and print buttons, shown from Share. */
@Composable
fun PatternSheetScreen(source: PatternSheetSource, onDismiss: () -> Unit) {
    val context = LocalContext.current
    var copied by remember(source) { mutableStateOf<Int?>(null) }
    androidx.compose.runtime.LaunchedEffect(copied) {
        if (copied != null) {
            kotlinx.coroutines.delay(1800)
            copied = null
        }
    }
    PanelSheet(stringResource(R.string.commands_share), "patternSheet", onDismiss) {
        PatternSheetContent(source, Modifier.fillMaxWidth())
        HorizontalDivider()
        Row(horizontalArrangement = Arrangement.spacedBy(12.dp), verticalAlignment = Alignment.Top) {
            ShareQRCode(source.url, Modifier.size(96.dp))
            SelectionContainer(Modifier.weight(1f)) {
                Text(
                    source.url, fontFamily = FontFamily.Monospace, fontSize = 11.sp, lineHeight = 14.sp,
                    color = MaterialTheme.colorScheme.onSurfaceVariant,
                )
            }
        }
        Row(
            Modifier.fillMaxWidth().horizontalScroll(rememberScrollState()),
            horizontalArrangement = Arrangement.spacedBy(8.dp, Alignment.End),
        ) {
            val padding = PaddingValues(horizontal = 14.dp)
            for ((id, text) in listOf(R.string.share_copyLink to source.url, R.string.share_copySite to source.notation)) {
                OutlinedButton(onClick = { copyText(context, text); copied = id }, contentPadding = padding) {
                    Icon(
                        if (copied == id) Icons.Default.Check else Icons.Default.ContentCopy, null,
                        Modifier.size(ButtonDefaults.IconSize),
                    )
                    Text(stringResource(if (copied == id) R.string.share_copied else id),
                        Modifier.padding(start = ButtonDefaults.IconSpacing))
                }
            }
            OutlinedButton(onClick = { shareLink(context, source) }, contentPadding = padding) {
                Icon(Icons.Default.Share, null, Modifier.size(ButtonDefaults.IconSize))
                Text(stringResource(R.string.share_share), Modifier.padding(start = ButtonDefaults.IconSpacing))
            }
            Button(onClick = { printSheet(context, source) }, Modifier.testTag("printPatternSheet"), contentPadding = padding) {
                Icon(Icons.Default.Print, null, Modifier.size(ButtonDefaults.IconSize))
                Text(stringResource(R.string.sheet_print), Modifier.padding(start = ButtonDefaults.IconSpacing))
            }
        }
    }
}

private fun copyText(context: Context, text: String) {
    val clipboard = context.getSystemService(ClipboardManager::class.java) ?: return
    clipboard.setPrimaryClip(ClipData.newPlainText(context.getString(R.string.title), text))
}

/** The system's share sheet with the link. */
private fun shareLink(context: Context, source: PatternSheetSource) {
    val send = Intent(Intent.ACTION_SEND).apply {
        type = "text/plain"
        putExtra(Intent.EXTRA_TEXT, source.url)
        putExtra(Intent.EXTRA_TITLE, source.name)
    }
    context.startActivity(Intent.createChooser(send, null))
}
