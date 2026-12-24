import Foundation
import JMKit
import Observation

/// Validity of typed siteswap text: per engine syntax, and whether an engine will juggle it.
public struct SiteswapValidation: Equatable, Sendable {
    public var juggleMaster: Bool
    public var juggleSaver: Bool
    public var isValid: Bool
}

/// The current siteswap with the throw being animated, `site[range]`.
public struct SiteswapDisplay: Equatable, Sendable {
    public var site = ""
    public var range = 0..<0
    /// For passing patterns written per juggler: whose row this is, and that juggler's body colour (0xRRGGBB).
    public var juggler: Int?
    public var color: Int?

    /// In a routine: the other jugglers' throws, and the part of the routine being juggled.
    public var otherThrows: [Range<Int>] = []
    public var part: Range<Int>?

    public var before: Substring { site.prefix(range.lowerBound) }
    public var active: Substring { site.dropFirst(range.lowerBound).prefix(range.count) }
    public var after: Substring { site.dropFirst(range.upperBound) }

    /// The site cut where a throw or the part starts or stops: whether each piece is a throw being made, and
    /// whether it is in the part.
    public var pieces: [(text: Substring, thrown: Bool, inPart: Bool)] {
        let throwsMade = [range] + otherThrows
        var cuts: Set<Int> = [0, site.count]
        for span in throwsMade + (part.map { [$0] } ?? []) {
            cuts.insert(min(max(span.lowerBound, 0), site.count))
            cuts.insert(min(max(span.upperBound, 0), site.count))
        }
        let at = cuts.sorted()
        return zip(at, at.dropFirst()).map { start, stop in
            (
                site.dropFirst(start).prefix(stop - start), throwsMade.contains { $0.contains(start) },
                part?.contains(start) ?? false
            )
        }
    }
}

/// Single source of truth for the UI, driving `Engine.shared`. Mirrors the web UI's state and rules
/// (Menu.tsx, PatternTabContent.tsx, Canvas.tsx); the C calls are synchronous, so state is re-read
/// from the engine right after each change.
@MainActor
@Observable
public final class JugglerModel {
    public static let styles = ["Normal", "Reverse", "Shower", "Mills Mess", "Center", "Windmill"]
    public static let speedStep = 0.1
    static let speedCommitDelay: Duration = .milliseconds(500)
    /// Zoom steps in from the framed view (0), and out from it in larger ones (the engine's MIN_EXTRA_ZOOM and
    /// MAX_EXTRA_ZOOM bound it).
    public static let zoomStep: Float = 0.05
    public static let zoomOutStep: Float = 0.2
    public static let zoomRange: ClosedRange<Float> = -0.8...0.9

    public private(set) var actualEngine = EngineType.juggleMaster
    /// Whether both engines juggle the current pattern.
    public private(set) var canSwitchEngine = false
    /// The engine a new pattern opens in: JuggleMaster for a siteswap it juggles, otherwise JuggleSaver.
    public private(set) var patternEngine = EngineType.juggleMaster
    /// The style chosen in the style picker, or the library pattern's own.
    public private(set) var selectedStyle = PatternDefaults.style
    /// The style the pattern came with, listed in the picker until another pattern is chosen.
    public private(set) var patternStyle = PatternDefaults.style
    public private(set) var renderMode = RenderMode.threeD
    public private(set) var objectType = ObjectType.default
    public private(set) var speed = AppState.defaultSpeed
    public private(set) var isPaused = false {
        didSet { if isPaused != oldValue { holdRandomizer() } }
    }
    public private(set) var zoom: Float = 0
    /// One row, or one per juggler for passing patterns written per juggler (`4.5p 3 3`).
    public private(set) var siteswap = [SiteswapDisplay]()
    /// The selected fixed angle, nil during motion or after a manual adjustment.
    public private(set) var cameraPreset: CameraPreset? = .front
    public var showSiteswap = false {
        didSet {
            guard showSiteswap != oldValue else { return }
            state.showSiteswap = showSiteswap
            persist()
        }
    }
    /// The diagram shown under the juggler, or nil for none.
    public var diagramMode: DiagramMode? {
        didSet {
            guard diagramMode != oldValue else { return }
            if diagramMode == nil && diagramPauseTarget != nil { setPaused(true) }
            state.diagram = diagramMode
            persist()
        }
    }
    /// How the diagram colours throws.
    public var diagramColoring = DiagramColoring.plain {
        didSet {
            guard diagramColoring != oldValue else { return }
            state.diagramColoring = diagramColoring
            persist()
        }
    }
    /// Where the diagram goes.
    public var diagramSide = DiagramSide.platformDefault {
        didSet {
            guard diagramSide != oldValue else { return }
            state.diagramSide = diagramSide
            persist()
        }
    }
    /// The current pattern as a diagram.
    public private(set) var diagram: Diagram?
    /// The diagram choices in settings order: none, then each mode.
    public static let diagramModes: [DiagramMode?] = [nil] + DiagramMode.allCases.map { $0 }

    public static func diagramTitle(_ mode: DiagramMode?) -> String {
        switch mode {
        case nil: jmLocalized("menu.off")
        case .ladder: jmLocalized("menu.diagramLadder")
        case .causal: jmLocalized("menu.diagramCausal")
        }
    }

    public static func diagramColoringTitle(_ coloring: DiagramColoring) -> String {
        switch coloring {
        case .plain: jmLocalized("menu.diagramColorPlain")
        case .throw: jmLocalized("menu.diagramColorThrow")
        case .object: jmLocalized("menu.diagramColorObject")
        }
    }

    public static func diagramSideTitle(_ side: DiagramSide) -> String {
        switch side {
        case .left: jmLocalized("menu.diagramSideLeft")
        case .bottom: jmLocalized("menu.diagramSideBottom")
        case .right: jmLocalized("menu.diagramSideRight")
        }
    }

    /// The next diagram side (Apple TV settings).
    public func cycleDiagramSide() {
        let all = DiagramSide.allCases
        diagramSide = all[((all.firstIndex(of: diagramSide) ?? 0) + 1) % all.count]
    }

    /// The next diagram colouring (Apple TV settings).
    public func cycleDiagramColoring() {
        let all = DiagramColoring.allCases
        diagramColoring = all[((all.firstIndex(of: diagramColoring) ?? 0) + 1) % all.count]
    }

    /// The next diagram choice: none, ladder, causal.
    public func cycleDiagramMode() {
        let index = Self.diagramModes.firstIndex(of: diagramMode) ?? 0
        diagramMode = Self.diagramModes[(index + 1) % Self.diagramModes.count]
    }
    /// Where the animation is on the diagram's clock; read every frame while the diagram is drawn.
    public var diagramTime: Double { engine.diagramTime }
    public var diagramPauseTarget: Double? { engine.diagramPauseTarget }

    public func tapDiagram(throwAt time: Double?) {
        noteInput()
        engine.tapDiagram(throwAt: time)
        isPaused = engine.isPaused
    }

    /// The objects as they are juggled now; read every frame while the diagram is coloured by object.
    public var diagramObjects: [Diagram.Object] { engine.diagramObjects }
    /// A juggler's body colour (0xRRGGBB), or nil when the jugglers are not coloured.
    public func jugglerColor(_ juggler: Int) -> Int? { colorJugglers ? engine.jugglerColor(juggler) : nil }
    /// Jugglers passing the current pattern; 1 for solo patterns.
    public private(set) var jugglerCount = 1
    /// A feed width as shown, e.g. "1.6 m".
    public func feedWidthTitle(_ width: Int) -> String {
        engine.feedWidthMetres(width).formatted(.number.precision(.fractionLength(1))) + " m"
    }

    public var cameraTitle: String {
        if camera != .still { return Self.cameraMotionTitle(camera) }
        return cameraPreset?.title ?? jmLocalized("camera.custom")
    }

