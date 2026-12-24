package net.jugglemaster

import android.content.Intent
import android.graphics.Color
import android.os.Bundle
import android.view.KeyEvent
import android.view.WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON
import androidx.activity.ComponentActivity
import androidx.activity.SystemBarStyle
import androidx.activity.compose.setContent
import androidx.activity.enableEdgeToEdge
import androidx.lifecycle.compose.LifecycleResumeEffect
import net.jugglemaster.engine.Command
import net.jugglemaster.engine.JugglerModel
import net.jugglemaster.kit.AppState
import net.jugglemaster.ui.JuggleMasterTheme
import net.jugglemaster.ui.RootScreen

class MainActivity : ComponentActivity() {
    private val app: JuggleMasterApp get() = application as JuggleMasterApp
    private lateinit var model: JugglerModel

    override fun onCreate(savedInstanceState: Bundle?) {
        // the juggler is drawn under the system bars, on black whatever the theme
        enableEdgeToEdge(statusBarStyle = SystemBarStyle.dark(Color.TRANSPARENT))
        super.onCreate(savedInstanceState)

        // a link opens its state; an activity restored later keeps what the juggler has come to since
        val linked = if (savedInstanceState == null) intent.data?.let(AppState::fromUri) else null
        val existing = app.model
        model = app.model(linked)
        if (existing != null && linked != null) model.load(linked)

        setContent {
            if (model.isRandomizing && !model.isPaused) {
                LifecycleResumeEffect(window) {
                    val acquired = (window.attributes.flags and FLAG_KEEP_SCREEN_ON) == 0
                    if (acquired) window.addFlags(FLAG_KEEP_SCREEN_ON)
                    onPauseOrDispose {
                        if (acquired) window.clearFlags(FLAG_KEEP_SCREEN_ON)
                    }
                }
            }
            JuggleMasterTheme { RootScreen(model, app.panels, app.store) }
        }
        model.loadLibrary(assets)
    }

    override fun onStart() {
        super.onStart()
        model.isInView = true
    }

    override fun onStop() {
        model.isInView = false
        super.onStop()
    }

    override fun onNewIntent(intent: Intent) {
        super.onNewIntent(intent)
        setIntent(intent)
        intent.data?.let { model.load(AppState.fromUri(it)) }
    }

    /** A key from the command table runs its command, unless a text field or a sheet took it. */
    override fun onKeyDown(keyCode: Int, event: KeyEvent): Boolean {
        // a key held down runs its command once
        val plain = !event.isCtrlPressed && !event.isAltPressed && !event.isMetaPressed && event.repeatCount == 0
        val key = event.unicodeChar.takeIf { it != 0 }?.toChar()
        val command = if (plain && key != null && !app.panels.isShowingSheet) Command.forKey(key) else null
        if (command != null) {
            app.panels.run(command, model)
            return true
        }
        return super.onKeyDown(keyCode, event)
    }
}
