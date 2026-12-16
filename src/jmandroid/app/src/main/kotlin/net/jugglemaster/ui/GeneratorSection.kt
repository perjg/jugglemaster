package net.jugglemaster.ui

import androidx.compose.animation.core.animateFloatAsState
import androidx.compose.foundation.background
import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.heightIn
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.lazy.LazyListScope
import androidx.compose.foundation.lazy.itemsIndexed
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.filled.Check
import androidx.compose.material.icons.filled.ExpandMore
import androidx.compose.material.icons.filled.Star
import androidx.compose.material.icons.filled.StarBorder
import androidx.compose.material3.Icon
import androidx.compose.material3.IconButton
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.alpha
import androidx.compose.ui.draw.rotate
import androidx.compose.ui.platform.testTag
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.semantics.Role
import androidx.compose.ui.semantics.selected
import androidx.compose.ui.semantics.semantics
import androidx.compose.ui.semantics.stateDescription
import androidx.compose.ui.text.font.FontFamily
import androidx.compose.ui.unit.dp
import net.jugglemaster.R
import net.jugglemaster.engine.JugglerModel
import net.jugglemaster.kit.GeneratedPattern
import net.jugglemaster.kit.GeneratorOptions

/** Whether the generator is open, kept on the device. */
internal const val GENERATOR_OPEN_KEY = "jm_generator_open"

/**
 * The siteswap generator in the Siteswap tab: the patterns for a number of objects, a period and a highest
 * throw; choosing one juggles it, and the previous and next pattern commands then step through the list.
 */
internal fun LazyListScope.generatorSection(
    model: JugglerModel, open: Boolean, onToggle: () -> Unit, onChoose: () -> Unit,
) {
    item(key = "generator") {
        MenuSection {
            GeneratorHeader(open, onToggle)
            if (open) GeneratorChoices(model)
        }
    }
    if (!open) return
    val result = model.generated
    item(key = "generatorCount") {
        Text(
            result.countText(), style = MaterialTheme.typography.bodySmall,
            color = MaterialTheme.colorScheme.onSurfaceVariant,
            modifier = Modifier.padding(horizontal = 28.dp, vertical = 4.dp),
        )
    }
    val playing = if (model.isPlayingGenerated) model.state.pattern else null
    itemsIndexed(result.patterns, key = { _, pattern -> "generated-${pattern.site}" }) { index, pattern ->
        // the rows of one card, which the list makes as they scroll into view
        val shape = RoundedCornerShape(
            topStart = if (index == 0) 16.dp else 0.dp, topEnd = if (index == 0) 16.dp else 0.dp,
            bottomStart = if (index == result.patterns.lastIndex) 16.dp else 0.dp,
            bottomEnd = if (index == result.patterns.lastIndex) 16.dp else 0.dp,
        )
        Box(Modifier.padding(horizontal = 12.dp).background(MaterialTheme.colorScheme.surfaceContainerHigh, shape)) {
            GeneratedRow(model, pattern, pattern.site == playing, onChoose)
        }
    }
    item(key = "generatorEnd") { Box(Modifier.height(6.dp)) }
}

@Composable
private fun GeneratorHeader(open: Boolean, onToggle: () -> Unit) {
    val turn by animateFloatAsState(if (open) 180f else 0f, label = "generator")
    val state = stringResource(if (open) R.string.menu_on else R.string.menu_off)
    Row(
        Modifier.fillMaxWidth().heightIn(min = 48.dp).clickable(role = Role.Button, onClick = onToggle)
            .semantics { stateDescription = state }.padding(horizontal = 16.dp).testTag("generator"),
        verticalAlignment = Alignment.CenterVertically,
    ) {
        Text(stringResource(R.string.generator_title), Modifier.weight(1f), style = MaterialTheme.typography.bodyLarge)
        Icon(Icons.Default.ExpandMore, null, Modifier.rotate(turn))
    }
}

@Composable
private fun GeneratorChoices(model: JugglerModel) {
    val options = model.generatorOptions
    Column {
        SegmentedRow(
            stringResource(R.string.generator_kind), options.kind,
            GeneratorOptions.Kind.entries.map { it to stringResource(it.titleRes) },
            { model.generatorOptions = options.copy(kind = it) },
        )
        SegmentedRow(
            stringResource(R.string.generator_multiplex), options.multiplex,
            listOf(false to stringResource(R.string.generator_off), true to stringResource(R.string.generator_multiplexTwo)),
            { model.generatorOptions = options.copy(multiplex = it) },
        )
        SegmentedRow(
            stringResource(R.string.generator_bounce), options.effectiveBounce,
            GeneratorOptions.Bounce.entries.map { it to stringResource(it.titleRes) },
            { model.generatorOptions = options.copy(bounce = it) },
            hint = stringResource(R.string.generator_bounceHint), enabled = !options.multiplex,
        )
        StepperRow(stringResource(R.string.generator_objects), options.objects, GeneratorOptions.objectsRange) {
            model.generatorOptions = options.copy(objects = it)
        }
        StepperRow(stringResource(R.string.generator_period), options.period, GeneratorOptions.periodRange) {
            model.generatorOptions = options.copy(period = it)
        }
        StepperRow(stringResource(R.string.generator_maxThrow), options.maxThrow, GeneratorOptions.maxThrowRange) {
            model.generatorOptions = options.copy(maxThrow = it)
        }
        SwitchRow(
            stringResource(R.string.generator_prime), options.prime, { model.generatorOptions = options.copy(prime = it) },
            "generatorPrime", hint = stringResource(R.string.generator_primeHint),
        )
        SwitchRow(
            stringResource(R.string.generator_ground), options.ground,
            { model.generatorOptions = options.copy(ground = it) }, "generatorGround",
            hint = stringResource(R.string.generator_groundHint),
        )
        SwitchRow(
            stringResource(R.string.generator_no0), options.no0, { model.generatorOptions = options.copy(no0 = it) },
            "generatorNo0",
        )
        SwitchRow(
            stringResource(R.string.generator_no2), options.no2, { model.generatorOptions = options.copy(no2 = it) },
            "generatorNo2",
        )
    }
}

@Composable
private fun GeneratedRow(model: JugglerModel, pattern: GeneratedPattern, playing: Boolean, onChoose: () -> Unit) {
    val favorite = model.isFavoriteSiteswap(pattern.site)
    Row(
        Modifier.fillMaxWidth().heightIn(min = 44.dp)
            .clickable(role = Role.Button) { if (model.chooseGenerated(pattern.site)) onChoose() }
            .semantics { selected = playing }.padding(start = 12.dp, end = 4.dp),
        verticalAlignment = Alignment.CenterVertically,
    ) {
        Icon(Icons.Default.Check, null, Modifier.size(18.dp).alpha(if (playing) 1f else 0f))
        Text(pattern.site, Modifier.weight(1f).padding(start = 8.dp), fontFamily = FontFamily.Monospace)
        if (!pattern.ground) {
            Text(
                stringResource(R.string.generator_excited), style = MaterialTheme.typography.bodySmall,
                color = MaterialTheme.colorScheme.onSurfaceVariant,
            )
        }
        IconButton({ model.toggleFavoriteSiteswap(pattern.site) }, Modifier.testTag("generated-favorite-${pattern.site}")) {
            Icon(
                if (favorite) Icons.Default.Star else Icons.Default.StarBorder,
                stringResource(if (favorite) R.string.menu_unfavorite else R.string.menu_favorite),
                tint = if (favorite) FavoriteColor else MaterialTheme.colorScheme.onSurfaceVariant,
            )
        }
    }
}
