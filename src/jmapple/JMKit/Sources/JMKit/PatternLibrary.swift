import Foundation
import JMCore

/// The engine a pattern version is written for.
public enum EngineId: String, Codable, Sendable, CaseIterable {
    case jm
    case js
}

/// An object type a pattern names: a JuggleMaster version's objects, or a JuggleSaver site made for one.
public enum ObjectName: String, Codable, Sendable, CaseIterable {
    case ball
    case club
    case ring
    case fish
}

/// A pattern's JuggleMaster version, as written.
public struct JmVersion: Codable, Hashable, Sendable {
    public var site: String
    public var style: String
    public var hr: Double
    public var dr: Double
    public var object: ObjectName?

    public init(
        site: String, style: String = PatternDefaults.style, hr: Double = PatternDefaults.hr,
        dr: Double = PatternDefaults.dr, object: ObjectName? = nil
    ) {
        self.site = site
        self.style = style
        self.hr = hr
        self.dr = dr
        self.object = object
    }

    public init(from decoder: any Decoder) throws {
        let c = try decoder.container(keyedBy: CodingKeys.self)
        site = try c.decode(String.self, forKey: .site)
        style = try c.decodeIfPresent(String.self, forKey: .style) ?? PatternDefaults.style
        hr = try c.decodeIfPresent(Double.self, forKey: .hr) ?? PatternDefaults.hr
        dr = try c.decodeIfPresent(Double.self, forKey: .dr) ?? PatternDefaults.dr
        object = try c.decodeIfPresent(ObjectName.self, forKey: .object)
    }
}

/// A pattern's JuggleSaver version, as written.
public struct JsVersion: Codable, Hashable, Sendable {
    public var site: String
    /// Height ratio; a bounce pattern keeps its gravity, so a lower one is a faster tempo. Nil for the default.
    public var hr: Double?
    /// For throws without an object letter.
    public var object: ObjectName?
    /// A site made for one object type, played when that object is chosen.
    public var sites: [ObjectName: String]

    public init(site: String, hr: Double? = nil, object: ObjectName? = nil, sites: [ObjectName: String] = [:]) {
        self.site = site
        self.hr = hr
        self.object = object
        self.sites = sites
    }

    enum CodingKeys: String, CodingKey {
        case site, hr, object, sites
    }

    public init(from decoder: any Decoder) throws {
        let c = try decoder.container(keyedBy: CodingKeys.self)
        site = try c.decode(String.self, forKey: .site)
        hr = try c.decodeIfPresent(Double.self, forKey: .hr)
        object = try c.decodeIfPresent(ObjectName.self, forKey: .object)
        let raw = try c.decodeIfPresent([String: String].self, forKey: .sites) ?? [:]
        sites = Dictionary(uniqueKeysWithValues: raw.compactMap { k, v in ObjectName(rawValue: k).map { ($0, v) } })
    }

    public func encode(to encoder: any Encoder) throws {
        var c = encoder.container(keyedBy: CodingKeys.self)
        try c.encode(site, forKey: .site)
        try c.encodeIfPresent(hr, forKey: .hr)
        try c.encodeIfPresent(object, forKey: .object)
        if !sites.isEmpty {
            try c.encode(Dictionary(uniqueKeysWithValues: sites.map { ($0.rawValue, $1) }), forKey: .sites)
        }
    }
}

/// A library pattern (data/library) as written, with what the apps read off it (`jm_pattern_derive` in jm_core.h).
public struct Pattern: Codable, Hashable, Identifiable, Sendable {
    public var id: String { didSet { derive() } }
    public var name: String { didSet { derive() } }
    /// Ids of categories without children; the first is the pattern's home.
    public var categories: [String] { didSet { derive() } }
    public var credits: [String]
    public var tags: [String] { didSet { derive() } }
    public var objects: Int
    public var jugglers: Int
    /// The version that opens from the library, when there are both.
    public var prefer: EngineId? { didSet { derive() } }
    /// Never played in the other engine.
    public var only: EngineId? { didSet { derive() } }
    /// The style its objects of the style's kind take while that kind's style is random
    /// (jm_set_pattern_object_style).
    public var objectStyle: String?
    public var jm: JmVersion? { didSet { derive() } }
    public var js: JsVersion? { didSet { derive() } }
    public private(set) var derived: PatternDerived

