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
            let jsPattern = libraryPattern(
                "js-x-1", "Bounce", site: Self.juggleSaverOnly, category: "js-x", juggleSaver: true)
            let jmPattern = libraryPattern("m-1", "Mess", site: "3", style: "Mills Mess", category: "basics")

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

            model.applyRecent(recent(jsPattern))
            #expect(model.actualEngine == .juggleSaver)
        }

        @Test func previewRevertsOrCommits() {
            let model = makeModel("pattern=531&style=Reverse&object=club")
            let jsPattern = libraryPattern(
                "js-x-1", "Bounce", site: Self.juggleSaverOnly, category: "js-x", juggleSaver: true)
            let jmPattern = libraryPattern("m-1", "Mess", site: "3", style: "Mills Mess", category: "basics")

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
            let mill = libraryPattern("t-1", "Tims Multi Mill", site: "6464", style: "Windmill", category: "t")
            let mess = libraryPattern("t-2", "Tims Multi Mess", site: "6464", style: "Mills Mess", category: "t")
            let saver = libraryPattern("js-1", "Bounce", site: Self.juggleSaverOnly, category: "js", juggleSaver: true)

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
            let mill = libraryPattern("t-1", "Mill", site: "6464", style: "Windmill", category: "t")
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
            let rejected = libraryPattern("js-r", "Circle", site: "3c*-", category: "js", juggleSaver: true)
            #expect(!model.apply(rejected))
            #expect(!model.applyRecent(recent(rejected)))
            #expect(model.recentPatterns.items.isEmpty)
            #expect(model.state.pattern == "531" && engine.site == "531")

            let mill = libraryPattern("t-1", "Mill", site: "6464", style: "Windmill", category: "t")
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
            let saver = libraryPattern("js-1", "Bounce", site: Self.juggleSaverOnly, category: "js", juggleSaver: true)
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
            let pattern = libraryPattern("js-441", "441", site: "441", category: "js", juggleSaver: true)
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
                libraryPattern("c-1", "One", site: "3", style: "Reverse", category: "c"),
                libraryPattern("c-2", "Two", site: "441", category: "c"),
                libraryPattern("d-1", "Other", site: "531", category: "d"),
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

        @Test func generatedPatternsPlayAndStepThroughTheList() throws {
            let model = makeModel()
            model.generatorOptions.objects = 3
            model.generatorOptions.period = 3
            model.generatorOptions.maxThrow = 5
            model.generatorOptions.no0 = false
            model.generatorOptions.no2 = false
            let sites = model.generated.sites
            #expect(sites.prefix(4) == ["3", "51", "42", "531"])
            #expect(!model.canStepPattern)
            #expect(model.playGenerated("51"))
            #expect(model.state.pattern == "51" && !model.state.fromLibrary && model.generatedIndex == 1)
            #expect(model.recentSiteswaps.items.isEmpty)
            #expect(model.canStepPattern && model.stepPattern(by: 1))
            #expect(model.state.pattern == "42")
            #expect(model.stepPattern(by: -3))
            let last = try #require(sites.last)
            #expect(model.state.pattern == last)
            #expect(model.generatedPosition?.contains("\(sites.count)") == true)
            model.submitSiteswap("97531")
            #expect(!model.canStepPattern && model.generatedPosition == nil)
        }

        @Test func aChosenGeneratedPatternGoesIntoRecentAndCanBeStarred() {
            let model = makeModel()
            #expect(model.chooseGenerated("51"))
            #expect(model.recentSiteswaps.items.map(\.site) == ["51"] && !model.isFavoriteSiteswap("51"))
            model.toggleFavoriteSiteswap("51")
            #expect(model.isFavoriteSiteswap("51"))
            model.toggleFavoriteSiteswap("42")
            #expect(model.isFavoriteSiteswap("42") && model.recentSiteswaps.items.count == 2)
            model.toggleFavoriteSiteswap("51")
            #expect(!model.isFavoriteSiteswap("51") && model.recentSiteswaps.items.map(\.site) == ["42", "51"])
        }

        @Test func aGeneratedPreviewIsKeptOrCancelled() {
            let model = makeModel()
            model.submitSiteswap("3")
            model.previewGenerated("51")
            model.previewGenerated("42")
            #expect(model.isPreviewing && model.state.pattern == "42" && model.isPlayingGenerated)
            model.cancelPreview()
            #expect(!model.isPreviewing && model.state.pattern == "3" && !model.isPlayingGenerated)
            model.previewGenerated("51")
            #expect(model.commitGeneratedPreview("51"))
            #expect(!model.isPreviewing && model.state.pattern == "51" && model.generatedIndex != nil)
            #expect(model.recentSiteswaps.items.map(\.site) == ["3"])
        }

        @Test func aPreviewKeepsAndALinkEndsGeneratedStepping() {
            let model = makeModel()
            let pattern = libraryPattern("c-1", "Three", site: "3", category: "c")
            model.setLibrary(PatternLibrary(categories: [], patterns: [pattern]))
            #expect(model.playGenerated("51"))
            model.preview(pattern)
            #expect(!model.isPlayingGenerated)
            model.cancelPreview()
            #expect(model.isPlayingGenerated)
            #expect(model.state.pattern == "51" && model.generatedIndex == model.generated.sites.firstIndex(of: "51"))
            model.load(AppState(query: "pattern=3&lib=1&cat=c"))
            #expect(model.generatedIndex == nil)
        }

        @Test func generatorOptionsAreKept() {
            let model = makeModel()
            model.generatorOptions.kind = .passing
            model.generatorOptions.objects = 6
            #expect(model.generated.sites.allSatisfy { $0.hasPrefix("<") })
            let again = makeModel()
            #expect(again.generatorOptions.kind == .passing && again.generatorOptions.objects == 6)
        }

        @Test func categoriesStepInMenuOrderFromTheirFirstPattern() {
            let model = makeModel()
            let patterns = [
                libraryPattern("c-1", "One", site: "3", category: "c"),
                libraryPattern("c-2", "Two", site: "441", category: "c"),
                libraryPattern("d-1", "Other", site: "531", category: "d"),
            ]
            let categories = [
                Category(id: "c", name: "C"), Category(id: "empty", name: "Empty"), Category(id: "d", name: "D"),
            ]
            model.setLibrary(PatternLibrary(categories: categories, patterns: patterns))
            #expect(model.stepCategory(by: -1))
            #expect(model.state.name == "Other" && model.state.categoryId == "d")
            #expect(model.stepCategory(by: 1))
            #expect(model.state.name == "One" && model.state.categoryId == "c")
            model.stepPattern(by: 1)
            #expect(model.stepCategory(by: 1))
            #expect(model.state.name == "Other")
            #expect(model.recentPatterns.items.isEmpty)
        }

        @Test func speedStepsAsMultiplesOfTheBaseSpeed() {
            let model = makeModel()
            #expect(model.speedMultiple == 1)
            model.run(.faster)
            #expect(model.speed == 3.75 && engine.speed == 3.75 && model.state.speed == 3.75)
            model.setSpeed(2.9)
            model.run(.slower)
            #expect(model.speedMultiple == 0.75)
            model.run(.baseSpeed)
            #expect(model.speed == AppState.defaultSpeed)
            for _ in 0..<12 { model.stepSpeed(by: 1) }
            #expect(model.speed == 9)
            #expect(SpeedMultiple.step(from: 0.1, by: -1) == 0.1)
            #expect(SpeedMultiple.label(0.5) == "0.5×" && SpeedMultiple.label(1) == "1×")
            #expect(SpeedMultiple.label(1.25) == "1.25×")
        }

        @Test func commandsChangeTheJuggler() {
            let model = makeModel()
            model.run(.nextObject)
            #expect(model.objectType == .club)
            model.run(.camera1)
            #expect(model.cameraPreset == .left)
            model.run(.nextDiagram)
            #expect(model.diagramMode == .ladder)
            model.run(.siteswapOverlay)
            #expect(model.showSiteswap)
            #expect(!model.run(.info) && !model.run(.help))
        }

        @Test func libraryHeightAndDwellRatiosAreKeptInTheLink() {
            let model = makeModel()
            let wide = libraryPattern("w", "Wide", site: "3", category: "w", hr: 0.12, dr: 0.6)
            model.apply(wide)
            #expect(model.state.hr == 0.12 && model.state.dr == 0.6)
            #expect(model.state.query.contains("hr=0.12") && model.state.query.contains("dr=0.6"))
            #expect(AppState(query: model.state.query).hr == 0.12)
            #expect(model.recentPatterns.items.first?.hr == 0.12)
            model.submitSiteswap("441")
            #expect(model.state.hr == PatternDefaults.hr && !model.state.query.contains("hr="))
        }

        @Test func cameraTitleTracksMotionAndManualAngles() {
            let model = makeModel("camera=glide")
            #expect(model.cameraTitle == JugglerModel.cameraMotionTitle(.glide))
            model.camera = .rotate
            #expect(model.cameraTitle == JugglerModel.cameraMotionTitle(.rotate))
            model.setCameraPreset(.left)
            #expect(model.cameraTitle == CameraPreset.left.title)
            model.orbit(dx: 0.1, dy: 0)
            #expect(model.cameraTitle == jmLocalized("camera.custom"))
        }

        @Test func handsSurviveChangingEngineAndRelaunch() {
            let model = makeModel("pattern=3&engine=jm")
            #expect(!model.hands && !engine.hands)
            model.hands = true
            #expect(model.state.query.contains("hands=1") && engine.hands)
            #expect(model.submitSiteswap("3r!"))
            #expect(model.actualEngine == .juggleSaver && engine.hands)
            #expect(JugglerModel(storage: storage).hands)
            model.hands = false
            #expect(!model.state.query.contains("hands=") && !engine.hands)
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

        @Test func diagramFreezesBeforePickingAThrowAndResumesOnEmptySpace() {
            let model = makeModel("pattern=531&diagram=ladder")
            let start = model.diagramTime
            model.tapDiagram(throwAt: start + 3)
            engine.frame()
            #expect(model.isPaused && !engine.isStepping && model.diagramTime == start)
            #expect(model.diagramPauseTarget == nil)
            let target = floor(start) + 3
            model.tapDiagram(throwAt: target)
            #expect(model.diagramPauseTarget == target && engine.isStepping && model.isPaused)
            for _ in 0..<600 where engine.isStepping { engine.frame() }
            #expect(!engine.isStepping && model.isPaused && model.diagramPauseTarget == nil)
            #expect(abs(model.diagramTime - target.truncatingRemainder(dividingBy: 6)) < 0.1)
            model.tapDiagram(throwAt: nil)
            #expect(!model.isPaused)
        }

        @Test func diagramAdvancesAcrossPeriodsAndCanBeInterrupted() throws {
            let model = makeModel("pattern=3r!&diagram=causal")
            let period = try #require(model.diagram?.period)
            model.tapDiagram(throwAt: nil)
            #expect(model.isPaused)
            let target = floor(model.diagramTime) + 1
            model.tapDiagram(throwAt: target - 2 * period)
            #expect(model.diagramPauseTarget == target)
            model.tapDiagram(throwAt: target)
            #expect(!engine.isStepping && model.isPaused)
            model.tapDiagram(throwAt: target + period)
            #expect(model.diagramPauseTarget == target + period)
            var wrapped = false
            for _ in 0..<1200 where engine.isStepping {
                let before = model.diagramTime
                engine.frame()
                if model.diagramTime < before { wrapped = true }
            }
            #expect(wrapped && model.isPaused && !engine.isStepping)
            #expect(abs(model.diagramTime - target.truncatingRemainder(dividingBy: period)) < 0.1)
            model.tapDiagram(throwAt: model.diagramTime + 1)
            model.togglePause()
            #expect(!model.isPaused && model.diagramPauseTarget == nil)
            model.tapDiagram(throwAt: nil)
            model.tapDiagram(throwAt: model.diagramTime + 1)
            model.diagramMode = nil
            #expect(!engine.isStepping && model.isPaused)
            model.diagramMode = .ladder
            model.tapDiagram(throwAt: model.diagramTime + 1)
            #expect(model.submitSiteswap("441"))
            #expect(!engine.isStepping && model.diagramPauseTarget == nil)
        }

        @Test func sharedLinkLeavesOutRandomize() {
            let model = makeModel("pattern=531&random=1")
            #expect(model.state.randomize)
            #expect(model.shareURL.query?.contains("random=") != true)
            #expect(model.shareURL.query?.contains("pattern=531") == true)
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
            #expect(model.state.query.contains("random=1&interval=10"))
            #expect(model.submitSiteswap("531"))
            #expect(!model.isRandomizing && !model.state.query.contains("random"))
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
                #expect(library.patterns.contains { $0.sites.contains(model.state.pattern) })
                #expect(!["learn-3", "learn-4", "learn-5", "hard", "words", "toys"].contains(model.state.categoryId))
            }
            #expect(seen.count > 10)
            #expect(model.recentPatterns.items.isEmpty)
            if let title = model.patternTitle {
                #expect(library.patterns.contains { $0.name == title })
            }
            model.setCameraPreset(.left)
            model.setSpeed(4)
            #expect(model.isRandomizing)
            #expect(model.submitSiteswap("531"))
            #expect(!model.isRandomizing && model.patternTitle == nil)
            model.setRandomizing(true)
            model.apply(library.patterns[0])
            #expect(!model.isRandomizing)
        }

        @Test func randomizeCommandPicksNowAndKeepsRandomizeOn() async throws {
            let model = makeModel()
            model.run(.randomize)
            #expect(!model.isRandomizing)  // nothing to pick from before the library loads
            await model.loadLibrary(from: Bundle(for: MemoryStore.self))
            model.run(.randomize)
            #expect(model.isRandomizing && model.state.randomize)
            for _ in 0..<5 {
                let before = [model.state.name, model.state.pattern]
                model.run(.randomize)
                #expect(model.isRandomizing && model.state.randomize)
                #expect([model.state.name, model.state.pattern] != before)
            }
            model.toggleRandomizing()
            #expect(!model.isRandomizing && !model.state.randomize)
        }

        @Test func sharingHoldsThePatternUntilDismissed() async throws {
            let model = makeModel()
            await model.loadLibrary(from: Bundle(for: MemoryStore.self))
            model.randomizeInterval = 1
            model.setRandomizing(true)
            model.nextRandomPattern()
            model.holdsRandomSelection = true
            let url = model.shareURL
            model.nextRandomPattern()
            try await Task.sleep(for: .milliseconds(1200))
            #expect(model.shareURL == url)
            #expect(model.isRandomizing && !model.isPaused)
            model.holdsRandomSelection = false
            #expect(model.shareURL == url)
            try await Task.sleep(for: .milliseconds(1400))
            #expect(model.shareURL != url)
            model.setRandomizing(false)
        }

        @Test func randomizeCommandRestartsTheInterval() async throws {
            let model = makeModel()
            await model.loadLibrary(from: Bundle(for: MemoryStore.self))
            model.randomizeInterval = 1  // below the range, to keep the test short
            let interval = 1.0
            model.run(.randomize)
            try await Task.sleep(for: .seconds(interval * 0.6))
            model.run(.randomize)
            let picked = [model.state.name, model.state.pattern]
            // past the first pick's interval, before the restarted one's
            try await Task.sleep(for: .seconds(interval * 0.6))
            #expect([model.state.name, model.state.pattern] == picked)
            try await Task.sleep(for: .seconds(interval * 0.8))
            #expect([model.state.name, model.state.pattern] != picked)
            model.setRandomizing(false)
        }

        @Test func randomizeLeavesTheModeAndHidesTheControlsUntilInput() async throws {
            let model = makeModel()
            await model.loadLibrary(from: Bundle(for: MemoryStore.self))
            model.controlsIdleDelay = .milliseconds(50)
            model.setRandomizing(true)
            for _ in 0..<60 { model.showRandomPattern() }
            #expect(model.renderMode == .threeD && model.state.mode == .threeD)
            #expect(!model.controlsHidden)
            try await Task.sleep(for: .milliseconds(500))
            #expect(model.controlsHidden)
            model.noteInput()
            #expect(!model.controlsHidden)
            try await Task.sleep(for: .milliseconds(500))
            #expect(model.controlsHidden)
            model.setRandomizing(false)
            #expect(!model.controlsHidden)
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

        @Test func topViewIsOfferedForEveryPattern() {
            let model = makeModel()
            #expect(model.cameraPresets.last == .top)
            model.setCameraPreset(.top)
            #expect(model.cameraPreset == .top)
            #expect(model.submitSiteswap("<3p 3 3 3|3p 3 3 3>"))
            #expect(model.cameraPreset == .front && model.cameraPresets.last == .top)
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
            #expect(model.availableObjectTypes == [.ball, .club, .ring])
            #expect(model.displayedObjectType == .ball)
            #expect(model.clubStyle == .random && engine.objectStyle(of: .club) == 0)
            model.setObjectType(.club)
            #expect(engine.objectType == .club)
            #expect(model.state.object == .club)
            model.clubStyle = .slim
            #expect(engine.objectStyle(of: .club) == 2)
            #expect(model.state.clubStyle == .slim)
            model.submitSiteswap("531")
            #expect(model.clubStyle == .slim && engine.objectStyle(of: .club) == 2)
            model.decoration = .spiral
            #expect(engine.clubDecoration == 5)
            #expect(model.state.decoration == .spiral)
            model.nextObjectType()
            #expect(model.objectType == .ring)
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

        @Test func leavingTheFixedEngineSurvivesARelaunch() {
            let model = makeModel()
            model.setFixedEngine(.juggleSaver)
            model.submitSiteswap("531")
            model.setEngine(.juggleMaster)
            #expect(model.state.engine == .juggleMaster)
            #expect(makeModel(model.state).actualEngine == .juggleMaster)
            model.setFixedEngine(nil)
            #expect(model.state.engine == .picked)
        }

        @Test func cameraInteractionStopsAutoRotation() {
            let model = makeModel("autorotate=1")
            #expect(model.autoRotate && model.camera == .rotate)
            model.orbit(dx: 0.1, dy: 0)
            #expect(!model.autoRotate)
            #expect(!engine.autoRotate)
            model.toggleAutoRotate()
            #expect(model.autoRotate && model.state.camera == .rotate)
            model.setCameraPreset(.high)
            #expect(!model.autoRotate && model.state.camera == .still)
        }

        @Test func aTourIsACameraMotionThatAPresetOrADragStops() {
            let model = makeModel("camera=rotate")
            model.camera = .glide
            #expect(engine.cameraMotion == AppState.CameraMotion.glide.engineValue && !engine.autoRotate)
            #expect(model.state.query.contains("camera=glide") && JugglerModel(storage: storage).camera == .glide)
            model.setCameraPreset(.left)
            #expect(model.camera == .still && engine.cameraMotion == AppState.CameraMotion.still.engineValue)
            model.run(.cameraMotion)
            #expect(model.camera == .rotate && engine.autoRotate)
            model.run(.cameraMotion)
            #expect(model.camera == .glide && model.cameraPreset == nil)
            model.orbit(dx: 0.1, dy: 0)
            #expect(model.camera == .still)
            model.camera = .zoom
            model.toggleAutoRotate()
            #expect(model.camera == .still && !model.state.query.contains("camera"))
            model.camera = .random
            #expect(model.state.query.contains("camera=random") && model.cameraPreset == nil)
        }

        @Test func theCameraFollowsAJugglerOfThePatternPlaying() {
            let model = makeModel("pattern=J2%3A966")
            #expect(model.followChoices == [.off, .all, .a, .b])
            model.run(.follow)
            model.run(.follow)
            #expect(model.follow == .a && engine.follow == AppState.Follow.a.engineValue)
            model.run(.follow)
            model.run(.follow)
            #expect(model.follow == .off)
            model.follow = .b
            #expect(model.state.query.contains("follow=b"))
            #expect(model.submitSiteswap("531"))
            #expect(model.followChoices == [.off])
            model.run(.follow)
            #expect(model.follow == .b)
        }

        @Test func floorShadowsAndBodyReachTheEngineAndAreKept() {
            let model = makeModel("pattern=531&floor=0&shadows=1&body=full")
            #expect(model.floor == .off && engine.floorMode == 0)
            #expect(model.shadows == .on && engine.shadowsMode == 1)
            #expect(model.body == .full && engine.legsMode == 1)
            model.floor = .auto
            #expect(engine.floorMode == 2 && !model.state.query.contains("floor"))
            let next = JugglerModel(storage: storage)
            #expect(next.floor == .auto && next.shadows == .on && next.body == .full)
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
            let tennis = libraryPattern("t", "Tennis", site: "3", style: "Tennis", category: "t")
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

        @Test func patternInfoDescribesWhatIsJuggled() {
            let model = makeModel("pattern=531")
            var info = model.patternInfo
            #expect(info.site == "531" && info.engine == .juggleMaster && info.objects == 3 && info.jugglers == 1)
            #expect(info.category == nil && info.ratios == nil)
            #expect(info.style == "Normal" && info.styleRows == ["{ 13,  0}{  4,  0}"])
            #expect(info.items.allSatisfy { $0.label != jmLocalized("info.shownSite") })

            #expect(model.submitSiteswap("3c3b3r"))
            info = model.patternInfo
            #expect(info.engine == .juggleSaver && info.shownSite == "333")
        }

        @Test func zoomLimits() {
            let model = makeModel()
            model.setRenderMode(.threeD)
            for _ in 0..<40 { model.zoomIn() }
            #expect(!model.canZoomIn)
            for _ in 0..<40 { model.zoomOut() }
            #expect(!model.canZoomOut)
            model.resetZoom()
            #expect(model.canZoomIn && model.canZoomOut)
            // out from the framed view in four steps, and back to it
            for _ in 0..<4 { model.zoomOut() }
            #expect(!model.canZoomOut)
            for _ in 0..<4 { model.zoomIn() }
            #expect(abs(model.zoom) < 0.0001)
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

        @Test func nextThrowPlaysOnToTheThrowAndStaysPaused() {
            let model = makeModel("pattern=531")
            let start = model.diagramTime
            #expect(model.run(.nextThrow))
            #expect(model.isPaused && engine.isStepping)
            for _ in 0..<600 where engine.isStepping { engine.frame() }
            #expect(!engine.isStepping && model.isPaused)
            // 531 throws every beat: the next throw is under a beat on, the clock coming round once a period
            let period = model.diagram?.period ?? 1
            let moved = (model.diagramTime - start + period).truncatingRemainder(dividingBy: period)
            #expect(moved > 0 && moved < 1.1)
            let stopped = model.diagramTime
            engine.frame()
            #expect(model.diagramTime == stopped)
        }

        @Test func nextFramePausesAndMovesOnAFrame() {
            let model = makeModel("pattern=531")
            let start = model.diagramTime
            #expect(model.run(.nextFrame))
            #expect(model.isPaused)
            let moved = model.diagramTime - start
            #expect(moved > 0 && moved < 0.1)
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

        @Test func storedVersionsPlayOnTheEngineSwitchAndForObjects() async throws {
            let model = makeModel()
            await model.loadLibrary(from: Bundle(for: MemoryStore.self))
            let library = try #require(model.library)

            // both versions: the switch plays the stored one, keeping the objects
            let mills = try #require(library.pattern(id: "standard-mills-mess"))
            model.apply(mills)
            #expect(model.actualEngine == .juggleSaver && model.state.pattern == mills.js?.site)
            model.chooseObjectType(.ring)
            model.setEngine(.juggleMaster)
            #expect(model.actualEngine == .juggleMaster && model.state.pattern == "3")
            #expect(engine.style == "Mills Mess" && model.state.hr == 0.13 && model.objectType == .ring)
            model.setEngine(.juggleSaver)
            #expect(model.state.pattern == mills.js?.site && model.objectType == .ring)

            // a JuggleSaver site made for one object
            let shower = try #require(library.pattern(id: "five-shower"))
            model.apply(shower)
            model.chooseObjectType(.ring)
            #expect(model.state.pattern == shower.js?.sites[.ring] && model.objectType == .ring)
            model.chooseObjectType(.club)
            #expect(model.state.pattern == shower.js?.site)

            // one engine only: no switch, and the fixed engine leaves it alone
            model.setLibrary(onlyInJuggleMaster("burkes-barrage", library))
            let burke = try #require(model.library?.pattern(id: "burkes-barrage"))
            model.setFixedEngine(.juggleSaver)
            model.apply(burke)
            #expect(model.actualEngine == .juggleMaster && !model.canSwitchEngine)
            #expect(engine.style == "Burke's Barrage")
            model.setFixedEngine(nil)
        }

        @Test func steppingKeepsTheObjectsAndLinksKeepOnlyPatternsInTheirEngine() async throws {
            let model = makeModel("pattern=423&name=Burke%27s+Barrage&style=Normal&lib=1&cat=tricks-3&engine=js")
            let library = try PatternLibrary.load(from: Bundle(for: MemoryStore.self))
            model.setLibrary(onlyInJuggleMaster("burkes-barrage", library))
            #expect(model.actualEngine == .juggleMaster && engine.style == "Burke's Barrage")
            #expect(!model.canSwitchEngine)

            let shower = try #require(model.library?.pattern(id: "five-shower"))
            model.apply(shower)
            model.chooseObjectType(.ring)
            #expect(model.stepPattern(by: 1))
            #expect(model.objectType == .ring)
        }

        @Test func shuffleOnlyStarsAndPreserveRecents() async throws {
            let model = makeModel()
            await model.loadLibrary(from: Bundle(for: MemoryStore.self))
            for site in ["3", "531", "441"] {
                #expect(model.submitSiteswap(site))
                if site != "3" { model.toggleCurrentFavorite() }
            }
            let before = model.recentSiteswaps.items
            model.shuffleFavorites(.siteswaps)
            model.nextRandomPattern()
            #expect(model.state.pattern == "531")
            #expect(model.isRandomizing && !model.state.randomize)
            model.nextRandomPattern()
            #expect(model.state.pattern == "441")
            #expect(model.recentSiteswaps.items == before)
            model.toggleCurrentFavorite()
            model.nextRandomPattern()
            #expect(!model.isRandomizing)
        }

        @Test func starWithoutRecents() async throws {
            let model = makeModel()
            await model.loadLibrary(from: Bundle(for: MemoryStore.self))
            let shower = try #require(model.library?.pattern(id: "five-shower"))
            model.apply(shower)
            model.chooseObjectType(.ring)
            model.recentPatterns.remove(try #require(model.recentPatterns.items.first))
            model.toggleCurrentFavorite()
            #expect(model.isCurrentFavorite)
            #expect(model.recentPatterns.items.first?.object == "ring")
            model.toggleCurrentFavorite()
            #expect(!model.isCurrentFavorite)
            model.submitSiteswap("531")
            model.toggleCurrentFavorite()
            #expect(model.isFavoriteSiteswap("531"))
        }

        @Test func favouritesKeepTheirObjects() async throws {
            let model = makeModel()
            await model.loadLibrary(from: Bundle(for: MemoryStore.self))
            let shower = try #require(model.library?.pattern(id: "five-shower"))
            model.apply(shower)
            model.chooseObjectType(.ring)
            let item = try #require(model.recentPatterns.items.first)
            model.toggleFavorite(item)
            #expect(model.recentPatterns.items.first?.object == "ring")
            model.submitSiteswap("531")
            #expect(model.applyRecent(try #require(model.recentPatterns.items.first)))
            #expect(model.state.pattern == shower.js?.sites[.ring] && model.objectType == .ring)
        }

        @Test func libraryLoadsFromBundle() async throws {
            let model = makeModel()
            await model.loadLibrary(from: Bundle(for: MemoryStore.self))
            #expect(!model.libraryFailed && (model.library?.patterns.count ?? 0) > 800)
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

    @Test func marksTheThrowsInsideTheRoutinesPart() {
        var display = SiteswapDisplay(site: "3 x4 > <3p 3|3p 3> x2", range: 8..<10)
        display.otherThrows = [13..<15]
        display.part = 7..<21
        let pieces = display.pieces.map { "\($0.thrown ? "*" : "")\($0.inPart ? "[" : "")\($0.text)" }
        #expect(pieces == ["3 x4 > ", "[<", "*[3p", "[ 3|", "*[3p", "[ 3> x2"])
    }
}

/// A library pattern with one version, in one category.
/// `library` with the pattern `id` played in JuggleMaster only.
private func onlyInJuggleMaster(_ id: String, _ library: PatternLibrary) -> PatternLibrary {
    let patterns = library.patterns.map { pattern in
        var pattern = pattern
        if pattern.id == id { pattern.only = .jm }
        return pattern
    }
    return PatternLibrary(categories: library.categories, patterns: patterns, styles: library.styles)
}

private func libraryPattern(
    _ id: String, _ name: String, site: String, style: String = PatternDefaults.style, category: String,
    hr: Double = PatternDefaults.hr, dr: Double = PatternDefaults.dr, juggleSaver: Bool = false
) -> Pattern {
    Pattern(
        id: id, name: name, categories: [category],
        jm: juggleSaver ? nil : JmVersion(site: site, style: style, hr: hr, dr: dr),
        js: juggleSaver ? JsVersion(site: site) : nil)
}

/// A recent entry as choosing `pattern` from the library makes it.
private func recent(_ pattern: Pattern) -> RecentPattern {
    let version = pattern.openVersion()
    return RecentPattern(
        pattern, playing: pattern.play(version)!, version: version,
        category: Category(id: pattern.categories[0], name: pattern.categories[0]))
}

struct CommandTableTests {
    @Test func keysFindTheirCommands() {
        #expect(Command.forKey("P") == .patternBrowser)
        #expect(Command.forKey("=") == .zoomIn && Command.forKey("+") == .zoomIn)
        #expect(Command.forKey(" ") == .pause && Command.forKey("x") == nil)
        #expect(Command.camera6.cameraPreset == .top)
        #expect(Set(Command.allCases.flatMap(\.keys)).count == Command.allCases.flatMap(\.keys).count)
    }

    /// The core's table has every command and control the Apple apps have; of its own, only the passing editor,
    /// which the web has first.
    @Test func theCoreTableHasEveryCommandAndControl() {
        let table = CommandTable.shared
        let commands = Set(Command.allCases.map(\.rawValue))
        let controls = Set(QuickControl.allCases.map(\.rawValue))
        #expect(commands.subtracting(table.commands.map(\.id)).isEmpty)
        #expect(Set(table.commands.map(\.id)).subtracting(commands) == ["passingEditor"])
        #expect(controls.subtracting(table.quickControls.map(\.id)).isEmpty)
        #expect(Set(table.quickControls.map(\.id)).subtracting(controls) == ["editor"])
        #expect(Set(Command.Group.ordered) == Set(Command.Group.allCases))
        #expect(QuickControl.available.contains(.settings) && !QuickControl.defaultPinned.contains(.settings))
        #if os(macOS)
        #expect(Command.available.count == Command.allCases.count)
        #else
        #expect(!Command.available.contains(.fullScreen) && !QuickControl.available.contains(.fullScreen))
        #endif
    }

    private static let allKnown = QuickControl.saved(QuickControl.available)

    @Test func pinnedControlsAreSavedInTheirOrder() {
        #expect(QuickControl.pinned(from: QuickControl.saved(QuickControl.defaultPinned)) == QuickControl.defaultPinned)
        #expect(QuickControl.pinned(from: "help,speed,help,nonsense", known: Self.allKnown) == [.help, .speed])
    }

    @Test func aControlAddedSinceThePinsWereSavedIsPinnedIfItIsByDefault() {
        #expect(QuickControl.defaultPinned.contains(.scene))
        #expect(QuickControl.pinned(from: "speed,objects") == [.speed, .objects, .scene])
        #expect(QuickControl.pinned(from: "speed,objects", known: Self.allKnown) == [.speed, .objects])
    }
}
