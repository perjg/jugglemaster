import Foundation

/// Picks library patterns at random for the screensaver and the apps' Randomize mode (port of
/// `src/jmwasm/ui/src/lib/patterns/shuffle.ts`; keep the two in step).
///
/// Tutorials, toys and extreme patterns are left out, at least every `passingEvery`-th pick is a
/// passing pattern, and none of the last `recentLimit` picks comes up again. Now and then a pick plays in
/// the other engine, or in 2D.
public struct PatternShuffler: Sendable {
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

    public static let objectRange = 3...12
    public static let passingEvery = 5
    public static let recentLimit = 10
    /// Seconds per pattern, unless the user picks another from `intervalRange` (in steps of `intervalStep`).
    public static let defaultInterval = 20
    public static let intervalRange = 10...60
    public static let intervalStep = 5
    /// One in this many JuggleMaster picks is shown in 2D.
    public static let twoDOneIn = 15
    /// One in this many picks plays in the other engine.
    public static let otherEngineOneIn = 4

    /// Categories of tutorials and deliberately extreme patterns.
    static let excludedCategories = ["learn-3", "learn-4", "learn-5", "hard"]

    private let solo: [Pattern]
    private let passing: [Pattern]
    private var recent: [String] = []
    private var sincePassing = 0

    public init(patterns: [Pattern]) {
        var solo: [Pattern] = []
        var passing: [Pattern] = []
        for pattern in patterns where !Self.isExcluded(pattern) {
            guard Self.objectRange.contains(pattern.objects) else { continue }
            if pattern.jugglers > 1 {
                passing.append(pattern)
            } else {
                solo.append(pattern)
            }
        }
        self.solo = solo
        self.passing = passing
    }

    public var candidateCount: Int { solo.count + passing.count }

    /// A JuggleSaver site that bounces throws on the floor ("4B", "<4pB 3|3 4pB>"), which keeps its balls.
    static func bounces(_ pattern: Pattern) -> Bool {
        guard let site = pattern.js?.site else { return false }
        return site.range(of: "[0-9xp]\\^?B", options: .regularExpression) != nil
    }

    static func isExcluded(_ pattern: Pattern) -> Bool {
        pattern.isToy || pattern.categories.contains { excludedCategories.contains($0) }
    }

    /// The next pattern, or nil if the library has none to offer.
    public mutating func next(using rng: inout some RandomNumberGenerator) -> Pick? {
        let mustPass = sincePassing >= Self.passingEvery - 1
        let wantPassing = !passing.isEmpty && (mustPass || solo.isEmpty || Int.random(in: 0..<5, using: &rng) == 0)
        let pool = wantPassing ? passing : solo
        guard !pool.isEmpty else { return nil }

        let fresh = pool.filter { !recent.contains($0.id) }
        guard let pattern = (fresh.isEmpty ? pool : fresh).randomElement(using: &rng) else { return nil }

        recent.append(pattern.id)
        if recent.count > Self.recentLimit { recent.removeFirst() }
        sincePassing = wantPassing ? 0 : sincePassing + 1

        let own = pattern.openVersion()
        let other: EngineId = own == .js ? .jm : .js
        let otherEngine = pattern.only == nil && Int.random(in: 0..<Self.otherEngineOneIn, using: &rng) == 0
        let version = otherEngine && pattern.version(other) ? other : own
        let switchEngine = otherEngine && version == own
        let inJuggleSaver = (version == .js) != switchEngine

        // a JuggleSaver site brings its own objects and placements, and a bounce pattern bounces balls
        let object: AppState.Object? =
            if Self.bounces(pattern) {
                nil
            } else if wantPassing {
                [.club, .fish].randomElement(using: &rng)
            } else if inJuggleSaver {
                nil
            } else {
                [.ball, .club, .ring].randomElement(using: &rng)
            }
        let twoD = !inJuggleSaver && Int.random(in: 0..<Self.twoDOneIn, using: &rng) == 0
        return Pick(pattern: pattern, version: version, switchEngine: switchEngine, object: object, twoD: twoD)
    }

    public mutating func next() -> Pick? {
        var rng = SystemRandomNumberGenerator()
        return next(using: &rng)
    }
}
