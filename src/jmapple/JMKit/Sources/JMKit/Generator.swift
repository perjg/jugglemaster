import Foundation

/// The siteswap generator's choices (port of the web's lib/generator.ts), kept on the device under
/// `jm_generator` in the web's JSON form, not in the link: what is shared is the pattern played.
public struct GeneratorOptions: Codable, Equatable, Sendable {
    public enum Kind: String, Codable, CaseIterable, Sendable {
        case async, sync, passing
        /// generator.h: GEN_ASYNC, GEN_SYNC, GEN_PASSING
        public var engineValue: Int32 {
            switch self {
            case .async: 0
            case .sync: 1
            case .passing: 2
            }
        }
    }

    public enum Bounce: String, Codable, CaseIterable, Sendable {
        case off, lift, force
        /// generator.h: GEN_BOUNCE_*
        public var engineValue: Int32 {
            switch self {
            case .off: 0
            case .lift: 1
            case .force: 2
            }
        }
    }

    public static let objectsRange = 1...12
    public static let periodRange = 1...10
    public static let maxThrowRange = 1...15
    public static let limit = 500
    public static let storageKey = "jm_generator"

    public var kind = Kind.async
    public var objects = 3
    /// Patterns of up to this many beats
    public var period = 5
    public var maxThrow = 7
    public var multiplex = false
    public var bounce = Bounce.off
    public var prime = true
    public var ground = false
    public var no0 = true
    public var no2 = true

    public init() {}

    public init(from decoder: Decoder) throws {
        let c = try decoder.container(keyedBy: CodingKeys.self)
        let d = GeneratorOptions()
        func number(_ key: CodingKeys, _ range: ClosedRange<Int>, _ fallback: Int) -> Int {
            ((try? c.decodeIfPresent(Int.self, forKey: key)) ?? nil).map {
                min(max($0, range.lowerBound), range.upperBound)
            }
                ?? fallback
        }
        func flag(_ key: CodingKeys, _ fallback: Bool) -> Bool {
            ((try? c.decodeIfPresent(Bool.self, forKey: key)) ?? nil) ?? fallback
        }
        kind = ((try? c.decodeIfPresent(Kind.self, forKey: .kind)) ?? nil) ?? d.kind
        objects = number(.objects, Self.objectsRange, d.objects)
        period = number(.period, Self.periodRange, d.period)
        maxThrow = number(.maxThrow, Self.maxThrowRange, d.maxThrow)
        multiplex = flag(.multiplex, d.multiplex)
        bounce = ((try? c.decodeIfPresent(Bounce.self, forKey: .bounce)) ?? nil) ?? d.bounce
        prime = flag(.prime, d.prime)
        ground = flag(.ground, d.ground)
        no0 = flag(.no0, d.no0)
        no2 = flag(.no2, d.no2)
    }

    /// generator.h: GEN_GROUND | GEN_PRIME | GEN_NO0 | GEN_NO2
    public var engineFlags: Int32 {
        (ground ? 1 : 0) | (prime ? 2 : 0) | (no0 ? 4 : 0) | (no2 ? 8 : 0)
    }

    /// Bounce is not offered with multiplex: the engine bounces no multiplex.
    public var effectiveBounce: Bounce { multiplex ? .off : bounce }

    public init(storage: any KeyValueStore) {
        let data = storage.string(forKey: Self.storageKey).flatMap { $0.data(using: .utf8) }
        self = data.flatMap { try? JSONDecoder().decode(Self.self, from: $0) } ?? Self()
    }

    public func save(to storage: any KeyValueStore) {
        guard let data = try? JSONEncoder().encode(self) else { return }
        storage.set(String(decoding: data, as: UTF8.self), forKey: Self.storageKey)
    }
}

/// A pattern the generator lists.
public struct GeneratedPattern: Equatable, Sendable, Identifiable {
    public let site: String
    /// Passes through the ground state
    public let ground: Bool
    public var id: String { site }

    public init(site: String, ground: Bool) {
        self.site = site
        self.ground = ground
    }
}

/// What the generator lists, shorter periods first and highest throws first.
public struct GeneratorResult: Equatable, Sendable {
    public var patterns: [GeneratedPattern]
    /// The list stops short: there are more
    public var more: Bool

    public init(patterns: [GeneratedPattern] = [], more: Bool = false) {
        self.patterns = patterns
        self.more = more
    }

    /// From jm_generate's JSON: {"patterns":[{"site":"744","ground":1},...],"more":0}
    public init(json: String) {
        struct Json: Decodable {
            struct Pattern: Decodable {
                let site: String
                let ground: Int
            }
            let patterns: [Pattern]
            let more: Int
        }
        guard let data = json.data(using: .utf8), let decoded = try? JSONDecoder().decode(Json.self, from: data) else {
            self.init()
            return
        }
        self.init(
            patterns: decoded.patterns.map { GeneratedPattern(site: $0.site, ground: $0.ground == 1) },
            more: decoded.more == 1)
    }

    public var sites: [String] { patterns.map(\.site) }
}
