package net.jugglemaster.ui

import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.PaddingValues
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.heightIn
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.lazy.LazyColumn
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.foundation.text.KeyboardActions
import androidx.compose.foundation.text.KeyboardOptions
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.automirrored.filled.HelpOutline
import androidx.compose.material.icons.filled.Check
import androidx.compose.material.icons.filled.Close
import androidx.compose.material.icons.filled.Search
import androidx.compose.material.icons.filled.Star
import androidx.compose.material.icons.filled.StarBorder
import androidx.compose.material.icons.outlined.Info
import androidx.compose.material.icons.outlined.Settings
import androidx.compose.material3.Icon
import androidx.compose.material3.IconButton
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.OutlinedTextField
import androidx.compose.material3.OutlinedTextFieldDefaults
import androidx.compose.material3.PrimaryTabRow
import androidx.compose.material3.Surface
import androidx.compose.material3.Tab
import androidx.compose.material3.Text
import androidx.compose.material3.TextButton
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.saveable.rememberSaveable
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.focus.FocusRequester
import androidx.compose.ui.focus.focusRequester
import androidx.compose.ui.focus.onFocusChanged
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.platform.LocalFocusManager
import androidx.compose.ui.platform.testTag
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.semantics.Role
import androidx.compose.ui.semantics.contentDescription
import androidx.compose.ui.semantics.selected
import androidx.compose.ui.semantics.semantics
import androidx.compose.ui.text.TextRange
import androidx.compose.ui.text.font.FontFamily
import androidx.compose.ui.text.input.ImeAction
import androidx.compose.ui.text.input.KeyboardCapitalization
import androidx.compose.ui.text.input.KeyboardType
import androidx.compose.ui.text.input.TextFieldValue
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.unit.dp
import kotlin.math.roundToInt
import kotlinx.coroutines.delay
import net.jugglemaster.R
import net.jugglemaster.engine.EngineType
import net.jugglemaster.engine.JugglerModel
import net.jugglemaster.engine.RenderMode
import net.jugglemaster.engine.SpeedMultiple
import net.jugglemaster.kit.AppState
import net.jugglemaster.kit.DiagramColoring
import net.jugglemaster.kit.DiagramSide
import net.jugglemaster.kit.KeyValueStore
import net.jugglemaster.kit.Pattern
import net.jugglemaster.kit.PatternLibrary

private enum class MenuTab { SITESWAP, PATTERN, SETTINGS, ABOUT }

private const val MAX_SEARCH_RESULTS = 50

/**
 * The web app's menu: siteswap entry or pattern library with mode, objects and recents, all the settings, or
 * About. Shown in a bottom sheet in portrait and as a side panel in landscape.
 *
 * `onPatternChosen` is called after a pattern was picked, so the menu can get out of the way, and `onTyping`
 * when one of its text fields takes the focus, so it can make room for the keyboard.
 */