    /// The camera presets offered for the current pattern.
    public var cameraPresets: [CameraPreset] { CameraPreset.displayOrder }
    /// Whether the current pattern is a feed (one juggler passing to several).
    public private(set) var isFeed = false
    /// How far apart the jugglers being fed stand, 0 (narrowest) to `AppState.widestFeed`.
    public var feedWidth = AppState.defaultFeedWidth {
        didSet {
            guard feedWidth != oldValue else { return }
            state.feedWidth = feedWidth
            engine.feedWidth = feedWidth
            persist()
        }
    }
    /// Whether a new pattern is juggled into from the one playing; patterns then open in JuggleSaver, which does it.
    public var smoothChanges = false {
        didSet {
            guard smoothChanges != oldValue else { return }
            state.smooth = smoothChanges
            engine.smoothChanges = smoothChanges
            persist()
        }
    }
    /// Whether several jugglers get different body colours.
    public var colorJugglers = true {
        didSet {
            guard colorJugglers != oldValue else { return }
            state.colorJugglers = colorJugglers
            engine.colorsJugglers = colorJugglers
            persist()
        }
    }
    public var hands = false {
        didSet {
            guard hands != oldValue else { return }
            state.hands = hands
            engine.hands = hands
            persist()
        }
    }
    /// Whether the floor is drawn.
    public var floor = AppState.Scene.auto {
        didSet {
            guard floor != oldValue else { return }
            state.floor = floor
            engine.floorMode = floor.engineValue
            persist()
        }
    }
    /// Whether the shadows on the floor are drawn.
    public var shadows = AppState.Scene.auto {
        didSet {
            guard shadows != oldValue else { return }
            state.shadows = shadows
            engine.shadowsMode = shadows.engineValue
            persist()
        }
    }
    /// The jugglers' bodies: the torso, or the full body with legs.
    public var body = AppState.Body.auto {
        didSet {
            guard body != oldValue else { return }
            state.body = body
            engine.legsMode = body.engineValue
            persist()
        }
    }
    /// What colours the objects.
    public var objectColoring = AppState.ObjectColoring.object {
        didSet {
            guard objectColoring != oldValue else { return }
            state.objectColoring = objectColoring
            engine.objectColoring = objectColoring.engineValue
            persist()
        }
    }

    /// How each kind of object looks, whatever chose them: random, picked again for each pattern, unless chosen.
    public var ballStyle = AppState.BallStyle.random {
        didSet {
            guard ballStyle != oldValue else { return }
            state.ballStyle = ballStyle
            engine.setObjectStyle(ballStyle.engineValue, of: .ball)
            persist()
        }
    }
    public var clubStyle = AppState.ClubStyle.random {
        didSet {
            guard clubStyle != oldValue else { return }
            state.clubStyle = clubStyle
            engine.setObjectStyle(clubStyle.engineValue, of: .club)
            persist()
        }
    }
    public var ringStyle = AppState.RingStyle.random {
        didSet {
            guard ringStyle != oldValue else { return }
            state.ringStyle = ringStyle
            engine.setObjectStyle(ringStyle.engineValue, of: .ring)
            persist()
        }
    }

    /// The kinds of object juggled now, whose styles the picker offers while the site's own objects are chosen.
    public private(set) var juggledKinds: [ObjectType] = []

    /// How clubs are decorated.
    public var decoration = AppState.Decoration.standard {
        didSet {
            guard decoration != oldValue else { return }
            state.decoration = decoration
            engine.clubDecoration = decoration.engineValue
            persist()
        }
    }

    /// What the scene stands in.
    public var stage = AppState.Stage.plain {
        didSet {
            guard stage != oldValue else { return }
            state.stage = stage
            engine.stage = stage.engineValue
            persist()
        }
    }

    /// A dotted line along each object's path: its flight while in the air, or on through the hand too.
    public var trails = AppState.Trails.off {
        didSet {
            guard trails != oldValue else { return }
            state.trails = trails
            engine.trails = trails.engineValue
            persist()
        }
    }

    /// How the camera moves on its own; a preset or orbiting stops it.
    public var camera = AppState.CameraMotion.still {
        didSet {
            guard camera != oldValue else { return }
            state.camera = camera
            engine.cameraMotion = camera.engineValue
            if camera != .still { cameraPreset = nil }
            persist()
        }
    }

    /// The camera turning steadily round.
    public var autoRotate: Bool { camera == .rotate }

    /// Whom the camera follows; a pattern without that juggler is framed as with nobody followed.
    public var follow = AppState.Follow.off {
        didSet {
            guard follow != oldValue else { return }
            state.follow = follow
            engine.follow = follow.engineValue
            persist()
        }
    }

    /// Whom the camera can follow in the pattern playing.
    public var followChoices: [AppState.Follow] { AppState.Follow.choices(jugglers: jugglerCount) }

    public func cycleCameraMotion() {
        let motions = AppState.CameraMotion.allCases
        camera = motions[((motions.firstIndex(of: camera) ?? 0) + 1) % motions.count]
    }

    /// Follows the next juggler in the pattern playing, after nobody and all of them; nothing for a solo.
    public func cycleFollow() {
        let choices = followChoices
        guard choices.count > 1 else { return }
        follow = choices[((choices.firstIndex(of: follow) ?? -1) + 1) % choices.count]
    }

    /// The camera's motion as the engine has it, which a preset or orbiting stops.
    private func syncCamera() {
        let motion = AppState.CameraMotion(engineValue: engine.cameraMotion)
        if camera != motion { camera = motion }
    }

    public nonisolated static func cameraMotionTitle(_ motion: AppState.CameraMotion) -> String {
        switch motion {
        case .still: jmLocalized("camera.motionStill")
        case .rotate: jmLocalized("camera.motionRotate")
        case .glide: jmLocalized("camera.motionGlide")
        case .sweep: jmLocalized("camera.motionSweep")
        case .zoom: jmLocalized("camera.motionZoom")
        case .random: jmLocalized("camera.motionRandom")
        }
    }

    /// Off, All or the juggler's letter.
    public nonisolated static func followTitle(_ follow: AppState.Follow) -> String {
        switch follow {
        case .off: jmLocalized("menu.off")
        case .all: jmLocalized("camera.followAll")
        default: follow.rawValue.uppercased()
        }
    }

    public static func stageTitle(_ stage: AppState.Stage) -> String {
        switch stage {
        case .plain: jmLocalized("menu.stagePlain")
        case .studio: jmLocalized("menu.stageStudio")
        case .night: jmLocalized("menu.stageNight")
        case .hall: jmLocalized("menu.stageHall")
        case .theatre: jmLocalized("menu.stageTheatre")
        case .park: jmLocalized("menu.stagePark")
        }
    }

    public static func stageHint(_ stage: AppState.Stage) -> String {
        switch stage {
        case .plain: jmLocalized("menu.stagePlainHint")
        case .studio: jmLocalized("menu.stageStudioHint")
        case .night: jmLocalized("menu.stageNightHint")
        case .hall: jmLocalized("menu.stageHallHint")
        case .theatre: jmLocalized("menu.stageTheatreHint")
        case .park: jmLocalized("menu.stageParkHint")
        }
    }

    public static func trailsTitle(_ trails: AppState.Trails) -> String {
        switch trails {
        case .off: jmLocalized("menu.off")
        case .air: jmLocalized("menu.trailsAir")
        case .full: jmLocalized("menu.trailsFull")
        }
    }

    public static func sceneTitle(_ scene: AppState.Scene) -> String {
        switch scene {
        case .auto: jmLocalized("menu.auto")
        case .on: jmLocalized("menu.on")
        case .off: jmLocalized("menu.off")
        }
    }

    public static func objectColoringTitle(_ coloring: AppState.ObjectColoring) -> String {
        switch coloring {
        case .object: jmLocalized("menu.objectColorObject")
        case .throw: jmLocalized("menu.objectColorThrow")
        case .thrower: jmLocalized("menu.objectColorThrower")
        }
    }

