package net.jugglemaster.ui

import androidx.compose.foundation.BorderStroke
import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.ColumnScope
import androidx.compose.foundation.layout.PaddingValues
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.RowScope
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.defaultMinSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.heightIn
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.layout.widthIn
import androidx.compose.foundation.selection.toggleable
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.filled.Add
import androidx.compose.material.icons.filled.ArrowDropDown
import androidx.compose.material.icons.filled.Check
import androidx.compose.material.icons.filled.Remove
import androidx.compose.material3.Button
import androidx.compose.material3.ButtonDefaults
import androidx.compose.material3.DropdownMenu
import androidx.compose.material3.DropdownMenuItem
import androidx.compose.material3.ExperimentalMaterial3Api
import androidx.compose.material3.FilledTonalIconButton
import androidx.compose.material3.HorizontalDivider
import androidx.compose.material3.Icon
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.OutlinedButton
import androidx.compose.material3.SegmentedButton
import androidx.compose.material3.SegmentedButtonDefaults
import androidx.compose.material3.SingleChoiceSegmentedButtonRow
import androidx.compose.material3.Slider
import androidx.compose.material3.Surface
import androidx.compose.material3.Switch
import androidx.compose.material3.Text
import androidx.compose.material3.rememberSliderState
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.graphics.vector.ImageVector
import androidx.compose.ui.platform.testTag
import androidx.compose.ui.semantics.Role
import androidx.compose.ui.semantics.contentDescription
import androidx.compose.ui.semantics.selected
import androidx.compose.ui.semantics.semantics
import androidx.compose.ui.semantics.stateDescription
import androidx.compose.ui.text.font.FontFamily
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.unit.dp

private val rowPadding = PaddingValues(horizontal = 16.dp, vertical = 8.dp)

/** A group of the menu's rows on a card, under an optional title (web: a menu section). */
@Composable
fun MenuSection(modifier: Modifier = Modifier, title: String? = null, content: @Composable ColumnScope.() -> Unit) {
    Column(modifier.fillMaxWidth().padding(horizontal = 12.dp, vertical = 6.dp)) {
        if (title != null) {
            Text(
                title, style = MaterialTheme.typography.labelLarge, color = MaterialTheme.colorScheme.primary,
                modifier = Modifier.padding(start = 12.dp, bottom = 6.dp, top = 4.dp),
            )
        }
        Surface(
            shape = RoundedCornerShape(16.dp), color = MaterialTheme.colorScheme.surfaceContainerHigh,
            modifier = Modifier.fillMaxWidth(),
        ) {
            Column(Modifier.padding(vertical = 4.dp), content = content)
        }
    }
}

/** A row of a section with anything in it. */
@Composable
fun MenuRow(modifier: Modifier = Modifier, content: @Composable RowScope.() -> Unit) {
    Row(
        modifier.fillMaxWidth().heightIn(min = 48.dp).padding(rowPadding),
        verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(12.dp),
        content = content,
    )
}

/** The hint under a row's label: what the web app shows in its tooltip. */
@Composable
private fun RowLabel(label: String, hint: String?, modifier: Modifier = Modifier) {
    Column(modifier) {
        Text(label, style = MaterialTheme.typography.bodyLarge)
        if (hint != null) {
            Text(
                hint, style = MaterialTheme.typography.bodySmall, color = MaterialTheme.colorScheme.onSurfaceVariant,
            )
        }
    }
}

/** A switch with its label, and the value it stands for ("3D") beside it. */
@Composable
fun SwitchRow(
    label: String, checked: Boolean, onChange: (Boolean) -> Unit, tag: String, modifier: Modifier = Modifier,
    value: String? = null, hint: String? = null, enabled: Boolean = true,
) {
    Row(
        modifier.fillMaxWidth().heightIn(min = 48.dp)
            .toggleable(checked, enabled = enabled, role = Role.Switch, onValueChange = onChange)
            .semantics { if (value != null) stateDescription = value }
            .padding(rowPadding).testTag(tag),
        verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(12.dp),
    ) {
        RowLabel(label, hint, Modifier.weight(1f))
        if (value != null) {
            Text(value, color = MaterialTheme.colorScheme.onSurfaceVariant, style = MaterialTheme.typography.bodyMedium)
        }
        Switch(checked, onCheckedChange = null, enabled = enabled)
    }
}