@Composable
fun MenuView(
    model: JugglerModel, panels: AppPanels, store: KeyValueStore, modifier: Modifier = Modifier,
    contentPadding: PaddingValues = PaddingValues(),
    onPatternChosen: () -> Unit = {}, onTyping: () -> Unit = {},
) {
    var tab by rememberSaveable {
        mutableStateOf(if (model.state.fromLibrary) MenuTab.PATTERN else MenuTab.SITESWAP)
    }
    var siteswap by rememberSaveable(stateSaver = TextFieldValue.Saver) { mutableStateOf(TextFieldValue()) }
    var query by rememberSaveable { mutableStateOf("") }
    var generatorOpen by remember { mutableStateOf(store.string(GENERATOR_OPEN_KEY) == "1") }
    val siteswapFocus = remember { FocusRequester() }
    val searchFocus = remember { FocusRequester() }

    val request = panels.menuRequest
    LaunchedEffect(request) {
        if (request == null) return@LaunchedEffect
        if (request.field == AppPanels.MenuField.SETTINGS) {
            tab = MenuTab.SETTINGS
            panels.menuRequestHandled()
            return@LaunchedEffect
        }
        tab = if (request.field == AppPanels.MenuField.SITESWAP) MenuTab.SITESWAP else MenuTab.PATTERN
        // the tab's field is there once it has been drawn
        delay(150)
        try {
            (if (request.field == AppPanels.MenuField.SITESWAP) siteswapFocus else searchFocus).requestFocus()
        } catch (_: IllegalStateException) {
            // the field is not on screen: the menu was closed again
        }
        panels.menuRequestHandled()
    }

    Column(modifier) {
        PrimaryTabRow(tab.ordinal, containerColor = Color.Transparent, modifier = Modifier.testTag("menuTab")) {
            Tab(tab == MenuTab.SITESWAP, { tab = MenuTab.SITESWAP }, text = { Text(stringResource(R.string.menu_tabSite)) })
            Tab(tab == MenuTab.PATTERN, { tab = MenuTab.PATTERN }, text = { Text(stringResource(R.string.menu_tabPattern)) })
            Tab(
                tab == MenuTab.SETTINGS, { tab = MenuTab.SETTINGS },
                icon = { Icon(Icons.Outlined.Settings, stringResource(R.string.menu_settings)) },
            )
            Tab(
                tab == MenuTab.ABOUT, { tab = MenuTab.ABOUT },
                icon = { Icon(Icons.Outlined.Info, stringResource(R.string.about_about)) },
            )
        }
        LazyColumn(Modifier.fillMaxWidth().weight(1f), contentPadding = contentPadding) {
            when (tab) {
                MenuTab.SITESWAP -> {
                    item {
                        SiteswapSection(
                            model, siteswap, { siteswap = it }, siteswapFocus, onTyping,
                            onSubmit = {
                                siteswap = TextFieldValue()
                                onPatternChosen()
                            },
                        )
                    }
                    item { QuickSettingsSection(model) }
                    generatorSection(
                        model, generatorOpen,
                        onToggle = {
                            generatorOpen = !generatorOpen
                            store.set(GENERATOR_OPEN_KEY, if (generatorOpen) "1" else "0")
                        },
                        onChoose = onPatternChosen,
                    )
                    item { RecentSiteswaps(model, onPatternChosen) }
                }
                MenuTab.PATTERN -> {
                    item {
                        PatternSection(model, query, { query = it }, searchFocus, onTyping, onPatternChosen)
                    }
                    item { QuickSettingsSection(model) }
                    item { RecentPatterns(model, onPatternChosen) }
                }
                MenuTab.SETTINGS -> {
                    item { SettingsSection(model) }
                    item {
                        MenuSection(title = stringResource(R.string.menu_experimental)) {
                            SwitchRow(
                                stringResource(R.string.menu_smoothChanges), model.smoothChanges,
                                { model.smoothChanges = it }, "smoothChanges",
                                hint = stringResource(R.string.menu_smoothChangesHint),
                            )
                        }
                    }
                }
                MenuTab.ABOUT -> aboutSections(model)
            }
        }
    }
}

@Composable
private fun ModeRow(model: JugglerModel) {
    val threeD = model.renderMode == RenderMode.THREE_D
    SwitchRow(
        stringResource(R.string.menu_mode), threeD,
        { model.renderMode = if (it) RenderMode.THREE_D else RenderMode.TWO_D }, "mode",
        value = if (threeD) "3D" else "2D",
    )
}

@Composable
private fun ObjectsRow(model: JugglerModel) {
    Column(Modifier.padding(horizontal = 16.dp, vertical = 8.dp), verticalArrangement = Arrangement.spacedBy(8.dp)) {
        Text(stringResource(R.string.menu_objects), style = MaterialTheme.typography.bodyLarge)
        ObjectTypePicker(model)
    }
}