    public static func bodyTitle(_ body: AppState.Body) -> String {
        switch body {
        case .auto: jmLocalized("menu.auto")
        case .torso: jmLocalized("menu.bodyTorso")
        case .full: jmLocalized("menu.bodyFull")
        }
    }

    /// What a share link or the next launch restores.
    public private(set) var state: AppState
    public private(set) var library: PatternLibrary?
    public private(set) var libraryFailed = false

    public let recentSiteswaps: RecentStore<RecentSiteswap>
    public let recentPatterns: RecentStore<RecentPattern>

    /// The generator's choices, kept on the device.
    public var generatorOptions: GeneratorOptions {
        didSet { if generatorOptions != oldValue { generatorOptions.save(to: storage) } }
    }

    @ObservationIgnored private let storage: any KeyValueStore
    @ObservationIgnored private let engine = Engine.shared
    @ObservationIgnored private var isApplied = false
    @ObservationIgnored private var previewOrigin:
        (state: AppState, objectType: ObjectType, style: String, generated: Bool)?
    @ObservationIgnored private var previewedPatternId: Pattern.ID?
    @ObservationIgnored private var previewPlay: LibraryPlay?
    @ObservationIgnored private var speedCommit: Task<Void, Never>?

    /// Query string of the last state; `-jm_last_state <query>` on the command line overrides it.
    static let stateKey = "jm_last_state"

    /// `initialState` (e.g. from a deep link) wins over the state saved by the previous launch.
    public init(initialState: AppState? = nil, storage: any KeyValueStore = UserDefaults.standard) {
        self.storage = storage
        recentSiteswaps = .siteswaps(storage: storage)
        recentPatterns = .patterns(storage: storage)
        generatorOptions = GeneratorOptions(storage: storage)
        let saved = storage.string(forKey: Self.stateKey).map { query in
            var state = AppState(query: query)
            // the side is always saved where the platform's default is not the bottom (see persist)
            if !query.contains("dside=") { state.diagramSide = .platformDefault }
            return state
        }
        state = initialState ?? saved ?? AppState()
        adoptSettings(of: state)
    }

    private func adoptSettings(of state: AppState) {
        let style = state.style
        selectedStyle = style == PatternDefaults.juggleSaverStyle ? PatternDefaults.style : style
        patternStyle = selectedStyle
        renderMode = state.mode == .twoD ? .twoD : .threeD
        objectType = ObjectType(rawValue: state.object.engineValue) ?? .default
        ballStyle = state.ballStyle
        clubStyle = state.clubStyle
        ringStyle = state.ringStyle
        decoration = state.decoration
        speed = state.speed
        camera = state.camera
        follow = state.follow
        showSiteswap = state.showSiteswap
        colorJugglers = state.colorJugglers
        hands = state.hands
        smoothChanges = state.smooth
        floor = state.floor
        shadows = state.shadows
        body = state.body
        objectColoring = state.objectColoring
        stage = state.stage
        trails = state.trails
        feedWidth = state.feedWidth
        randomizeInterval = state.randomizeInterval
        diagramMode = state.diagram
        diagramColoring = state.diagramColoring
        diagramSide = state.diagramSide
    }

    // MARK: Engine lifecycle

    /// Applies the state to the engine; call once the engine has started (in Canvas.tsx order).
    public func engineDidStart() {
        guard !isApplied, engine.isStarted else { return }
        isApplied = true
        applyToEngine()
        resumeRandomizing()
    }

    /// Switches to the settings of a share or deep link.
    public func load(_ newState: AppState) {
        setRandomizing(false)
        endPreview()
        isPlayingGenerated = false
        state = newState
        adoptSettings(of: newState)
        if isApplied {
            applyToEngine()
            persist()
            resumeRandomizing()
        }
    }

    private func applyToEngine() {
        cameraPreset = camera == .still ? .front : nil
        engine.objectType = objectType
        engine.setObjectStyle(ballStyle.engineValue, of: .ball)
        engine.setObjectStyle(clubStyle.engineValue, of: .club)
        engine.setObjectStyle(ringStyle.engineValue, of: .ring)
        engine.clubDecoration = decoration.engineValue
        engine.colorsJugglers = colorJugglers
        engine.hands = hands
        engine.smoothChanges = smoothChanges
        engine.floorMode = floor.engineValue
        engine.shadowsMode = shadows.engineValue
        engine.legsMode = body.engineValue
        engine.objectColoring = objectColoring.engineValue
        engine.stage = stage.engineValue
        engine.trails = trails.engineValue
        engine.feedWidth = feedWidth
        if let style = setEnginePattern(
            name: state.name, site: state.pattern, style: state.style, engine: nil, hr: state.hr, dr: state.dr,
            linked: Self.engineType(state.engine))
        {
            selectedStyle = style
            patternStyle = selectedStyle
            applyObjectStyle()
        } else {
            let defaults = AppState()
            state.pattern = defaults.pattern
            state.name = defaults.name
            state.style = defaults.style
            state.engine = defaults.engine
            state.fromLibrary = false
            state.categoryId = ""
            selectedStyle = defaults.style
            patternStyle = selectedStyle
            engine.setPattern(name: state.name, site: state.pattern)
            engine.setStyle(state.style)
            persist()
        }
        engine.setRenderMode(renderMode)
        engine.cameraMotion = camera.engineValue
        engine.follow = follow.engineValue
        engine.speed = Float(speed)
        if !keepOnlyPatternInItsEngine() { syncFromEngine() }
    }

    /// A pattern that plays in one engine only plays its own version there, whatever a link or the saved
    /// state asked for; true if it had to be played again.
    @discardableResult
    private func keepOnlyPatternInItsEngine() -> Bool {
        guard let pattern = currentLibraryPattern, let only = pattern.only, engine.engineType != Self.engineType(only)
        else { return false }
        playVersion(pattern, only, objectType: objectType)
        return true
    }

    /// Polls what changes while animating; publishes only on change.
    public func frameDidRender() {
        setIfChanged(\.siteswap, engine.siteRows)
        setIfChanged(\.zoom, engine.zoom)
    }

    private func syncFromEngine() {
        setIfChanged(\.actualEngine, engine.engineType)
        // a pattern that plays in one engine stays there; one with both versions switches between them
        let pattern = currentLibraryPattern
        setIfChanged(
            \.canSwitchEngine,
            pattern?.only == nil && (engine.canSwitchEngine || (pattern?.jm != nil && pattern?.js != nil)))
        setIfChanged(\.patternEngine, engine.patternEngineType)
        setIfChanged(\.jugglerCount, engine.jugglerCount)
        setIfChanged(\.juggledKinds, engine.objectKinds)
        setIfChanged(\.diagram, engine.diagram)
        setIfChanged(\.isFeed, engine.isFeed)
        syncCamera()
        setIfChanged(\.isPaused, engine.isPaused)
        frameDidRender()
    }

    /// Observation notifies on every assignment; per-frame and per-drag updates skip unchanged values.
    private func setIfChanged<Value: Equatable>(
        _ keyPath: ReferenceWritableKeyPath<JugglerModel, Value>, _ value: Value
    ) {
        if self[keyPath: keyPath] != value {
            self[keyPath: keyPath] = value
        }
    }

    // MARK: Library

    /// Parses the bundled pattern files off the main actor.
    public func loadLibrary(from bundle: Bundle = .main) async {
        let result = await Task.detached(priority: .userInitiated) {
            Result { try PatternLibrary.load(from: bundle) }
        }.value
        switch result {
        case .success(let library):
            setLibrary(library)
        case .failure: libraryFailed = true
        }
    }

    public func setLibrary(_ library: PatternLibrary) {
        self.library = library
        keys = [:]
        libraryGeneration += 1
        defineStyles(of: library)
        libraryFailed = false
        if isApplied, !keepOnlyPatternInItsEngine() {
            syncFromEngine()
        }
        resumeRandomizing()
    }

    static func engineType(_ id: EngineId) -> EngineType { id == .js ? .juggleSaver : .juggleMaster }

