import Testing

@testable import JMKit

/// Deterministic generator for repeatable picks.
struct SplitMix64: RandomNumberGenerator {
    var state: UInt64
    mutating func next() -> UInt64 {
        state &+= 0x9E37_79B9_7F4A_7C15
        var z = state
        z = (z ^ (z >> 30)) &* 0xBF58_476D_1CE4_E5B9
        z = (z ^ (z >> 27)) &* 0x94D0_49BB_1331_11EB
        return z ^ (z >> 31)
    }
}

struct PatternShufflerTests {
    /// Jugglers are 2 for ids starting with "pass".
    static func pattern(
        _ id: String, category: String, version: EngineId = .jm, objects: Int = 3, tags: [String] = []
    ) -> Pattern {
        Pattern(
            id: id, name: id, categories: [category], tags: tags, objects: objects,
            jugglers: id.hasPrefix("pass") ? 2 : 1,
            jm: version == .jm ? JmVersion(site: String(objects)) : nil,
            js: version == .js ? JsVersion(site: "\(objects)c") : nil)
    }

    static func shuffler(_ patterns: [Pattern]) -> PatternShuffler {
        PatternShuffler(patterns: patterns)
    }

    static let library: [Pattern] =
        (0..<30).map { pattern("solo\($0)", category: "isaac-orr") }
        + (0..<12).map { pattern("pass\($0)", category: "passing-2-6", version: .js, objects: 6) }
        + (0..<6).map { pattern("js\($0)", category: "clubs", version: .js, objects: 5) }

    @Test func titleIsLeftOutWhenItRepeatsTheSiteswap() {
        func titled(_ name: String, _ site: String) -> String? {
            Pattern(id: name, name: name, categories: ["x"], jm: JmVersion(site: site)).title(site: site)
        }
        #expect(titled("531", "531") == nil)
        #expect(titled("(4x, 4x)", "(4x,4x)") == nil)
        #expect(titled("Mills Mess", "-3-3-3") == "Mills Mess")
    }

    @Test func leavesOutTutorialsJokesAndExtremes() {
        let excluded = [
            Self.pattern("a", category: "learn-3"), Self.pattern("b", category: "hard"),
            Self.pattern("c", category: "toys", tags: ["toy"]), Self.pattern("d", category: "words", tags: ["toy"]),
            Self.pattern("e", category: "hard", version: .js),
            Self.pattern("g", category: "shower", objects: 2), Self.pattern("h", category: "shower", objects: 13),
            Self.pattern("i", category: "shower", objects: 0),
        ]
        let kept = [Self.pattern("ok3", category: "shower"), Self.pattern("ok12", category: "shower", objects: 12)]
        var shuffler = Self.shuffler(excluded + kept)
        #expect(shuffler.candidateCount == 2)
        var rng = SplitMix64(state: 1)
        let seen = Set((0..<20).compactMap { _ in shuffler.next(using: &rng)?.pattern.id })
        #expect(seen == ["ok3", "ok12"])
    }

    @Test func atLeastEveryFifthPickIsPassing() {
        var shuffler = Self.shuffler(Self.library)
        var rng = SplitMix64(state: 7)
        var sincePassing = 0
        var passing = 0
        for _ in 0..<2000 {
            let pick = shuffler.next(using: &rng)!
            if pick.pattern.id.hasPrefix("pass") {
                passing += 1
                sincePassing = 0
            } else {
                sincePassing += 1
            }
            #expect(sincePassing < PatternShuffler.passingEvery)
        }
        // forced every fifth plus a fifth of the others: well above a fifth overall
        #expect(passing > 2000 / 5)
    }

    @Test func noPatternComesBackWithinTenPicks() {
        var shuffler = Self.shuffler(Self.library)
        var rng = SplitMix64(state: 3)
        var history: [String] = []
        for _ in 0..<500 {
            let id = shuffler.next(using: &rng)!.pattern.id
            #expect(!history.suffix(PatternShuffler.recentLimit).contains(id))
            history.append(id)
        }
    }

    static func inJuggleSaver(_ pick: PatternShuffler.Pick) -> Bool {
        (pick.version == .js) != pick.switchEngine
    }

    @Test func objectsFollowThePatternKind() {
        var shuffler = Self.shuffler(Self.library)
        var rng = SplitMix64(state: 11)
        var passingObjects: Set<AppState.Object> = []
        var soloObjects: Set<AppState.Object> = []
        for _ in 0..<500 {
            let pick = shuffler.next(using: &rng)!
            if pick.pattern.id.hasPrefix("pass") {
                passingObjects.insert(pick.object!)
            } else if Self.inJuggleSaver(pick) {
                #expect(pick.object == nil)
            } else {
                soloObjects.insert(pick.object!)
            }
        }
        #expect(passingObjects == [.club, .fish])
        #expect(soloObjects == [.ball, .club, .ring])
    }

    @Test func onlyJuggleMasterPicksSometimesShowIn2D() {
        var shuffler = Self.shuffler(Self.library)
        var rng = SplitMix64(state: 5)
        var twoD = 0
        var inJuggleMaster = 0
        for _ in 0..<3000 {
            let pick = shuffler.next(using: &rng)!
            if Self.inJuggleSaver(pick) {
                #expect(!pick.twoD)
            } else {
                inJuggleMaster += 1
                if pick.twoD { twoD += 1 }
            }
        }
        // about one in fifteen
        #expect(twoD > inJuggleMaster / 30 && twoD < inJuggleMaster / 8)
    }

    @Test func somePicksPlayInTheOtherEngine() {
        var shuffler = Self.shuffler(Self.library)
        var rng = SplitMix64(state: 9)
        let picks = (0..<2000).map { _ in shuffler.next(using: &rng)! }
        #expect(picks.allSatisfy { $0.pattern.version($0.version) })
        let other = picks.filter(\.switchEngine).count
        let expected = 2000 / PatternShuffler.otherEngineOneIn
        #expect(other > expected / 2 && other < expected * 2)

        // the other stored version where there is one, never for a pattern in one engine only
        var both = Self.pattern("both", category: "shower")
        both.js = JsVersion(site: "3c")
        both.prefer = .js
        var only = Self.pattern("only", category: "shower")
        only.only = .jm
        var pair = Self.shuffler([both, only])
        var versions: Set<EngineId> = []
        for _ in 0..<400 {
            let pick = pair.next(using: &rng)!
            #expect(!pick.switchEngine)
            if pick.pattern.id == "only" { #expect(pick.version == .jm) } else { versions.insert(pick.version) }
        }
        #expect(versions == [.jm, .js])
    }

    @Test func bouncePatternsKeepTheirBalls() {
        var pass = Self.pattern("passB", category: "bounce-passing", version: .js, objects: 7)
        pass.js = JsVersion(site: "<4pB 3|3 4pB>")
        var solo = Self.pattern("soloB", category: "bounce-solo", version: .js, objects: 4)
        solo.js = JsVersion(site: "4B")
        var shuffler = Self.shuffler([pass, solo])
        var rng = SplitMix64(state: 5)
        for _ in 0..<50 { #expect(shuffler.next(using: &rng)?.object == nil) }
    }

    @Test func sameSeedSamePicks() {
        var a = Self.shuffler(Self.library)
        var b = Self.shuffler(Self.library)
        var ra = SplitMix64(state: 42)
        var rb = SplitMix64(state: 42)
        for _ in 0..<50 { #expect(a.next(using: &ra) == b.next(using: &rb)) }
    }

    @Test func emptyLibraryGivesNothing() {
        var shuffler = Self.shuffler([])
        #expect(shuffler.next() == nil)
    }
}
