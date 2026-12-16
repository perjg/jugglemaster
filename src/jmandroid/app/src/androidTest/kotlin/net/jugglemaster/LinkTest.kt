package net.jugglemaster

import android.content.Intent
import android.net.Uri
import androidx.test.core.app.ActivityScenario
import androidx.test.ext.junit.runners.AndroidJUnit4
import androidx.test.platform.app.InstrumentationRegistry
import org.junit.Assert.assertEquals
import org.junit.Test
import org.junit.runner.RunWith

/** Links that open the app: when it starts, and while it runs. */
@RunWith(AndroidJUnit4::class)
class LinkTest {
    private val instrumentation = InstrumentationRegistry.getInstrumentation()

    private fun view(link: String) = Intent(Intent.ACTION_VIEW, Uri.parse(link)).apply {
        setClass(instrumentation.targetContext, MainActivity::class.java)
    }

    @Test
    fun aLinkOpensItsPatternAndTheNextOneReplacesIt() {
        val scenario = ActivityScenario.launch<MainActivity>(view("jugglemaster://?pattern=534&stage=park"))
        scenario.onActivity { activity ->
            val model = (activity.application as JuggleMasterApp).model!!
            assertEquals("534", model.state.pattern)
            assertEquals("park", model.state.stage.value)
            instrumentation.callActivityOnNewIntent(activity, view("https://jugglemaster.net/?pattern=441"))
            assertEquals("441", model.state.pattern)
            assertEquals("plain", model.state.stage.value)
            activity.finish()
        }
    }
}
