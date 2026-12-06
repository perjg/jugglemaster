import Testing

@testable import JugglerKit

#if canImport(UIKit)
import OpenGLES
#else
import OpenGL.GL
#endif

/// Engine is a process-wide singleton: every suite that touches it nests in here so they run serially.
@MainActor
@Suite(.serialized)
struct EngineSuites {
    static let width = 800
    static let height = 600

    /// One render target for the whole run, so tests don't accumulate GPU allocations.
    static let sharedTarget: MultisampleTarget? = {
        GLContext.shared.makeCurrent()
        return MultisampleTarget(width: GLsizei(width), height: GLsizei(height))
    }()

    /// Starts the engine with the shared 800×600 target bound and the harness defaults of tests/visual.
    @discardableResult
    static func prepare() -> MultisampleTarget? {
        GLContext.shared.makeCurrent()
        let target = sharedTarget
        target?.bind()
        let engine = Engine.shared
        engine.start(width: width, height: height)
        engine.resize(width: width, height: height)
        engine.isPaused = false
        engine.setFixedFrameRate(60)
        engine.speed = Engine.defaultSpeed
        engine.objectType = .default
        engine.autoRotate = false
        engine.setCameraPreset(.front)
        engine.setRenderMode(.twoD)
        engine.setPattern(name: "3 Cascade", site: "3")
        engine.setStyle("Normal")
        return target
    }
}

extension EngineSuites {
    @MainActor
    @Suite struct EngineAPI {
        let target = EngineSuites.prepare()
        let engine = Engine.shared

        @Test func startsAndReportsDefaults() throws {
            #expect(try #require(target).samples > 0)
            #expect(engine.isStarted)
            #expect(engine.engineType == .juggleMaster)
            #expect(engine.patternName == "3 Cascade")
            #expect(engine.style == "Normal")
        }

        @Test func siteswapPatternSelectsJuggleMaster() {
            engine.setPattern(name: "531", site: "531")
            #expect(engine.engineType == .juggleMaster)
            #expect(engine.patternName == "531")
            #expect(engine.site == "531")
        }

        @Test func passingPatternSelectsJuggleSaverWithTwoJugglers() {
            #expect(!engine.isValidJuggleMasterPattern("J2:966"))
            #expect(engine.isValidJuggleSaverPattern("J2:966"))
            #expect(engine.isValidPattern("J2:966"))
            #expect(!engine.isValidPattern("J2:965"))
            #expect(engine.setPattern(name: "3-count", site: "J2:966"))
            #expect(engine.engineType == .juggleSaver)
            #expect(engine.jugglerCount == 2)
            #expect(engine.site == "J2:966")
            engine.setPattern(name: "531", site: "531")
            #expect(engine.jugglerCount == 1)
        }

        @Test func passingPatternStaysOnJuggleSaverWhenAStyleIsChosen() {
            engine.setPattern(name: "3-count", site: "J2:966")
            engine.setStyle("Reverse")
            #expect(engine.engineType == .juggleSaver)
            #expect(engine.jugglerCount == 2)
        }

        @Test func objectLettersSelectJuggleSaver() {
            engine.setPattern(name: "[5c4c]24", site: "[5c4c]24")
            #expect(engine.engineType == .juggleSaver)
            engine.setStyle("Reverse")
            #expect(engine.engineType == .juggleSaver)
        }

        @Test func prechacPatternShowsOneRowPerJuggler() {
            #expect(engine.setPattern(name: "3-count", site: "4.5p 3 3"))
            #expect(engine.jugglerCount == 2)
            var starts: [Set<Int>] = [[], []]
            for _ in 0..<240 {
                engine.frame()
                let rows = engine.siteRows
                #expect(rows.map(\.site) == ["4.5p 3 3", "4.5p 3 3"])
                #expect(rows.map(\.juggler) == [0, 1])
                for (index, row) in rows.enumerated() { starts[index].insert(row.range.lowerBound) }
            }
            // each juggler steps through "4.5p", "3" and "3"
            #expect(starts == [[0, 5, 7], [0, 5, 7]])
            let rows = engine.siteRows
            #expect(rows[0].color != rows[1].color)
            engine.colorsJugglers = false
            #expect(engine.siteRows[0].color == engine.siteRows[1].color)
            engine.colorsJugglers = true
        }

        @Test func syncPassingShowsEachJugglersBar() {
            #expect(engine.setPattern(name: "feed", site: "<3p2c 3p3c|3p1c 3c|3c 3p1c>"))
            #expect(engine.jugglerCount == 3)
            // as shown: without the object letters
            #expect(engine.siteRows.map(\.site) == ["3p2 3p3", "3p1 3", "3 3p1"])
            var starts: Set<[Int]> = []
            for _ in 0..<120 {
                engine.frame()
                starts.insert(engine.siteRows.map(\.range.lowerBound))
            }
            // everyone throws together: the feeder's first throw with the others' first, and so on
            #expect(starts == [[0, 0, 0], [4, 4, 2]])
        }

