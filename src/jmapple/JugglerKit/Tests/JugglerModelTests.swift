import Foundation
import Testing

@testable import JugglerKit

final class MemoryStore: KeyValueStore {
    var values: [String: Any] = [:]
    func data(forKey key: String) -> Data? { values[key] as? Data }
    func string(forKey key: String) -> String? { values[key] as? String }
    func set(_ value: Any?, forKey key: String) { values[key] = value }
}

extension EngineSuites {
    @MainActor
    @Suite struct JugglerModelRules {
        let storage = MemoryStore()
        let target = EngineSuites.prepare()
        let engine = Engine.shared

        static let juggleSaverOnly = "3b@(-0.5,0)>(1.5,0) 3b@(0.5,0)>(-1.5,0)"

        func makeModel(_ query: String = "") -> JugglerModel {
            makeModel(AppState(query: query))
        }

        func makeModel(_ state: AppState) -> JugglerModel {
            let model = JugglerModel(initialState: state, storage: storage)
            model.engineDidStart()
            return model
        }

        @Test func patternSheetReadsTheEngineAndPrints() throws {
            let model = makeModel("pattern=J2:975&object=club")
            let source = try #require(PatternSheetSource(model: model))
            #expect(source.name == "J2:975")
            #expect(source.sheet.objects == 7)
            #expect(source.sheet.rows.map(\.start) == [[2, 2], [1, 2]])
            #if os(iOS) || os(macOS)
            let pdf = try #require(patternSheetPDF(source))
            #expect(pdf.starts(with: Data("%PDF".utf8)))
            #endif
        }

        @Test func initialStateComesFromQuery() {
            let model = makeModel("pattern=531&style=JuggleSaver&mode=2d&object=club&speed=4.5&autorotate=1&siteswap=1")
            #expect(model.actualEngine == .juggleSaver)
            #expect(model.selectedStyle == "Normal")
            #expect(model.renderMode == .twoD)
            #expect(model.objectType == .club)
            #expect(model.speed == 4.5)
            #expect(model.autoRotate)
            #expect(model.showSiteswap)
            #expect(engine.patternName == "531")
            #expect(engine.speed == 4.5)
            #expect(model.actualEngine == engine.engineType)
        }

        @Test func loadingADeepLinkAppliesAllSettings() {
            let model = makeModel()
            model.load(AppState(query: "pattern=441&style=Shower&mode=2d&object=ring&speed=5&siteswap=1"))
            #expect(engine.patternName == "441" && engine.style == "Shower")
            #expect(model.renderMode == .twoD && model.objectType == .ring && engine.objectType == .ring)
            #expect(model.speed == 5 && engine.speed == 5)
            #expect(model.showSiteswap && model.selectedStyle == "Shower")
            #expect(JugglerModel(storage: storage).state.pattern == "441")
        }

        @Test func diagramSideStartsAtThePlatformDefaultAndIsKept() {
            #expect(JugglerModel(storage: MemoryStore()).diagramSide == DiagramSide.platformDefault)
            let saved = MemoryStore()
            saved.set("pattern=531", forKey: JugglerModel.stateKey)
            #expect(JugglerModel(storage: saved).diagramSide == DiagramSide.platformDefault)
            let model = makeModel()
            for side in DiagramSide.allCases {
                model.diagramSide = side
                #expect(JugglerModel(storage: storage).diagramSide == side)
            }
        }

        @Test func rejectedInitialPatternFallsBackToDefault() {
            let model = makeModel("pattern=54&style=JuggleSaver&cat=x&lib=1")
            #expect(engine.patternName == "3 Cascade")
            #expect(model.state.pattern == "3" && model.state.style == "Normal" && !model.state.fromLibrary)
            #expect(model.state.engine == .picked)
            #expect(model.actualEngine == .juggleMaster)
        }

        @Test func juggleSaverPatternFromQuerySelectsJuggleSaver() {
            var state = AppState()
            state.pattern = Self.juggleSaverOnly
            state.style = "JuggleSaver"
            let model = makeModel(state)
            #expect(model.actualEngine == .juggleSaver)
            #expect(model.canSwitchEngine)
            #expect(model.state.engine == .picked)
        }

        @Test func invalidSiteswapIsIgnored() {
            let model = makeModel()
            #expect(!model.submitSiteswap("54"))
            #expect(!model.submitSiteswap("   "))
            #expect(engine.patternName == "3 Cascade")
            #expect(model.recentSiteswaps.items.isEmpty)
        }

