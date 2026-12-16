package net.jugglemaster.ui

import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.ColumnScope
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.defaultMinSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.foundation.text.selection.SelectionContainer
import androidx.compose.foundation.verticalScroll
import androidx.compose.material3.ExperimentalMaterial3Api
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.ModalBottomSheet
import androidx.compose.material3.Text
import androidx.compose.material3.SheetValue
import androidx.compose.material3.rememberBottomSheetState
import androidx.compose.runtime.Composable
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.platform.testTag
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.semantics.heading
import androidx.compose.ui.semantics.semantics
import androidx.compose.ui.text.font.FontFamily
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.unit.dp
import java.text.DecimalFormat
import net.jugglemaster.R
import net.jugglemaster.engine.Command
import net.jugglemaster.engine.EngineType
import net.jugglemaster.engine.PatternInfo

/** A panel over the juggler: a bottom sheet with a title, closed by dragging it down or going back. */
@OptIn(ExperimentalMaterial3Api::class)
@Composable
fun PanelSheet(title: String, tag: String, onDismiss: () -> Unit, content: @Composable ColumnScope.() -> Unit) {
    val state = rememberBottomSheetState(SheetValue.Hidden, setOf(SheetValue.Hidden, SheetValue.Expanded))
    ModalBottomSheet(onDismiss, sheetState = state) {
        Column(
            Modifier.fillMaxWidth().verticalScroll(rememberScrollState()).padding(horizontal = 20.dp)
                .padding(bottom = 24.dp).testTag(tag),
            verticalArrangement = Arrangement.spacedBy(12.dp),
        ) {
            Text(title, style = MaterialTheme.typography.titleLarge, modifier = Modifier.semantics { heading() })
            content()
        }
    }
}

/** One labelled value of the pattern info; a site or style data is shown in a fixed-width font. */
private class InfoItem(val label: String, val text: String, val isCode: Boolean = false)

/**
 * The details of the pattern being juggled: its site as written and as juggled, and its style (web:
 * PatternInfo.tsx). The shown and juggled sites are listed only where they differ from the site.
 */
@Composable
fun PatternInfoSheet(info: PatternInfo, onDismiss: () -> Unit) {
    val number = DecimalFormat("0.###")
    val items = buildList {
        info.category?.let { add(InfoItem(stringResource(R.string.info_category), it)) }
        if (info.credits.isNotEmpty()) {
            add(InfoItem(stringResource(R.string.info_credits), info.credits.joinToString(", ")))
        }
        val engine = if (info.engine == EngineType.JUGGLE_SAVER) "JuggleSaver" else "JuggleMaster"
        add(InfoItem(stringResource(R.string.info_engine), engine))
        if (info.objects > 0) add(InfoItem(stringResource(R.string.info_objects), info.objects.toString()))
        add(InfoItem(stringResource(R.string.info_jugglers), info.jugglers.toString()))
        info.ratios?.let { (hr, dr) ->
            add(InfoItem(stringResource(R.string.info_ratios), "${number.format(hr)} / ${number.format(dr)}"))
        }
        add(InfoItem(stringResource(R.string.info_site), info.site, isCode = true))
        if (info.shownSite != info.site) {
            add(InfoItem(stringResource(R.string.info_shownSite), info.shownSite, isCode = true))
        }
        if (info.juggledSite != info.site && info.juggledSite != info.shownSite) {
            add(InfoItem(stringResource(R.string.info_juggledSite), info.juggledSite, isCode = true))
        }
        add(InfoItem(stringResource(R.string.info_style), info.style))
        if (info.styleRows.isNotEmpty()) {
            add(InfoItem(stringResource(R.string.info_styleData), info.styleRows.joinToString("\n"), isCode = true))
        }
    }
    PanelSheet(stringResource(R.string.info_title), "patternInfo", onDismiss) {
        Text(info.name, style = MaterialTheme.typography.titleMedium)
        for (item in items) {
            Column(Modifier.semantics(mergeDescendants = true) {}, verticalArrangement = Arrangement.spacedBy(2.dp)) {
                Text(
                    item.label, style = MaterialTheme.typography.labelMedium,
                    color = MaterialTheme.colorScheme.onSurfaceVariant,
                )
                if (item.isCode) {
                    SelectionContainer {
                        Text(
                            item.text, fontFamily = FontFamily.Monospace, style = MaterialTheme.typography.bodySmall,
                            modifier = Modifier.fillMaxWidth()
                                .background(MaterialTheme.colorScheme.surfaceContainerHighest, RoundedCornerShape(6.dp))
                                .padding(horizontal = 8.dp, vertical = 4.dp),
                        )
                    }
                } else {
                    Text(item.text)
                }
            }
        }
    }
}

/** Every command and its key, from the command table, in its groups (web: HelpOverlay.tsx). */
@Composable
fun HelpSheet(onDismiss: () -> Unit) {
    PanelSheet(stringResource(R.string.commands_help), "help", onDismiss) {
        for (group in Command.Group.ordered) {
            Column {
                Text(
                    stringResource(group.titleRes), style = MaterialTheme.typography.labelLarge,
                    color = MaterialTheme.colorScheme.primary,
                    modifier = Modifier.padding(bottom = 4.dp).semantics { heading() },
                )
                for (command in Command.available.filter { it.group == group }) {
                    Row(
                        Modifier.fillMaxWidth().padding(vertical = 6.dp).semantics(mergeDescendants = true) {},
                        verticalAlignment = Alignment.CenterVertically,
                    ) {
                        Text(stringResource(command.titleRes), Modifier.weight(1f))
                        KeyCap(command.keyLabel())
                    }
                }
            }
        }
    }
}

/** A key as printed on the keyboard. */
@Composable
private fun KeyCap(label: String) {
    val shape = RoundedCornerShape(4.dp)
    Text(
        label, fontFamily = FontFamily.Monospace, fontWeight = FontWeight.Medium, textAlign = TextAlign.Center,
        style = MaterialTheme.typography.bodySmall,
        modifier = Modifier.defaultMinSize(minWidth = 30.dp)
            .background(MaterialTheme.colorScheme.surfaceContainerHighest, shape)
            .border(1.dp, MaterialTheme.colorScheme.outlineVariant, shape)
            .padding(horizontal = 6.dp, vertical = 2.dp),
    )
}