        @Test func soloSyncShowsItsThrows() {
            engine.setPattern(name: "box", site: "(4c,2cx)(2cx,4c)")
            engine.setStyle("JuggleSaver")
            #expect(engine.engineType == .juggleSaver)
            #expect(engine.siteRows.map(\.site) == ["(4,2x)(2x,4)"])
            var ranges: Set<Range<Int>> = []
            var shown: Set<Range<Int>> = []
            for _ in 0..<120 {
                engine.frame()
                ranges.insert(engine.siteRange)
                shown.insert(engine.siteRows[0].range)
            }
            #expect(ranges == [0..<8, 8..<16])
            #expect(shown == [0..<6, 6..<12])
        }

        @Test func shorthandsAreJuggledInTheirLongForm() {
            #expect(engine.setPattern(name: "Juggling Lab 3-count", site: "<3p|3p><3|3>"))
            #expect(engine.siteRows.map(\.site) == ["3p 3", "3p 3"])
            #expect(engine.setPattern(name: "(6x,4)*", site: "(6x,4)*"))
            #expect(engine.engineType == .juggleMaster)
            #expect(engine.site == "(6x,4)(4,6x)")
        }

        @Test func soloAndFourHandedPatternsShowOneRow() {
            engine.setPattern(name: "531", site: "531")
            #expect(engine.siteRows.count == 1 && engine.siteRows[0].juggler == nil)
            engine.setPattern(name: "966", site: "J2:966")
            #expect(engine.siteRows.map(\.site) == ["J2:966"])
        }

        @Test(arguments: [
            ("3", 3, 1), ("531", 3, 1), ("[34]1", 4, 1), ("(4,2x)(2x,4)", 3, 1), ("5c3b4r", 4, 1),
            ("J2:966", 7, 2), ("<3p 3 3 3|3p 3 3 3>", 6, 2), ("<3p2 3p3|3p1 3|3 3p1>", 9, 3), ("54", 0, 0),
            ("(6x,4)*", 5, 1), ("<3p|3p><3|3>", 6, 2), ("<A 2 3|A 2 3>", 10, 2), ("J2:B6666B6666", 7, 2),
            ("J2:a", 0, 0), ("(2cx,4cx)", 3, 1), ("(4c,4c)", 4, 1), ("(4c*2,4c*2)", 4, 1),
            ("<[3p/3] 3 3|3p 3 3>", 7, 2), ("J2:[96]66", 9, 2), ("[5@(0,0)>(1,0)4]24", 5, 1),
            ("[5c4c]24", 5, 1),
            (
                "<(2c,4xpc) (4xc,2c) (4xpc,4xpc) (0,4xc) (4xpc,2c) (2c,4xc) (4xpc,4xpc) (4xc,0)|(2c,4xpc) (4xc,2c) "
                    + "(4xpc,4xpc) (0,4xc) (4xpc,2c) (2c,4xc) (4xpc,4xpc) (4xc,0)>", 6, 2
            ),
        ])
        func objectAndJugglerCounts(pattern: String, objects: Int, jugglers: Int) {
            engine.setPattern(name: "531", site: "531")
            #expect(engine.objectCount(of: pattern) == objects)
            #expect(engine.jugglerCount(of: pattern) == jugglers)
            #expect(engine.site == "531")
        }

        @Test func patternKeysMatchAcrossNotations() {
            engine.setPattern(name: "531", site: "531")
            let grail = engine.patternKey(of: "J2:9c7c5c")
            #expect(!grail.isEmpty)
            #expect(engine.patternKey(of: "3.5pc 4.5pc 2.5pc") == grail)
            #expect(engine.patternKey(of: "J2:966") != grail)
            #expect(engine.patternKey(of: "531") == engine.patternKey(of: "315"))
            #expect(engine.patternKey(of: "6r3c1b23") == engine.patternKey(of: "63123"))
            #expect(engine.patternKey(of: "54").isEmpty)
            #expect(engine.site == "531")
        }

        @Test func diagramOfTheCurrentPattern() throws {
            #expect(engine.setPattern(name: "531", site: "531"))
            let diagram = try #require(engine.diagram)
            #expect(diagram.period == 6 && diagram.jugglers == 1)
            #expect(diagram.throws.map(\.label) == ["5", "3", "1", "5", "3", "1"])
            engine.step(frames: 600)
            #expect((0..<6).contains(engine.diagramTime))
            let objects = engine.diagramObjects
            #expect(objects.count == 3)
            #expect(objects.allSatisfy { $0.time <= engine.diagramTime && $0.catchTime > $0.time })
            #expect(engine.setPattern(name: "pass", site: "<3p|3p>"))
            #expect(engine.diagram?.jugglers == 2)
        }

