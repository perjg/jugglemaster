package net.jugglemaster.kit

import kotlinx.serialization.SerializationException
import kotlinx.serialization.json.Json

/**
 * Values to and from the apps' shared logic (src/jmlib/core, jm_core.h), which cross as JSON text.
 */
internal object Core {
    val json = Json {
        ignoreUnknownKeys = true
        explicitNulls = false
        encodeDefaults = true
    }

    /** The core's JSON as a `T`; null when it is JSON null or not one. */
    inline fun <reified T> decode(text: String?): T? {
        if (text == null) return null
        return try {
            json.decodeFromString<T?>(text)
        } catch (_: SerializationException) {
            null
        } catch (_: IllegalArgumentException) {
            null
        }
    }

    inline fun <reified T> encode(value: T): String = json.encodeToString(value)
}

/** Where the apps keep what they remember between launches, as text by key. */
interface KeyValueStore {
    fun string(key: String): String?
    fun set(key: String, value: String?)
}

/** A store that forgets when the process ends (tests). */
class MemoryStore(private val values: MutableMap<String, String> = mutableMapOf()) : KeyValueStore {
    override fun string(key: String): String? = values[key]

    override fun set(key: String, value: String?) {
        if (value == null) values.remove(key) else values[key] = value
    }
}
