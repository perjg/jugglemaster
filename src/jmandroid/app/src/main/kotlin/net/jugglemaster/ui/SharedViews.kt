package net.jugglemaster.ui

import androidx.compose.animation.AnimatedVisibility
import androidx.compose.animation.core.tween
import androidx.compose.animation.fadeIn
import androidx.compose.animation.fadeOut
import androidx.compose.foundation.background
import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material3.Icon
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Surface
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.SideEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.vector.ImageVector
import androidx.compose.ui.platform.testTag
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.semantics.Role
import androidx.compose.ui.semantics.clearAndSetSemantics
import androidx.compose.ui.semantics.contentDescription
import androidx.compose.ui.semantics.selected
import androidx.compose.ui.semantics.semantics
import androidx.compose.ui.text.SpanStyle
import androidx.compose.ui.text.buildAnnotatedString
import androidx.compose.ui.text.font.FontFamily
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.text.withStyle
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import net.jugglemaster.R
import net.jugglemaster.engine.JugglerModel
import net.jugglemaster.engine.ObjectType
import net.jugglemaster.engine.SiteswapDisplay
import net.jugglemaster.kit.AppState
import net.jugglemaster.kit.RecentPattern
import net.jugglemaster.kit.RecentSiteswap

private val overlayShape = RoundedCornerShape(4.dp)

/**
 * The current siteswap with the throw being animated in red, and in a routine the part being juggled on a faint
 * red ground; passing patterns written per juggler get a row per juggler, labelled A, B, … in the juggler's
 * colour.
 */
@Composable
fun SiteswapOverlay(rows: List<SiteswapDisplay>, modifier: Modifier = Modifier) {
    if (rows.firstOrNull()?.site.isNullOrEmpty()) return
    Column(
        modifier.background(OverlayBackground, overlayShape).padding(horizontal = 12.dp, vertical = 4.dp)
            .clearAndSetSemantics { contentDescription = rows.joinToString("\n") { it.site } }
            .testTag("siteswapOverlay"),
    ) {
        for (row in rows) {
            val line = buildAnnotatedString {
                if (row.juggler != null) {
                    withStyle(SpanStyle(color = rgbColor(row.color ?: 0xFFFFFF), fontWeight = FontWeight.Bold)) {
                        append('A' + row.juggler)
                        append(' ')
                    }
                }
                for (piece in row.pieces) {
                    val style = SpanStyle(
                        color = if (piece.thrown) ActiveThrowColor else Color.Unspecified,
                        background = if (piece.inPart) ActiveThrowColor.copy(alpha = 0.22f) else Color.Unspecified,
                    )
                    withStyle(style) { append(piece.text) }
                }
            }
            Text(line, color = Color.White, fontFamily = FontFamily.Monospace, fontSize = 16.sp)
        }
    }
}

/** The name of a pattern just switched to, shown under the siteswap and then faded out. */
@Composable
fun PatternTitle(title: String?, modifier: Modifier = Modifier) {
    // the last title stays while it fades out
    var last by remember { mutableStateOf("") }
    SideEffect { if (title != null) last = title }
    val shown = title ?: last
    AnimatedVisibility(title != null, modifier, enter = fadeIn(tween(1000)), exit = fadeOut(tween(1000))) {
        Text(
            shown, color = Color.White, fontSize = 14.sp, maxLines = 1, overflow = TextOverflow.Ellipsis,
            modifier = Modifier.background(OverlayBackground, overlayShape).padding(horizontal = 12.dp, vertical = 3.dp)
                .testTag("patternTitle"),
        )
    }
}

/** A single icon button styled like the web overlay controls. */
@Composable
fun OverlayIconButton(icon: ImageVector, label: String, onClick: () -> Unit, modifier: Modifier = Modifier) {
    Box(
        modifier.size(40.dp).clip(overlayShape).background(OverlayBackground)
            .clickable(role = Role.Button, onClickLabel = label, onClick = onClick),
        contentAlignment = Alignment.Center,
    ) {
        Icon(icon, label, tint = Color.White, modifier = Modifier.size(22.dp))
    }
}

/**
 * The kinds of object as icons (Mixed only for JuggleSaver patterns), and under them the styles of the kinds
 * juggled (Random last), for clubs then their decorations; with stylesFirst the styles are above, so the kind
 * is chosen nearest a bar below.
 */
@Composable
fun ObjectTypePicker(model: JugglerModel, modifier: Modifier = Modifier, stylesFirst: Boolean = false) {
    // the kind chosen, or while the site's own objects are, the kinds juggled
    val kind = model.displayedObjectType.kind
    val styledKinds = if (kind == ObjectType.DEFAULT) model.juggledKinds else listOf(kind)
    Column(modifier, verticalArrangement = Arrangement.spacedBy(8.dp)) {
        if (stylesFirst) {
            styledKinds.asReversed().forEach { ObjectStyles(model, it, decorationsFirst = true) }
            ObjectKinds(model)
        } else {
            ObjectKinds(model)
            styledKinds.forEach { ObjectStyles(model, it, decorationsFirst = false) }
        }
    }
}

