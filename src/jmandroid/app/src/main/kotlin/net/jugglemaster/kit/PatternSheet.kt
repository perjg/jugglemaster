package net.jugglemaster.kit

import kotlinx.serialization.SerialName
import kotlinx.serialization.Serializable

/**
 * The current pattern as a sheet to read and print (`jm_get_pattern_sheet`, PatternSheetToJson in
 * src/jmlib/diagram.h): each juggler's start, throws and the passers' names for them.
 */
@Serializable
data class PatternSheet(
    val jugglers: Int,
    val objects: Int,
    val period: Int,
    val rows: List<Row>,
) {
    @Serializable
    data class Throw(
        /** Beats in the air: "4.5", "3", "4x". */
        @SerialName("v") val value: String,
        @SerialName("p") private val passFlag: Int,
        /** The catcher's letter, with more than two jugglers. */
        val to: String,
        /** "X" to the partner's same hand, "||" to the other hand, "" for a self. */
        @SerialName("m") val mark: String,
        /** The passers' name: "zap", "single", "heff"; "" when it has none. */
        @SerialName("w") val word: String,
    ) {
        val pass: Boolean get() = passFlag != 0
    }

    @Serializable
    data class Row(
        /** Objects in the left and right hand before the first throw. */
        val start: List<Int>,
        /** Hands that make the pattern's first throw: 1 right, 2 left, 3 both. */
        val first: Int,
        /**
         * Each beat's throws: one hand, or two for a juggler whose hands throw together; several throws from a
         * hand are a multiplex, none a 0.
         */
        val beats: List<List<List<Throw>>>,
    )

    private val allThrows: List<Throw> get() = rows.flatMap { row -> row.beats.flatMap { it.flatten() } }

    /** The words the sheet uses, in legend order. */
    val usedWords: List<String>
        get() {
            val used = allThrows.map { it.word }.toSet()
            return words.filter { it in used }
        }

    /** The pass marks the sheet uses, "X" before "||". */
    val usedMarks: List<String>
        get() {
            val used = allThrows.map { it.mark }.toSet()
            return listOf("X", "||").filter { it in used }
        }

    companion object {
        /** Null for the engine's "{}" (no pattern) or anything that does not read. */
        fun fromJson(json: String?): PatternSheet? = Core.decode<PatternSheet>(json)?.takeIf { it.rows.isNotEmpty() }

        fun letter(juggler: Int): String = ('A' + juggler).toString()

        /** The words in the order passers learn them, for the legend. */
        val words = listOf("zip", "flip", "zap", "self", "single", "heff", "double", "trelf", "triple")

        /** A beat's throws as one piece of text, each from `part`: "3", "[3/3p]", "(4,2x)", and `empty` for a 0. */
        fun text(beat: List<List<Throw>>, empty: String = "0", part: (Throw) -> String): String {
            fun hand(throws: List<Throw>): String = when (throws.size) {
                0 -> empty
                1 -> part(throws[0])
                else -> throws.joinToString("/", "[", "]", transform = part)
            }
            return if (beat.size == 1) hand(beat[0]) else beat.joinToString(",", "(", ")") { hand(it) }
        }
    }
}