/** One choice of a drop-down: its value and title, under a group header when it starts a group. */
data class DropdownChoice<T>(val value: T, val title: String, val group: String? = null)

/** A setting with a few values: its label and the value chosen, which opens a menu of the choices. */
@Composable
fun <T> DropdownRow(
    label: String, selected: T, choices: List<DropdownChoice<T>>, onSelect: (T) -> Unit, tag: String,
    modifier: Modifier = Modifier, hint: String? = null, placeholder: String = "",
) {
    var open by remember { mutableStateOf(false) }
    val title = choices.firstOrNull { it.value == selected }?.title ?: placeholder
    Row(
        modifier.fillMaxWidth().heightIn(min = 48.dp)
            .clickable(role = Role.DropdownList) { open = true }
            .semantics { stateDescription = title }
            .padding(rowPadding).testTag(tag),
        verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(12.dp),
    ) {
        RowLabel(label, hint, Modifier.weight(1f))
        Box(Modifier.widthIn(max = 210.dp), contentAlignment = Alignment.CenterEnd) {
            Row(verticalAlignment = Alignment.CenterVertically) {
                Text(
                    title, color = MaterialTheme.colorScheme.onSurfaceVariant, maxLines = 1,
                    overflow = TextOverflow.Ellipsis, style = MaterialTheme.typography.bodyMedium,
                    modifier = Modifier.weight(1f, fill = false),
                )
                Icon(Icons.Default.ArrowDropDown, null, tint = MaterialTheme.colorScheme.onSurfaceVariant)
            }
            DropdownMenu(open, onDismissRequest = { open = false }) {
                choices.forEachIndexed { index, choice ->
                    if (choice.group != null && choice.group != choices.getOrNull(index - 1)?.group) {
                        if (index > 0) HorizontalDivider()
                        Text(
                            choice.group, style = MaterialTheme.typography.labelMedium,
                            color = MaterialTheme.colorScheme.primary,
                            modifier = Modifier.padding(horizontal = 12.dp, vertical = 8.dp),
                        )
                    }
                    DropdownMenuItem(
                        text = { Text(choice.title) },
                        onClick = {
                            open = false
                            onSelect(choice.value)
                        },
                        trailingIcon = if (choice.value == selected) {
                            { Icon(Icons.Default.Check, null) }
                        } else {
                            null
                        },
                        modifier = Modifier.semantics { this.selected = choice.value == selected },
                    )
                }
            }
        }
    }
}

/** A slider under its label and value. */
@Composable
fun SliderRow(
    label: String, valueText: String, value: Float, range: ClosedFloatingPointRange<Float>, steps: Int,
    onChange: (Float) -> Unit, tag: String, modifier: Modifier = Modifier, hint: String? = null,
    onFinished: () -> Unit = {},
) {
    Column(modifier.fillMaxWidth().padding(start = 16.dp, end = 16.dp, top = 8.dp)) {
        Row(verticalAlignment = Alignment.CenterVertically) {
            RowLabel(label, hint, Modifier.weight(1f))
            Text(
                valueText, color = MaterialTheme.colorScheme.onSurfaceVariant, fontFamily = FontFamily.Monospace,
                style = MaterialTheme.typography.bodyMedium,
            )
        }
        ValueSlider(
            value, range, steps, onChange,
            Modifier.testTag(tag).semantics {
                contentDescription = label
                stateDescription = valueText
            },
            onFinished,
        )
    }
}

/** A slider that shows `value`, which `onChange` is to change. */
@OptIn(ExperimentalMaterial3Api::class)
@Composable
fun ValueSlider(
    value: Float, range: ClosedFloatingPointRange<Float>, steps: Int, onChange: (Float) -> Unit,
    modifier: Modifier = Modifier, onFinished: () -> Unit = {},
) {
    val state = rememberSliderState(value, steps, range)
    LaunchedEffect(value) { if (state.value != value) state.value = value }
    Slider(
        state,
        onValueChange = {
            state.value = it
            onChange(it)
        },
        modifier = modifier, onValueChangeFinished = onFinished,
    )
}