    public init(
        id: String, name: String, categories: [String], credits: [String] = [], tags: [String] = [],
        objects: Int = 3, jugglers: Int = 1, prefer: EngineId? = nil, only: EngineId? = nil,
        objectStyle: String? = nil, jm: JmVersion? = nil, js: JsVersion? = nil
    ) {
        self.id = id
        self.name = name
        self.categories = categories
        self.credits = credits
        self.tags = tags
        self.objects = objects
        self.jugglers = jugglers
        self.prefer = prefer
        self.only = only
        self.objectStyle = objectStyle
        self.jm = jm
        self.js = js
        derived = .none
        derive()
    }

    enum CodingKeys: String, CodingKey {
        case id, name, categories, credits, tags, objects, jugglers, prefer, only, objectStyle, jm, js, derived
    }

    public init(from decoder: any Decoder) throws {
        let c = try decoder.container(keyedBy: CodingKeys.self)
        id = try c.decode(String.self, forKey: .id)
        name = try c.decode(String.self, forKey: .name)
        categories = try c.decode([String].self, forKey: .categories)
        credits = try c.decodeIfPresent([String].self, forKey: .credits) ?? []
        tags = try c.decodeIfPresent([String].self, forKey: .tags) ?? []
        objects = try c.decode(Int.self, forKey: .objects)
        jugglers = try c.decode(Int.self, forKey: .jugglers)
        prefer = try c.decodeIfPresent(EngineId.self, forKey: .prefer)
        only = try c.decodeIfPresent(EngineId.self, forKey: .only)
        objectStyle = try c.decodeIfPresent(String.self, forKey: .objectStyle)
        jm = try c.decodeIfPresent(JmVersion.self, forKey: .jm)
        js = try c.decodeIfPresent(JsVersion.self, forKey: .js)
        derived = .none
        if let given = try c.decodeIfPresent(PatternDerived.self, forKey: .derived) {
            derived = given
        } else {
            derive()
        }
    }

    public func encode(to encoder: any Encoder) throws {
        var c = encoder.container(keyedBy: CodingKeys.self)
        try c.encode(id, forKey: .id)
        try c.encode(name, forKey: .name)
        try c.encode(categories, forKey: .categories)
        try c.encode(credits, forKey: .credits)
        try c.encode(tags, forKey: .tags)
        try c.encode(objects, forKey: .objects)
        try c.encode(jugglers, forKey: .jugglers)
        try c.encodeIfPresent(prefer, forKey: .prefer)
        try c.encodeIfPresent(only, forKey: .only)
        try c.encodeIfPresent(objectStyle, forKey: .objectStyle)
        try c.encodeIfPresent(jm, forKey: .jm)
        try c.encodeIfPresent(js, forKey: .js)
    }

    /// Patterns are the same when written the same: `derived` follows from the rest.
    public static func == (a: Pattern, b: Pattern) -> Bool {
        a.id == b.id && a.name == b.name && a.categories == b.categories && a.credits == b.credits && a.tags == b.tags
            && a.objects == b.objects && a.jugglers == b.jugglers && a.prefer == b.prefer && a.only == b.only
            && a.objectStyle == b.objectStyle && a.jm == b.jm && a.js == b.js
    }

    public func hash(into hasher: inout Hasher) {
        hasher.combine(id)
        hasher.combine(name)
        hasher.combine(jm)
        hasher.combine(js)
    }

    private mutating func derive() {
        derived = Core.decode(PatternDerived.self, jm_pattern_derive(Core.encode(self))) ?? .none
    }

    public var isToy: Bool { derived.toy }

    public func version(_ engine: EngineId) -> Bool {
        engine == .jm ? jm != nil : js != nil
    }

    /// The version it opens in: the only one, the fixed engine's, the preferred one, else JuggleSaver's.
    public func openVersion(fixed: EngineId? = nil) -> EngineId {
        switch fixed {
        case .jm: derived.open.jm
        case .js: derived.open.js
        case nil: derived.open.none
        }
    }