/** Style, engine, mode and objects, at hand next to the pattern. */
@Composable
private fun QuickSettingsSection(model: JugglerModel) {
    MenuSection {
        DropdownRow(
            stringResource(R.string.menu_style), model.selectedStyle,
            model.styleChoices.map { style ->
                val asWritten = model.isStyleAsWritten(style)
                DropdownChoice(style, if (asWritten) stringResource(R.string.menu_styleAsWritten) else style)
            },
            model::setStyle, "style",
        )
        SwitchRow(
            stringResource(R.string.menu_engine), model.actualEngine == EngineType.JUGGLE_SAVER,
            { model.setEngine(if (it) EngineType.JUGGLE_SAVER else EngineType.JUGGLE_MASTER) }, "engine",
            value = stringResource(model.actualEngine.titleRes),
            hint = if (model.canSwitchEngine) null else stringResource(R.string.menu_engineFixed),
            enabled = model.canSwitchEngine,
        )
        ModeRow(model)
        ObjectsRow(model)
    }
}

@Composable
private fun SettingsSection(model: JugglerModel) {
    @Composable
    fun <T> choices(values: List<T>, title: (T) -> Int) = values.map { DropdownChoice(it, stringResource(title(it))) }
    MenuSection {
        ModeRow(model)
        DropdownRow(
            stringResource(R.string.menu_fixEngine), model.fixedEngine,
            listOf(
                DropdownChoice<EngineType?>(null, stringResource(R.string.menu_fixEngineOwn)),
                DropdownChoice(EngineType.JUGGLE_SAVER, stringResource(R.string.menu_fixEngineJuggleSaver)),
                DropdownChoice(EngineType.JUGGLE_MASTER, stringResource(R.string.menu_fixEngineJuggleMaster)),
            ),
            model::setFixedEngine, "fixEngine",
        )
        DropdownRow(
            stringResource(R.string.camera_motion), model.camera,
            choices(AppState.CameraMotion.entries) { it.titleRes }, { model.camera = it }, "cameraMotion",
        )
        if (model.jugglerCount > 1) {
            DropdownRow(
                stringResource(R.string.camera_follow), model.follow,
                model.followChoices.map { DropdownChoice(it, it.title()) }, { model.follow = it }, "follow",
            )
        }
        SwitchRow(
            stringResource(R.string.menu_showSiteswap), model.showSiteswap, { model.showSiteswap = it }, "showSiteswap",
        )
        DropdownRow(
            stringResource(R.string.menu_diagram), model.diagramMode,
            choices(JugglerModel.diagramModes) { it.titleRes }, { model.diagramMode = it }, "diagram",
        )
        if (model.diagramMode != null) {
            DropdownRow(
                stringResource(R.string.menu_diagramColors), model.diagramColoring,
                choices(DiagramColoring.entries) { it.titleRes }, { model.diagramColoring = it }, "diagramColors",
            )
            DropdownRow(
                stringResource(R.string.menu_diagramSide), model.diagramSide,
                choices(DiagramSide.entries) { it.titleRes }, { model.diagramSide = it }, "diagramSide",
            )
        }
        DropdownRow(
            stringResource(R.string.menu_body), model.body, choices(AppState.Body.entries) { it.titleRes },
            { model.body = it }, "body", hint = stringResource(R.string.menu_bodyAutoHint),
        )
        SwitchRow(stringResource(R.string.menu_hands), model.hands, { model.hands = it }, "hands")
        DropdownRow(
            stringResource(R.string.menu_stage), model.stage, choices(AppState.Stage.entries) { it.titleRes },
            { model.stage = it }, "stage", hint = stringResource(model.stage.hintRes),
        )
        DropdownRow(
            stringResource(R.string.menu_trails), model.trails, choices(AppState.Trails.entries) { it.titleRes },
            { model.trails = it }, "trails",
            hint = stringResource(
                if (model.trails == AppState.Trails.FULL) R.string.menu_trailsFullHint else R.string.menu_trailsAirHint,
            ),
        )
        DropdownRow(
            stringResource(R.string.menu_floor), model.floor, choices(AppState.Scene.entries) { it.titleRes },
            { model.floor = it }, "floor", hint = stringResource(R.string.menu_sceneAutoHint),
        )
        DropdownRow(
            stringResource(R.string.menu_shadows), model.shadows, choices(AppState.Scene.entries) { it.titleRes },
            { model.shadows = it }, "shadows", hint = stringResource(R.string.menu_shadowsAutoHint),
        )
        DropdownRow(
            stringResource(R.string.menu_objectColors), model.objectColoring,
            choices(AppState.ObjectColoring.entries) { it.titleRes }, { model.objectColoring = it }, "objectColoring",
            hint = stringResource(
                if (model.objectColoring == AppState.ObjectColoring.THROWER) {
                    R.string.menu_objectColorThrowerHint
                } else {
                    R.string.menu_objectColorThrowHint
                },
            ),
        )
        if (model.jugglerCount > 1) {
            SwitchRow(
                stringResource(R.string.menu_colorJugglers), model.colorJugglers, { model.colorJugglers = it },
                "colorJugglers",
            )
        }
        if (model.isFeed) FeedWidthRow(model)
        val sliderSteps =
            ((SpeedMultiple.sliderRange.endInclusive - SpeedMultiple.sliderRange.start) / SpeedMultiple.SLIDER_STEP)
                .roundToInt() - 1
        SliderRow(
            stringResource(R.string.menu_speed), SpeedMultiple.label(model.speedMultiple),
            model.speedMultiple.toFloat(),
            SpeedMultiple.sliderRange.start.toFloat()..SpeedMultiple.sliderRange.endInclusive.toFloat(), sliderSteps,
            onChange = { model.setSpeedMultiple((it / SpeedMultiple.SLIDER_STEP).roundToInt() * SpeedMultiple.SLIDER_STEP, commit = false) },
            tag = "speed", onFinished = { model.setSpeedMultiple(model.speedMultiple) },
        )
        RandomizeIntervalRow(model)
        ObjectsRow(model)
    }
}