        @Test func siteswapFallsBackToTheOtherEngine() {
            let model = makeModel("style=Reverse")
            #expect(model.submitSiteswap(" \(Self.juggleSaverOnly) "))
            #expect(model.actualEngine == .juggleSaver)
            #expect(model.objectType == .default)
            #expect(model.state.pattern == Self.juggleSaverOnly)
            #expect(model.state.style == "Reverse")
            #expect(!model.state.fromLibrary)
            #expect(model.recentSiteswaps.items.first == RecentSiteswap(site: Self.juggleSaverOnly, style: "Reverse"))
        }

        @Test func engineSwitchLastsUntilTheNextPattern() {
            let model = makeModel()
            #expect(model.canSwitchEngine)
            model.setEngine(.juggleSaver)
            #expect(model.actualEngine == .juggleSaver)
            #expect(model.state.engine == .juggleSaver && model.state.style == "Normal")
            #expect(model.state.query.contains("engine=js"))
            #expect(model.submitSiteswap("531"))
            #expect(model.actualEngine == .juggleMaster)
            #expect(model.state.engine == .picked)
            #expect(makeModel("pattern=531&engine=js").actualEngine == .juggleSaver)
        }

        @Test func stylesApplyInBothEngines() {
            let model = makeModel()
            model.setStyle("Mills Mess")
            model.setEngine(.juggleSaver)
            #expect(engine.style == "Mills Mess")
            #expect(model.state.style == "Mills Mess")
            model.setEngine(.juggleMaster)
            #expect(engine.style == "Mills Mess" && model.actualEngine == .juggleMaster)
        }

        @Test func libraryPatternsApplyStyleAfterPattern() {
            let model = makeModel()
            let jsPattern = Pattern(
                id: "js-x-1", name: "Bounce", data: Self.juggleSaverOnly, style: "JuggleSaver",
                categoryName: "X (JuggleSaver)", categoryId: "js-x", source: .js)
            let jmPattern = Pattern(
                id: "m-1", name: "Mess", data: "3", style: "Mills Mess", categoryName: "Basics", categoryId: "basics",
                source: .jm)

            model.setObjectType(.ring)
            model.apply(jsPattern)
            #expect(model.actualEngine == .juggleSaver)
            #expect(model.objectType == .default)
            #expect(model.state.fromLibrary && model.state.categoryId == "js-x" && model.state.name == "Bounce")
            #expect(model.recentPatterns.items.map(\.name) == ["Bounce"])

            model.setObjectType(.ring)
            model.preview(jmPattern)
            #expect(model.actualEngine == .juggleMaster)
            #expect(engine.style == "Mills Mess")
            #expect(model.selectedStyle == "Mills Mess")
            #expect(model.objectType == .ring)
            #expect(model.recentPatterns.items.map(\.name) == ["Bounce"])

            model.applyRecent(RecentPattern(jsPattern))
            #expect(model.actualEngine == .juggleSaver)
        }

        @Test func previewRevertsOrCommits() {
            let model = makeModel("pattern=531&style=Reverse&object=club")
            let jsPattern = Pattern(
                id: "js-x-1", name: "Bounce", data: Self.juggleSaverOnly, style: "JuggleSaver",
                categoryName: "X (JuggleSaver)", categoryId: "js-x", source: .js)
            let jmPattern = Pattern(
                id: "m-1", name: "Mess", data: "3", style: "Mills Mess", categoryName: "Basics", categoryId: "basics",
                source: .jm)

            model.preview(jsPattern)
            model.preview(jmPattern)
            #expect(model.isPreviewing)
            #expect(engine.style == "Mills Mess")
            #expect(model.recentPatterns.items.isEmpty)
            model.cancelPreview()
            #expect(!model.isPreviewing)
            #expect(engine.patternName == "531")
            #expect(engine.style == "Reverse")
            #expect(model.selectedStyle == "Reverse")
            #expect(model.objectType == .club && engine.objectType == .club)
            #expect(model.state.pattern == "531" && !model.state.fromLibrary)

            model.preview(jsPattern)
            model.commitPreview(jsPattern)
            #expect(!model.isPreviewing)
            #expect(model.actualEngine == .juggleSaver)
            #expect(model.recentPatterns.items.map(\.name) == ["Bounce"])
            model.cancelPreview()
            #expect(model.state.pattern == Self.juggleSaverOnly)

            model.commitPreview(jmPattern)
            #expect(engine.style == "Mills Mess")
            #expect(model.recentPatterns.items.map(\.name) == ["Mess", "Bounce"])
        }

