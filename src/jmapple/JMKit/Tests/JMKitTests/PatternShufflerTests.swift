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
    static func pattern(_ id: String, category: String, source: PatternSource = .jm, objects: Int = 3) -> Pattern {
        Pattern(
            id: id, name: id, data: String(objects), style: "Normal", categoryName: category, categoryId: category,
            source: source)
    }

    /// Objects are the pattern's data; jugglers are 2 for ids starting with "pass".
    static func shuffler(_ patterns: [Pattern]) -> PatternShuffler {
        PatternShuffler(
            patterns: patterns, objectCount: { Int($0.data) ?? 0 },
            jugglerCount: { $0.id.hasPrefix("pass") ? 2 : 1 })
    }

    static let library: [Pattern] =
        (0..<30).map { pattern("solo\($0)", category: "Tricks by Isaac Orr") }
        + (0..<12).map { pattern("pass\($0)", category: "Passing (JuggleSaver)", source: .js, objects: 6) }
        + (0..<6).map { pattern("js\($0)", category: "Club patterns (JuggleSaver)", source: .js, objects: 5) }

    @Test func titleIsLeftOutWhenItRepeatsTheSiteswap() {
        func titled(_ name: String, _ data: String) -> String? {
            Pattern(id: name, name: name, data: data, style: "Normal", categoryName: "", categoryId: "", source: .jm)
                .title
        }
        #expect(titled("531", "531") == nil)
        #expect(titled("(4x, 4x)", "(4x,4x)") == nil)
        #expect(titled("Mills Mess", "-3-3-3") == "Mills Mess")
    }

    @Test func leavesOutTutorialsJokesAndExtremes() {
        let excluded = [
            Self.pattern("a", category: "3-Cascade Step By Step"), Self.pattern("b", category: "Numbers"),
            Self.pattern("c", category: "Stupid Patterns By Chunky Kibbles"),
            Self.pattern("d", category: "Valid patterns in my /usr/share/dict/words"),
            Self.pattern("e", category: "Are You God?"),
            Self.pattern(
                "f", category: "Hard to Impossible patterns (objects > 5 , Height > 8 ) (JuggleSaver)", source: .js),
            Self.pattern("g", category: "Shower", objects: 2), Self.pattern("h", category: "Shower", objects: 13),
            Self.pattern("i", category: "Shower", objects: 0),
        ]
        let kept = [Self.pattern("ok3", category: "Shower"), Self.pattern("ok12", category: "Shower", objects: 12)]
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

    @Test func objectsFollowThePatternKind() {
        var shuffler = Self.shuffler(Self.library)
        var rng = SplitMix64(state: 11)
        var passingObjects: Set<AppState.Object> = []
        var soloObjects: Set<AppState.Object> = []
        for _ in 0..<500 {
            let pick = shuffler.next(using: &rng)!
            switch pick.pattern.id.prefix(2) {
            case "pa": passingObjects.insert(pick.object!)
            case "js": #expect(pick.object == nil)
            default: soloObjects.insert(pick.object!)
            }
        }
        #expect(passingObjects == [.club, .fish])
        #expect(soloObjects == [.ball, .club, .ring])
    }

    @Test func onlyJuggleMasterPatternsSometimesShowIn2D() {
        var shuffler = Self.shuffler(Self.library)
        var rng = SplitMix64(state: 5)
        var twoD = 0
        var soloPicks = 0
        for _ in 0..<3000 {
            let pick = shuffler.next(using: &rng)!
            if pick.pattern.isJuggleSaver {
                #expect(!pick.twoD)
            } else {
                soloPicks += 1
                if pick.twoD { twoD += 1 }
            }
        }
        // about one in fifteen
        #expect(twoD > soloPicks / 30 && twoD < soloPicks / 8)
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
