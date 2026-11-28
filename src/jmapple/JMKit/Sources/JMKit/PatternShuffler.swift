import Foundation

/// Picks library patterns at random for the screensaver and the apps' Randomize mode (port of
/// `src/jmwasm/ui/src/lib/patterns/shuffle.ts`; keep the two in step).
///
/// Tutorials, joke categories and extreme patterns are left out, at least every `passingEvery`-th pick is a
/// passing pattern, and none of the last `recentLimit` picks comes up again.
public struct PatternShuffler: Sendable {
    public struct Pick: Equatable, Sendable {
        public var pattern: Pattern
        /// The object type to juggle it with; nil keeps the pattern's own objects.
        public var object: AppState.Object?
        /// Show it in 2D: now and then for JuggleMaster patterns (the screensaver uses this; Randomize leaves
        /// the mode to the user).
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

    /// Category names (or their start) that are tutorials, jokes or deliberately extreme.
    static let excludedCategories = [
        "Numbers", "Stupid Patterns", "Valid patterns in my /usr/share/dict/words", "Are You God?",
        "Hard to Impossible",
    ]

    private let solo: [Pattern]
    private let passing: [Pattern]
    private var recent: [String] = []
    private var sincePassing = 0

    /// `objectCount` and `jugglerCount` come from the engine; 0 objects means no engine juggles it.
    public init(patterns: [Pattern], objectCount: (Pattern) -> Int, jugglerCount: (Pattern) -> Int) {
        var solo: [Pattern] = []
        var passing: [Pattern] = []
        for pattern in patterns where !Self.isExcluded(category: pattern.categoryName) {
            guard Self.objectRange.contains(objectCount(pattern)) else { continue }
            if jugglerCount(pattern) > 1 {
                passing.append(pattern)
            } else {
                solo.append(pattern)
            }
        }
        self.solo = solo
        self.passing = passing
    }

    public var candidateCount: Int { solo.count + passing.count }

    static func isExcluded(category: String) -> Bool {
        category.contains("Step By Step") || excludedCategories.contains { category.hasPrefix($0) }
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

        let object: AppState.Object? =
            if wantPassing {
                [.club, .fish].randomElement(using: &rng)
            } else if pattern.isJuggleSaver {
                nil
            } else {
                [.ball, .club, .ring].randomElement(using: &rng)
            }
        let twoD = !pattern.isJuggleSaver && Int.random(in: 0..<Self.twoDOneIn, using: &rng) == 0
        return Pick(pattern: pattern, object: object, twoD: twoD)
    }

    public mutating func next() -> Pick? {
        var rng = SystemRandomNumberGenerator()
        return next(using: &rng)
    }
}
