import Foundation
import JMCore

/// The siteswap generator's choices, kept on the device under `jm_generator` in the web's JSON form, not in the link:
/// what is shared is the pattern played. Defaults, ranges and the engine's arguments come from `jm_generator_*` in
/// jm_core.h. Read stored choices with `init(storage:)`, which keeps them to their ranges; decoding expects every
/// field.
public struct GeneratorOptions: Codable, Equatable, Sendable {
    public enum Kind: String, Codable, CaseIterable, Sendable {
        case async, sync, passing
    }

    public enum Bounce: String, Codable, CaseIterable, Sendable {
        case off, lift, force
    }

    private struct Schema: Decodable, Sendable {
        struct Range: Decodable, Sendable {
            var min: Int
            var max: Int
        }
        var defaults: GeneratorOptions
        var ranges: [String: Range]
        var limit: Int
    }

    private static let schema = Core.decode(Schema.self, jm_generator_schema())!
    private static func range(_ key: String) -> ClosedRange<Int> {
        guard let range = schema.ranges[key] else { preconditionFailure("jm_generator_schema has no range \(key)") }
        return range.min...range.max
    }

    public static let objectsRange = range("objects")
    public static let periodRange = range("period")
    public static let maxThrowRange = range("maxThrow")
    public static let limit = schema.limit
    public static let storageKey = "jm_generator"

    public var kind: Kind
    public var objects: Int
    /// Patterns of up to this many beats
    public var period: Int
    public var maxThrow: Int
    public var multiplex: Bool
    public var bounce: Bounce
    public var prime: Bool
    public var ground: Bool
    public var no0: Bool
    public var no2: Bool

    public init() {
        self = Self.schema.defaults
    }

    /// jm_generate's arguments for these choices.
    public struct EngineArguments: Decodable, Equatable, Sendable {
        public var kind: Int32
        public var objects: Int32
        public var maxPeriod: Int32
        public var maxThrow: Int32
        public var multiplex: Int32
        public var bounce: Int32
        public var flags: Int32
        public var limit: Int32
    }

    public var engineArguments: EngineArguments {
        Core.decode(EngineArguments.self, jm_generator_args(Core.encode(self)))!
    }

    /// generator.h: GEN_GROUND | GEN_PRIME | GEN_NO0 | GEN_NO2
    public var engineFlags: Int32 { engineArguments.flags }

    /// Bounce is not offered with multiplex: the engine bounces no multiplex.
    public var effectiveBounce: Bounce { multiplex ? .off : bounce }

    /// The choices kept in `storage`, within their ranges.
    public init(storage: any KeyValueStore) {
        self = Core.decode(Self.self, jm_generator_options(storage.string(forKey: Self.storageKey) ?? "null")) ?? Self()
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
