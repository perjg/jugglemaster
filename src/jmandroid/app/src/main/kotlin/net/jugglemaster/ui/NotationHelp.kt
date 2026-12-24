package net.jugglemaster.ui

import androidx.annotation.StringRes
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.BoxWithConstraints
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.verticalScroll
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.filled.Close
import androidx.compose.material3.Icon
import androidx.compose.material3.IconButton
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Surface
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.platform.LocalDensity
import androidx.compose.ui.platform.testTag
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.semantics.heading
import androidx.compose.ui.semantics.semantics
import androidx.compose.ui.text.font.FontFamily
import androidx.compose.ui.unit.dp
import androidx.compose.ui.window.Dialog
import net.jugglemaster.R

@Composable
internal fun NotationHelp(close: () -> Unit) {
    Dialog(onDismissRequest = close) {
        Surface(shape = MaterialTheme.shapes.extraLarge, tonalElevation = 6.dp) {
            Column(Modifier.padding(start = 20.dp, end = 12.dp, top = 8.dp, bottom = 16.dp)) {
                Row(verticalAlignment = Alignment.CenterVertically) {
                    Text(
                        stringResource(R.string.notation_title), style = MaterialTheme.typography.titleMedium,
                        modifier = Modifier.weight(1f).semantics { heading() },
                    )
                    IconButton(onClick = close, modifier = Modifier.testTag("closeNotation")) {
                        Icon(Icons.Default.Close, stringResource(R.string.sheet_close))
                    }
                }
                Column(
                    Modifier.verticalScroll(rememberScrollState()).padding(end = 8.dp),
                    verticalArrangement = Arrangement.spacedBy(8.dp),
                ) {
                    Heading(R.string.notation_basics)
                    Example("531", R.string.notation_beats)
                    Example("0 · 2", R.string.notation_hold)
                    Example("[33]", R.string.notation_multiplex)
                    Example("(4,4)", R.string.notation_sync)
                    Example("(4x,4x)", R.string.notation_cross)
                    Heading(R.string.notation_objects)
                    Example("3b · 3c · 3r", R.string.notation_props)
                    Example("5c*2", R.string.notation_spins)
                    Example("3r!", R.string.notation_pancake)
                    Example("4B · 4BB", R.string.notation_bounce)
                    Heading(R.string.notation_passing)
                    Example("J2:966", R.string.notation_two)
                    Example("J3:8", R.string.notation_three)
                    Example("3p 3", R.string.notation_pass)
                    Example("4.5p 3 3", R.string.notation_fraction)
                    Example("<3p 3 3|3p 3 3>", R.string.notation_separate)
                }
            }
        }
    }
}

@Composable
private fun Heading(@StringRes title: Int) {
    Text(
        stringResource(title), style = MaterialTheme.typography.titleSmall,
        modifier = Modifier.padding(top = 6.dp).semantics { heading() },
    )
}

@Composable
private fun Example(example: String, @StringRes meaning: Int) {
    val text = stringResource(meaning)
    val style = MaterialTheme.typography.bodyMedium
    val code = style.copy(fontFamily = FontFamily.Monospace, color = MaterialTheme.colorScheme.primary)
    BoxWithConstraints(Modifier.fillMaxWidth().semantics(mergeDescendants = true) {}) {
        val scale = LocalDensity.current.fontScale
        if (maxWidth < 278.dp * scale) {
            Column {
                Text(example, style = code)
                Text(text, style = style)
            }
        } else {
            Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                Text(example, style = code, modifier = Modifier.width(136.dp * scale))
                Text(text, style = style)
            }
        }
    }
}