/** A whole number with buttons to take one off or add one. */
@Composable
fun StepperRow(label: String, value: Int, range: IntRange, modifier: Modifier = Modifier, onChange: (Int) -> Unit) {
    MenuRow(modifier) {
        Text(label, Modifier.weight(1f), style = MaterialTheme.typography.bodyLarge)
        FilledTonalIconButton({ onChange(value - 1) }, Modifier.size(36.dp), enabled = value > range.first) {
            Icon(Icons.Default.Remove, "$label −")
        }
        Text(
            value.toString(), fontFamily = FontFamily.Monospace, style = MaterialTheme.typography.bodyLarge,
            modifier = Modifier.defaultMinSize(minWidth = 24.dp).semantics { contentDescription = "$label $value" },
        )
        FilledTonalIconButton({ onChange(value + 1) }, Modifier.size(36.dp), enabled = value < range.last) {
            Icon(Icons.Default.Add, "$label +")
        }
    }
}

/** One of a few values as a segmented button, under its label. */
@Composable
fun <T> SegmentedRow(
    label: String, selected: T, choices: List<Pair<T, String>>, onSelect: (T) -> Unit, modifier: Modifier = Modifier,
    hint: String? = null, enabled: Boolean = true,
) {
    Column(modifier.fillMaxWidth().padding(rowPadding), verticalArrangement = Arrangement.spacedBy(4.dp)) {
        RowLabel(label, hint)
        SingleChoiceSegmentedButtonRow(Modifier.fillMaxWidth()) {
            choices.forEachIndexed { index, (value, title) ->
                SegmentedButton(
                    selected = value == selected, onClick = { onSelect(value) }, enabled = enabled,
                    shape = SegmentedButtonDefaults.itemShape(index, choices.size), icon = {},
                ) {
                    Text(title, maxLines = 1, overflow = TextOverflow.Ellipsis)
                }
            }
        }
    }
}

/** One of a row of choices: filled when selected, outlined otherwise (the web's popover buttons). */
@Composable
fun ChoiceButton(
    title: String, onClick: () -> Unit, modifier: Modifier = Modifier, selected: Boolean = false,
    enabled: Boolean = true, icon: ImageVector? = null,
) {
    val padding = PaddingValues(horizontal = 8.dp, vertical = 6.dp)
    val shape = RoundedCornerShape(10.dp)
    val semantics = Modifier.semantics { this.selected = selected }
    val content: @Composable RowScope.() -> Unit = {
        if (icon != null) {
            Icon(icon, title, Modifier.size(20.dp))
        } else {
            Text(title, maxLines = 1, overflow = TextOverflow.Ellipsis, style = MaterialTheme.typography.labelLarge)
        }
    }
    if (selected) {
        Button(onClick, modifier.heightIn(min = 40.dp).then(semantics), enabled, shape, contentPadding = padding, content = content)
    } else {
        OutlinedButton(
            onClick, modifier.heightIn(min = 40.dp).then(semantics), enabled, shape,
            border = BorderStroke(1.dp, MaterialTheme.colorScheme.outlineVariant),
            colors = ButtonDefaults.outlinedButtonColors(contentColor = MaterialTheme.colorScheme.onSurface),
            contentPadding = padding, content = content,
        )
    }
}

/** A small heading over a group of choices. */
@Composable
fun ChoiceLabel(text: String, modifier: Modifier = Modifier) {
    Text(
        text, modifier, style = MaterialTheme.typography.labelMedium, color = MaterialTheme.colorScheme.onSurfaceVariant,
    )
}

/** Choices in rows of `columns`, each as wide as the others. */
@Composable
fun ChoiceGrid(count: Int, columns: Int, modifier: Modifier = Modifier, item: @Composable (Int, Modifier) -> Unit) {
    Column(modifier, verticalArrangement = Arrangement.spacedBy(4.dp)) {
        for (start in 0 until count step columns) {
            Row(horizontalArrangement = Arrangement.spacedBy(4.dp)) {
                for (index in start until start + columns) {
                    if (index < count) item(index, Modifier.weight(1f)) else Spacer(Modifier.weight(1f))
                }
            }
        }
    }
}