        @Test func jugglerColorsRoundTrip() {
            engine.colorsJugglers = false
            #expect(!engine.colorsJugglers)
            engine.colorsJugglers = true
            #expect(engine.colorsJugglers)
        }

        @Test func juggleSaverOnlyPatternSelectsJuggleSaver() {
            engine.setPattern(name: "Pass", site: "<3p|3p>")
            #expect(engine.engineType == .juggleSaver && engine.patternEngineType == .juggleSaver)
            #expect(!engine.canSwitchEngine && !engine.setEngine(.juggleMaster))
            #expect(engine.engineType == .juggleSaver)
            #expect(engine.patternName == "Pass")
        }

        @Test func juggleSaverSiteWithItsOwnThrowsSwitchesToJuggleMaster() {
            let site = "4b@(-2,1)>(1,1)2b3b@(-2,1)>(1,4) 4b@(2,1)>(-1,1)2b3b@(2,1)>(-1,4)"
            engine.setPattern(name: "423 Variation", site: site)
            engine.setStyle("Normal")
            #expect(engine.engineType == .juggleSaver && engine.canSwitchEngine)
            #expect(engine.setEngine(.juggleMaster))
            #expect(engine.engineType == .juggleMaster && engine.site == "423423")
            #expect(engine.style == "Normal" && engine.patternEngineType == .juggleSaver)
            #expect(engine.canSwitchEngine && engine.setEngine(.juggleSaver))
            #expect(engine.engineType == .juggleSaver && engine.patternName == "423 Variation")
        }

        @Test func speedIsBeatsPerSecondInBothEngines() {
            engine.setFixedFrameRate(60)
            defer { engine.setFixedFrameRate(0) }
            engine.speed = 1
            defer { engine.speed = Engine.defaultSpeed }
            for target in [EngineType.juggleMaster, .juggleSaver] {
                engine.setPattern(name: "531", site: "531")
                engine.setEngine(target)
                engine.step(frames: 30)
                let start = engine.diagramTime
                engine.step(frames: 120)
                let beats = (engine.diagramTime - start + 6).truncatingRemainder(dividingBy: 6)
                #expect(abs(beats - 2) < 0.1, "\(target): \(beats) beats in 2 s at speed 1")
            }
        }

        @Test func heightAndDwellRatiosReachTheEngine() {
            #expect(engine.setPattern(name: "Wide", site: "3", hr: 0.12, dr: 0.5))
            #expect(engine.setPattern(name: "Too high", site: "3", hr: 5, dr: 0.5))
        }

        @Test func engineSwitchKeepsTheStyle() {
            engine.setPattern(name: "3", site: "3")
            engine.setStyle("Reverse")
            #expect(engine.canSwitchEngine && engine.patternEngineType == .juggleMaster)
            #expect(engine.setEngine(.juggleSaver))
            #expect(engine.engineType == .juggleSaver && engine.style == "Reverse")
            #expect(engine.patternName == "3")
            #expect(engine.setEngine(.juggleMaster))
            #expect(engine.engineType == .juggleMaster && engine.style == "Reverse")
            // the name older links use for JuggleSaver switches engine and keeps the style
            engine.setStyle("JuggleSaver")
            #expect(engine.engineType == .juggleSaver && engine.style == "Reverse")
            engine.setStyle("Normal")
            #expect(engine.engineType == .juggleSaver)
        }

        @Test func definedStylesAreFoundByName() {
            engine.setPattern(name: "3", site: "3")
            engine.setStyle("Over the Head (test)")
            #expect(engine.style == "Normal")
            engine.defineStyle("Over the Head (test)", rows: [12, 19, 3, 19])
            #expect(engine.style == "Over the Head (test)")
            #expect(engine.setEngine(.juggleSaver))
            #expect(engine.style == "Over the Head (test)")
        }

        @Test func juggleSaverStyleKeepsJuggleSaver() {
            engine.setPattern(name: "441", site: "441")
            engine.setStyle("JuggleSaver")
            engine.setStyle("JuggleSaver")
            #expect(engine.engineType == .juggleSaver)
        }

        @Test func longestSiteswapAndRandomStyle() {
            let longest = String(repeating: "3", count: 56)
            #expect(engine.setPattern(name: String(repeating: "n", count: 56), site: longest))
            #expect(engine.site == longest)
            engine.setStyle("Random")
            #expect(engine.style == "Random")
            #expect(engine.site == longest)
        }