        @Test func previewIdentityAndObjectIsolation() {
            let model = makeModel("object=club")
            let mill = Pattern(
                id: "t-1", name: "Tims Multi Mill", data: "6464", style: "Windmill", categoryName: "T",
                categoryId: "t", source: .jm)
            let mess = Pattern(
                id: "t-2", name: "Tims Multi Mess", data: "6464", style: "Mills Mess", categoryName: "T",
                categoryId: "t", source: .jm)
            let saver = Pattern(
                id: "js-1", name: "Bounce", data: Self.juggleSaverOnly, style: "JuggleSaver", categoryName: "J",
                categoryId: "js", source: .js)

            model.preview(saver)
            #expect(model.objectType == .default)
            model.preview(mill)
            #expect(model.objectType == .club)
            model.commitPreview(mess)
            #expect(engine.style == "Mills Mess")
            #expect(model.state.name == "Tims Multi Mess")
            #expect(model.objectType == .club)
            #expect(!model.isPreviewing)
        }

        @Test func explicitChoicesEndAPreview() {
            let model = makeModel("pattern=531")
            let mill = Pattern(
                id: "t-1", name: "Mill", data: "6464", style: "Windmill", categoryName: "T", categoryId: "t",
                source: .jm)
            model.preview(mill)
            model.applyRecent(
                RecentPattern(name: "441", data: "441", style: "Normal", categoryId: "x", categoryName: "X"))
            #expect(!model.isPreviewing)
            model.cancelPreview()
            #expect(engine.patternName == "441")
        }

        @Test func patternsTheEngineRefusesAreRejected() {
            let model = makeModel("pattern=531")
            #expect(model.validate("[03]")?.isValid == false)
            #expect(!model.submitSiteswap("[03]"))
            #expect(engine.patternName == "531")
            #expect(model.validate("3b@(" + String(repeating: "1", count: 40) + ",0)>(1,0)")?.isValid == false)
        }

        @Test func rejectedLibraryPatternsChangeNothing() {
            let model = makeModel("pattern=531")
            let rejected = Pattern(
                id: "js-r", name: "Circle", data: "3c*-1", style: "JuggleSaver", categoryName: "J", categoryId: "js",
                source: .js)
            #expect(!model.apply(rejected))
            #expect(!model.applyRecent(RecentPattern(rejected)))
            #expect(model.recentPatterns.items.isEmpty)
            #expect(model.state.pattern == "531" && engine.site == "531")

            let mill = Pattern(
                id: "t-1", name: "Mill", data: "6464", style: "Windmill", categoryName: "T", categoryId: "t",
                source: .jm)
            model.preview(mill)
            model.preview(rejected)
            #expect(!model.commitPreview(rejected))
            #expect(model.isPreviewing)
            #expect(model.recentPatterns.items.isEmpty)
            model.cancelPreview()
            #expect(engine.site == "531")
        }

        @Test func previewsAreNotSaved() {
            let model = makeModel("pattern=531&object=club")
            let saver = Pattern(
                id: "js-1", name: "Bounce", data: Self.juggleSaverOnly, style: "JuggleSaver", categoryName: "J",
                categoryId: "js", source: .js)
            model.preview(saver)
            model.setSpeed(2)
            let relaunched = JugglerModel(storage: storage)
            #expect(relaunched.state.pattern == "531")
            #expect(relaunched.objectType == .club)
            #expect(relaunched.speed == 2)
            model.commitPreview(saver)
            #expect(JugglerModel(storage: storage).state.pattern == Self.juggleSaverOnly)
        }

        @Test func aJuggleSaverLibraryPatternOpensInJuggleSaver() {
            let model = makeModel()
            let pattern = Pattern(
                id: "js-441", name: "441", data: "441", style: "Normal", categoryName: "J", categoryId: "js",
                source: .js)
            model.apply(pattern)
            #expect(model.actualEngine == .juggleSaver && model.canSwitchEngine)
            #expect(model.state.engine == .juggleSaver)
            model.setEngine(.juggleMaster)
            #expect(model.actualEngine == .juggleMaster && model.state.engine == .picked)
            model.applyRecent(model.recentPatterns.items[0])
            #expect(model.actualEngine == .juggleSaver)
        }

