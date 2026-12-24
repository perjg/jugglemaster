package net.jugglemaster

import android.view.WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.test.assertIsDisplayed
import androidx.compose.ui.test.assertTextContains
import androidx.compose.ui.test.click
import androidx.compose.ui.test.hasTestTag
import androidx.compose.ui.test.junit4.v2.createAndroidComposeRule
import androidx.compose.ui.test.onNodeWithTag
import androidx.compose.ui.test.onRoot
import androidx.compose.ui.test.performClick
import androidx.compose.ui.test.performImeAction
import androidx.compose.ui.test.performScrollTo
import androidx.compose.ui.test.performTextInput
import androidx.compose.ui.test.performTouchInput
import androidx.compose.ui.test.swipeUp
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
    fun onlyRunningRandomizeKeepsTheDisplayAwake() {
        fun checkAwake(expected: Boolean) {
            app.runOnIdle {
                assertEquals(expected, (app.activity.window.attributes.flags and FLAG_KEEP_SCREEN_ON) != 0)
            }
        }
        checkAwake(false)
        app.waitUntil(10_000) { model.library != null }
        app.runOnIdle { model.isRandomizing = true }
        checkAwake(true)
        app.runOnIdle { model.isPaused = true }
        checkAwake(false)
        app.runOnIdle { model.isPaused = false }
        checkAwake(true)
        app.runOnIdle { model.isRandomizing = false }
        checkAwake(false)
    }

    @Test
    fun notationHelpKeepsTheDraft() {
        app.runOnUiThread { panels.openMenu(AppPanels.MenuField.SITESWAP) }
        val field = app.onNodeWithTag("siteswapField")
        field.performTextInput("J2:96")
        app.onNodeWithTag("notationHelp").performClick()
        app.onNodeWithTag("closeNotation").assertIsDisplayed().performClick()
        field.assertTextContains("J2:96")
        assertEquals("3", app.runOnUiThread<String> { model.state.pattern })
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
    fun theDiagramPausesAnywhereAndAnEmptyTapResumes() {
        // The scrolling diagram requests frames continuously.
        app.mainClock.autoAdvance = false
        try {
            app.runOnUiThread {
                model.load(AppState.fromQuery("pattern=531&diagram=ladder"))
                model.isPaused = false
            }
            app.mainClock.advanceTimeBy(100)
            val strip = app.onNodeWithTag("diagramStrip")
            strip.assertIsDisplayed().performTouchInput { click(center) }
            app.mainClock.advanceTimeBy(100)
            app.onNodeWithTag("pausedStrip").assertIsDisplayed()
            strip.performTouchInput { click(Offset(5f, 5f)) }
            app.mainClock.advanceTimeBy(100)
            app.onNodeWithTag("pausedStrip").assertDoesNotExist()
        } finally {
            app.runOnUiThread { model.diagramMode = null }
            app.mainClock.autoAdvance = true
        }
    }

    @Test
    fun settingsFromMoreOpensTheHandsSwitch() {
        app.onNodeWithTag("settings").assertDoesNotExist()
        app.onNodeWithTag("quickBarMore").performClick()
        app.onNodeWithTag("settings").performScrollTo().performClick()
        app.onNodeWithTag("cameraMotion").assertIsDisplayed()
        // Expand the bottom sheet so scrolling targets the full height of the list.
        app.onRoot().performTouchInput { swipeUp(startY = height * 0.8f, endY = height * 0.15f) }
        app.onNodeWithTag("hands").performScrollTo().assertIsDisplayed().performClick()
        assertTrue(app.runOnUiThread<Boolean> { model.hands && model.state.query.contains("hands=1") })
    }

    @Test
    fun moreListsTheControlsToPin() {
        app.onNodeWithTag("quickBarMore").performClick()
        app.onNodeWithTag("editQuickBar").performScrollTo().assertIsDisplayed().performClick()
        app.waitUntil(5000) { app.onAllNodes(hasTestTag("pin-category")).fetchSemanticsNodes().size == 1 }
        app.onNodeWithTag("pin-category").assertIsDisplayed()
        app.onNodeWithTag("move-category").assertIsDisplayed()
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