    /// What a version plays: JuggleSaver's site for the chosen object when it has one.
    public func play(_ engine: EngineId, object: ObjectName? = nil) -> VersionPlay? {
        if engine == .js, let object, let play = derived.plays.jsObjects?[object.rawValue] { return play }
        return engine == .jm ? derived.plays.jm : derived.plays.js
    }

    /// Every site the pattern is written with.
    public var sites: [String] { derived.sites }

    /// The version a site belongs to.
    public func version(ofSite site: String) -> EngineId? { derived.siteVersions[site] }

    /// The site it opens with, for showing after its name: none when long, placed or the name itself.
    public var shownSite: String? { derived.shownSite.isEmpty ? nil : derived.shownSite }

    /// The name to show next to the siteswap, or nil when it only repeats `site`.
    public func title(site: String) -> String? {
        Core.decode(String?.self, jm_pattern_title(name, site)) ?? nil
    }
}

/// What the apps read off a pattern (`jm_pattern_derive` in jm_core.h).
public struct PatternDerived: Codable, Hashable, Sendable {
    public struct Open: Codable, Hashable, Sendable {
        /// By the fixed engine, none for each pattern's own.
        public var none: EngineId
        public var jm: EngineId
        public var js: EngineId

        enum CodingKeys: String, CodingKey {
            case none = ""
            case jm, js
        }
    }

    public struct Plays: Codable, Hashable, Sendable {
        public var jm: VersionPlay?
        public var js: VersionPlay?
        /// JuggleSaver's sites for one object type.
        public var jsObjects: [String: VersionPlay]?
    }

    public var sites: [String]
    public var open: Open
    public var plays: Plays
    public var siteVersions: [String: EngineId]
    public var toy: Bool
    public var shownSite: String

    static let none = PatternDerived(
        sites: [], open: Open(none: .jm, jm: .jm, js: .jm), plays: Plays(), siteVersions: [:], toy: false,
        shownSite: "")
}

/// A version's site and style, and its height and dwell ratios.
public struct VersionPlay: Codable, Hashable, Sendable {
    public var site: String
    public var style: String = PatternDefaults.style
    public var hr: Double = PatternDefaults.hr
    public var dr: Double = PatternDefaults.dr
}

public struct Category: Hashable, Identifiable, Sendable, Decodable {
    public var id: String
    public var name: String
    /// Names from the top category down to this one.
    public var path: [String]
    public var parentId: String?
    /// Holds patterns; the others hold categories.
    public var isLeaf: Bool

    public init(id: String, name: String, path: [String]? = nil, parentId: String? = nil, isLeaf: Bool = true) {
        self.id = id
        self.name = name
        self.path = path ?? [name]
        self.parentId = parentId
        self.isLeaf = isLeaf
    }

    enum CodingKeys: String, CodingKey {
        case id, name, path, parentId
        case isLeaf = "leaf"
    }

    /// Its path for showing it on its own: "Passing › 2 jugglers › 6 clubs".
    public var label: String { path.joined(separator: " › ") }
}

/// Limits and defaults from src/jmlib/jmlib.h, as the links keep them (jm_state_schema).
public enum PatternDefaults {
    public static let hr = AppState.schema.defaults.hr
    public static let hrRange = AppState.schema.ranges.hr.min...AppState.schema.ranges.hr.max
    public static let dr = AppState.schema.defaults.dr
    public static let drRange = AppState.schema.ranges.dr.min...AppState.schema.ranges.dr.max
    public static let style = "Normal"
    /// What older links and saved patterns call "juggle this with JuggleSaver".
    public static let juggleSaverStyle = "JuggleSaver"
}

/// The pattern library (data/library) as the shared core reads it (`jm_library_*` in jm_core.h). Queries go to the
/// core, which names patterns and categories by id.
public struct PatternLibrary: Sendable {
    /// Every category, parents before their children, in the library's order.
    public let categories: [Category]
    public let patterns: [Pattern]
    /// JuggleMaster styles by name: rows of catch x, catch y, throw x, throw y.
    public let styles: [String: [Int8]]
    let core: CoreLibrary
    private let patternIndex: [String: Int]

    /// The library in the core; read once and never changed, so any thread may query it.
    final class CoreLibrary: @unchecked Sendable {
        let pointer: OpaquePointer

