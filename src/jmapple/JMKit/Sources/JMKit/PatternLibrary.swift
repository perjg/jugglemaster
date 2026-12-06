import Foundation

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
        try c.encodeIfPresent(object, forKey: .object)
        if !sites.isEmpty {
            try c.encode(Dictionary(uniqueKeysWithValues: sites.map { ($0.rawValue, $1) }), forKey: .sites)
        }
    }
}

/// A library pattern (data/library; web: src/jmwasm/ui/src/lib/patterns/library.ts, keep the two in step).
public struct Pattern: Codable, Hashable, Identifiable, Sendable {
    public var id: String
    public var name: String
    /// Ids of categories without children; the first is the pattern's home.
    public var categories: [String]
    public var credits: [String]
    public var tags: [String]
    public var objects: Int
    public var jugglers: Int
    /// The version that opens from the library, when there are both.
    public var prefer: EngineId?
    /// Never played in the other engine.
    public var only: EngineId?
    public var jm: JmVersion?
    public var js: JsVersion?

    public init(
        id: String, name: String, categories: [String], credits: [String] = [], tags: [String] = [],
        objects: Int = 3, jugglers: Int = 1, prefer: EngineId? = nil, only: EngineId? = nil,
        jm: JmVersion? = nil, js: JsVersion? = nil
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
        self.jm = jm
        self.js = js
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
        jm = try c.decodeIfPresent(JmVersion.self, forKey: .jm)
        js = try c.decodeIfPresent(JsVersion.self, forKey: .js)
    }

    public var isToy: Bool { tags.contains("toy") }

    public func version(_ engine: EngineId) -> Bool {
        engine == .jm ? jm != nil : js != nil
    }

    /// The version it opens in: the only one, the fixed engine's, the preferred one, else JuggleSaver's.
    public func openVersion(fixed: EngineId? = nil) -> EngineId {
        if let only { return only }
        if let fixed, version(fixed) { return fixed }
        if let prefer { return prefer }
        return js != nil ? .js : .jm
    }

    /// What a version plays: JuggleSaver's site for the chosen object when it has one.
    public func play(_ engine: EngineId, object: ObjectName? = nil) -> VersionPlay? {
        switch engine {
        case .jm:
            guard let jm else { return nil }
            return VersionPlay(site: jm.site, style: jm.style, hr: jm.hr, dr: jm.dr)
        case .js:
            guard let js else { return nil }
            return VersionPlay(site: object.flatMap { js.sites[$0] } ?? js.site, hr: js.hr ?? PatternDefaults.hr)
        }
    }

    /// Every site the pattern is written with.
    public var sites: [String] {
        var sites: [String] = []
        if let jm { sites.append(jm.site) }
        if let js { sites += [js.site] + js.sites.values.sorted() }
        return sites
    }

    /// The version a site belongs to.
    public func version(ofSite site: String) -> EngineId? {
        if let js, js.site == site || js.sites.values.contains(site) { return .js }
        return jm?.site == site ? .jm : nil
    }

    /// The site it opens with, for showing after its name: none when long, placed or the name itself.
    public var shownSite: String? {
        guard let site = play(openVersion())?.site else { return nil }
        let placed = site.contains("@(") || site.contains(">(")
        return site.count > 24 || placed || site == name ? nil : site
    }

    /// The name to show next to the siteswap, or nil when it only repeats `site`.
    public func title(site: String) -> String? {
        let squeezed = { (text: String) in text.filter { !$0.isWhitespace }.lowercased() }
        return squeezed(name) == squeezed(site) ? nil : name
    }
}

/// A version's site and style, and its height and dwell ratios.
public struct VersionPlay: Equatable, Sendable {
    public var site: String
    public var style: String = PatternDefaults.style
    public var hr: Double = PatternDefaults.hr
    public var dr: Double = PatternDefaults.dr
}

public struct Category: Hashable, Identifiable, Sendable {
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

    /// Its path for showing it on its own: "Passing › 2 jugglers › 6 clubs".
    public var label: String { path.joined(separator: " › ") }
}

/// Limits and defaults from src/jmlib/jmlib.h.
public enum PatternDefaults {
    public static let hr = 0.17
    public static let hrRange = 0.04...1.0
    public static let dr = 0.5
    public static let drRange = 0.1...0.9
    public static let style = "Normal"
    /// What older links and saved patterns call "juggle this with JuggleSaver".
    public static let juggleSaverStyle = "JuggleSaver"
}

public struct PatternLibrary: Sendable {
    /// Every category, parents before their children, in the library's order.
    public var categories: [Category]
    public var patterns: [Pattern]
    /// JuggleMaster styles by name: rows of catch x, catch y, throw x, throw y.
    public var styles: [String: [Int8]]