        @Test func steppingGoesRoundTheCategoryKeepingTheEngine() {
            let model = makeModel()
            let patterns = [
                Pattern(
                    id: "c-1", name: "One", data: "3", style: "Reverse", categoryName: "C", categoryId: "c", source: .jm
                ),
                Pattern(
                    id: "c-2", name: "Two", data: "441", style: "Normal", categoryName: "C", categoryId: "c",
                    source: .jm),
                Pattern(
                    id: "d-1", name: "Other", data: "531", style: "Normal", categoryName: "D", categoryId: "d",
                    source: .jm),
            ]
            model.setLibrary(PatternLibrary(categories: [], patterns: patterns))
            #expect(!model.canStepPattern)
            model.apply(patterns[0])
            model.setEngine(.juggleSaver)
            #expect(model.stepPattern(by: 1))
            #expect(model.state.name == "Two" && model.actualEngine == .juggleSaver && model.selectedStyle == "Normal")
            #expect(model.stepPattern(by: 1))
            #expect(model.state.name == "One" && engine.style == "Reverse" && model.actualEngine == .juggleSaver)
            #expect(model.stepPattern(by: -1))
            #expect(model.state.name == "Two")
            #expect(model.recentPatterns.items.map(\.name) == ["One"])
        }

        @Test func libraryHeightAndDwellRatiosAreKeptInTheLink() {
            let model = makeModel()
            let wide = Pattern(
                id: "w", name: "Wide", data: "3", style: "Normal", categoryName: "W", categoryId: "w", hr: 0.12,
                dr: 0.6, source: .jm)
            model.apply(wide)
            #expect(model.state.hr == 0.12 && model.state.dr == 0.6)
            #expect(model.state.query.contains("hr=0.12") && model.state.query.contains("dr=0.6"))
            #expect(AppState(query: model.state.query).hr == 0.12)
            #expect(model.recentPatterns.items.first?.hr == 0.12)
            model.submitSiteswap("441")
            #expect(model.state.hr == PatternDefaults.hr && !model.state.query.contains("hr="))
        }

        @Test func cameraPresetIsTracked() {
            let model = makeModel()
            model.setCameraPreset(.left)
            #expect(model.cameraPreset == .left)
            model.orbit(dx: 0.1, dy: 0)
            #expect(model.cameraPreset == nil)
            model.setCameraPreset(.left)
            model.submitSiteswap("531")
            #expect(model.cameraPreset == .front)
        }

        @Test func diagramFollowsTheEngine() {
            let model = makeModel("pattern=531")
            // both engines throw beat 0 with the same hand
            #expect(model.diagram?.throws.first?.hand == 0)
            model.setEngine(.juggleSaver)
            #expect(model.diagram?.throws.first?.hand == 0 && model.actualEngine == .juggleSaver)
            model.setEngine(.juggleMaster)
            #expect(model.diagram?.throws.first?.hand == 0 && model.actualEngine == .juggleMaster)
        }

        @Test func tappingADiagramThrowPausesWhenItIsMadeAndTappingAgainResumes() {
            let model = makeModel("pattern=531&diagram=ladder")
            let target = model.diagramTime + 3
            model.tapDiagram(throwAt: target)
            #expect(model.diagramPauseTarget == target)
            for _ in 0..<5000 where !model.isPaused {
                engine.step(frames: 1)
                model.frameDidRender()
            }
            #expect(model.isPaused && model.diagramPauseTarget == nil)
            #expect(abs(model.diagramTime - target.truncatingRemainder(dividingBy: 6)) < 0.25)
            model.tapDiagram(throwAt: nil)
            #expect(!model.isPaused)
            model.tapDiagram(throwAt: model.diagramTime + 1)
            #expect(model.submitSiteswap("441"))
            #expect(model.diagramPauseTarget == nil)
        }