    static func engineId(_ type: EngineType?) -> EngineId? {
        type.map { $0 == .juggleSaver ? .js : .jm }
    }

    // Same-throws keys of the library's sites, worked out on the first search by throws
    @ObservationIgnored private var keys: [String: String] = [:]

    /// Library patterns whose name or sites contain `text`; a site also finds the same pattern written in
    /// another notation.
    public func searchLibrary(_ text: String) -> [Pattern] {
        guard let library else { return [] }
        return library.search(text) { [self] site in
            if let key = keys[site] { return key }
            let key = engine.patternKey(of: site)
            keys[site] = key
            return key
        }
    }

    /// The library's styles, which `Engine.setStyle` then finds by name.
    private func defineStyles(of library: PatternLibrary) {
        for (name, rows) in library.styles where !rows.isEmpty {
            engine.defineStyle(name, rows: rows)
        }
    }

    // MARK: Patterns

    /// Sets a pattern, its style and its engine: the one `linked` (a link's) asks for, else the fixed engine, else
    /// JuggleSaver for smooth changes, else `wanted` (a JuggleSaver library pattern's own), else the one the engine
    /// picks for the site. Style
    /// "JuggleSaver" is the older way to ask for JuggleSaver. Returns the style shown, or nil (nothing changes) if no
    /// engine juggles the site.
    private func setEnginePattern(
        name: String, site: String, style: String, engine wanted: EngineType?, hr: Double = PatternDefaults.hr,
        dr: Double = PatternDefaults.dr, linked: EngineType? = nil
    ) -> String? {
        guard engine.setPattern(name: name, site: site, hr: hr, dr: dr) else { return nil }
        let isOldJuggleSaver = style == PatternDefaults.juggleSaverStyle
        let shown = isOldJuggleSaver ? PatternDefaults.style : style
        engine.setStyle(shown)
        let smooth: EngineType? = state.smooth ? .juggleSaver : nil
        if let target = isOldJuggleSaver
            ? .juggleSaver : linked ?? Self.engineType(state.fixedEngine) ?? smooth ?? wanted
        {
            engine.setEngine(target)
        }
        return shown
    }

    static func engineType(_ param: AppState.Engine) -> EngineType? {
        switch param {
        case .picked: nil
        case .juggleMaster: .juggleMaster
        case .juggleSaver: .juggleSaver
        }
    }

    /// The engine for links: left out only when it is the one picked for the site and the fixed engine (if any), so
    /// the link opens in it either way.
    private var engineParam: AppState.Engine {
        let current = engine.engineType
        if current == engine.patternEngineType && (Self.engineType(state.fixedEngine) ?? current) == current {
            return .picked
        }
        return current == .juggleSaver ? .juggleSaver : .juggleMaster
    }

    public func validate(_ text: String) -> SiteswapValidation? {
        let site = text.trimmingCharacters(in: .whitespacesAndNewlines)
        guard !site.isEmpty else { return nil }
        return SiteswapValidation(
            juggleMaster: engine.isValidJuggleMasterPattern(site), juggleSaver: engine.isValidJuggleSaverPattern(site),
            isValid: engine.isValidPattern(site))
    }

    /// Juggles typed text if either engine accepts it, falling back to the preferred engine's style.
    @discardableResult
    public func submitSiteswap(_ text: String) -> Bool {
        let site = text.trimmingCharacters(in: .whitespacesAndNewlines)
        setRandomizing(false)
        endPreview()
        guard !site.isEmpty, let style = setEnginePattern(name: site, site: site, style: selectedStyle, engine: nil)
        else { return false }
        selectedStyle = style
        patternStyle = selectedStyle
        patternDidChange(name: site, site: site, style: style, fromLibrary: false, categoryId: "")
        recentSiteswaps.push(RecentSiteswap(site: site, style: style))
        return true
    }

    @discardableResult
    public func applyRecent(_ item: RecentSiteswap) -> Bool {
        setRandomizing(false)
        return playRecent(item)
    }

    private func playRecent(_ item: RecentSiteswap) -> Bool {
        endPreview()
        guard let style = setEnginePattern(name: item.site, site: item.site, style: item.style, engine: nil)
        else { return false }
        selectedStyle = style
        patternStyle = selectedStyle
        patternDidChange(name: item.site, site: item.site, style: style, fromLibrary: false, categoryId: "")
        if favoriteSource == nil { recentSiteswaps.push(item) }
        return true
    }

    @discardableResult
    public func applyRecent(_ item: RecentPattern) -> Bool {
        setRandomizing(false)
        return applyRecentPattern(item)
    }

    private func applyRecentPattern(_ item: RecentPattern) -> Bool {
        // saved before the library had its categories, perhaps; a favourite comes back with its objects,
        // and with the site its JuggleSaver version has for them
        let pattern = library?.findPattern(site: item.data, name: item.name, categoryId: item.categoryId)
        let category = pattern.flatMap { p in
            library?.category(id: p.categories.contains(item.categoryId) ? item.categoryId : p.categories[0])
        }
        let object = item.object.flatMap(AppState.Object.init(rawValue:))
        let objectSite =
            item.isJuggleSaver
            ? object.flatMap { ObjectName(rawValue: $0.rawValue) }.flatMap { pattern?.js?.sites[$0] } : nil
        guard
            endingPreview({
                apply(
                    name: item.name, data: objectSite ?? item.data, style: item.style,
                    engine: item.isJuggleSaver ? .juggleSaver : nil,
                    categoryId: category?.id ?? item.categoryId, hr: item.hr ?? PatternDefaults.hr,
                    dr: item.dr ?? PatternDefaults.dr, linked: pattern?.only.map(Self.engineType))
            })
        else { return false }
        if let object { setObjectType(ObjectType(rawValue: object.engineValue) ?? .default) }
        var pushed = item
        if let category {
            pushed.categoryId = category.id
            pushed.categoryName = category.label
        }
        if favoriteSource == nil { recentPatterns.push(pushed) }
        return true
    }

    private var currentFavorite: RecentPattern? {
        guard let pattern = currentLibraryPattern else { return nil }
        return recentPatterns.items.first {
            $0.isFavorite
                && ($0.data == state.pattern && $0.style == state.style
                    || library?.findPattern(site: $0.data, name: $0.name, categoryId: $0.categoryId) == pattern)
        }
    }

    public var isCurrentFavorite: Bool {
        currentLibraryPattern == nil ? isFavoriteSiteswap(state.pattern) : currentFavorite != nil
    }

    public func toggleCurrentFavorite() {
        guard !state.pattern.isEmpty else { return }
        let removing = isCurrentFavorite
        if let entry = currentFavorite {
            toggleFavorite(entry)
        } else if let pattern = currentLibraryPattern {
            var entry = RecentPattern(
                name: pattern.name, data: state.pattern, style: state.style,
                categoryId: state.categoryId, categoryName: library?.category(id: state.categoryId)?.label ?? "",
                engine: actualEngine == .juggleSaver ? "js" : nil, isFavorite: true)
            entry.hr = state.hr
            entry.dr = state.dr
            entry.object = state.object.rawValue
            recentPatterns.push(entry)
        } else {
            toggleFavoriteSiteswap(state.pattern)
        }
        showTitle(removing ? jmLocalized("quickbar.removed") : jmLocalized("quickbar.saved"))
    }

    /// Stars or unstars a recent pattern; a favourite keeps the objects chosen for the pattern being juggled.
    public func toggleFavorite(_ item: RecentPattern) {
        let isCurrent =
            item.data == state.pattern
            || (currentLibraryPattern != nil
                && library?.findPattern(site: item.data, name: item.name, categoryId: item.categoryId)
                    == currentLibraryPattern)
        let object = state.object.rawValue
        recentPatterns.toggleFavorite(item) { entry, favorite in
            if !favorite {
                entry.object = nil
            } else if isCurrent {
                entry.object = object
            }
        }
    }

