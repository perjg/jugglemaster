package net.jugglemaster

import androidx.compose.ui.test.assertIsDisplayed
import androidx.compose.ui.test.hasTestTag
import androidx.compose.ui.test.junit4.v2.createAndroidComposeRule
import androidx.compose.ui.test.onNodeWithTag
import androidx.compose.ui.test.onRoot
import androidx.compose.ui.test.performClick
import androidx.compose.ui.test.performImeAction
import androidx.compose.ui.test.performTextInput
import androidx.test.ext.junit.runners.AndroidJUnit4
import net.jugglemaster.engine.Command
import net.jugglemaster.kit.AppState
import net.jugglemaster.ui.AppPanels
import org.junit.Assert.assertEquals
import org.junit.Assert.assertTrue
import org.junit.Before
import org.junit.Rule
import org.junit.Test
import org.junit.runner.RunWith

/** The app as it is used: the juggler with its quick bar, the menu and the panels. */
@RunWith(AndroidJUnit4::class)
class AppTest {
    @get:Rule
    val app = createAndroidComposeRule<MainActivity>()

    private val application get() = app.activity.application as JuggleMasterApp
    private val model get() = application.model!!
    private val panels get() = application.panels

    /** The model and the panels outlive the activity, so each test starts them over. */
    @Before
    fun startOver() {
        app.runOnUiThread {
            model.load(AppState.defaults)
            panels.isMenuOpen = false
            panels.info = null
            panels.sheetSource = null
            panels.isHelpShown = false
        }
        app.waitForIdle()
    }

    @Test
    fun theMenuJugglesATypedSiteswap() {
        app.onNodeWithTag("quickBar").assertIsDisplayed()
        app.onNodeWithTag("menuButton").performClick()
        app.onNodeWithTag("menuTab").assertIsDisplayed()
        app.runOnUiThread { panels.openMenu(AppPanels.MenuField.SITESWAP) }
        app.waitUntil(5000) { app.onAllNodes(hasTestTag("siteswapField")).fetchSemanticsNodes().size == 1 }
        app.onNodeWithTag("siteswapField").performTextInput("441")
        app.onNodeWithTag("siteswapField").performImeAction()
        app.waitForIdle()
        assertEquals("441", app.runOnUiThread<String> { model.state.pattern })
        assertEquals("441", app.runOnUiThread<String> { model.recentSiteswaps.items.first().site })
    }

    @Test
    fun moreListsTheControlsToPin() {
        app.onNodeWithTag("quickBarMore").performClick()
        app.onNodeWithTag("editQuickBar").performClick()
        app.onNodeWithTag("pin-category").assertIsDisplayed()
    }

    @Test
    fun aCommandOpensThePatternInfo() {
        app.runOnUiThread { panels.run(Command.INFO, model) }
        app.onNodeWithTag("patternInfo").assertIsDisplayed()
        assertTrue(app.runOnUiThread<Boolean> { panels.isShowingSheet })
    }

    /** The pinned controls that do not fit go under More: the bar stays inside the window, clear of the menu button. */
    @Test
    fun theQuickBarFitsTheWindow() {
        fun bounds(tag: String) = app.onNodeWithTag(tag).fetchSemanticsNode().boundsInRoot
        val window = app.onRoot().fetchSemanticsNode().boundsInRoot
        val bar = bounds("quickBar")
        assertTrue("bar $bar in window $window", bar.left >= window.left && bar.right <= window.right)
        val more = bounds("quickBarMore")
        assertTrue("More $more in bar $bar", more.left >= bar.left && more.right <= bar.right)
        assertTrue("bar $bar clear of the menu button", bar.left >= bounds("menuButton").right)
    }
}
