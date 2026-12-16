package net.jugglemaster.kit

import android.content.res.AssetManager
import java.io.IOException
import kotlinx.serialization.SerialName
import kotlinx.serialization.Serializable
import net.jugglemaster.engine.Native

/** The engine a pattern version is written for. */
@Serializable
enum class EngineId {
    @SerialName("jm") JM,
    @SerialName("js") JS,
}

/** A pattern's JuggleMaster version, as written. */
@Serializable
data class JmVersion(
    val site: String,
    val style: String = PatternDefaults.STYLE,
    val hr: Double = PatternDefaults.hr,
    val dr: Double = PatternDefaults.dr,
    @SerialName("object") val objects: String? = null,
)

/** A pattern's JuggleSaver version, as written. */
@Serializable
data class JsVersion(
    val site: String,
    /** Height ratio; a bounce pattern keeps its gravity, so a lower one is a faster tempo. Null for the default. */
    val hr: Double? = null,
    /** For throws without an object letter. */
    @SerialName("object") val objects: String? = null,
    /** A site made for one object type ("ball", "club", "ring", "fish"), played when that object is chosen. */
    val sites: Map<String, String> = emptyMap(),
)

/** A version's site and style, and its height and dwell ratios. */
@Serializable
data class VersionPlay(
    val site: String,
    val style: String = PatternDefaults.STYLE,
    val hr: Double = PatternDefaults.hr,
    val dr: Double = PatternDefaults.dr,
)

/** What the apps read off a pattern (`jm_pattern_derive` in jm_core.h). */
@Serializable
data class PatternDerived(
    val sites: List<String> = emptyList(),
    val open: Open = Open(),
    val plays: Plays = Plays(),
    val siteVersions: Map<String, EngineId> = emptyMap(),
    val toy: Boolean = false,
    val shownSite: String = "",
) {
    /** The version it opens in, by the fixed engine; none for each pattern's own. */
    @Serializable
    data class Open(
        @SerialName("") val none: EngineId = EngineId.JM,
        val jm: EngineId = EngineId.JM,
        val js: EngineId = EngineId.JM,
    )

    @Serializable
    data class Plays(
        val jm: VersionPlay? = null,
        val js: VersionPlay? = null,
        /** JuggleSaver's sites for one object type. */
        val jsObjects: Map<String, VersionPlay>? = null,
    )
}

/** A library pattern (data/library) as written, with what the apps read off it. */
@Serializable
data class Pattern(
    val id: String,
    val name: String,
    /** Ids of categories without children; the first is the pattern's home. */
    val categories: List<String>,
    val credits: List<String> = emptyList(),
    val tags: List<String> = emptyList(),
    val objects: Int = 3,
    val jugglers: Int = 1,
    /** The version that opens from the library, when there are both. */
    val prefer: EngineId? = null,
    /** Never played in the other engine. */
    val only: EngineId? = null,
    /** The style its objects take while their kind's style is random (jm_set_pattern_object_style). */
    val objectStyle: String? = null,
    val jm: JmVersion? = null,
    val js: JsVersion? = null,
    val derived: PatternDerived = PatternDerived(),
) {
    val isToy: Boolean get() = derived.toy

    fun hasVersion(engine: EngineId): Boolean = if (engine == EngineId.JM) jm != null else js != null

    /** The version it opens in: the only one, the fixed engine's, the preferred one, else JuggleSaver's. */
    fun openVersion(fixed: EngineId? = null): EngineId = when (fixed) {
        EngineId.JM -> derived.open.jm
        EngineId.JS -> derived.open.js
        null -> derived.open.none
    }

    /** What a version plays: JuggleSaver's site for the chosen object ("ball", "club", ...) when it has one. */
    fun play(engine: EngineId, objects: String? = null): VersionPlay? {
        if (engine == EngineId.JS && objects != null) derived.plays.jsObjects?.get(objects)?.let { return it }
        return if (engine == EngineId.JM) derived.plays.jm else derived.plays.js
    }

    /** Every site the pattern is written with. */
    val sites: List<String> get() = derived.sites

    /** The site it opens with, for showing after its name: none when long, placed or the name itself. */
    val shownSite: String? get() = derived.shownSite.ifEmpty { null }

    /** The name to show next to the siteswap, or null when it only repeats `site`. */
    fun title(site: String): String? = Core.decode<String>(Native.patternTitle(name, site))
}