        init?(index: String, files: [String]) {
            guard let pointer = jm_library_new(index) else { return nil }
            self.pointer = pointer
            for file in files { jm_library_add_file(pointer, file) }
        }

        /// What did not read, file by file.
        var errors: [String] { Core.decode([String].self, jm_library_errors(pointer)) ?? [] }

        deinit { jm_library_free(pointer) }

        private let lock = NSLock()
        private var cachedKeys: [String: String]?

        /// The patterns' same-throws keys, made on the first search by throws.
        func keys(_ make: () -> [String: String]) -> [String: String] {
            lock.withLock {
                if let cachedKeys { return cachedKeys }
                let keys = make()
                cachedKeys = keys
                return keys
            }
        }
    }

    private struct LibraryJson: Decodable {
        var categories: [Category]
        var patterns: [Pattern]
        var styles: [String: [Int]]
    }

    private init?(core: CoreLibrary) {
        guard let json = Core.decode(LibraryJson.self, jm_library_json(core.pointer)) else { return nil }
        self.core = core
        categories = json.categories
        patterns = json.patterns
        styles = json.styles.mapValues { rows in rows.map { Int8(clamping: $0) } }
        patternIndex = Dictionary(json.patterns.enumerated().map { ($1.id, $0) }) { first, _ in first }
    }

    /// A library of these categories and patterns (made in code: tests, previews), read as data/library is: the
    /// categories as a tree from their parents (paths, leaves and order follow from it; one whose parent is
    /// missing is left out), the patterns as one file.
    public init(categories: [Category], patterns: [Pattern], styles: [String: [Int8]] = [:]) {
        struct Node: Encodable {
            var id: String
            var name: String
            var children: [Node]
        }
        func nodes(under parent: String?) -> [Node] {
            categories.filter { $0.parentId == parent }.map {
                Node(id: $0.id, name: $0.name, children: nodes(under: $0.id))
            }
        }
        struct Index: Encodable {
            var version = 1
            var files = ["patterns.json"]
            var categories: [Node]
            var styles: [String: [[Int]]]
        }
        let index = Index(
            categories: nodes(under: nil),
            styles: styles.mapValues { rows in
                stride(from: 0, to: rows.count - 3, by: 4).map { rows[$0..<$0 + 4].map(Int.init) }
            })
        let file = Core.encode(["patterns": patterns])
        guard let core = CoreLibrary(index: Core.encode(index), files: [file]), let library = Self(core: core) else {
            preconditionFailure("A library made in code does not read")
        }
        self = library
    }

    /// The pattern files `index.json` lists, by name.
    public static func files(inIndex index: Data) throws -> [String] {
        struct IndexFiles: Decodable { var files: [String] }
        return try JSONDecoder().decode(IndexFiles.self, from: index).files
    }

    /// The library from index.json and its pattern files, in the index's order.
    public init(index: Data, files: [Data]) throws {
        let text = { (data: Data) in String(decoding: data, as: UTF8.self) }
        let core = CoreLibrary(index: text(index), files: files.map(text))
        guard let core, core.errors.isEmpty, let library = Self(core: core) else {
            throw CocoaError(
                .fileReadCorruptFile,
                userInfo: [NSLocalizedFailureReasonErrorKey: core?.errors.joined(separator: "; ") ?? "index.json"])
        }
        self = library
    }

    /// Loads the `library` folder (data/library) from `bundle`.
    public static func load(from bundle: Bundle = .main) throws -> PatternLibrary {
        guard let folder = bundle.url(forResource: "library", withExtension: nil) else {
            throw CocoaError(.fileNoSuchFile, userInfo: [NSFilePathErrorKey: "library"])
        }
        return try load(folder: folder)
    }

    /// Loads index.json and its pattern files from `folder`.
    public static func load(folder: URL) throws -> PatternLibrary {
        let index = try Data(contentsOf: folder.appendingPathComponent("index.json"))
        let files = try Self.files(inIndex: index).map { try Data(contentsOf: folder.appendingPathComponent($0)) }
        return try PatternLibrary(index: index, files: files)
    }

    /// The library's patterns with these ids, in that order.
    func patterns(ids: [String]) -> [Pattern] {
        ids.compactMap { patternIndex[$0].map { patterns[$0] } }
    }