        @Test func diagramFollowsTheSettingAndThePattern() {
            let model = makeModel("diagram=ladder")
            #expect(model.diagramMode == .ladder)
            #expect(model.diagram?.period == 2)
            #expect(model.submitSiteswap("531"))
            #expect(model.diagram?.throws.count == 6)
            model.cycleDiagramMode()
            #expect(model.diagramMode == .causal)
            #expect(model.shareURL.query?.contains("diagram=causal") == true)
            model.cycleDiagramMode()
            #expect(model.diagramMode == nil)
            #expect(model.shareURL.query?.contains("diagram") != true)
            model.cycleDiagramMode()
            #expect(model.diagramMode == .ladder)
            #expect(JugglerModel.diagramTitle(.ladder) == "Ladder")
            #expect(JugglerModel.diagramTitle(.causal) == "Causal")
            model.cycleDiagramColoring()
            #expect(model.diagramColoring == .throw)
            #expect(model.shareURL.query?.contains("dcolor=throw") == true)
            model.cycleDiagramColoring()
            #expect(model.diagramColoring == .object)
            model.cycleDiagramColoring()
            #expect(model.diagramColoring == .plain)
            #expect(makeModel("dcolor=throw").diagramColoring == .throw)
        }

        @Test func randomizeAndItsIntervalComeFromAndGoToTheLink() async throws {
            let model = makeModel("random=1&interval=40")
            #expect(model.randomizeInterval == 40 && !model.isRandomizing)
            await model.loadLibrary(from: Bundle(for: MemoryStore.self))
            #expect(model.isRandomizing)
            model.randomizeInterval = 10
            #expect(model.shareURL.query?.contains("random=1&interval=10") == true)
            #expect(model.submitSiteswap("531"))
            #expect(!model.isRandomizing && model.shareURL.query?.contains("random") == false)
        }

        @Test func randomizeShowsLibraryPatternsUntilAPatternIsPicked() async throws {
            let model = makeModel()
            model.setRandomizing(true)
            #expect(!model.isRandomizing)  // nothing to pick from before the library loads
            await model.loadLibrary(from: Bundle(for: MemoryStore.self))
            let library = try #require(model.library)
            model.setRandomizing(true)
            #expect(model.isRandomizing)
            var seen: Set<String> = []
            for _ in 0..<30 {
                model.showRandomPattern()
                seen.insert(model.state.pattern)
                #expect(library.patterns.contains { $0.data == model.state.pattern })
                #expect(
                    !model.state.categoryId.hasPrefix("jm-valid") && !model.state.categoryId.contains("step-by-step"))
            }
            #expect(seen.count > 10)
            #expect(model.recentPatterns.items.isEmpty)
            let title = try #require(model.randomTitle ?? library.patterns.first { $0.title != nil }?.title)
            #expect(library.patterns.contains { $0.title == title })
            model.setCameraPreset(.left)
            model.setSpeed(4)
            #expect(model.isRandomizing)
            #expect(model.submitSiteswap("531"))
            #expect(!model.isRandomizing && model.randomTitle == nil)
            model.setRandomizing(true)
            model.apply(library.patterns[0])
            #expect(!model.isRandomizing)
        }

        @Test func feedWidthIsOfferedForFeedsAndKept() {
            let model = makeModel()
            #expect(!model.isFeed)
            #expect(model.submitSiteswap("<3p2 3p3|3p1 3|3 3p1>"))
            #expect(model.isFeed)
            #expect(engine.feedWidths == AppState.widestFeed + 1)
            #expect(model.feedWidthTitle(AppState.widestFeed) == "1.8 m")
            #expect(model.feedWidthTitle(0) == "1.3 m")
            model.feedWidth = 1
            #expect(engine.feedWidth == 1)
            #expect(JugglerModel(storage: storage).feedWidth == 1)
            #expect(model.submitSiteswap("<3p|3p>"))
            #expect(!model.isFeed)
            model.feedWidth = AppState.defaultFeedWidth
        }

        @Test func topViewIsOfferedForPassingOnly() {
            let model = makeModel()
            #expect(!model.cameraPresets.contains(.top))
            #expect(model.submitSiteswap("<3p 3 3 3|3p 3 3 3>"))
            #expect(model.cameraPresets.last == .top)
            model.setCameraPreset(.top)
            #expect(model.cameraPreset == .top)
            #expect(model.submitSiteswap("531"))
            #expect(model.cameraPreset == .front && !model.cameraPresets.contains(.top))
        }