@Serializable
data class Category(
    val id: String,
    val name: String,
    /** Names from the top category down to this one. */
    val path: List<String> = listOf(name),
    val parentId: String? = null,
    /** Holds patterns; the others hold categories. */
    @SerialName("leaf") val isLeaf: Boolean = true,
) {
    /** Its path for showing it on its own: "Passing › 2 jugglers › 6 clubs". */
    val label: String get() = path.joinToString(" › ")
}

/** The categories with patterns under one parent, as the menus list them. */
data class CategoryGroup(val title: String, val categories: List<Category>)

@Serializable
private data class GroupJson(val title: String, val categories: List<String>)

@Serializable
private data class NextJson(val categoryId: String, val pattern: String)

@Serializable
private data class IndexFilesJson(val files: List<String>)

/** The pattern being juggled, as a link records it. */
@Serializable
data class CurrentPattern(
    val name: String,
    val site: String,
    val categoryId: String,
    val style: String,
    val fromLibrary: Boolean,
)

/**
 * The pattern library (data/library) as the shared core reads it (`jm_library_*` in jm_core.h). Queries go to
 * the core, which names patterns and categories by id. A library is read once and never changed, so any thread
 * may query it; it lives until [close].
 */
class PatternLibrary private constructor(internal val handle: Long, json: LibraryJson) : AutoCloseable {
    /** Every category, parents before their children, in the library's order. */
    val categories: List<Category> = json.categories
    val patterns: List<Pattern> = json.patterns

    /** JuggleMaster styles by name: rows of catch x, catch y, throw x, throw y. */
    val styles: Map<String, ByteArray> = json.styles.mapValues { (_, rows) ->
        ByteArray(rows.size) { rows[it].coerceIn(-128, 127).toByte() }
    }

    private val patternsById: Map<String, Pattern> = patterns.asReversed().associateBy { it.id }
    private val categoriesById: Map<String, Category> = categories.asReversed().associateBy { it.id }

    /** The categories with patterns, grouped under their parent's path. */
    val categoryGroups: List<CategoryGroup> =
        (Core.decode<List<GroupJson>>(Native.libraryCategoryGroups(handle)) ?: emptyList()).map { group ->
            CategoryGroup(group.title, group.categories.mapNotNull { category(it) })
        }

    @Serializable
    internal data class LibraryJson(
        val categories: List<Category>,
        val patterns: List<Pattern>,
        val styles: Map<String, List<Int>> = emptyMap(),
    )

    private var keyTable: String? = null

    override fun close() = Native.libraryFree(handle)

    private fun ids(result: String?): List<String> = Core.decode<List<String>>(result) ?: emptyList()

    /** The library's patterns with these ids, in that order. */
    private fun patterns(ids: List<String>): List<Pattern> = ids.mapNotNull { patternsById[it] }

    fun patterns(categoryId: String): List<Pattern> = patterns(ids(Native.libraryPatternsIn(handle, categoryId)))

    fun category(id: String): Category? = categoriesById[id]

    fun pattern(id: String?): Pattern? = patternsById[id]

    /** The library pattern being juggled, or null for a typed siteswap. */
    fun findCurrent(current: CurrentPattern): Pattern? =
        pattern(Native.libraryFindCurrent(handle, Core.encode(current)))

    /** The category a pattern is browsed in: the link's when the pattern is in it, else its home. */
    fun currentCategory(pattern: Pattern, current: CurrentPattern): String? =
        Native.libraryCurrentCategory(handle, pattern.id, Core.encode(current))?.ifEmpty { null }