/** A recent entry with favourite and remove buttons. */
@Composable
private fun RecentRow(
    isFavorite: Boolean, onApply: () -> Unit, onToggleFavorite: () -> Unit, onRemove: () -> Unit,
    label: @Composable (Modifier) -> Unit,
) {
    Row(
        Modifier.fillMaxWidth().heightIn(min = 48.dp).clickable(role = Role.Button, onClick = onApply)
            .padding(start = 16.dp, end = 4.dp),
        verticalAlignment = Alignment.CenterVertically,
    ) {
        label(Modifier.weight(1f).padding(vertical = 6.dp))
        IconButton(onToggleFavorite) {
            Icon(
                if (isFavorite) Icons.Default.Star else Icons.Default.StarBorder,
                stringResource(if (isFavorite) R.string.menu_unfavorite else R.string.menu_favorite),
                tint = if (isFavorite) FavoriteColor else MaterialTheme.colorScheme.onSurfaceVariant,
            )
        }
        IconButton(onRemove) {
            Icon(Icons.Default.Close, stringResource(R.string.menu_remove), tint = MaterialTheme.colorScheme.onSurfaceVariant)
        }
    }
}

/** A starred entry's star. */
internal val FavoriteColor = Color(0xFFEAB308)

@Composable
private fun RecentSiteswaps(model: JugglerModel, onChosen: () -> Unit) {
    val items = model.recentSiteswaps.items
    if (items.isEmpty()) return
    MenuSection(title = stringResource(R.string.menu_recent)) {
        val source = JugglerModel.FavoriteSource.SITESWAPS
        val active = model.favoriteSource == source
        if (active || items.count { it.isFavorite } > 1) {
            TextButton({ model.shuffleFavorites(source); onChosen() }) {
                Text(stringResource(if (active) R.string.quickbar_stopShuffle else R.string.quickbar_shuffleFavorites))
            }
        }
        for (item in items) {
            RecentRow(
                item.isFavorite, { if (model.applyRecent(item)) onChosen() },
                { model.recentSiteswaps.toggleFavorite(item) }, { model.recentSiteswaps.remove(item) },
            ) { RecentSiteswapLabel(item, it) }
        }
    }
}

