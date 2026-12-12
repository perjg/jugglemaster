import Foundation
import JMCore

/// Picks library patterns at random for the screensaver and the apps' Randomize mode (`jm_shuffler_*` in
/// jm_core.h).
///
/// Tutorials, toys and extreme patterns are left out, at least every `passingEvery`-th pick is a
/// passing pattern, and none of the last `recentLimit` picks comes up again. Now and then a pick plays in
/// the other engine, or in 2D. A shuffler is shared, not copied: every holder sees the same recent picks, and picks are
/// taken one at a time.
public final class PatternShuffler: @unchecked Sendable {
    public struct Pick: Equatable, Sendable {
        public var pattern: Pattern
        /// The version to play: now and then the pattern's other one, where it has one.
        public var version: EngineId
        /// Play the version's site in the other engine, where that engine juggles it.
        public var switchEngine = false
        /// The object type to juggle it with; nil keeps the pattern's own objects.
        public var object: AppState.Object?
        /// Show it in 2D, if it plays in JuggleMaster.
        public var twoD = false
    }

    private struct Settings: Decodable, Sendable {
        var objectsMin: Int
        var objectsMax: Int
        var passingEvery: Int
        var recentLimit: Int
        var twoDOneIn: Int
        var otherEngineOneIn: Int
    }

    private static let settings = Core.decode(Settings.self, jm_shuffler_settings())!

    public static let objectRange = settings.objectsMin...settings.objectsMax
    public static let passingEvery = settings.passingEvery
    public static let recentLimit = settings.recentLimit
    /// Seconds per pattern, unless the user picks another from `intervalRange` (in steps of `intervalStep`).
    public static let defaultInterval = AppState.schema.defaults.randomizeInterval
    public static let intervalRange =
        Int(AppState.schema.ranges.randomizeInterval.min)...Int(AppState.schema.ranges.randomizeInterval.max)
    public static let intervalStep = Int(AppState.schema.ranges.randomizeInterval.step ?? 1)
    /// One in this many JuggleMaster picks is shown in 2D.
    public static let twoDOneIn = settings.twoDOneIn
    /// One in this many picks plays in the other engine.
    public static let otherEngineOneIn = settings.otherEngineOneIn

    private let library: PatternLibrary
    private let pointer: OpaquePointer
    /// The patterns picks are made of, by id: the caller's own.
    private let byId: [String: Pattern]
    private let lock = NSLock()

    private struct PickJson: Decodable {
        var pattern: String
        var version: EngineId
        var switchEngine: Bool
        var object: AppState.Object?
        var twoD: Bool
    }

    /// Picks from a loaded library.
    public init(library: PatternLibrary) {
        self.library = library
        pointer = jm_shuffler_new(library.core.pointer)
        byId = Dictionary(library.patterns.map { ($0.id, $0) }) { first, _ in first }
    }

    /// Picks from patterns made in code.
    public init(patterns: [Pattern]) {
        library = PatternLibrary(categories: [], patterns: patterns)
        pointer = jm_shuffler_new(library.core.pointer)
        byId = Dictionary(patterns.map { ($0.id, $0) }) { first, _ in first }
    }

    deinit { jm_shuffler_free(pointer) }

    public var candidateCount: Int { Int(jm_shuffler_candidates(pointer)) }

    /// The next pattern, or nil if the library has none to offer.
    public func next(using rng: inout some RandomNumberGenerator) -> Pick? {
        let seed = UInt32.random(in: .min ... .max, using: &rng)
        let json = lock.withLock { Core.string(jm_shuffler_next(pointer, seed)) }
        guard let pick = json.withCString({ Core.decode(PickJson?.self, $0) }) ?? nil,
            let pattern = byId[pick.pattern]
        else { return nil }
        return Pick(
            pattern: pattern, version: pick.version, switchEngine: pick.switchEngine, object: pick.object,
            twoD: pick.twoD)
    }

    public func next() -> Pick? {
        var rng = SystemRandomNumberGenerator()
        return next(using: &rng)
    }
}
