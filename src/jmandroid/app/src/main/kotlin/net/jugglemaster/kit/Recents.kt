package net.jugglemaster.kit

import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.setValue
import kotlinx.serialization.KSerializer
import kotlinx.serialization.SerialName
import kotlinx.serialization.Serializable
import kotlinx.serialization.builtins.ListSerializer

/** An entry of a recents list, which may be starred. */
interface RecentItem<Self> {
    val isFavorite: Boolean

    fun withFavorite(favorite: Boolean): Self

    /** Whether `other` is the same entry (whatever its star), so that one replaces the other. */
    fun isSameEntry(other: Self): Boolean
}

/** A typed siteswap, as the web app keeps it. */
@Serializable
data class RecentSiteswap(
    val site: String,
    val style: String,
    @SerialName("favorite") override val isFavorite: Boolean = false,
) : RecentItem<RecentSiteswap> {
    override fun withFavorite(favorite: Boolean) = copy(isFavorite = favorite)

    override fun isSameEntry(other: RecentSiteswap) = site == other.site
}

/** A library pattern as it was played, as the web app keeps it. */
@Serializable
data class RecentPattern(
    val name: String,
    val data: String,
    val style: String,
    val categoryId: String,
    val categoryName: String,
    /** "js" for a JuggleSaver version. */
    val engine: String? = null,
    val hr: Double? = null,
    val dr: Double? = null,
    @SerialName("favorite") override val isFavorite: Boolean = false,
    /** The objects a favourite was saved with ("ball", "club", "ring"). */
    @SerialName("object") val objects: String? = null,
) : RecentItem<RecentPattern> {
    constructor(pattern: Pattern, play: VersionPlay, version: EngineId, category: Category?) : this(
        name = pattern.name, data = play.site, style = play.style, categoryId = category?.id ?: "",
        categoryName = category?.label ?: "",
        engine = if (version == EngineId.JS) AppState.Engine.JUGGLE_SAVER.value else null, hr = play.hr, dr = play.dr,
    )

    val isJuggleSaver: Boolean
        get() = engine == AppState.Engine.JUGGLE_SAVER.value || style == PatternDefaults.JUGGLE_SAVER_STYLE

    override fun withFavorite(favorite: Boolean) = copy(isFavorite = favorite)

    override fun isSameEntry(other: RecentPattern) = data == other.data && style == other.style
}

/** The most recent entries, favourites first, kept on the device as JSON under `key`. */
class RecentStore<Item : RecentItem<Item>>(
    private val key: String,
    private val serializer: KSerializer<Item>,
    private val storage: KeyValueStore,
    private val maxItems: Int = DEFAULT_MAX_ITEMS,
) {
    var items: List<Item> by mutableStateOf(
        storage.string(key)?.let {
            try {
                Core.json.decodeFromString(ListSerializer(serializer), it)
            } catch (_: IllegalArgumentException) {
                null
            }
        } ?: emptyList(),
    )
        private set

    fun replace(item: Item) = update(items.map { if (it.isSameEntry(item)) item else it })

    /** Puts `item` first; one already there keeps its star. */
    fun push(item: Item) {
        val starred = items.firstOrNull { it.isSameEntry(item) }?.isFavorite == true
        val pushed = if (starred) item.withFavorite(true) else item
        val rest = items.filter { !it.isSameEntry(item) }
        update(favoritesFirst(listOf(pushed) + rest))
    }

    fun remove(item: Item) = update(items.filter { !it.isSameEntry(item) })

    /** Stars or unstars the entry; `change` may alter the toggled entry, given its new star. */
    fun toggleFavorite(item: Item, change: ((Item, Boolean) -> Item)? = null) {
        update(
            favoritesFirst(
                items.map { entry ->
                    if (!entry.isSameEntry(item)) return@map entry
                    val toggled = entry.withFavorite(!entry.isFavorite)
                    change?.invoke(toggled, toggled.isFavorite) ?: toggled
                },
            ),
        )
    }

    private fun update(next: List<Item>) {
        items = next
        storage.set(key, Core.json.encodeToString(ListSerializer(serializer), next))
    }

    private fun favoritesFirst(items: List<Item>): List<Item> =
        items.filter { it.isFavorite } + items.filter { !it.isFavorite }.take(maxItems)

    companion object {
        const val DEFAULT_MAX_ITEMS = 10

        fun siteswaps(storage: KeyValueStore) = RecentStore("jm_recent_siteswaps", RecentSiteswap.serializer(), storage)

        fun patterns(storage: KeyValueStore) = RecentStore("jm_recent_patterns", RecentPattern.serializer(), storage)
    }
}