    /** The pattern `step` places on in the current one's category, wrapping at either end. */
    fun adjacentPattern(current: CurrentPattern, step: Int): Pattern? =
        pattern(Native.libraryAdjacentPattern(handle, Core.encode(current), step))

    /**
     * The category `step` places on from the current pattern's, in the order the menus list them (those with
     * patterns, wrapping), and its first pattern; from a typed siteswap, the first or last category.
     */
    fun adjacentCategory(current: CurrentPattern, step: Int): Pair<String, Pattern>? {
        val next = Core.decode<NextJson>(Native.libraryAdjacentCategory(handle, Core.encode(current), step)) ?: return null
        return pattern(next.pattern)?.let { next.categoryId to it }
    }

    /**
     * A pattern written with this site: one named `name` first, then one in `categoryId`, then one whose
     * version with that site has `style`.
     */
    fun findPattern(site: String, name: String = "", categoryId: String = "", style: String = ""): Pattern? =
        pattern(Native.libraryFind(handle, site, name, categoryId, style))

    /**
     * Partial, case-insensitive match on name and sites; with `keyOf` (the engine's same-throws key), text that
     * is a site also finds the same pattern in another notation.
     */
    fun search(text: String, keyOf: ((String) -> String)? = null): List<Pattern> {
        // words can read as sites (a, b, c are throws); only text with a digit is searched by its throws
        val byKey = keyOf != null && text.any { it.isDigit() }
        val key = if (byKey) keyOf(text.trim()) else ""
        val keys = if (byKey) keyTable(keyOf) else "null"
        return patterns(ids(Native.librarySearch(handle, text, key, keys)))
    }

    /** The patterns' same-throws keys, made on the first search by throws. */
    private fun keyTable(keyOf: (String) -> String): String =
        keyTable ?: Core.encode(patterns.asReversed().associate { it.id to keyOf(it.sites.firstOrNull() ?: "") })
            .also { keyTable = it }

    /** The library as JuggleMaster's patterns.jm (the patterns with a JuggleMaster version). */
    fun exportJuggleMaster(): String = Native.libraryExportJm(handle) ?: ""

    /** The library as JuggleSaver's pattern list (the patterns with a JuggleSaver version). */
    fun exportJuggleSaver(): String = Native.libraryExportJs(handle) ?: ""

    companion object {
        /** JuggleMaster's built-in Normal (jmlib.cpp), which a classic file defines like any other style. */
        val normalRows: List<Int> = Core.decode<List<Int>>(Native.libraryStyleRows(0, PatternDefaults.STYLE))
            ?: emptyList()

        /** A style as a classic file writes it: %name, then {catch x, catch y}{throw x, throw y} a row. */
        fun styleBlock(name: String, rows: List<Int>): List<String> =
            Core.decode<List<String>>(Native.styleBlock(name, Core.encode(rows))) ?: emptyList()

        /** The library from index.json and its pattern files, in the index's order. */
        @Throws(IOException::class)
        fun read(index: String, files: List<String>): PatternLibrary {
            val handle = Native.libraryNew(index)
            if (handle == 0L) throw IOException("index.json does not read")
            files.forEach { Native.libraryAddFile(handle, it) }
            val errors = Core.decode<List<String>>(Native.libraryErrors(handle)) ?: emptyList()
            val json = if (errors.isEmpty()) Core.decode<LibraryJson>(Native.libraryJson(handle)) else null
            if (json == null) {
                Native.libraryFree(handle)
                throw IOException(errors.joinToString("; ").ifEmpty { "The library does not read" })
            }
            return PatternLibrary(handle, json)
        }

        /** Loads the `library` folder (data/library) from the app's assets. */
        @Throws(IOException::class)
        fun load(assets: AssetManager, folder: String = "library"): PatternLibrary {
            fun text(name: String) = assets.open("$folder/$name").bufferedReader().use { it.readText() }
            val index = text("index.json")
            val files = Core.decode<IndexFilesJson>(index)?.files ?: throw IOException("index.json lists no files")
            return read(index, files.map(::text))
        }
    }
}