        @Test func olderRecentSiteswapsAskingForJuggleSaverGetIt() {
            let model = makeModel()
            model.applyRecent(RecentSiteswap(site: "3", style: "JuggleSaver"))
            #expect(model.actualEngine == .juggleSaver && model.selectedStyle == "Normal")
            model.applyRecent(RecentSiteswap(site: "441", style: "Shower"))
            #expect(model.selectedStyle == "Shower")
            #expect(model.actualEngine == .juggleMaster)
            #expect(model.recentSiteswaps.items.map(\.site) == ["441", "3"])
        }

        @Test func objectTypesPerEngine() {
            let model = makeModel()
            #expect(model.availableObjectTypes == [.ball, .club, .ring, .fish])
            #expect(model.displayedObjectType == .ball)
            model.setObjectType(.fish)
            #expect(engine.objectType == .fish)
            #expect(model.state.object == .fish)
            model.submitSiteswap(Self.juggleSaverOnly)
            #expect(model.availableObjectTypes.first == .default)
            #expect(model.displayedObjectType == .default)
        }

        @Test func aJuggleSaverSiteKeepsItsOwnObjectsInJuggleMaster() {
            let model = makeModel()
            model.submitSiteswap("6r3c1b23")
            model.setEngine(.juggleMaster)
            #expect(model.actualEngine == .juggleMaster)
            #expect(model.availableObjectTypes.first == .default && model.displayedObjectType == .default)
        }

        @Test func aFixedEngineOpensEveryPatternThatItJuggles() {
            let model = makeModel()
            model.setFixedEngine(.juggleSaver)
            #expect(model.actualEngine == .juggleSaver && model.state.query.contains("fixengine=js"))
            model.submitSiteswap("531")
            #expect(model.actualEngine == .juggleSaver && model.state.engine == .juggleSaver)
            model.setFixedEngine(.juggleMaster)
            model.submitSiteswap(Self.juggleSaverOnly)
            #expect(model.actualEngine == .juggleMaster)
            model.submitSiteswap("<3p|3p>")
            #expect(model.actualEngine == .juggleSaver)
            model.setFixedEngine(nil)
            model.submitSiteswap("531")
            #expect(model.actualEngine == .juggleMaster && !model.state.query.contains("fixengine"))
        }

        @Test func cameraInteractionStopsAutoRotation() {
            let model = makeModel("autorotate=1")
            #expect(model.autoRotate)
            model.orbit(dx: 0.1, dy: 0)
            #expect(!model.autoRotate)
            #expect(!engine.autoRotate)
            model.toggleAutoRotate()
            #expect(model.autoRotate && model.state.autoRotate)
            model.setCameraPreset(.high)
            #expect(!model.autoRotate && !model.state.autoRotate)
        }

        @Test func passingPatternsCountJugglersAndKeepTheColourSetting() {
            let model = makeModel("pattern=J2%3A966&jcolors=0")
            #expect(model.jugglerCount == 2)
            #expect(!model.colorJugglers && !engine.colorsJugglers)
            model.colorJugglers = true
            #expect(engine.colorsJugglers)
            #expect(JugglerModel(storage: storage).colorJugglers)
            #expect(model.submitSiteswap("531"))
            #expect(model.jugglerCount == 1)
        }

        @Test func speedRoundsClampsAndCommits() {
            let model = makeModel()
            model.setSpeed(2.34, commit: false)
            #expect(abs(model.speed - 2.3) < 1e-9)
            #expect(model.state.speed == AppState.defaultSpeed)
            #expect(model.shareURL.absoluteString.contains("speed=2.3"))
            model.setSpeed(42)
            #expect(model.speed == 10)
            #expect(model.state.speed == 10)
            model.setSpeed(0)
            #expect(model.speed == 0.1)
        }

        @Test(arguments: [(2.9, "2.9"), (0.7, "0.7"), (2.34, "2.3")])
        func speedIsSharedWithoutFloatNoise(value: Double, query: String) {
            let model = makeModel()
            model.setSpeed(value)
            let items = URLComponents(url: model.shareURL, resolvingAgainstBaseURL: false)?.queryItems ?? []
            #expect(items.first { $0.name == "speed" }?.value == query)
        }

        @Test func rejectedRestoredStateIsReplaced() {
            _ = makeModel("pattern=54")
            #expect(JugglerModel(storage: storage).state.pattern == "3")
        }

