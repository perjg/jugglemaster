import Foundation
import Testing

@testable import JMKit

final class MemoryStore: KeyValueStore {
    var values: [String: Any] = [:]
    func data(forKey key: String) -> Data? { values[key] as? Data }
    func string(forKey key: String) -> String? { values[key] as? String }
    func set(_ value: Any?, forKey key: String) { values[key] = value }
}

@MainActor
struct RecentStoreTests {
    let storage = MemoryStore()

    func siteswap(_ site: String, favorite: Bool = false) -> RecentSiteswap {
        RecentSiteswap(site: site, style: "Normal", isFavorite: favorite)
    }

    @Test func pushMovesToFrontDedupesAndCaps() {
        let store = RecentStore<RecentSiteswap>(key: "k", storage: storage, maxItems: 3)
        for site in ["3", "441", "531", "3", "51"] {
            store.push(siteswap(site))
        }
        #expect(store.items.map(\.site) == ["51", "3", "531"])
    }

    @Test func favoritesSurviveOverflowAndReload() {
        let store = RecentStore<RecentSiteswap>.siteswaps(storage: storage)
        let favorites = ["3", "4", "5", "6", "7", "8", "9", "441", "531", "51", "423"]
        for site in favorites { store.push(siteswap(site, favorite: true)) }
        for n in 1...12 { store.push(siteswap("9\(n)")) }
        let saved = RecentStore<RecentSiteswap>.siteswaps(storage: storage)
        #expect(saved.items.filter(\.isFavorite).map(\.site) == Array(favorites.reversed()))
        #expect(saved.items.count == favorites.count + 10)
        saved.toggleFavorite(siteswap("3"))
        #expect(saved.items.count == favorites.count + 9)
        #expect(saved.items.first { !$0.isFavorite }?.site == "3")
    }

    @Test func favoritesStayFirstAndSurviveRepush() {
        let store = RecentStore<RecentSiteswap>(key: "k", storage: storage)
        store.push(siteswap("3"))
        store.push(siteswap("441"))
        store.toggleFavorite(siteswap("3"))
        #expect(store.items.map(\.site) == ["3", "441"])
        store.push(siteswap("531"))
        #expect(store.items.map(\.site) == ["3", "531", "441"])
        store.push(siteswap("3"))
        #expect(store.items.first?.isFavorite == true)
        store.toggleFavorite(siteswap("3"))
        #expect(store.items.map(\.site) == ["3", "531", "441"])
        #expect(store.items.allSatisfy { !$0.isFavorite })
    }

    @Test func removeAndPersistence() {
        let store = RecentStore<RecentSiteswap>(key: "k", storage: storage)
        store.push(siteswap("3"))
        store.push(siteswap("441", favorite: true))
        store.remove(siteswap("3"))
        let reloaded = RecentStore<RecentSiteswap>(key: "k", storage: storage)
        #expect(reloaded.items == [siteswap("441", favorite: true)])
    }

    @Test func patternsAreKeyedBySiteAndStyle() {
        let store = RecentStore<RecentPattern>.patterns(storage: storage)
        store.push(RecentPattern(name: "A", data: "3", style: "Normal", categoryId: "x", categoryName: "X"))
        store.push(RecentPattern(name: "B", data: "3", style: "Mills Mess", categoryId: "y", categoryName: "Y"))
        store.push(RecentPattern(name: "A again", data: "3", style: "Normal", categoryId: "z", categoryName: "Z"))
        #expect(store.items.map(\.name) == ["A again", "B"])
        #expect(storage.data(forKey: "jm_recent_patterns") != nil)
    }

    @Test func aFavouriteKeepsItsObjectUntilUnstarred() throws {
        let store = RecentStore<RecentPattern>.patterns(storage: storage)
        let item = RecentPattern(name: "A", data: "3", style: "Normal", categoryId: "x", categoryName: "X")
        store.push(item)
        store.toggleFavorite(item) { entry, favorite in entry.object = favorite ? "club" : nil }
        #expect(store.items.first?.object == "club" && store.items.first?.isFavorite == true)
        let reloaded = RecentStore<RecentPattern>.patterns(storage: storage)
        #expect(reloaded.items.first?.object == "club")
        store.toggleFavorite(item) { entry, favorite in entry.object = favorite ? "club" : nil }
        #expect(store.items.first?.object == nil && store.items.first?.isFavorite == false)
    }

    @Test func readsWebShapedJSONWithoutFavoriteFlag() throws {
        storage.values["jm_recent_siteswaps"] = Data(
            #"[{"site":"531","style":"Normal"},{"site":"3","style":"JuggleSaver","favorite":true}]"#.utf8)
        let store = RecentStore<RecentSiteswap>.siteswaps(storage: storage)
        #expect(store.items == [siteswap("531"), RecentSiteswap(site: "3", style: "JuggleSaver", isFavorite: true)])
    }

    @Test func corruptStorageStartsEmpty() {
        storage.values["k"] = Data("not json".utf8)
        #expect(RecentStore<RecentSiteswap>(key: "k", storage: storage).items.isEmpty)
    }

    @Test func recentPatternFromLibraryPattern() throws {
        let pattern = Pattern(
            id: "box", name: "Box", categories: ["box"], jm: JmVersion(site: "(2x,4)(4,2x)", style: "Box"),
            js: JsVersion(site: "(4,2x)(2x,4)"))
        let category = Category(id: "box", name: "Box", path: ["Tricks", "Box"])
        let recent = RecentPattern(
            pattern, playing: try #require(pattern.play(.js)), version: .js, category: category)
        #expect(recent.data == "(4,2x)(2x,4)" && recent.style == "Normal" && recent.isJuggleSaver)
        #expect(recent.categoryId == "box" && recent.categoryName == "Tricks › Box")
        let jm = RecentPattern(pattern, playing: try #require(pattern.play(.jm)), version: .jm, category: category)
        #expect(jm.style == "Box" && !jm.isJuggleSaver)
        let older = RecentPattern(
            name: "Box", data: "(4,2x)(2x,4)", style: "JuggleSaver", categoryId: "c", categoryName: "J")
        #expect(older.isJuggleSaver)
    }
}
