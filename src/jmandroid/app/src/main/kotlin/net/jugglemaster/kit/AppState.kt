package net.jugglemaster.kit

import android.net.Uri
import kotlin.math.min
import kotlinx.serialization.SerialName
import kotlinx.serialization.Serializable
import net.jugglemaster.engine.Native

/** A setting with a few values, as a link writes each. */
interface LinkValue {
    val value: String
}

/**
 * The settings the apps keep in their links (`jm_state_*` in jm_core.h, the same in every port). Used for share
 * links, deep links and restoring the last state on launch.
 */
@Serializable
data class AppState(
    val pattern: String,
    val name: String,
    val style: String,
    val engine: Engine,
    /** The engine every pattern opens in where it can (`fixengine=`), PICKED for each pattern's own. */
    val fixedEngine: Engine,
    /** A new pattern is juggled into from the one playing, where JuggleSaver can (`smooth=1`). */
    val smooth: Boolean,
    /** A library pattern's height and dwell ratios (`hr=`, `dr=`; JuggleMaster's #HR and #DR). */
    val hr: Double,
    val dr: Double,
    val mode: Mode,
    val showSiteswap: Boolean,
    /** How the camera moves (`camera=rotate`) and whom it follows (`follow=b`). */
    val camera: CameraMotion,
    val follow: Follow,
    val fromLibrary: Boolean,
    val categoryId: String,
    @SerialName("object") val objects: Objects,
    /** How each kind of object looks, whatever chose them (`balls=`, `clubs=`, `rings=`). */
    val ballStyle: BallStyle,
    val clubStyle: ClubStyle,
    val ringStyle: RingStyle,
    /** How clubs are decorated, whatever chose them (`decoration=`). */
    val decoration: Decoration,
    val speed: Double,
    /** Several jugglers get different body colours (`jcolors=0` turns it off). */
    val colorJugglers: Boolean,
    val hands: Boolean,
    /** The floor (`floor=1` or `floor=0`), the shadows on it (`shadows=`) and the jugglers' bodies (`body=`). */
    val floor: Scene,
    val shadows: Scene,
    val body: Body,
    val objectColoring: ObjectColoring,
    val stage: Stage,
    val trails: Trails,
    /** How far apart the jugglers in a feed stand, 0 (narrowest) to [widestFeed] (`feed=<width>`). */
    val feedWidth: Int,
    /** Randomize mode: a random library pattern every [randomizeInterval] seconds (`random=1`). */
    val randomize: Boolean,
    /** Seconds per Randomize pattern, within [PatternShuffler.intervalRange] (`interval=<seconds>`). */
    val randomizeInterval: Int,
    /** The diagram under the juggler, or null for none (`diagram=ladder`). */
    val diagram: DiagramMode? = null,
    /** How the diagram colours throws (`dcolor=throw`). */
    val diagramColoring: DiagramColoring,
    /** Where the diagram goes (`dside=left`); a link without it means the bottom. */
    val diagramSide: DiagramSide,
) {
    @Serializable
    enum class Mode(override val value: String) : LinkValue {
        @SerialName("2d") TWO_D("2d"),
        @SerialName("3d") THREE_D("3d"),
    }

    /** The `object` query parameter: the site's own objects, or all of one kind. */
    @Serializable
    enum class Objects(override val value: String) : LinkValue {
        @SerialName("") DEFAULT(""),
        @SerialName("ball") BALL("ball"),
        @SerialName("club") CLUB("club"),
        @SerialName("ring") RING("ring");

        val engineValue: Int get() = engineValue("object", value)

        companion object {
            fun of(engineValue: Int): Objects = entries.firstOrNull { it.engineValue == engineValue } ?: DEFAULT
        }
    }

    /** The `balls` query parameter; random (no parameter) is picked again for each pattern. */
    @Serializable
    enum class BallStyle(override val value: String) : LinkValue {
        @SerialName("random") RANDOM("random"),
        @SerialName("solid") SOLID("solid"),
        @SerialName("beanbag") BEANBAG("beanbag"),
        @SerialName("stage") STAGE("stage"),
        @SerialName("silicone") SILICONE("silicone");

        /** For jm_set_object_style. */
        val engineValue: Int get() = engineValue("ballStyle", value)
    }

    /** The `clubs` query parameter; random (no parameter) is picked again for each pattern. */
    @Serializable
    enum class ClubStyle(override val value: String) : LinkValue {
        @SerialName("random") RANDOM("random"),
        @SerialName("standard") STANDARD("standard"),
        @SerialName("slim") SLIM("slim"),
        @SerialName("fish") FISH("fish");

        val engineValue: Int get() = engineValue("clubStyle", value)
    }

    /** The `rings` query parameter; random (no parameter) is picked again for each pattern. */
    @Serializable
    enum class RingStyle(override val value: String) : LinkValue {
        @SerialName("random") RANDOM("random"),
        @SerialName("standard") STANDARD("standard"),
        @SerialName("two-tone") TWO_TONE("two-tone");

        val engineValue: Int get() = engineValue("ringStyle", value)
    }

    /** The `engine` query parameter: the engine, when it is not the one picked for the site. */
    @Serializable
    enum class Engine(override val value: String) : LinkValue {
        @SerialName("") PICKED(""),
        @SerialName("jm") JUGGLE_MASTER("jm"),
        @SerialName("js") JUGGLE_SAVER("js"),
    }

    /** The `floor` and `shadows` query parameters: AUTO shows them for patterns that bounce on the floor. */
    @Serializable
    enum class Scene(override val value: String) : LinkValue {
        @SerialName("auto") AUTO("auto"),
        @SerialName("on") ON("on"),
        @SerialName("off") OFF("off");

        /** For jm_set_floor and jm_set_shadows. */
        val engineValue: Int get() = engineValue("floor", value)
    }

    /** The `body` query parameter: AUTO gives patterns that bounce on the floor the full body, with legs. */
    @Serializable
    enum class Body(override val value: String) : LinkValue {
        @SerialName("auto") AUTO("auto"),
        @SerialName("torso") TORSO("torso"),
        @SerialName("full") FULL("full");

        /** For jm_set_legs. */
        val engineValue: Int get() = engineValue("body", value)
    }

    /** The `ocolor` query parameter: each object its own colour, its throw's or its thrower's. */
    @Serializable
    enum class ObjectColoring(override val value: String) : LinkValue {
        @SerialName("object") OBJECT("object"),
        @SerialName("throw") THROW("throw"),
        @SerialName("thrower") THROWER("thrower");

        val engineValue: Int get() = engineValue("objectColoring", value)
    }

    /** The `stage` query parameter: what the scene stands in. */
    @Serializable
    enum class Stage(override val value: String) : LinkValue {
        @SerialName("plain") PLAIN("plain"),
        @SerialName("studio") STUDIO("studio"),
        @SerialName("night") NIGHT("night"),
        @SerialName("hall") HALL("hall"),
        @SerialName("theatre") THEATRE("theatre"),
        @SerialName("park") PARK("park");

        val engineValue: Int get() = engineValue("stage", value)
    }

    /** The `decoration` query parameter: how clubs are decorated, whatever chose them. */
    @Serializable
    enum class Decoration(override val value: String) : LinkValue {
        @SerialName("standard") STANDARD("standard"),
        @SerialName("white-handle") WHITE_HANDLE("white-handle"),
        @SerialName("stripes") STRIPES("stripes"),
        @SerialName("bands") BANDS("bands"),
        @SerialName("single") SINGLE("single"),
        @SerialName("spiral") SPIRAL("spiral"),
        @SerialName("glitter") GLITTER("glitter"),
        @SerialName("random") RANDOM("random");

        val engineValue: Int get() = engineValue("decoration", value)
    }

    /**
     * The `camera` query parameter: how the camera moves on its own while the pattern plays, not at all (no
     * parameter), turning round (auto-rotate; older links' `autorotate=1`), or on a tour: slowly round, rising and
     * falling, up over the top and back, or round, in close at the front and out wide at the back; or on those
     * three tours one after another in a random order.
     */
    @Serializable
    enum class CameraMotion(override val value: String) : LinkValue {
        @SerialName("still") STILL("still"),
        @SerialName("rotate") ROTATE("rotate"),
        @SerialName("glide") GLIDE("glide"),
        @SerialName("sweep") SWEEP("sweep"),
        @SerialName("zoom") ZOOM("zoom"),
        @SerialName("random") RANDOM("random");

        /** For jm_set_camera_motion. */
        val engineValue: Int get() = engineValue("camera", value)

        /** A tour, which goes its own way round: not still and not turning steadily. */
        val isTour: Boolean get() = this != STILL && this != ROTATE

        companion object {
            fun of(engineValue: Int): CameraMotion = entries.firstOrNull { it.engineValue == engineValue } ?: STILL
        }
    }

    /**
     * The `follow` query parameter: whom the camera follows in a pattern with several jugglers, nobody (no
     * parameter), the middle of them all, or juggler A to H.
     */
    @Serializable
    enum class Follow(override val value: String) : LinkValue {
        @SerialName("off") OFF("off"),
        @SerialName("all") ALL("all"),
        @SerialName("a") A("a"),
        @SerialName("b") B("b"),
        @SerialName("c") C("c"),
        @SerialName("d") D("d"),
        @SerialName("e") E("e"),
        @SerialName("f") F("f"),
        @SerialName("g") G("g"),
        @SerialName("h") H("h");

        /** For jm_set_follow. */
        val engineValue: Int get() = engineValue("follow", value)

        companion object {
            /** The follows a pattern with that many jugglers offers, in order. */
            fun choices(jugglers: Int): List<Follow> =
                if (jugglers > 1) entries.take(2 + min(jugglers, 8)) else listOf(OFF)
        }
    }

    /** The `trails` query parameter: a dotted line along each object's path. */
    @Serializable
    enum class Trails(override val value: String) : LinkValue {
        @SerialName("off") OFF("off"),
        @SerialName("air") AIR("air"),
        @SerialName("full") FULL("full");

        val engineValue: Int get() = engineValue("trails", value)
    }

    /** Query string without "?", omitting defaults exactly like the web app. */
    val query: String get() = Native.stateToQuery(Core.encode(this)) ?: ""

    /** Link to the web app with this state. */
    val webLink: String get() = query.let { if (it.isEmpty()) WEB_URL else "$WEB_URL?$it" }

    @Serializable
    internal data class Schema(
        val defaults: AppState,
        val ranges: Ranges,
        val choices: Map<String, List<Choice>>,
    ) {
        @Serializable
        data class Range(val min: Double, val max: Double, val step: Double? = null)

        @Serializable
        data class Ranges(
            val hr: Range, val dr: Range, val speed: Range, val feedWidth: Range, val randomizeInterval: Range,
        )

        @Serializable
        data class Choice(val value: String? = null, val engine: Int? = null)
    }

    companion object {
        const val WEB_URL = "https://jugglemaster.net/"

        /** Every link setting's default, the numbers' ranges and the engine's values (jm_state_schema). */
        internal val schema: Schema = checkNotNull(Core.decode<Schema>(Native.stateSchema())) {
            "jm_state_schema does not read"
        }

        val defaults: AppState get() = schema.defaults
        val speedRange: ClosedFloatingPointRange<Double> = schema.ranges.speed.min..schema.ranges.speed.max
        val defaultSpeed: Double = schema.defaults.speed

        /** The engine's widest feed (jm_get_feed_width_count() - 1), and the default width (about 1.6 m). */
        val widestFeed: Int = schema.ranges.feedWidth.max.toInt()
        val defaultFeedWidth: Int = schema.defaults.feedWidth

        /** Reads a query string (with or without the leading "?"); missing or invalid values take the defaults. */
        fun fromQuery(query: String): AppState = Core.decode<AppState>(Native.stateFromQuery(query)) ?: defaults

        /** Reads the query of a web share link or a `jugglemaster://` deep link. */
        fun fromUri(uri: Uri): AppState = fromQuery(uri.encodedQuery ?: "")

        /** The engine's value for a setting's value (jm_set_floor, jm_set_stage, ...). */
        private fun engineValue(setting: String, value: String): Int =
            schema.choices[setting]?.firstOrNull { it.value == value }?.engine ?: 0
    }
}

/** Limits and defaults from src/jmlib/jmlib.h, as the links keep them (jm_state_schema). */
object PatternDefaults {
    val hr: Double = AppState.schema.defaults.hr
    val dr: Double = AppState.schema.defaults.dr
    const val STYLE = "Normal"

    /** What older links and saved patterns call "juggle this with JuggleSaver". */
    const val JUGGLE_SAVER_STYLE = "JuggleSaver"
}
