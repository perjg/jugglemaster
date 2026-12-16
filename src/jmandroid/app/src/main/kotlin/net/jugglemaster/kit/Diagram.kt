package net.jugglemaster.kit

import kotlin.math.abs
import kotlin.math.hypot
import kotlinx.serialization.SerialName
import kotlinx.serialization.Serializable
import net.jugglemaster.engine.Native

/** The diagram drawn under the juggler (`diagram` query parameter). */
@Serializable
enum class DiagramMode(override val value: String) : LinkValue {
    @SerialName("ladder") LADDER("ladder"),
    @SerialName("causal") CAUSAL("causal"),
}

/** How the diagram colours throws (`dcolor` query parameter; plain is the default and not written). */
@Serializable
enum class DiagramColoring(override val value: String) : LinkValue {
    @SerialName("plain") PLAIN("plain"),
    @SerialName("throw") THROW("throw"),
    @SerialName("object") OBJECT("object"),
}

/**
 * Where the diagram goes (`dside` query parameter; bottom is not written): along the bottom with time left to
 * right, or down one side with time top to bottom.
 */
@Serializable
enum class DiagramSide(override val value: String) : LinkValue {
    @SerialName("left") LEFT("left"),
    @SerialName("bottom") BOTTOM("bottom"),
    @SerialName("right") RIGHT("right"),
}

/** A point as the core writes it. */
@Serializable
data class DiagramPoint(val x: Double, val y: Double)

/** A throw drawn in a diagram, which a tap can pick. */
interface DiagramNode {
    val at: DiagramPoint

    /** When the throw is made, on the diagram's clock. */
    val time: Double
    val label: String

    /** The throw being made now. */
    val current: Boolean

    /** Which side of its row the label goes: -1 above, 1 below. */
    val labelSide: Double
}

/**
 * The current pattern as the engine describes it (`jm_get_diagram`, src/jmlib/diagram.h): one period of throws,
 * in beats of one juggler. The layouts are the shared core's (`jm_layout_*` in jm_core.h).
 */
@Serializable
data class Diagram(
    val jugglers: Int,
    /** Beats; the throws repeat every period. */
    val period: Double,
    /** Per juggler: both hands throw at the same moments. */
    val sync: List<Boolean>,
    val throws: List<Throw>,
) {
    @Serializable
    data class Throw(
        @SerialName("j") val juggler: Int,
        /** 0 is the juggler's right hand. */
        @SerialName("h") val hand: Int,
        @SerialName("t") val time: Double,
        @SerialName("c") val catchTime: Double,
        @SerialName("tj") val toJuggler: Int,
        @SerialName("th") val toHand: Int,
        /** The throw as written: "5", "4x", "3p". */
        @SerialName("l") val label: String,
    )

    /** The engine's JSON it was read from, which the layouts are given. */
    @kotlinx.serialization.Transient
    private var source: String = ""

    /** Where a strip shows now, and how many points a beat takes. */
    @Serializable
    data class Timeline(
        val nowX: Double,
        val beatWidth: Double,
        /** Beats shown before and after now. */
        val before: Double,
        val after: Double,
    )

    /**
     * Points a strip needs: ladders two rails per juggler, causal diagrams one row per juggler and another for
     * each juggler whose hands throw together.
     */
    fun stripHeight(mode: DiagramMode): Double = Native.layoutStripHeight(mode.value, source)

    /** The ladder for `now` (beats, on the engine's clock) in a strip of the given size. */
    fun ladder(now: Double, width: Double, height: Double, objects: String? = null): LadderLayout? =
        Core.decode<LadderLayout>(Native.layoutDiagram("ladder", source, objects, now, width, height))

    /** The causal diagram for `now` in a strip of the given size. */
    fun causal(now: Double, width: Double, height: Double, objects: String? = null): CausalLayout? =
        Core.decode<CausalLayout>(Native.layoutDiagram("causal", source, objects, now, width, height))

    companion object {
        /** Null for the engine's "{}" (no pattern) or anything that does not read. */
        fun fromJson(json: String?): Diagram? {
            val diagram = Core.decode<Diagram>(json) ?: return null
            if (diagram.throws.isEmpty() || diagram.period <= 0 || diagram.jugglers <= 0) return null
            diagram.source = json ?: ""
            return diagram
        }

        /** Times come as decimals (thirds of a beat in three-person patterns), so compare them with some slack. */
        fun sameTime(a: Double, b: Double): Boolean = abs(a - b) < 1e-3

        /** About two periods, at least 8 and at most 16 beats, with now 0.3 of the way across. */
        fun timeline(period: Double, width: Double): Timeline =
            Core.decode<Timeline>(Native.layoutTimeline(period, width)) ?: Timeline(0.0, 0.0, 0.0, 0.0)

        /** The colour (0xRRGGBB) for a throw of this many beats: 1 to 9, and everything higher like 9. */
        fun valueColor(beats: Double): Int = Native.layoutValueColor(beats)

        /** The node a tap at (x, y) picks: the nearest within `reach` points. */
        fun <N : DiagramNode> node(nodes: List<N>, x: Double, y: Double, reach: Double = 16.0): N? =
            nodes.map { it to hypot(it.at.x - x, it.at.y - y) }.filter { it.second <= reach }.minByOrNull { it.second }
                ?.first
    }
}

/**
 * Ladder diagram layout: two rails per juggler (right hand above left), time running left to right, each throw
 * a curve from its hand at the throw to the catching hand at the catch.
 */
@Serializable
data class LadderLayout(
    val rails: List<Rail>,
    /** x of each visible beat: the ladder's rungs. */
    val rungs: List<Double>,
    val curves: List<Curve>,
    val nodes: List<Node>,
    val nowX: Double,
) {
    @Serializable
    data class Rail(val juggler: Int, val hand: Int, val y: Double)

    @Serializable
    data class Curve(
        /** "self", "cross", "hold" or "pass". */
        val kind: String,
        /** The throw's beats in the air and in the hand. */
        val beats: Double,
        val from: DiagramPoint,
        val control: DiagramPoint,
        val to: DiagramPoint,
        /** Where the object is along the curve now, if it is in the air. */
        @SerialName("object") val objectAt: DiagramPoint? = null,
        /** The colour (0xRRGGBB) of the object thrown, when the objects are given. */
        val objectColor: Int? = null,
    )

    @Serializable
    data class Node(
        override val at: DiagramPoint,
        override val time: Double,
        override val label: String,
        override val current: Boolean,
        override val labelSide: Double,
    ) : DiagramNode
}

/**
 * Causal diagram layout: one row per juggler (two, right above left, when its hands throw together), a node per
 * throw and an arrow from each throw to the throw it forces.
 */
@Serializable
data class CausalLayout(
    val rows: List<Row>,
    val arrows: List<Arrow>,
    val nodes: List<Node>,
    val nowX: Double,
) {
    @Serializable
    data class Row(
        val juggler: Int,
        /** The hand, for a juggler whose hands throw together; null when the row has both. */
        val hand: Int? = null,
        val y: Double,
    )

    @Serializable
    data class Arrow(
        val beats: Double,
        val from: DiagramPoint,
        val control: DiagramPoint,
        val to: DiagramPoint,
        val pass: Boolean,
        /** From the throw being made now. */
        val current: Boolean,
        val objectColor: Int? = null,
    )

    @Serializable
    data class Node(
        override val at: DiagramPoint,
        override val time: Double,
        override val label: String,
        override val current: Boolean,
        override val labelSide: Double,
    ) : DiagramNode
}