    private func ids(_ result: UnsafePointer<CChar>?) -> [String] {
        Core.decode([String].self, result) ?? []
    }

    public func patterns(in categoryId: String) -> [Pattern] {
        patterns(ids: ids(jm_library_patterns_in(core.pointer, categoryId)))
    }

    public func category(id: String) -> Category? {
        categories.first { $0.id == id }
    }

    public func pattern(id: String) -> Pattern? {
        patternIndex[id].map { patterns[$0] }
    }

    /// The categories with patterns, grouped under their parent's path.
    public var categoryGroups: [(title: String, categories: [Category])] {
        struct Group: Decodable {
            var title: String
            var categories: [String]
        }
        let groups = Core.decode([Group].self, jm_library_category_groups(core.pointer)) ?? []
        return groups.map { group in (group.title, group.categories.compactMap { category(id: $0) }) }
    }

    /// The pattern being juggled, as a link records it.
    public struct CurrentPattern: Encodable, Sendable {
        public var name: String
        public var site: String
        public var categoryId: String
        public var style: String
        public var fromLibrary: Bool

        public init(name: String, site: String, categoryId: String, style: String, fromLibrary: Bool) {
            self.name = name
            self.site = site
            self.categoryId = categoryId
            self.style = style
            self.fromLibrary = fromLibrary
        }
    }

    /// The library pattern being juggled, or nil for a typed siteswap.
    public func findCurrent(_ current: CurrentPattern) -> Pattern? {
        pattern(id: Core.string(jm_library_find_current(core.pointer, Core.encode(current))))
    }

    /// The category a pattern is browsed in: the link's when the pattern is in it, else its home.
    public func currentCategory(of pattern: Pattern, _ current: CurrentPattern) -> String? {
        let id = Core.string(jm_library_current_category(core.pointer, pattern.id, Core.encode(current)))
        return id.isEmpty ? nil : id
    }

    /// The pattern `step` places on in the current one's category, wrapping at either end.
    public func adjacentPattern(_ current: CurrentPattern, step: Int) -> Pattern? {
        pattern(id: Core.string(jm_library_adjacent_pattern(core.pointer, Core.encode(current), Int32(step))))
    }

    /// The category `step` places on from the current pattern's, in the order the menus list them (those with
    /// patterns, wrapping), and its first pattern; from a typed siteswap, the first or last category.
    public func adjacentCategory(_ current: CurrentPattern, step: Int) -> (categoryId: String, pattern: Pattern)? {
        struct Next: Decodable {
            var categoryId: String
            var pattern: String
        }
        guard
            let next = Core.decode(
                Next?.self, jm_library_adjacent_category(core.pointer, Core.encode(current), Int32(step))) ?? nil,
            let first = pattern(id: next.pattern)
        else { return nil }
        return (next.categoryId, first)
    }

    /// The categories under `parentId` (the top ones for nil), in order.
    public func children(of parentId: String?) -> [Category] {
        categories.filter { $0.parentId == parentId }
    }

    /// A pattern written with this site: one named `name` first, then one in `categoryId`, then one whose
    /// version with that site has `style`.
    public func findPattern(site: String, name: String = "", categoryId: String = "", style: String = "") -> Pattern? {
        pattern(id: Core.string(jm_library_find(core.pointer, site, name, categoryId, style)))
    }

    /// Partial, case-insensitive match on name and sites; with `keyOf` (the engine's same-throws key),
    /// text that is a site also finds the same pattern in another notation.
    public func search(_ text: String, keyOf: ((String) -> String)? = nil) -> [Pattern] {
        // words can read as sites (a, b, c are throws); only text with a digit is searched by its throws
        let byKey = keyOf != nil && text.contains(where: \.isNumber)
        let key = byKey ? keyOf?(text.trimmingCharacters(in: .whitespacesAndNewlines)) ?? "" : ""
        let keys = byKey ? Core.encode(keyTable(keyOf!)) : "null"
        return patterns(ids: ids(jm_library_search(core.pointer, text, key, keys)))
    }

    private func keyTable(_ keyOf: (String) -> String) -> [String: String] {
        core.keys { Dictionary(patterns.map { ($0.id, keyOf($0.sites.first ?? "")) }) { first, _ in first } }
    }
}