@Composable
private fun RecentPatterns(model: JugglerModel, onChosen: () -> Unit) {
    val items = model.recentPatterns.items
    if (items.isEmpty()) return
    MenuSection(title = stringResource(R.string.menu_recent)) {
        val source = JugglerModel.FavoriteSource.PATTERNS
        val active = model.favoriteSource == source
        if (active || items.count { it.isFavorite } > 1) {
            TextButton({ model.shuffleFavorites(source); onChosen() }) {
                Text(stringResource(if (active) R.string.quickbar_stopShuffle else R.string.quickbar_shuffleFavorites))
            }
        }
        for (item in items) {
            RecentRow(
                item.isFavorite, { if (model.applyRecent(item)) onChosen() }, { model.toggleFavorite(item) },
                { model.recentPatterns.remove(item) },
            ) { RecentPatternLabel(item, model.categoryLabel(item), it) }
        }
    }
}

/** A small label for what a siteswap is valid for. */
@Composable
private fun Badge(text: String) {
    Surface(shape = RoundedCornerShape(4.dp), color = MaterialTheme.colorScheme.secondaryContainer) {
        Text(
            text, style = MaterialTheme.typography.labelSmall, color = MaterialTheme.colorScheme.onSecondaryContainer,
            modifier = Modifier.padding(horizontal = 6.dp, vertical = 2.dp),
        )
    }
}

private val ValidColor = Color(0xFF16A34A)

/** Typed siteswap with live validation. */
@Composable
private fun SiteswapSection(
    model: JugglerModel, text: TextFieldValue, onText: (TextFieldValue) -> Unit, focus: FocusRequester,
    onTyping: () -> Unit, onSubmit: () -> Unit,
) {
    val validation = model.validate(text.text)
    var focused by remember { mutableStateOf(false) }
    val focusManager = LocalFocusManager.current
    var showNotation by rememberSaveable { mutableStateOf(false) }
    if (showNotation) NotationHelp { showNotation = false }
    val submit = {
        if (model.submitSiteswap(text.text)) {
            focusManager.clearFocus()
            onSubmit()
        }
    }
    MenuSection {
        Column(Modifier.padding(horizontal = 16.dp, vertical = 8.dp), verticalArrangement = Arrangement.spacedBy(8.dp)) {
            Row(verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(6.dp)) {
                Row(Modifier.weight(1f), verticalAlignment = Alignment.CenterVertically) {
                    Text(
                        stringResource(R.string.menu_enterSiteswap), style = MaterialTheme.typography.titleSmall,
                        modifier = Modifier.weight(1f, fill = false),
                    )
                    IconButton(
                        onClick = { showNotation = true },
                        modifier = Modifier.testTag("notationHelp"),
                    ) {
                        Icon(Icons.AutoMirrored.Filled.HelpOutline, stringResource(R.string.notation_title))
                    }
                }
                if (validation?.isValid == true) {
                    if (validation.juggleMaster) Badge(stringResource(R.string.menu_filterJm))
                    if (validation.juggleSaver) Badge(stringResource(R.string.menu_filterJs))
                }
            }
            val border = when (validation?.isValid) {
                true -> ValidColor
                else -> MaterialTheme.colorScheme.outline
            }
            OutlinedTextField(
                text, onText, singleLine = true, isError = validation?.isValid == false,
                placeholder = { Text(stringResource(R.string.menu_siteswapPlaceholder)) },
                textStyle = MaterialTheme.typography.bodyLarge.copy(fontFamily = FontFamily.Monospace),
                keyboardOptions = KeyboardOptions(
                    capitalization = KeyboardCapitalization.None, autoCorrectEnabled = false,
                    keyboardType = KeyboardType.Ascii, imeAction = ImeAction.Go,
                ),
                keyboardActions = KeyboardActions(onGo = { submit() }),
                colors = OutlinedTextFieldDefaults.colors(focusedBorderColor = border, unfocusedBorderColor = border),
                trailingIcon = {
                    if (validation?.isValid == true) {
                        TextButton(submit) { Text(stringResource(R.string.menu_juggle)) }
                    }
                },
                modifier = Modifier.fillMaxWidth().focusRequester(focus).testTag("siteswapField").onFocusChanged {
                    if (it.isFocused && !focused) onTyping()
                    focused = it.isFocused
                },
            )
            // the symbols siteswaps use, which a phone's keyboard keeps a layer away
            if (focused) {
                Row(horizontalArrangement = Arrangement.spacedBy(4.dp)) {
                    for (symbol in listOf("[", "]", "(", ")", ",", "x")) {
                        ChoiceButton(symbol, { onText(text.inserting(symbol)) }, Modifier.weight(1f))
                    }
                }
            }
        }
    }
}

