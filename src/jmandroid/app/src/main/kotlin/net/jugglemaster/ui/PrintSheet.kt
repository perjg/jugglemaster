package net.jugglemaster.ui

import android.annotation.SuppressLint
import android.app.Activity
import android.content.Context
import android.content.ContextWrapper
import android.print.PrintAttributes
import android.print.PrintManager
import android.webkit.WebView
import android.webkit.WebViewClient
import androidx.core.text.htmlEncode
import kotlin.math.atan2
import kotlin.math.cos
import kotlin.math.sin
import net.jugglemaster.R
import net.jugglemaster.kit.PatternSheet

/** The activity a context belongs to, which printing needs. */
internal tailrec fun Context.findActivity(): Activity? = when (this) {
    is Activity -> this
    is ContextWrapper -> baseContext.findActivity()
    else -> null
}

// The page being laid out, which nothing else refers to; made with the application's context, and let go once it is
@SuppressLint("StaticFieldLeak")
private var printing: WebView? = null

/** Opens the system print dialog for the sheet, laid out for paper: black on white, with the QR code and link. */
internal fun printSheet(context: Context, source: PatternSheetSource) {
    val activity = context.findActivity() ?: return
    val manager = activity.getSystemService(PrintManager::class.java) ?: return
    val page = WebView(activity.applicationContext)
    page.webViewClient = object : WebViewClient() {
        override fun onPageFinished(view: WebView, url: String?) {
            manager.print(source.name, view.createPrintDocumentAdapter(source.name), PrintAttributes.Builder().build())
            printing = null
        }
    }
    printing = page
    page.loadDataWithBaseURL(null, patternSheetHtml(activity, source), "text/html", "UTF-8", null)
}

private fun html(text: String): String = text.htmlEncode()

private fun number(value: Double): String = "%.2f".format(java.util.Locale.ROOT, value)

/** The printed sheet as a page of HTML (web: PatternSheet.tsx's print layout). */
internal fun patternSheetHtml(context: Context, source: PatternSheetSource): String {
    val sheet = source.sheet
    val text = SheetText(context.resources, sheet)
    val page = StringBuilder()
    page.append(
        """<!DOCTYPE html><html><head><meta charset="utf-8"><style>
        @page { margin: 14mm; }
        body { font: 11pt sans-serif; color: #000; }
        .mono, td, th { font-family: monospace; }
        h1 { font-size: 18pt; margin: 0 0 3pt; }
        .head { display: flex; gap: 16pt; align-items: flex-start; }
        .head > div:first-child { flex: 1; }
        .qr { text-align: center; font-size: 8pt; color: #555; width: 96pt; }
        .dim { color: #555; }
        table { border-collapse: collapse; margin: 10pt 0; }
        td, th { text-align: left; padding: 1pt 14pt 1pt 0; font-weight: normal; vertical-align: baseline; }
        th { color: #555; }
        sub { font-size: 75%; }
        .words { font-family: sans-serif; }
        .link { font: 8pt monospace; color: #555; word-break: break-all; margin-top: 10pt; }
        svg text { font: 11px monospace; }
        </style></head><body>""",
    )
    page.append("<div class=\"head\"><div><h1>").append(html(source.name)).append("</h1>")
    if (source.site != source.name) page.append("<div class=\"mono\">").append(html(source.site)).append("</div>")
    page.append("<div class=\"mono dim\">").append(html(text.facts)).append("</div>")
    page.append("<div class=\"mono\">").append(html(text.start)).append("</div></div>")
    qrSvg(source.url)?.let { qr ->
        page.append("<div class=\"qr\">").append(qr).append("<div>")
            .append(html(context.getString(R.string.share_scanHint))).append("</div></div>")
    }
    page.append("</div><table><tr>")
    if (text.passing) page.append("<th></th>")
    page.append("<th>").append(html(context.getString(R.string.sheet_start))).append("</th>")
    page.append("<th>").append(html(context.getString(R.string.sheet_throws))).append("</th>")
    if (text.passing) page.append("<th>").append(html(context.getString(R.string.sheet_words))).append("</th>")
    page.append("</tr>")
    sheet.rows.forEachIndexed { j, row ->
        page.append("<tr>")
        if (text.passing) page.append("<td><b>").append(PatternSheet.letter(j)).append("</b></td>")
        page.append("<td>").append(html(text.start(row))).append("</td><td>")
        row.beats.forEachIndexed { k, beat ->
            if (k > 0) page.append("&nbsp;&nbsp;")
            for ((piece, lowered) in text.pieces(beat)) {
                if (lowered) page.append("<sub>").append(html(piece)).append("</sub>") else page.append(html(piece))
            }
        }
        page.append("</td>")
        if (text.passing) page.append("<td class=\"words\">").append(html(text.words(row))).append("</td>")
        page.append("</tr>")
    }
    page.append("</table>")
    val legend = text.legend
    if (legend.isNotEmpty()) {
        page.append("<table class=\"dim\">")
        for ((mark, meaning) in legend) {
            page.append("<tr><td>").append(html(mark)).append("</td><td class=\"words\">").append(html(meaning))
                .append("</td></tr>")
        }
        page.append("</table>")
    }
    page.append(diagramSvg(source))
    page.append("<div class=\"link\">").append(html(source.url)).append("</div></body></html>")
    return page.toString()
}

