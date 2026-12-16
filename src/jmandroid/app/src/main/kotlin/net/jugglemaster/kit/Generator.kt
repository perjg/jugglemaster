package net.jugglemaster.kit

import kotlinx.serialization.SerialName
import kotlinx.serialization.Serializable
import net.jugglemaster.engine.Native

/** The siteswap generator's choices, as the apps keep them on the device (`jm_generator_*` in jm_core.h). */
@Serializable
data class GeneratorOptions(
    val kind: Kind,
    val objects: Int,
    val period: Int,
    val maxThrow: Int,
    val multiplex: Boolean,
    val bounce: Bounce,
    val prime: Boolean,
    val ground: Boolean,
    val no0: Boolean,
    val no2: Boolean,
) {
    @Serializable
    enum class Kind {
        @SerialName("async") ASYNC,
        @SerialName("sync") SYNC,
        @SerialName("passing") PASSING,
    }

    @Serializable
    enum class Bounce {
        @SerialName("off") OFF,
        @SerialName("lift") LIFT,
        @SerialName("force") FORCE,
    }

    /** jm_generate's arguments. */
    @Serializable
    data class EngineArguments(
        val kind: Int,
        val objects: Int,
        val maxPeriod: Int,
        val maxThrow: Int,
        val multiplex: Int,
        val bounce: Int,
        val flags: Int,
        val limit: Int,
    )

    val engineArguments: EngineArguments
        get() = checkNotNull(Core.decode<EngineArguments>(Native.generatorArgs(Core.encode(this)))) {
            "jm_generator_args does not read"
        }

    /** Bounce as the generator uses it: multiplex patterns do not bounce. */
    val effectiveBounce: Bounce get() = if (multiplex) Bounce.OFF else bounce

    fun save(storage: KeyValueStore) = storage.set(STORAGE_KEY, Core.encode(this))

    @Serializable
    private data class Schema(val defaults: GeneratorOptions, val ranges: Map<String, Range>, val limit: Int) {
        @Serializable
        data class Range(val min: Int, val max: Int)
    }

    companion object {
        const val STORAGE_KEY = "jm_generator"

        private val schema: Schema = checkNotNull(Core.decode<Schema>(Native.generatorSchema())) {
            "jm_generator_schema does not read"
        }

        private fun range(key: String): IntRange =
            checkNotNull(schema.ranges[key]) { "jm_generator_schema has no range $key" }.let { it.min..it.max }

        val defaults: GeneratorOptions get() = schema.defaults
        val objectsRange: IntRange = range("objects")
        val periodRange: IntRange = range("period")
        val maxThrowRange: IntRange = range("maxThrow")

        /** The most patterns a list holds. */
        val limit: Int = schema.limit

        /** The choices kept in `storage`: a number out of range is clamped, anything else not valid is the default. */
        fun load(storage: KeyValueStore): GeneratorOptions =
            Core.decode<GeneratorOptions>(Native.generatorOptions(storage.string(STORAGE_KEY) ?: "null")) ?: defaults
    }
}

/** One of the generator's patterns; a ground state pattern can be started from a cascade or fountain. */
data class GeneratedPattern(val site: String, val ground: Boolean)

/** What the generator lists; `more` when the list stops short (the limit, or out of time). */
data class GeneratorResult(val patterns: List<GeneratedPattern> = emptyList(), val more: Boolean = false) {
    val sites: List<String> get() = patterns.map { it.site }

    @Serializable
    private data class Json(val patterns: List<Entry>, val more: Int) {
        @Serializable
        data class Entry(val site: String, val ground: Int)
    }

    companion object {
        /** jm_generate's JSON; an empty list when it does not read. */
        fun fromJson(json: String?): GeneratorResult {
            val decoded = Core.decode<Json>(json) ?: return GeneratorResult()
            return GeneratorResult(decoded.patterns.map { GeneratedPattern(it.site, it.ground == 1) }, decoded.more == 1)
        }
    }
}