/** Replaces the selection (or inserts at the cursor) like typing would. */
private fun TextFieldValue.inserting(symbol: String): TextFieldValue {
    val next = text.replaceRange(selection.min, selection.max, symbol)
    return TextFieldValue(next, TextRange(selection.min + symbol.length))
}

/** A category picked that starts nothing ("Select category"), until another pattern is juggled. */
private class PickedCategory(val id: String?)

/** Library search and category browsing. */
@Composable
private fun PatternSection(
    model: JugglerModel, query: String, onQuery: (String) -> Unit, focus: FocusRequester, onTyping: () -> Unit,
    onChoose: () -> Unit,
) {
    var picked by remember { mutableStateOf<PickedCategory?>(null) }
    val state = model.state
    LaunchedEffect(state.name, state.pattern, state.categoryId, state.style, state.fromLibrary) { picked = null }

    MenuSection {
        val library = model.library
        if (library == null) {
            MenuRow {
                if (model.libraryFailed) {
                    Text(stringResource(R.string.menu_patternsLoadError), color = MaterialTheme.colorScheme.error)
                } else {
                    Text(stringResource(R.string.menu_patternsLoading), color = MaterialTheme.colorScheme.onSurfaceVariant)
                }
            }
            return@MenuSection
        }
        OutlinedTextField(
            query, onQuery, singleLine = true,
            placeholder = { Text(stringResource(R.string.menu_searchPlaceholder)) },
            leadingIcon = { Icon(Icons.Default.Search, null) },
            trailingIcon = {
                if (query.isNotEmpty()) {
                    IconButton({ onQuery("") }) { Icon(Icons.Default.Close, stringResource(R.string.menu_clear)) }
                }
            },
            keyboardOptions = KeyboardOptions(autoCorrectEnabled = false, imeAction = ImeAction.Search),
            modifier = Modifier.fillMaxWidth().padding(horizontal = 16.dp, vertical = 8.dp).focusRequester(focus)
                .testTag("patternSearch").onFocusChanged { if (it.isFocused) onTyping() },
        )
        if (query.isBlank()) {
            // the category the juggled pattern is browsed in, unless one was just picked that starts nothing
            val shownId = (picked?.let { it.id } ?: if (picked == null) model.currentCategoryId else null)
                ?.takeIf { library.category(it)?.isLeaf == true }
            CategoryPicker(library, shownId) { id ->
                val first = id?.let { library.patterns(it).firstOrNull() }
                if (id != null && first != null) {
                    picked = null
                    model.apply(first, id)
                } else {
                    picked = PickedCategory(id)
                }
            }
            if (shownId != null) {
                PatternPicker(model, library.patterns(shownId), shownId, onChoose)
            } else {
                MenuRow {
                    Text(stringResource(R.string.menu_patternsNoCategory), color = MaterialTheme.colorScheme.onSurfaceVariant)
                }
            }
        } else {
            val results = remember(query, library) { model.searchLibrary(query) }
            if (results.isEmpty()) {
                MenuRow {
                    Text(stringResource(R.string.menu_searchNoResults), color = MaterialTheme.colorScheme.onSurfaceVariant)
                }
            }
            for (pattern in results.take(MAX_SEARCH_RESULTS)) {
                SearchResultRow(model, library, pattern) {
                    picked = null
                    if (model.apply(pattern)) onChoose()
                }
            }
            if (results.size > MAX_SEARCH_RESULTS) {
                MenuRow {
                    Text(
                        stringResource(R.string.menu_searchTruncated, MAX_SEARCH_RESULTS, results.size),
                        style = MaterialTheme.typography.bodySmall, color = MaterialTheme.colorScheme.onSurfaceVariant,
                    )
                }
            }
        }
    }
}