    /// The library's category label for a recent pattern, or the one it was saved with.
    public func categoryLabel(of item: RecentPattern) -> String {
        let key = [item.data, item.name, item.categoryId, String(libraryGeneration)]
        if let label = recentLabels[key] { return label }
        var label = item.categoryName
        if let library,
            let pattern = library.findPattern(site: item.data, name: item.name, categoryId: item.categoryId),
            let category = library.category(
                id: pattern.categories.contains(item.categoryId) ? item.categoryId : pattern.categories[0])
        {
            label = category.label
        }
        recentLabels[key] = label
        return label
    }

    // Recent patterns' category labels, worked out once each
    @ObservationIgnored private var recentLabels: [[String]: String] = [:]

    /// Juggles a library pattern, browsed in `categoryId` (its home by default), and adds it to recents;
    /// false (and nothing changes) if no engine accepts it.
    @discardableResult
    public func apply(_ pattern: Pattern, categoryId: String? = nil) -> Bool {
        setRandomizing(false)
        var played: LibraryPlay?
        guard
            endingPreview({
                played = juggle(pattern, categoryId: categoryId)
                return played != nil
            })
        else { return false }
        pushRecent(pattern, played)
        return true
    }

    private func pushRecent(_ pattern: Pattern, _ played: LibraryPlay?) {
        guard let played else { return }
        var item = RecentPattern(
            pattern, playing: played.play, version: played.version, category: library?.category(id: played.categoryId))
        // a favourite keeps the objects it was saved with
        item.object = recentPatterns.items.first { $0.isSameEntry(as: item) }?.object
        recentPatterns.push(item)
    }

    /// The library pattern being juggled, or nil for a typed siteswap.
    public var currentLibraryPattern: Pattern? {
        guard let library, state.fromLibrary else { return nil }
        let key = [state.pattern, state.name, state.categoryId, state.style, String(libraryGeneration)]
        if let cached = currentCache, cached.key == key { return cached.pattern }
        let pattern = library.findCurrent(current)
        currentCache = (key, pattern)
        return pattern
    }

    /// Gives the pattern being juggled its library pattern's own object style.
    private func applyObjectStyle() {
        engine.setPatternObjectStyle(currentLibraryPattern?.objectStyle)
    }

    /// The pattern being juggled, as the link records it.
    private var current: PatternLibrary.CurrentPattern {
        PatternLibrary.CurrentPattern(
            name: state.name, site: state.pattern, categoryId: state.categoryId, style: state.style,
            fromLibrary: state.fromLibrary)
    }

    // The library pattern found for the state it was found for; a new library starts over
    @ObservationIgnored private var currentCache: (key: [String], pattern: Pattern?)?
    @ObservationIgnored private var libraryGeneration = 0

    /// The category the current pattern is browsed in: the link's when the pattern is in it, else its home.
    public var currentCategoryId: String? {
        guard let library, let pattern = currentLibraryPattern else { return nil }
        return library.currentCategory(of: pattern, current)
    }

    /// What the generator lists for its choices, made when they change.
    public var generated: GeneratorResult {
        if let cached = generatedCache, cached.options == generatorOptions { return cached.result }
        let result = engine.generate(generatorOptions)
        generatedCache = (generatorOptions, result)
        return result
    }

    @ObservationIgnored private var generatedCache: (options: GeneratorOptions, result: GeneratorResult)?

    /// Whether the pattern being juggled was chosen from the generator's list.
    public private(set) var isPlayingGenerated = false

    /// Where the generated pattern being juggled is in the list, which `stepPattern(by:)` then steps through.
    public var generatedIndex: Int? {
        isPlayingGenerated && !state.fromLibrary ? generated.sites.firstIndex(of: state.pattern) : nil
    }

    /// "Generator · 12 of 93" while a generated pattern is juggled.
    public var generatedPosition: String? {
        generatedIndex.map { String(format: jmLocalized("generator.position"), $0 + 1, generated.patterns.count) }
    }

    /// Juggles one of the generator's patterns in the current style, like a typed siteswap; not added to recents.
    @discardableResult
    public func playGenerated(_ site: String) -> Bool {
        setRandomizing(false)
        endPreview()
        return juggleGenerated(site, style: selectedStyle)
    }

    /// Juggles a generated pattern chosen from the list, and adds it to the recent siteswaps.
    @discardableResult
    public func chooseGenerated(_ site: String) -> Bool {
        guard playGenerated(site) else { return false }
        recentSiteswaps.push(RecentSiteswap(site: site, style: selectedStyle))
        return true
    }

    /// Juggles a generated pattern while browsing the list, in the style from before browsing; not added to
    /// recents. `cancelPreview()` returns to the pattern from before.
    public func previewGenerated(_ site: String) {
        setRandomizing(false)
        if previewOrigin == nil {
            previewOrigin = (state, objectType, selectedStyle, isPlayingGenerated)
        }
        restoreOriginObjectType()
        previewPlay = nil
        previewedPatternId = nil
        _ = juggleGenerated(site, style: previewOrigin?.style ?? selectedStyle)
    }

    /// Keeps the generated pattern being previewed, or juggles `site`; not added to recents.
    @discardableResult
    public func commitGeneratedPreview(_ site: String) -> Bool {
        if isPreviewing, isPlayingGenerated, state.pattern == site {
            endPreview()
            persist()
            return true
        }
        restoreOriginObjectType()
        return playGenerated(site)
    }

    /// Whether `site` is a starred recent siteswap.
    public func isFavoriteSiteswap(_ site: String) -> Bool {
        recentSiteswaps.items.contains { $0.site == site && $0.isFavorite }
    }

    /// Stars `site` among the recent siteswaps (adding it in the current style), or unstars it.
    public func toggleFavoriteSiteswap(_ site: String) {
        if let item = recentSiteswaps.items.first(where: { $0.site == site }) {
            recentSiteswaps.toggleFavorite(item)
        } else {
            recentSiteswaps.push(RecentSiteswap(site: site, style: selectedStyle, isFavorite: true))
        }
    }

    private func juggleGenerated(_ site: String, style: String) -> Bool {
        guard let style = setEnginePattern(name: site, site: site, style: style, engine: nil) else { return false }
        selectedStyle = style
        patternStyle = selectedStyle
        patternDidChange(name: site, site: site, style: style, fromLibrary: false, categoryId: "")
        isPlayingGenerated = true
        return true
    }

    /// Whether `stepPattern(by:)` has a category, or the generator's list, to step through.
    public var canStepPattern: Bool { currentLibraryPattern != nil || generatedIndex != nil }

    /// Juggles the pattern `step` places on in the current one's category, wrapping at either end, in the
    /// engine being used (where it juggles it) and its own style; not added to recents. A generated pattern
    /// steps through the generator's list.
    @discardableResult
    public func stepPattern(by step: Int) -> Bool {
        if let index = generatedIndex {
            let sites = generated.sites
            return playGenerated(sites[((index + step) % sites.count + sites.count) % sites.count])
        }
        guard let library, currentLibraryPattern != nil, let categoryId = currentCategoryId,
            let next = library.adjacentPattern(current, step: step)
        else { return false }
        return playStepped(next, categoryId: categoryId)
    }

    /// Juggles the first pattern of the category `step` places on from the current pattern's, in the order the
    /// menu lists them (those with patterns, wrapping); from a typed siteswap, the first or last category. Like
    /// `stepPattern(by:)`, in the engine being used and not added to recents.
    @discardableResult
    public func stepCategory(by step: Int) -> Bool {
        guard let next = library?.adjacentCategory(current, step: step) else { return false }
        return playStepped(next.pattern, categoryId: next.categoryId)
    }