/** The link's QR code as an SVG image. */
private fun qrSvg(url: String): String? {
    val matrix = qrCode(url) ?: return null
    val svg = StringBuilder("<svg viewBox=\"0 0 ${matrix.width} ${matrix.height}\" width=\"96pt\" height=\"96pt\">")
    for (y in 0 until matrix.height) {
        for (x in 0 until matrix.width) {
            if (matrix[x, y]) svg.append("<rect x=\"$x\" y=\"$y\" width=\"1.02\" height=\"1.02\"/>")
        }
    }
    return svg.append("</svg>").toString()
}

/** The causal diagram as an SVG image, as wide as the page. */
private fun diagramSvg(source: PatternSheetSource): String {
    val diagram = source.diagram
    val width = maxOf(515f, SheetCausalDiagram.minWidth(diagram))
    val height = SheetCausalDiagram.height(diagram)
    val layout = SheetCausalDiagram.layout(diagram, width) ?: return ""
    val gutter = SheetCausalDiagram.gutter(diagram)
    val inset = gutter + 16
    val svg = StringBuilder(
        "<svg viewBox=\"0 0 ${number(width.toDouble())} ${number(height.toDouble())}\" width=\"100%\">" +
            "<defs><clipPath id=\"rows\"><rect x=\"$gutter\" y=\"0\" width=\"${width - gutter}\" height=\"$height\"/>" +
            "</clipPath></defs>",
    )
    for (row in layout.rows) {
        val y = number(row.y)
        svg.append("<line x1=\"$gutter\" y1=\"$y\" x2=\"$width\" y2=\"$y\" stroke=\"#999\"/>")
        var x = 3f
        if (diagram.jugglers > 1) {
            svg.append("<text x=\"$x\" y=\"$y\" dominant-baseline=\"central\">${PatternSheet.letter(row.juggler)}</text>")
            x += 9f
        }
        row.hand?.let { svg.append("<text x=\"$x\" y=\"$y\" dominant-baseline=\"central\">${if (it == 0) "R" else "L"}</text>") }
    }
    svg.append("<g clip-path=\"url(#rows)\">")
    for (arrow in layout.arrows) {
        val color = if (arrow.pass) "#0369A1" else "#555"
        val (fx, fy) = arrow.from.x + inset to arrow.from.y
        val (cx, cy) = arrow.control.x + inset to arrow.control.y
        val (tx, ty) = arrow.to.x + inset to arrow.to.y
        svg.append(
            "<path d=\"M${number(fx)},${number(fy)} Q${number(cx)},${number(cy)} ${number(tx)},${number(ty)}\" " +
                "fill=\"none\" stroke=\"$color\" stroke-width=\"1.5\"/>",
        )
        val angle = atan2(ty - cy, tx - cx)
        val (px, py) = tx - 4 * cos(angle) to ty - 4 * sin(angle)
        val head = listOf(-0.4, 0.4).joinToString(" ") { side ->
            "${number(px - 7 * cos(angle + side))},${number(py - 7 * sin(angle + side))}"
        }
        svg.append("<polygon points=\"${number(px)},${number(py)} $head\" fill=\"$color\"/>")
    }
    for (node in layout.nodes) {
        val x = number(node.at.x + inset)
        svg.append("<circle cx=\"$x\" cy=\"${number(node.at.y)}\" r=\"2.5\"/>")
        val y = number(node.at.y + SheetCausalDiagram.labelSide(diagram, node) * 10)
        svg.append("<text x=\"$x\" y=\"$y\" text-anchor=\"middle\" dominant-baseline=\"central\">${html(node.label)}</text>")
    }
    return svg.append("</g></svg>").toString()
}