/** The categories with patterns as a drop-down, grouped under their parents. */
@Composable
private fun CategoryPicker(library: PatternLibrary, selected: String?, onSelect: (String?) -> Unit) {
    val choices = buildList {
        add(DropdownChoice<String?>(null, stringResource(R.string.menu_patternsSelectCategory)))
        for (group in library.categoryGroups) {
            for (category in group.categories) add(DropdownChoice<String?>(category.id, category.name, group.title))
        }
    }
    DropdownRow(stringResource(R.string.menu_category), selected, choices, onSelect, "category")
}

/** A category's patterns, as a drop-down like the category, so what follows stays in reach. */
@Composable
private fun PatternPicker(model: JugglerModel, patterns: List<Pattern>, categoryId: String, onChoose: () -> Unit) {
    // the model keeps the pattern it found until the state changes
    val currentId = model.currentLibraryPattern?.id?.takeIf { id -> patterns.any { it.id == id } }
    val choices = buildList {
        if (currentId == null) add(DropdownChoice<String?>(null, stringResource(R.string.menu_patternsSelectPattern)))
        for (pattern in patterns) add(DropdownChoice<String?>(pattern.id, pattern.name))
    }
    DropdownRow(
        stringResource(R.string.menu_pattern), currentId, choices,
        { id -> patterns.firstOrNull { it.id == id }?.let { if (model.apply(it, categoryId)) onChoose() } },
        "pattern",
    )
}

@Composable
private fun SearchResultRow(model: JugglerModel, library: PatternLibrary, pattern: Pattern, onClick: () -> Unit) {
    val current = model.currentLibraryPattern?.id == pattern.id
    Row(
        Modifier.fillMaxWidth().clickable(role = Role.Button, onClick = onClick).semantics { selected = current }
            .padding(horizontal = 16.dp, vertical = 8.dp),
        verticalAlignment = Alignment.CenterVertically,
    ) {
        Column(Modifier.weight(1f), verticalArrangement = Arrangement.spacedBy(2.dp)) {
            Text(pattern.name, maxLines = 1, overflow = TextOverflow.Ellipsis)
            pattern.shownSite?.let {
                Text(
                    it, style = MaterialTheme.typography.bodySmall, fontFamily = FontFamily.Monospace,
                    color = MaterialTheme.colorScheme.onSurfaceVariant, maxLines = 1, overflow = TextOverflow.Ellipsis,
                )
            }
            pattern.categories.firstOrNull()?.let { library.category(it) }?.let { home ->
                Text(
                    home.label, style = MaterialTheme.typography.bodySmall,
                    color = MaterialTheme.colorScheme.onSurfaceVariant, maxLines = 1, overflow = TextOverflow.Ellipsis,
                )
            }
        }
        if (current) Icon(Icons.Default.Check, null, tint = MaterialTheme.colorScheme.primary)
    }
}