    private func playStepped(_ next: Pattern, categoryId: String) -> Bool {
        let engineBefore = engine.engineType
        let version = Self.engineId(engineBefore).flatMap { next.version($0) && next.only == nil ? $0 : nil }
        setRandomizing(false)
        // the object chosen stays, with the site JuggleSaver has for it
        let object = ObjectName(rawValue: state.object.rawValue)
        let objectType = objectType
        guard endingPreview({ juggle(next, version: version, object: object, categoryId: categoryId) != nil })
        else { return false }
        setObjectType(objectType)
        if engine.engineType != engineBefore, next.only == nil, engine.canSwitchEngine {
            setEngine(engineBefore)
        }
        return true
    }

    /// Plays `version` of the current library pattern (the engine switch, the fixed engine, or a site made
    /// for the chosen object), keeping the object type and every other setting.
    private func playVersion(_ pattern: Pattern, _ version: EngineId, objectType type: ObjectType) {
        let object = ObjectName(rawValue: AppState.Object(engineValue: type.rawValue).rawValue)
        guard juggle(pattern, version: version, object: object, categoryId: currentCategoryId) != nil else { return }
        setObjectType(type)
    }

    /// Runs `change` outside of any preview; a rejected change leaves the preview as it was.
    private func endingPreview(_ change: () -> Bool) -> Bool {
        let origin = previewOrigin
        let previewed = previewedPatternId
        endPreview()
        if change() { return true }
        previewOrigin = origin
        previewedPatternId = previewed
        return false
    }

    // MARK: Preview

    /// Juggles `pattern` while browsing, without touching recents. Each preview starts from the object
    /// type chosen before browsing, which `cancelPreview()` restores along with the pattern and style.
    public func preview(_ pattern: Pattern, categoryId: String? = nil) {
        setRandomizing(false)
        if previewOrigin == nil {
            previewOrigin = (state, objectType, selectedStyle, isPlayingGenerated)
        }
        restoreOriginObjectType()
        previewPlay = juggle(pattern, categoryId: categoryId)
        previewedPatternId = previewPlay != nil ? pattern.id : nil
    }

    /// Keeps `pattern` (re-applied unless it is the one being previewed) and adds it to recents; false if no
    /// engine accepts it, in which case the preview continues.
    @discardableResult
    public func commitPreview(_ pattern: Pattern, categoryId: String? = nil) -> Bool {
        setRandomizing(false)
        if previewedPatternId == pattern.id {
            let played = previewPlay
            endPreview()
            pushRecent(pattern, played)
            persist()
            return true
        }
        restoreOriginObjectType()
        return apply(pattern, categoryId: categoryId)
    }

    /// Returns to the pattern, style and object type from before the first preview.
    public func cancelPreview() {
        guard let origin = previewOrigin else { return }
        endPreview()
        _ = setEnginePattern(
            name: origin.state.name, site: origin.state.pattern, style: origin.state.style,
            engine: nil, hr: origin.state.hr, dr: origin.state.dr, linked: Self.engineType(origin.state.engine))
        engine.objectType = origin.objectType
        objectType = origin.objectType
        selectedStyle = origin.style
        patternStyle = selectedStyle
        cameraPreset = camera == .still ? .front : nil
        state = origin.state
        applyObjectStyle()
        isPlayingGenerated = origin.generated
        syncFromEngine()
        persist()
    }

    public var isPreviewing: Bool { previewOrigin != nil }

    private func endPreview() {
        previewOrigin = nil
        previewedPatternId = nil
    }

    private func restoreOriginObjectType() {
        guard let origin = previewOrigin, objectType != origin.objectType else { return }
        objectType = origin.objectType
        engine.objectType = origin.objectType
        state.object = AppState.Object(engineValue: origin.objectType.rawValue)
    }

    /// What `juggle` played: the version, its site, style and ratios, and the category it is browsed in.
    struct LibraryPlay {
        var version: EngineId
        var play: VersionPlay
        var categoryId: String
    }

    /// A library pattern: `version` (by default the one it opens in, which follows the fixed engine) in its
    /// own engine and style, with JuggleSaver's site for `object` when it has one. A pattern that plays in one
    /// engine only stays in it whatever the fixed engine. Nil (nothing changes) if no engine juggles it.
    @discardableResult
    private func juggle(
        _ pattern: Pattern, version: EngineId? = nil, object: ObjectName? = nil, categoryId: String? = nil
    ) -> LibraryPlay? {
        let chosen = version ?? pattern.openVersion(fixed: Self.engineId(fixedEngine))
        guard let play = pattern.play(chosen, object: object) ?? pattern.play(pattern.openVersion(), object: object)
        else { return nil }
        let category = categoryId ?? pattern.categories.first ?? ""
        // a version asked for plays in its own engine, whatever the fixed engine
        guard
            apply(
                name: pattern.name, data: play.site, style: play.style, engine: Self.engineType(chosen),
                categoryId: category, hr: play.hr, dr: play.dr, linked: (pattern.only ?? version).map(Self.engineType))
        else { return nil }
        return LibraryPlay(version: chosen, play: play, categoryId: category)
    }

    private func apply(
        name: String, data: String, style: String, engine wanted: EngineType?, categoryId: String,
        hr: Double = PatternDefaults.hr, dr: Double = PatternDefaults.dr, linked: EngineType? = nil
    ) -> Bool {
        guard
            let shown = setEnginePattern(
                name: name, site: data, style: style, engine: wanted, hr: hr, dr: dr, linked: linked)
        else { return false }
        selectedStyle = shown
        patternStyle = selectedStyle
        patternDidChange(name: name, site: data, style: shown, fromLibrary: true, categoryId: categoryId)
        state.hr = hr
        state.dr = dr
        persist()
        return true
    }

    private func patternDidChange(name: String, site: String, style: String, fromLibrary: Bool, categoryId: String) {
        isPlayingGenerated = false
        if name != state.name || site != state.pattern {
            let squeezed = { (text: String) in text.filter { !$0.isWhitespace }.lowercased() }
            showTitle(squeezed(name) == squeezed(site) ? nil : name)
        }
        actualEngine = engine.engineType
        // Setting a pattern re-centers the camera
        cameraPreset = camera == .still ? .front : nil
        // JuggleSaver patterns carry their own object types
        if actualEngine == .juggleSaver {
            objectType = .default
            engine.objectType = .default
            state.object = .default
        }
        state.name = name
        state.pattern = site
        state.style = style
        state.engine = engineParam
        state.hr = PatternDefaults.hr
        state.dr = PatternDefaults.dr
        state.fromLibrary = fromLibrary
        state.categoryId = categoryId
        applyObjectStyle()
        syncFromEngine()
        persist()
    }

    // MARK: Settings

    /// The style picker's choices: the built-in styles, after the library pattern's own.
    public var styleChoices: [String] {
        Self.styles.contains(patternStyle) ? Self.styles : [patternStyle] + Self.styles
    }

    /// How the picker shows `style`: Normal is "As written" for a JuggleSaver site that places its own throws.
    public func styleTitle(_ style: String) -> String {
        let ownThrows = state.pattern.contains("@(") || state.pattern.contains(">(")
        return style == PatternDefaults.style && actualEngine == .juggleSaver && ownThrows
            ? jmLocalized("menu.styleAsWritten") : style
    }

    public func setStyle(_ style: String) {
        selectedStyle = style
        engine.setStyle(style)
        syncFromEngine()
        state.style = style
        persist()
    }

    /// Opens every pattern in `fixed` where it can (nil: each pattern's own), starting with this one.
    public func setFixedEngine(_ fixed: EngineType?) {
        state.fixedEngine =
            switch fixed {
            case nil: .picked
            case .juggleMaster: .juggleMaster
            case .juggleSaver: .juggleSaver
            }
        if let fixed, let pattern = currentLibraryPattern, pattern.only == nil,
            let version = Self.engineId(fixed), pattern.version(version)
        {
            playVersion(pattern, version, objectType: objectType)
        } else {
            if let fixed, canSwitchEngine {
                engine.setEngine(fixed)
                syncFromEngine()
            }
            state.engine = engineParam
        }
        persist()
    }

    public var fixedEngine: EngineType? { Self.engineType(state.fixedEngine) }