    public init(categories: [Category], patterns: [Pattern], styles: [String: [Int8]] = [:]) {
        self.categories = categories
        self.patterns = patterns
        self.styles = styles
    }

    private struct CategoryJson: Decodable {
        var id: String
        var name: String
        var children: [CategoryJson]?
    }

    private struct IndexJson: Decodable {
        var version: Int
        var files: [String]
        var categories: [CategoryJson]
        var styles: [String: [[Int]]]
    }

    private struct FileJson: Decodable {
        var patterns: [Pattern]
    }

    /// The pattern files `index.json` lists, by name.
    public static func files(inIndex index: Data) throws -> [String] {
        try JSONDecoder().decode(IndexJson.self, from: index).files
    }

    /// The library from index.json and its pattern files, in the index's order.
    public init(index: Data, files: [Data]) throws {
        let decoded = try JSONDecoder().decode(IndexJson.self, from: index)
        var categories: [Category] = []
        func walk(_ nodes: [CategoryJson], _ parent: Category?) {
            for node in nodes {
                let category = Category(
                    id: node.id, name: node.name, path: (parent?.path ?? []) + [node.name], parentId: parent?.id,
                    isLeaf: node.children?.isEmpty ?? true)
                categories.append(category)
                walk(node.children ?? [], category)
            }
        }
        walk(decoded.categories, nil)
        let patterns = try files.flatMap { try JSONDecoder().decode(FileJson.self, from: $0).patterns }
        let styles = decoded.styles.mapValues { rows in rows.flatMap { $0.map { Int8(clamping: $0) } } }
        self.init(categories: categories, patterns: patterns, styles: styles)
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

    public func patterns(in categoryId: String) -> [Pattern] {
        patterns.filter { $0.categories.contains(categoryId) }
    }

    public func category(id: String) -> Category? {
        categories.first { $0.id == id }
    }

    public func pattern(id: String) -> Pattern? {
        patterns.first { $0.id == id }
    }

    /// The categories with patterns, grouped under their parent's path.
    public var categoryGroups: [(title: String, categories: [Category])] {
        var groups: [(title: String, categories: [Category])] = []
        for category in categories where category.isLeaf {
            let title =
                category.path.count > 1 ? category.path.dropLast().joined(separator: " › ") : category.name
            if let i = groups.firstIndex(where: { $0.title == title }) {
                groups[i].categories.append(category)
            } else {
                groups.append((title, [category]))
            }
        }
        return groups
    }

    /// The categories under `parentId` (the top ones for nil), in order.
    public func children(of parentId: String?) -> [Category] {
        categories.filter { $0.parentId == parentId }
    }

    /// A pattern written with this site: one named `name` first, then one in `categoryId`, then one whose
    /// version with that site has `style`.
    public func findPattern(site: String, name: String = "", categoryId: String = "", style: String = "") -> Pattern? {
        func narrow(_ pool: [Pattern], _ test: (Pattern) -> Bool) -> [Pattern] {
            let kept = pool.filter(test)
            return kept.isEmpty ? pool : kept
        }
        func styleOf(_ pattern: Pattern) -> String? {
            pattern.version(ofSite: site) == .jm ? pattern.jm?.style : PatternDefaults.style
        }
        let written = patterns.filter { $0.sites.contains(site) }
        let pool = narrow(narrow(narrow(written) { $0.name == name }) { $0.categories.contains(categoryId) }) {
            style.isEmpty || styleOf($0) == style
                || (style == PatternDefaults.juggleSaverStyle && styleOf($0) == PatternDefaults.style)
        }
        return pool.first
    }

    /// Partial, case-insensitive match on name and sites; with `keyOf` (the engine's same-throws key),
    /// text that is a site also finds the same pattern in another notation.
    public func search(_ text: String, keyOf: ((String) -> String)? = nil) -> [Pattern] {
        let text = text.trimmingCharacters(in: .whitespacesAndNewlines)
        let query = text.lowercased()
        // words can read as sites (a, b, c are throws); only text with a digit is searched by its throws
        let key = text.contains(where: \.isNumber) ? keyOf?(text) ?? "" : ""
        return patterns.filter { pattern in
            if query.isEmpty || pattern.name.lowercased().contains(query)
                || pattern.sites.contains(where: { $0.lowercased().contains(query) })
            {
                return true
            }
            guard !key.isEmpty, let keyOf, let site = pattern.sites.first else { return false }
            return keyOf(site) == key
        }
    }
}
