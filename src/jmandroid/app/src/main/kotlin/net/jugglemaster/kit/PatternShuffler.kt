package net.jugglemaster.kit

import kotlin.random.Random
import kotlinx.serialization.Serializable
import net.jugglemaster.engine.Native

/**
 * Randomize: library patterns picked at random (`jm_shuffler_*` in jm_core.h). The library must outlive the
 * shuffler.
 */
class PatternShuffler(private val library: PatternLibrary) : AutoCloseable {
    /** A pick: the pattern and version to play, perhaps in the other engine, with other objects or in 2D. */
    data class Pick(
        val pattern: Pattern,
        val version: EngineId,
        val switchEngine: Boolean = false,
        /** Null keeps the pattern's own objects. */
        val objects: AppState.Objects? = null,
        val twoD: Boolean = false,
    )

    @Serializable
    private data class Settings(
        val objectsMin: Int,
        val objectsMax: Int,
        val passingEvery: Int,
        val recentLimit: Int,
        val twoDOneIn: Int,
        val otherEngineOneIn: Int,
    )

    @Serializable
    private data class PickJson(
        val pattern: String,
        val version: EngineId,
        val switchEngine: Boolean,
        val `object`: AppState.Objects? = null,
        val twoD: Boolean,
    )

    private val handle = Native.shufflerNew(library.handle)

    /** How many patterns it picks from. */
    val candidateCount: Int get() = Native.shufflerCandidates(handle)

    /** The next pick, or null when the library has nothing to offer. */
    @Synchronized
    fun next(random: Random = Random.Default): Pick? {
        val pick = Core.decode<PickJson>(Native.shufflerNext(handle, random.nextInt())) ?: return null
        val pattern = library.pattern(pick.pattern) ?: return null
        return Pick(pattern, pick.version, pick.switchEngine, pick.`object`, pick.twoD)
    }

    override fun close() = Native.shufflerFree(handle)

    companion object {
        private val settings: Settings = checkNotNull(Core.decode<Settings>(Native.shufflerSettings())) {
            "jm_shuffler_settings does not read"
        }

        val objectRange: IntRange = settings.objectsMin..settings.objectsMax
        val recentLimit: Int = settings.recentLimit

        /** Seconds per Randomize pattern. */
        val defaultInterval: Int = AppState.schema.defaults.randomizeInterval
        val intervalRange: IntRange =
            AppState.schema.ranges.randomizeInterval.min.toInt()..AppState.schema.ranges.randomizeInterval.max.toInt()
        val intervalStep: Int = (AppState.schema.ranges.randomizeInterval.step ?: 1.0).toInt()
    }
}