    /// Juggles the current pattern with `target`: its own version for that engine when the library has one,
    /// else the same site in the other engine, when both engines juggle it.
    public func setEngine(_ target: EngineType) {
        if let pattern = currentLibraryPattern, let version = Self.engineId(target), pattern.version(version),
            pattern.only == nil || pattern.only == version, engine.engineType != target
        {
            playVersion(pattern, version, objectType: objectType)
            return
        }
        engine.setEngine(target)
        syncFromEngine()
        state.engine = engineParam
        persist()
    }

    public func setRenderMode(_ mode: RenderMode) {
        renderMode = mode
        engine.setRenderMode(mode)
        state.mode = mode == .twoD ? .twoD : .threeD
        persist()
    }

    public func setAutoRotate(_ on: Bool) {
        camera = on ? .rotate : .still
    }

    // MARK: Randomize

    /// Juggles a random library pattern every `randomizeInterval` seconds, like the screensaver, until it is
    /// turned off or the user picks a pattern. Camera, speed and the other settings stay usable.
    public private(set) var isRandomizing = false
    /// Hold the selection while a QR code is on screen. Playback remains independent.
    public var holdsRandomSelection = false {
        didSet { if holdsRandomSelection != oldValue { holdRandomizer() } }
    }
    /// Seconds per Randomize pattern, within `PatternShuffler.intervalRange`.
    public var randomizeInterval = PatternShuffler.defaultInterval {
        didSet {
            guard randomizeInterval != oldValue else { return }
            state.randomizeInterval = randomizeInterval
            persist()
            if isRandomizing { startRandomizer(showingNow: false) }
        }
    }
    /// The name of the pattern just switched to, for `PatternTitle.duration`.
    public private(set) var patternTitle: String?
    @ObservationIgnored private var randomizer: Task<Void, Never>?
    @ObservationIgnored private var titleTimer: Task<Void, Never>?
    @ObservationIgnored private var shuffler: PatternShuffler?

    /// While Randomize runs, the on-screen controls hide after `controlsIdleDelay` without input (`noteInput`),
    /// and come back with the next input.
    public private(set) var controlsHidden = false
    @ObservationIgnored var controlsIdleDelay = Duration.seconds(4)
    @ObservationIgnored private var lastInput = ContinuousClock.now
    @ObservationIgnored private var idleWatch: Task<Void, Never>?

    /// Mouse, touch or keyboard input on the juggler: shows the controls again.
    public func noteInput() {
        lastInput = .now
        if controlsHidden { controlsHidden = false }
    }

    private func watchForIdle() {
        idleWatch?.cancel()
        controlsHidden = false
        guard isRandomizing else { return }
        lastInput = .now
        idleWatch = Task { [weak self] in
            while !Task.isCancelled {
                guard let since = self?.lastInput else { return }
                guard let delay = self?.controlsIdleDelay else { return }
                let due = since + delay
                if ContinuousClock.now >= due {
                    if self?.controlsHidden == false { self?.controlsHidden = true }
                    // until the next input moves `lastInput` on
                    try? await Task.sleep(for: .milliseconds(250))
                } else {
                    try? await Task.sleep(until: due)
                }
            }
        }
    }

    /// Turning it on before the library loads or the engine starts takes effect once both are ready.
    public func setRandomizing(_ on: Bool) {
        setRandomizing(on, source: nil)
    }

    public enum FavoriteSource { case patterns, siteswaps }
    public private(set) var favoriteSource: FavoriteSource?

    public func shuffleFavorites(_ source: FavoriteSource) {
        if favoriteSource == source { setRandomizing(false) } else { setRandomizing(true, source: source) }
    }

    private func setRandomizing(_ on: Bool, source: FavoriteSource?) {
        let all = on && source == nil
        if state.randomize != all {
            state.randomize = all
            persist()
        }
        guard on != isRandomizing || source != favoriteSource else { return }
        if isRandomizing { engine.setRenderMode(renderMode) }
        favoriteSource = on && library != nil ? source : nil
        randomizer?.cancel()
        randomizer = nil
        titleTimer?.cancel()
        patternTitle = nil
        isRandomizing = on && library != nil
        watchForIdle()
        if isRandomizing {
            startRandomizer(showingNow: true)
        } else {
            // the mode Randomize may have left for a pick in 2D
            engine.setRenderMode(renderMode)
        }
    }

    private func resumeRandomizing() {
        if state.randomize && isApplied { setRandomizing(true) }
    }

    /// After a hold, the current selection gets a full interval.
    private func holdRandomizer() {
        guard isRandomizing else { return }
        if isPaused || holdsRandomSelection {
            randomizer?.cancel()
            randomizer = nil
        } else {
            startRandomizer(showingNow: false)
        }
    }

    private func startRandomizer(showingNow: Bool) {
        guard isRandomizing, !holdsRandomSelection, !isPaused else { return }
        randomizer?.cancel()
        randomizer = Task { [weak self] in
            var show = showingNow
            while !Task.isCancelled {
                if show, self?.isPaused == false { self?.showRandomPattern() }
                if self?.isPaused != false { return }
                show = true
                guard let seconds = self?.randomizeInterval else { return }
                try? await Task.sleep(for: .seconds(seconds))
            }
        }
    }

    private func showTitle(_ title: String?) {
        patternTitle = title
        titleTimer?.cancel()
        guard title != nil else { return }
        titleTimer = Task { [weak self] in
            try? await Task.sleep(for: PatternTitle.duration)
            guard !Task.isCancelled else { return }
            self?.patternTitle = nil
        }
    }

    public func toggleRandomizing() {
        setRandomizing(!isRandomizing)
    }

    /// Shows a new random pattern now and keeps Randomize on (turning it on if it is off), the next pick a
    /// full `randomizeInterval` later.
    public func nextRandomPattern() {
        guard library != nil else { return }
        guard isRandomizing else {
            setRandomizing(true)
            return
        }
        showRandomPattern()
        startRandomizer(showingNow: false)
    }

    /// Applies the shuffler's next pick (skipping any the engine refuses), with its object type, engine and 2D;
    /// with a fixed engine, every pick plays in it where it can. 2D leaves `renderMode` alone.
    func showRandomPattern() {
        guard !holdsRandomSelection, let library else { return }
        if let favoriteSource {
            switch favoriteSource {
            case .patterns:
                let favorites = recentPatterns.items.filter(\.isFavorite)
                let current = currentFavorite
                if favorites.count > 1 {
                    for item in favorites.shuffled() where item != current {
                        if applyRecentPattern(item) { return }
                    }
                }
            case .siteswaps:
                let favorites = recentSiteswaps.items.filter(\.isFavorite)
                if favorites.count > 1 {
                    for item in favorites.shuffled() where item.site != state.pattern {
                        if playRecent(item) { return }
                    }
                }
            }
            setRandomizing(false)
            return
        }
        if shuffler == nil {
            shuffler = PatternShuffler(library: library)
        }
        let fixed = Self.engineId(fixedEngine)
        for _ in 0..<5 {
            guard let pick = shuffler?.next() else { return }
            let pattern = pick.pattern
            let version = fixed.map { pattern.openVersion(fixed: $0) } ?? pick.version
            var played: LibraryPlay?
            guard
                endingPreview({
                    played = juggle(
                        pattern, version: version, object: pick.object.flatMap { ObjectName(rawValue: $0.rawValue) })
                    return played != nil
                })
            else { continue }
            if fixed == nil, pick.switchEngine, engine.canSwitchEngine {
                engine.setEngine(version == .js ? .juggleMaster : .juggleSaver)
                syncFromEngine()
                state.engine = engineParam
                persist()
            }
            setObjectType(pick.object.flatMap { ObjectType(rawValue: $0.engineValue) } ?? .default)
            engine.setRenderMode(pick.twoD && engine.engineType == .juggleMaster ? .twoD : renderMode)
            showTitle(played.flatMap { pattern.title(site: $0.play.site) })
            return
        }
    }