        @Test func customLibraryStylesShowInThePicker() {
            let model = makeModel("style=Reverse")
            model.setLibrary(
                PatternLibrary(
                    categories: [], patterns: [], styles: ["Tennis": [8, 0, 4, 0, 8, 0, 4, 0, 14, 3, 14, 3]]))
            let tennis = Pattern(
                id: "t", name: "Tennis", data: "3", style: "Tennis", categoryName: "T", categoryId: "t", source: .jm)
            model.apply(tennis)
            #expect(model.selectedStyle == "Tennis" && engine.style == "Tennis")
            #expect(model.styleChoices.first == "Tennis" && model.styleChoices.contains("Reverse"))
            #expect(model.state.style == "Tennis")
            model.setStyle("Reverse")
            #expect(model.styleChoices.first == "Tennis")
            model.submitSiteswap("441")
            #expect(model.styleChoices == JugglerModel.styles)
            #expect(makeModel("style=Tennis").selectedStyle == "Tennis")
        }

        @Test func uncommittedSpeedIsSavedOnceItSettles() async throws {
            let model = makeModel()
            model.setSpeed(4.2, commit: false)
            #expect(model.state.speed == AppState.defaultSpeed)
            try await Task.sleep(for: .milliseconds(800))
            #expect(abs(model.state.speed - 4.2) < 1e-9)
            #expect(JugglerModel(storage: storage).speed == model.state.speed)
        }

        @Test func zoomLimits() {
            let model = makeModel()
            model.setRenderMode(.threeD)
            for _ in 0..<40 { model.zoomIn() }
            #expect(!model.canZoomIn)
            for _ in 0..<40 { model.zoomOut() }
            #expect(!model.canZoomOut)
            model.resetZoom()
            // the default view frames the whole pattern, as far out as zoom goes
            #expect(model.canZoomIn && !model.canZoomOut)
        }

        @Test func stateIsSavedAndRestored() {
            let model = makeModel()
            model.submitSiteswap("531")
            model.setRenderMode(.twoD)
            model.showSiteswap = true
            let restored = JugglerModel(storage: storage)
            #expect(restored.state.pattern == "531")
            #expect(restored.renderMode == .twoD)
            #expect(restored.showSiteswap)
            #expect(restored.recentSiteswaps.items.map(\.site) == ["531"])
            #expect(JugglerModel(initialState: AppState(), storage: storage).state == AppState())
        }

        @Test func framesPublishTheActiveThrow() {
            let model = makeModel()
            model.submitSiteswap("97531")
            target?.bind()
            var ranges: Set<Int> = []
            for _ in 0..<90 {
                engine.frame()
                model.frameDidRender()
                ranges.insert(model.siteswap.first?.range.lowerBound ?? -1)
                #expect(model.siteswap.map(\.site) == ["97531"])
            }
            #expect(ranges.count > 1)
        }

        @Test func pauseAndValidation() {
            let model = makeModel()
            model.togglePause()
            #expect(model.isPaused && engine.isPaused)
            model.togglePause()
            #expect(!model.isPaused)
            #expect(model.validate("  ") == nil)
            #expect(model.validate("531") == SiteswapValidation(juggleMaster: true, juggleSaver: true, isValid: true))
            #expect(
                model.validate(Self.juggleSaverOnly)
                    == SiteswapValidation(juggleMaster: false, juggleSaver: true, isValid: true))
            let tooLong = String(repeating: "3", count: 57)
            #expect(
                model.validate(tooLong) == SiteswapValidation(juggleMaster: false, juggleSaver: true, isValid: false))
            #expect(!model.submitSiteswap(tooLong))
            #expect(model.validate("54")?.isValid == false)
        }

        @Test func libraryLoadsFromBundle() async throws {
            let model = makeModel()
            await model.loadLibrary(from: Bundle(for: MemoryStore.self))
            #expect(!model.libraryFailed && (model.library?.patterns.count ?? 0) > 1000)
            await model.loadLibrary(from: Bundle(for: JugglerModel.self))
            #expect(model.libraryFailed)
            model.setLibrary(PatternLibrary(categories: [], patterns: []))
            #expect(!model.libraryFailed && model.library != nil)
        }
    }
}

struct SiteswapDisplayTests {
    @Test func splitsAroundTheActiveThrow() {
        let display = SiteswapDisplay(site: "(4,2x)(2x,4)", range: 1..<2)
        #expect(display.before == "(")
        #expect(display.active == "4")
        #expect(display.after == ",2x)(2x,4)")
        #expect(SiteswapDisplay().active.isEmpty)
    }
}
