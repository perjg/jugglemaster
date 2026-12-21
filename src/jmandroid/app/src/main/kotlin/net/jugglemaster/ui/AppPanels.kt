package net.jugglemaster.ui

import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.setValue
import net.jugglemaster.engine.Command
import net.jugglemaster.engine.JugglerModel
import net.jugglemaster.engine.PatternInfo
import net.jugglemaster.engine.run
import net.jugglemaster.kit.Diagram
import net.jugglemaster.kit.PatternSheet

/** What a pattern sheet shows, read from the engine when it opens. */
class PatternSheetSource private constructor(
    val name: String,
    val site: String,
    val notation: String,
    val url: String,
    val sheet: PatternSheet,
    val diagram: Diagram,
    /** Per juggler, the colour its body is drawn in (null when the jugglers are not coloured). */
    val jugglerColors: List<Int?>,
) {
    companion object {
        fun of(model: JugglerModel): PatternSheetSource? {
            val current = model.patternSheet ?: return null
            val diagram = model.diagram ?: return null
            return PatternSheetSource(
                current.name, current.site, model.state.pattern, model.shareUrl, current.sheet, diagram,
                (0 until current.sheet.jugglers).map { model.jugglerColor(it) },
            )
        }
    }
}

/**
 * What the app shows beside the juggler: the menu, the pattern info, the share sheet and the help. The quick
 * bar and the keyboard run commands through [run].
 */
class AppPanels {
    /** The menu's text fields a command focuses. */
    enum class MenuField { SITESWAP, SEARCH, SETTINGS }

    data class MenuRequest(val field: MenuField, val serial: Int)

    /** The menu: a bottom sheet, or a side panel in landscape. */
    var isMenuOpen by mutableStateOf(false)

    /** The field the menu is to open with, until the menu has done it. */
    var menuRequest: MenuRequest? by mutableStateOf(null)
        private set
    var info: PatternInfo? by mutableStateOf(null)
    var sheetSource: PatternSheetSource? by mutableStateOf(null)
    var isHelpShown by mutableStateOf(false)

    private var requests = 0

    /** While a sheet is up the juggler's keys are left alone. */
    val isShowingSheet: Boolean get() = info != null || sheetSource != null || isHelpShown

    fun run(command: Command, model: JugglerModel) {
        model.noteInput()
        if (model.run(command)) return
        when (command) {
            Command.PATTERN_BROWSER -> openMenu(MenuField.SEARCH)
            Command.SITESWAP_ENTRY -> openMenu(MenuField.SITESWAP)
            Command.INFO -> info = model.patternInfo
            Command.SHARE -> sheetSource = PatternSheetSource.of(model)
            Command.HELP -> isHelpShown = true
            else -> Unit
        }
    }

    fun openMenu(field: MenuField) {
        requests += 1
        isMenuOpen = true
        menuRequest = MenuRequest(field, requests)
    }

    fun menuRequestHandled() {
        menuRequest = null
    }
}