@Composable
private fun ObjectKinds(model: JugglerModel) {
    Row(horizontalArrangement = Arrangement.spacedBy(4.dp)) {
        for (type in model.availableObjectTypes) {
            val selected = model.displayedObjectType.kind == type
            val title = stringResource(type.kindTitleRes)
            Surface(
                onClick = { model.chooseObjectType(type) },
                shape = RoundedCornerShape(10.dp),
                color = if (selected) MaterialTheme.colorScheme.primary else MaterialTheme.colorScheme.surfaceContainerHighest,
                modifier = Modifier.weight(1f).height(48.dp).testTag("object-${type.name.lowercase()}").semantics {
                    contentDescription = title
                    this.selected = selected
                },
            ) {
                Box(contentAlignment = Alignment.Center) { ObjectIcon(type, Modifier.size(32.dp)) }
            }
        }
    }
}

@Composable
private fun ObjectStyles(model: JugglerModel, kind: ObjectType, decorationsFirst: Boolean) {
    @Composable
    fun decorations() = Choices(
        stringResource(R.string.menu_objectDecoration), AppState.Decoration.entries, model.decoration,
        { stringResource(it.titleRes) },
    ) { model.decoration = it }
    when (kind) {
        ObjectType.BALL -> Choices(
            stringResource(kind.stylesTitleRes), randomLast(AppState.BallStyle.entries), model.ballStyle,
            { stringResource(it.titleRes) },
        ) { model.ballStyle = it }
        ObjectType.CLUB -> {
            if (decorationsFirst) decorations()
            Choices(
                stringResource(kind.stylesTitleRes), randomLast(AppState.ClubStyle.entries), model.clubStyle,
                { stringResource(it.titleRes) },
            ) { model.clubStyle = it }
            if (!decorationsFirst) decorations()
        }
        ObjectType.RING -> Choices(
            stringResource(kind.stylesTitleRes), randomLast(AppState.RingStyle.entries), model.ringStyle,
            { stringResource(it.titleRes) },
        ) { model.ringStyle = it }
        else -> Unit
    }
}

/** A kind's styles with Random, the first, moved last. */
private fun <T> randomLast(styles: List<T>): List<T> = styles.drop(1) + styles.take(1)

@Composable
private fun <T> Choices(title: String, items: List<T>, chosen: T, name: @Composable (T) -> String, choose: (T) -> Unit) {
    Column(verticalArrangement = Arrangement.spacedBy(4.dp)) {
        ChoiceLabel(title)
        ChoiceGrid(items.size, columns = 3) { index, modifier ->
            val item = items[index]
            ChoiceButton(name(item), { choose(item) }, modifier, selected = item == chosen)
        }
    }
}

/** Title and style of a recent siteswap. */
@Composable
fun RecentSiteswapLabel(item: RecentSiteswap, modifier: Modifier = Modifier) {
    Row(modifier, verticalAlignment = Alignment.CenterVertically) {
        Text(
            item.site, fontFamily = FontFamily.Monospace, maxLines = 1, overflow = TextOverflow.Ellipsis,
            modifier = Modifier.weight(1f),
        )
        Text(
            item.style, style = MaterialTheme.typography.bodySmall, color = MaterialTheme.colorScheme.onSurfaceVariant,
            modifier = Modifier.padding(start = 8.dp),
        )
    }
}

/** Title and category of a recent library pattern. */
@Composable
fun RecentPatternLabel(item: RecentPattern, category: String, modifier: Modifier = Modifier) {
    // a long site, or one that places its throws, is left out
    val placed = "@(" in item.data || ">(" in item.data
    val shownSite = if (item.name == item.data || item.data.length > 24 || placed) null else item.data
    Column(modifier) {
        Text(
            if (shownSite != null) "${item.name} ($shownSite)" else item.name, maxLines = 1,
            overflow = TextOverflow.Ellipsis,
        )
        Text(
            category, style = MaterialTheme.typography.bodySmall, color = MaterialTheme.colorScheme.onSurfaceVariant,
            maxLines = 1, overflow = TextOverflow.Ellipsis,
        )
    }
}

/** Seconds per Randomize pattern. */
@Composable
fun RandomizeIntervalRow(model: JugglerModel) {
    val range = net.jugglemaster.kit.PatternShuffler.intervalRange
    val step = net.jugglemaster.kit.PatternShuffler.intervalStep
    SliderRow(
        stringResource(R.string.menu_randomizeInterval), "${model.randomizeInterval} s",
        model.randomizeInterval.toFloat(), range.first.toFloat()..range.last.toFloat(),
        steps = (range.last - range.first) / step - 1,
        onChange = { model.randomizeInterval = Math.round(it / step) * step },
        tag = "randomizeInterval", hint = stringResource(R.string.menu_randomizeIntervalHint),
    )
}

/** How far apart the jugglers being fed stand. */
@Composable
fun FeedWidthRow(model: JugglerModel) {
    SliderRow(
        stringResource(R.string.menu_feedWidth), model.feedWidthTitle(model.feedWidth), model.feedWidth.toFloat(),
        0f..AppState.widestFeed.toFloat(), steps = AppState.widestFeed - 1,
        onChange = { model.feedWidth = Math.round(it) }, tag = "feedWidth",
    )
}
