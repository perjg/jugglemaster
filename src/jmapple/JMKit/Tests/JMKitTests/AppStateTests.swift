import Foundation
import Testing

@testable import JMKit

struct AppStateTests {
    @Test func defaultsWriteOnlyThePattern() {
        #expect(AppState().query == "pattern=3")
        #expect(AppState().webLink.absoluteString == "https://jugglemaster.net/?pattern=3")
        #expect(AppState(url: AppState().webLink).name == AppState().name)
    }

    @Test func writesOnlyNonDefaultsInWebOrder() {
        var state = AppState()
        state.pattern = "3b@(-0.5,0)>(1.5,0) 3b@(0.5,0)>(-1.5,0)"
        state.name = "Bounce, mine"
        state.style = "JuggleSaver"
        state.mode = .twoD
        state.showSiteswap = true
        state.camera = .rotate
        state.fromLibrary = true
        state.categoryId = "js-bounce"
        state.object = .club
        state.speed = 2.5
        let pattern = "3b%40%28-0.5%2C0%29%3E%281.5%2C0%29+3b%40%280.5%2C0%29%3E%28-1.5%2C0%29"
        #expect(
            state.query
                == "pattern=\(pattern)&name=Bounce%2C+mine&style=JuggleSaver&mode=2d&siteswap=1&camera=rotate"
                + "&lib=1&cat=js-bounce&object=club&speed=2.5")
    }

    @Test func floorShadowsAndBodyFollowThePatternUnlessSet() {
        let plain = AppState(query: "pattern=531")
        #expect(plain.floor == .auto && plain.shadows == .auto && plain.body == .auto)
        var state = AppState()
        state.pattern = "531"
        state.floor = .off
        state.shadows = .on
        state.body = .torso
        #expect(state.query == "pattern=531&floor=0&shadows=1&body=torso")
        let read = AppState(query: state.query)
        #expect(read.floor == .off && read.shadows == .on && read.body == .torso)
        #expect(AppState(query: "floor=1&body=bogus").floor == .on)
        #expect(AppState(query: "floor=1&body=bogus").body == .auto)
    }

    @Test func jugglerColoursAreOnUnlessTurnedOff() {
        #expect(AppState(query: "pattern=J2%3A966").colorJugglers)
        #expect(!AppState(query: "pattern=J2%3A966&jcolors=0").colorJugglers)
        var state = AppState()
        state.pattern = "4.5p 3 3"
        #expect(state.query == "pattern=4.5p+3+3")
        state.colorJugglers = false
        #expect(state.query == "pattern=4.5p+3+3&jcolors=0")
        #expect(!AppState(query: state.query).colorJugglers)
    }

    @Test func trailsAreOffUnlessSet() {
        #expect(AppState(query: "pattern=3").trails == .off)
        #expect(AppState(query: "trails=bogus").trails == .off)
        var state = AppState()
        state.trails = .air
        #expect(state.query == "trails=air")
        state.trails = .full
        #expect(state.query == "trails=full")
        #expect(AppState(query: state.query).trails == .full)
    }

    @Test func stageIsPlainUnlessSet() {
        #expect(AppState(query: "pattern=3").stage == .plain)
        #expect(AppState(query: "stage=bogus").stage == .plain)
        for stage in AppState.Stage.allCases where stage != .plain {
            var state = AppState()
            state.stage = stage
            #expect(state.query == "stage=\(stage.rawValue)")
            #expect(AppState(query: state.query).stage == stage)
        }
        #expect(AppState.Stage.allCases.map(\.engineValue) == Array(0...5))
        #expect(AppState.Stage.allCases.map(\.rawValue) == ["plain", "studio", "night", "hall", "theatre", "park"])
    }

    @Test func randomizeAndItsIntervalAreSharedAndRead() {
        var state = AppState()
        state.randomize = true
        state.randomizeInterval = 40
        #expect(state.query == "random=1&interval=40")
        let read = AppState(query: "random=1&interval=40")
        #expect(read.randomize && read.randomizeInterval == 40)
        #expect(AppState(query: "interval=5").randomizeInterval == PatternShuffler.defaultInterval)
        #expect(!AppState(query: "").randomize)
    }

    @Test func diagramIsSharedAndRead() {
        var state = AppState()
        state.diagram = .ladder
        #expect(state.query == "diagram=ladder")
        #expect(AppState(query: "diagram=ladder").diagram == .ladder)
        #expect(AppState(query: "diagram=causal").diagram == .causal)
        #expect(AppState(query: "diagram=bogus").diagram == nil)
        #expect(AppState(query: "").diagram == nil)
        state.diagramColoring = .throw
        #expect(state.query == "diagram=ladder&dcolor=throw")
        #expect(AppState(query: "dcolor=throw").diagramColoring == .throw)
        #expect(AppState(query: "dcolor=plain").diagramColoring == .plain)
        #expect(AppState(query: "dcolor=object").diagramColoring == .object)
        #expect(AppState(query: "dcolor=bogus").diagramColoring == .plain)
        state.diagramSide = .right
        #expect(state.query == "diagram=ladder&dcolor=throw&dside=right")
        #expect(AppState(query: "dside=left").diagramSide == .left)
        #expect(AppState(query: "dside=bottom").diagramSide == .bottom)
        #expect(AppState(query: "dside=bogus").diagramSide == .bottom)
        #expect(AppState(query: "").diagramSide == .bottom)
        #expect(AppState().diagramSide == DiagramSide.platformDefault)
    }

    @Test func feedWidthsAreSharedAndRead() {
        var state = AppState()
        #expect(state.query == "pattern=3")
        state.feedWidth = 2
        #expect(state.query == "feed=2")
        #expect(AppState(query: "feed=2").feedWidth == 2)
        #expect(AppState(query: "feed=9").feedWidth == AppState.defaultFeedWidth)
        #expect(AppState(query: "").feedWidth == AppState.defaultFeedWidth)
        state.feedWidth = AppState.defaultFeedWidth
        #expect(state.query == "pattern=3")
    }

    @Test func nameEqualToPatternIsOmitted() {
        var state = AppState()
        state.pattern = "531"
        state.name = "531"
        #expect(state.query == "pattern=531")
    }

    @Test func roundTrips() {
        var state = AppState()
        state.pattern = "(4,2x)(2x,4)"
        state.name = "Box & co"
        state.style = "Mills Mess"
        state.object = .ring
        state.clubStyle = .slim
        state.ringStyle = .twoTone
        state.speed = 10
        state.categoryId = "x"
        #expect(AppState(query: state.query) == state)
        #expect(AppState(url: state.webLink) == state)
    }

    @Test func readsWebURLs() throws {
        let url = try #require(
            URL(string: "https://jugglemaster.net/?pattern=531&style=Reverse&mode=2d&object=ring&speed=0.5&siteswap=1"))
        let state = AppState(url: url)
        #expect(state.pattern == "531")
        #expect(state.name == "531")
        #expect(state.style == "Reverse")
        #expect(state.mode == .twoD)
        #expect(state.object == .ring)
        #expect(state.object.engineValue == 3)
        #expect(state.speed == 0.5)
        #expect(state.showSiteswap)
        #expect(state.camera == .still)
    }

    @Test func invalidValuesFallBackToDefaults() {
        let state = AppState(query: "?mode=4d&object=knife&speed=12&siteswap=yes&autorotate=0")
        #expect(state == AppState())
        #expect(AppState(query: "speed=abc").speed == AppState.defaultSpeed)
        #expect(AppState(query: "speed=").speed == AppState.defaultSpeed)
    }

    @Test func deepLinkAndPlusDecoding() throws {
        let url = try #require(URL(string: "jugglemaster://open?pattern=3b+3b&name=Two%20words"))
        let state = AppState(url: url)
        #expect(state.pattern == "3b 3b")
        #expect(state.name == "Two words")
    }

    @Test func objectEngineValues() {
        #expect(AppState.Object.allCases.map(\.engineValue) == [0, 1, 2, 3])
        #expect(AppState.BallStyle.allCases.map(\.engineValue) == [0, 1, 2, 3, 4])
        #expect(AppState.ClubStyle.fish.engineValue == 3 && AppState.RingStyle.twoTone.engineValue == 2)
        #expect(AppState().ballStyle == .random && AppState().clubStyle == .random)
        let fish = AppState(query: "object=fish")
        #expect(fish.object == .club && fish.clubStyle == .fish)
        #expect(AppState.Object(engineValue: 4) == .default)
    }

    @Test func decorationRoundTrips() {
        #expect(AppState.Decoration.allCases.map(\.engineValue) == Array(0...7))
        let state = AppState(query: "object=club&decoration=white-handle")
        #expect(state.decoration == .whiteHandle)
        #expect(state.query == "object=club&decoration=white-handle")
        #expect(AppState(query: "decoration=nonsense").decoration == .standard)
        #expect(AppState().query.contains("decoration") == false)
    }

    @Test func writesSpeedLikeJavaScript() {
        var state = AppState()
        state.speed = 0.1
        #expect(state.query == "speed=0.1")
        state.speed = 2.5
        #expect(state.query == "speed=2.5")
        state.speed = 4
        #expect(state.query == "speed=4")
    }

    @Test func aSettingWithoutANumberKeepsTheRest() {
        var state = AppState()
        state.pattern = "531"
        state.speed = .nan
        #expect(state.query == "pattern=531")
    }

    @Test func rangesComeFromTheCore() {
        #expect(PatternDefaults.hr == 0.17 && PatternDefaults.hrRange == 0.04...1.0)
        #expect(PatternDefaults.dr == 0.5 && PatternDefaults.drRange == 0.1...0.9)
        #expect(PatternShuffler.defaultInterval == 20 && PatternShuffler.intervalRange == 10...60)
        #expect(PatternShuffler.intervalStep == 5)
    }
}