    /// The camera turning round, or still whatever it did.
    public func toggleAutoRotate() {
        setAutoRotate(camera == .still)
    }

    /// Sets the speed, rounded to the 0.1 step and clamped. Without `commit` (slider drags) it is saved once
    /// it stops changing for `speedCommitDelay`.
    public func setSpeed(_ value: Double, commit: Bool = true) {
        let steps = 1 / Self.speedStep
        applySpeed((value * steps).rounded() / steps, commit: commit)
    }

    /// The speed as a multiple of the base speed, `AppState.defaultSpeed` (web: speed / SPEED_DEFAULT).
    public var speedMultiple: Double { speed / AppState.defaultSpeed }

    /// Sets the speed to a multiple of the base speed, to the hundredth; `commit` as for `setSpeed`.
    public func setSpeedMultiple(_ multiple: Double, commit: Bool = true) {
        applySpeed((multiple * AppState.defaultSpeed * 100).rounded() / 100, commit: commit)
    }

    /// The next speed step up (`direction` 1) or down (-1), `SpeedMultiple.steps`.
    public func stepSpeed(by direction: Int) {
        setSpeedMultiple(SpeedMultiple.step(from: speedMultiple, by: direction))
    }

    private func applySpeed(_ value: Double, commit: Bool) {
        let clamped = value.clamped(to: AppState.speedRange)
        speed = clamped
        engine.speed = Float(clamped)
        speedCommit?.cancel()
        if commit {
            state.speed = clamped
            persist()
        } else {
            speedCommit = Task { [weak self] in
                try? await Task.sleep(for: Self.speedCommitDelay)
                guard let self, !Task.isCancelled else { return }
                state.speed = speed
                persist()
            }
        }
    }

    /// Sets the object type; a JuggleSaver site made for that object (or back from one) is played too.
    public func chooseObjectType(_ type: ObjectType) {
        if let pattern = currentLibraryPattern, let js = pattern.js, !js.sites.isEmpty, actualEngine == .juggleSaver {
            let object = type.siteName.flatMap(ObjectName.init(rawValue:))
            if pattern.play(.js, object: object)?.site != state.pattern {
                playVersion(pattern, .js, objectType: type)
                return
            }
        }
        setObjectType(type)
    }

    /// The kind of object after the one shown, round the ones offered.
    public func nextObjectType() {
        let types = availableObjectTypes
        let index = types.firstIndex(of: displayedObjectType.kind) ?? -1
        chooseObjectType(types[(index + 1) % types.count])
    }

    public func setObjectType(_ type: ObjectType) {
        objectType = type
        engine.objectType = type
        state.object = AppState.Object(engineValue: type.rawValue)
        setIfChanged(\.juggledKinds, engine.objectKinds)
        persist()
    }

    /// The kinds of object offered; Default, the pattern's own objects, is a choice for a JuggleSaver site, in
    /// either engine.
    public var availableObjectTypes: [ObjectType] {
        hasOwnObjects ? [.default] + ObjectType.kinds : ObjectType.kinds
    }

    /// A JuggleMaster site has no objects of its own, so Default shows as Balls.
    public var displayedObjectType: ObjectType {
        !hasOwnObjects && objectType == .default ? .ball : objectType
    }

    private var hasOwnObjects: Bool { actualEngine == .juggleSaver || patternEngine == .juggleSaver }

    public func setPaused(_ paused: Bool) {
        engine.isPaused = paused
        isPaused = engine.isPaused
    }

    public func togglePause() {
        setPaused(!isPaused)
    }

    /// Pauses, then plays on until the pattern's next throw has been made.
    public func playToNextThrow() {
        engine.playToNextThrow()
        isPaused = engine.isPaused
    }

    /// Pauses and moves on one frame.
    public func nextFrame() {
        engine.nextFrame()
        isPaused = engine.isPaused
    }

    // MARK: Camera

    /// Rotates by a drag delta normalized to the view size; dragging stops the camera moving on its own.
    public func orbit(dx: Float, dy: Float) {
        setIfChanged(\.cameraPreset, nil)
        engine.orbit(dx: dx, dy: dy)
        syncCamera()
    }

    /// Slides the scene by a drag delta normalized to the view height; a preset centres it again.
    public func pan(dx: Float, dy: Float) {
        setIfChanged(\.cameraPreset, nil)
        engine.pan(dx: dx, dy: dy)
    }

    public func setCameraPreset(_ preset: CameraPreset) {
        cameraPreset = preset
        engine.setCameraPreset(preset)
        syncCamera()
        persist()
    }

    public var canZoomIn: Bool { zoom < Self.zoomRange.upperBound - 0.005 }
    public var canZoomOut: Bool { zoom > Self.zoomRange.lowerBound + 0.005 }

    // A step towards the framed view never passes it, so out then in comes back to it
    public func zoomIn() { zoom(by: zoom < -0.005 ? min(Self.zoomOutStep, -zoom) : Self.zoomStep) }
    public func zoomOut() { zoom(by: -(zoom > 0.005 ? min(Self.zoomStep, zoom) : Self.zoomOutStep)) }

    public func zoom(by delta: Float) {
        engine.zoom(by: delta)
        zoom = engine.zoom
    }

    public func resetZoom() {
        engine.resetZoom()
        zoom = engine.zoom
    }

    // MARK: Persistence

    /// Saves the state; while previewing, the pattern from before browsing stands in for the preview.
    public func persist() {
        var saved = state
        if let origin = previewOrigin?.state {
            saved.name = origin.name
            saved.pattern = origin.pattern
            saved.style = origin.style
            saved.fromLibrary = origin.fromLibrary
            saved.categoryId = origin.categoryId
            saved.object = origin.object
        }
        var query = saved.query
        if saved.diagramSide == .bottom && DiagramSide.platformDefault != .bottom {
            query += query.isEmpty ? "dside=bottom" : "&dside=bottom"
        }
        storage.set(query, forKey: Self.stateKey)
    }

    /// The current pattern as a sheet, with its name and site as the engine has them; read when shown.
    public var patternSheet: (name: String, site: String, sheet: PatternSheet)? {
        engine.patternSheet.map { (engine.patternName, engine.site, $0) }
    }

    /// What is being juggled, as the pattern info shows it; read when shown.
    public var patternInfo: PatternInfo {
        let pattern = currentLibraryPattern
        let engineType = engine.engineType
        let style = engine.style
        // JuggleSaver places its own throws unless a style other than Normal is chosen
        let rows =
            style != PatternDefaults.style
            ? library?.styles[style] : engineType == .juggleMaster ? PatternLibrary.normalRows : nil
        let ratios: (hr: Double, dr: Double)? =
            switch engineType {
            case .juggleMaster: pattern?.jm.map { ($0.hr, $0.dr) }
            case .juggleSaver: pattern?.js?.hr.map { ($0, PatternDefaults.dr) }
            }
        return PatternInfo(
            name: state.name.isEmpty ? engine.patternName : state.name,
            category: pattern != nil ? library?.category(id: currentCategoryId ?? "")?.label : nil,
            credits: pattern?.credits ?? [],
            engine: engineType,
            objects: engine.objectCount(of: state.pattern),
            jugglers: engine.jugglerCount,
            ratios: ratios,
            site: state.pattern,
            shownSite: engine.shownSite(of: state.pattern),
            juggledSite: engine.site,
            style: style,
            styleRows: rows.map { Array(PatternLibrary.styleBlock(style, $0).dropFirst()) } ?? [])
    }

    /// Link to the web app with the current settings, including an uncommitted speed; it opens the pattern, not
    /// Randomize.
    public var shareURL: URL {
        var current = state
        current.speed = speed
        current.randomize = false
        return current.webLink
    }
}

extension Comparable {
    fileprivate func clamped(to range: ClosedRange<Self>) -> Self {
        min(max(self, range.lowerBound), range.upperBound)
    }
}
