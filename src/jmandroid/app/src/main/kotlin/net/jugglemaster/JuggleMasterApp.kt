package net.jugglemaster

import android.app.Application
import android.content.Context
import androidx.core.content.edit
import net.jugglemaster.engine.JugglerModel
import net.jugglemaster.kit.AppState
import net.jugglemaster.kit.KeyValueStore
import net.jugglemaster.ui.AppPanels

/** What the app remembers between launches, in its shared preferences (the Apple apps' user defaults). */
class PreferencesStore(context: Context) : KeyValueStore {
    private val preferences = context.getSharedPreferences("jugglemaster", Context.MODE_PRIVATE)

    override fun string(key: String): String? = preferences.getString(key, null)

    override fun set(key: String, value: String?) {
        preferences.edit { if (value == null) remove(key) else putString(key, value) }
    }
}

/**
 * Holds the model for the life of the process, like the engine it drives: an activity made again (a new
 * window size, a return from the background) finds the juggler as it left it.
 */
class JuggleMasterApp : Application() {
    val store: KeyValueStore by lazy { PreferencesStore(this) }
    val panels = AppPanels()

    var model: JugglerModel? = null
        private set

    /** The model, made on first use with the state of the link the app was opened with, if any. */
    fun model(initialState: AppState?): JugglerModel =
        model ?: JugglerModel(initialState, store).also { model = it }
}