        @Test(arguments: [
            ("531", true, true),
            ("(4,2x)(2x,4)", true, true),
            ("3b@(-0.5,0)>(1.5,0) 3b@(0.5,0)>(-1.5,0)", false, true),
            ("54", false, false),
            ("[54]24", true, true),
            ("[5c4c]24", false, true),
            (String(repeating: "3", count: 57), false, true),
            (String(repeating: "(4,4)", count: 260), false, false),
            ("", false, false),
        ])
        func validators(pattern: String, juggleMaster: Bool, juggleSaver: Bool) {
            #expect(engine.isValidJuggleMasterPattern(pattern) == juggleMaster)
            #expect(engine.isValidJuggleSaverPattern(pattern) == juggleSaver)
            #expect(engine.isValidPattern(pattern) == ((juggleMaster || juggleSaver) && pattern.count <= 56))
        }

        @Test func pausedFramesDoNotAdvance() {
            engine.setPattern(name: "97531", site: "97531")
            engine.isPaused = true
            let before = engine.siteRange
            for _ in 0..<120 { engine.frame() }
            #expect(engine.siteRange == before)
            engine.isPaused = false
            var seen: Set<Int> = [before.lowerBound]
            for _ in 0..<120 {
                engine.frame()
                seen.insert(engine.siteRange.lowerBound)
            }
            #expect(seen.count > 1)
        }

        @Test func siteRangeStaysInsideSite() {
            engine.setPattern(name: "(4,2x)(2x,4)", site: "(4,2x)(2x,4)")
            for _ in 0..<60 {
                engine.frame()
                let range = engine.siteRange
                #expect(range.lowerBound >= 0 && range.upperBound <= engine.site.count)
            }
        }

        @Test func juggleSaverSiteRangeFollowsEachThrow() {
            engine.setPattern(name: "531", site: "531")
            engine.setStyle("JuggleSaver")
            #expect(engine.engineType == .juggleSaver)
            var seen: Set<Int> = []
            for _ in 0..<240 {
                engine.frame()
                let range = engine.siteRange
                #expect(range.count == 1 && range.upperBound <= engine.site.count)
                seen.insert(range.lowerBound)
            }
            #expect(seen == [0, 1, 2])
        }

        @Test func longJuggleSaverSiteRangeStaysInsideSite() {
            let site = String(repeating: "3c", count: 140)
            #expect(engine.setPattern(name: site, site: site))
            #expect(engine.engineType == .juggleSaver)
            engine.speed = 10
            var highest = 0
            for _ in 0..<600 {
                engine.frame()
                let range = engine.siteRange
                #expect(range.count == 1 && range.upperBound <= engine.site.count)
                highest = max(highest, range.lowerBound)
            }
            #expect(highest > 127)
        }

        @Test func rejectedPatternsKeepTheCurrentOne() {
            #expect(engine.setPattern(name: "531", site: "531"))
            #expect(!engine.setPattern(name: "bad", site: "54"))
            #expect(!engine.setPattern(name: "long", site: String(repeating: "3", count: 57)))
            #expect(engine.patternName == "531" && engine.site == "531")
            let longName = String(repeating: "n", count: 80)
            #expect(engine.setPattern(name: longName, site: "441"))
            #expect(engine.patternName == longName && engine.site == "441")
        }

        @Test func speedIsClamped() {
            engine.speed = 20
            #expect(engine.speed == Engine.speedRange.upperBound)
            engine.speed = 0
            #expect(engine.speed == Engine.speedRange.lowerBound)
            engine.speed = 2.5
            #expect(engine.speed == 2.5)
        }

        @Test func zoomIsClampedAndResets() {
            engine.setRenderMode(.threeD)
            engine.resetZoom()
            let initial = engine.zoom
            engine.zoom(by: 10)
            #expect(engine.zoom <= 0.9 + 0.0001)
            engine.zoom(by: -10)
            #expect(engine.zoom >= -0.8 - 0.0001)
            engine.resetZoom()
            #expect(abs(engine.zoom - initial) < 0.0001)
        }

        @Test func objectTypeRoundTrips() {
            for type in ObjectType.allCases {
                engine.objectType = type
                #expect(engine.objectType == type)
            }
        }

        @Test func autoRotateRoundTripsAndPresetsDraw() {
            engine.setRenderMode(.threeD)
            engine.autoRotate = true
            #expect(engine.autoRotate)
            engine.autoRotate = false
            #expect(!engine.autoRotate)
            for preset in CameraPreset.allCases {
                engine.setCameraPreset(preset)
                engine.orbit(dx: 0.1, dy: -0.05)
                engine.draw()
            }
            #expect(!engine.autoRotate)
        }
    }
}
