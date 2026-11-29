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

    public var before: Substring { site.prefix(range.lowerBound) }
    public var active: Substring { site.dropFirst(range.lowerBound).prefix(range.count) }
    public var after: Substring { site.dropFirst(range.upperBound) }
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
    public static let zoomStep: Float = 0.05
    public static let zoomRange: ClosedRange<Float> = 0.01...0.9

    /// Engine the siteswap tab prefers; the actual engine may differ when a pattern only suits the other.
    public private(set) var preferredEngine = EngineType.juggleMaster
    public private(set) var actualEngine = EngineType.juggleMaster
    /// JuggleMaster style chosen in the style picker.
    public private(set) var selectedStyle = PatternDefaults.style
    public private(set) var renderMode = RenderMode.threeD
    public private(set) var objectType = ObjectType.default
    public private(set) var speed = AppState.defaultSpeed
    public private(set) var autoRotate = false
    public private(set) var isPaused = false
    public private(set) var zoom: Float = 0
    /// One row, or one per juggler for passing patterns written per juggler (`4.5p 3 3`).
    public private(set) var siteswap = [SiteswapDisplay]()
    /// The last camera preset chosen, nil once the camera was orbited.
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

    /// The next diagram colouring (Apple TV settings).
    public func cycleDiagramColoring() {
        let all = DiagramColoring.allCases
        diagramColoring = all[((all.firstIndex(of: diagramColoring) ?? 0) + 1) % all.count]
    }

    /// The next diagram choice (Apple TV settings).
    public func cycleDiagramMode() {
        let index = Self.diagramModes.firstIndex(of: diagramMode) ?? 0
        diagramMode = Self.diagramModes[(index + 1) % Self.diagramModes.count]
    }
    /// Where the animation is on the diagram's clock; read every frame while the diagram is drawn.
    public var diagramTime: Double { engine.diagramTime }
    /// The diagram throw the animation pauses at, on the diagram's clock (past the period until the clock wraps
    /// to it).
    public private(set) var diagramPauseTarget: Double?
    @ObservationIgnored private var lastDiagramTime = 0.0

    /// A tap on the diagram: resumes when paused, otherwise pauses when the throw made at `time` comes round.
    public func tapDiagram(throwAt time: Double?) {
        if isPaused {
            diagramPauseTarget = nil
            setPaused(false)
            return
        }
        guard let time, let period = diagram?.period else { return }
        let now = engine.diagramTime
        diagramPauseTarget = time < now ? time + ((now - time) / period).rounded(.up) * period : time
        lastDiagramTime = now
    }

    private func checkDiagramPause() {
        guard var target = diagramPauseTarget, let period = diagram?.period else { return }
        let now = engine.diagramTime
        if now < lastDiagramTime { target -= period }
        lastDiagramTime = now
        if now >= target {
            diagramPauseTarget = nil
            setPaused(true)
        } else {
            setIfChanged(\.diagramPauseTarget, target)
        }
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

    /// The camera presets offered for the current pattern.
    public var cameraPresets: [CameraPreset] { CameraPreset.displayOrder(jugglers: jugglerCount) }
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
    /// Whether several jugglers get different body colours.
    public var colorJugglers = true {
        didSet {
            guard colorJugglers != oldValue else { return }
            state.colorJugglers = colorJugglers
            engine.colorsJugglers = colorJugglers
            persist()
        }
    }

    /// What a share link or the next launch restores.
    public private(set) var state: AppState
    public private(set) var library: PatternLibrary?
    public private(set) var libraryFailed = false

    public let recentSiteswaps: RecentStore<RecentSiteswap>
    public let recentPatterns: RecentStore<RecentPattern>

    @ObservationIgnored private let storage: any KeyValueStore
    @ObservationIgnored private let engine = Engine.shared
    @ObservationIgnored private var isApplied = false
    @ObservationIgnored private var previewOrigin: (state: AppState, objectType: ObjectType, style: String)?
    @ObservationIgnored private var previewedPatternId: Pattern.ID?
    @ObservationIgnored private var speedCommit: Task<Void, Never>?

    /// Query string of the last state; `-jm_last_state <query>` on the command line overrides it.
    static let stateKey = "jm_last_state"

    /// `initialState` (e.g. from a deep link) wins over the state saved by the previous launch.
    public init(initialState: AppState? = nil, storage: any KeyValueStore = UserDefaults.standard) {
        self.storage = storage
        recentSiteswaps = .siteswaps(storage: storage)
        recentPatterns = .patterns(storage: storage)
        let saved = storage.string(forKey: Self.stateKey).map { AppState(query: $0) }
        state = initialState ?? saved ?? AppState()
        adoptSettings(of: state)
    }

    private func adoptSettings(of state: AppState) {
        let style = state.style
        preferredEngine = style == PatternDefaults.juggleSaverStyle ? .juggleSaver : .juggleMaster
        selectedStyle = Self.styles.contains(style) ? style : PatternDefaults.style
        renderMode = state.mode == .twoD ? .twoD : .threeD
        objectType = ObjectType(rawValue: state.object.engineValue) ?? .default
        speed = state.speed
        autoRotate = state.autoRotate
        showSiteswap = state.showSiteswap
        colorJugglers = state.colorJugglers
        feedWidth = state.feedWidth
        randomizeInterval = state.randomizeInterval
        diagramMode = state.diagram
        diagramColoring = state.diagramColoring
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
        state = newState
        adoptSettings(of: newState)
        if isApplied {
            applyToEngine()
            persist()
            resumeRandomizing()
        }
    }

    private func applyToEngine() {
        cameraPreset = .front
        engine.objectType = objectType
        engine.colorsJugglers = colorJugglers
        engine.feedWidth = feedWidth
        if !engine.setPattern(name: state.name, site: state.pattern) {
            let defaults = AppState()
            state.pattern = defaults.pattern
            state.name = defaults.name
            state.style = defaults.style
            state.fromLibrary = false
            state.categoryId = ""
            preferredEngine = .juggleMaster
            selectedStyle = defaults.style
            engine.setPattern(name: state.name, site: state.pattern)
            persist()
        }
        engine.setStyle(state.style)
        engine.setRenderMode(renderMode)
        engine.autoRotate = autoRotate
        engine.speed = Float(speed)
        syncFromEngine()
    }

    /// Polls what changes while animating; publishes only on change.
    public func frameDidRender() {
        setIfChanged(\.siteswap, engine.siteRows)
        setIfChanged(\.zoom, engine.zoom)
        checkDiagramPause()
    }

    private func syncFromEngine() {
        setIfChanged(\.actualEngine, engine.engineType)
        setIfChanged(\.jugglerCount, engine.jugglerCount)
        setIfChanged(\.diagram, engine.diagram)
        setIfChanged(\.diagramPauseTarget, nil)
        setIfChanged(\.isFeed, engine.isFeed)
        setIfChanged(\.autoRotate, engine.autoRotate)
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
            self.library = library
            resumeRandomizing()
        case .failure: libraryFailed = true
        }
    }

    public func setLibrary(_ library: PatternLibrary) {
        self.library = library
        libraryFailed = false
        resumeRandomizing()
    }

    // MARK: Patterns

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
        guard !site.isEmpty, engine.setPattern(name: site, site: site) else { return false }
        let style = preferredEngine == .juggleSaver ? PatternDefaults.juggleSaverStyle : selectedStyle
        engine.setStyle(style)
        patternDidChange(name: site, site: site, style: style, fromLibrary: false, categoryId: "")
        recentSiteswaps.push(RecentSiteswap(site: site, style: style))
        return true
    }

    @discardableResult
    public func applyRecent(_ item: RecentSiteswap) -> Bool {
        setRandomizing(false)
        endPreview()
        guard engine.setPattern(name: item.site, site: item.site) else { return false }
        engine.setStyle(item.style)
        if item.style == PatternDefaults.juggleSaverStyle {
            preferredEngine = .juggleSaver
        } else {
            if Self.styles.contains(item.style) { selectedStyle = item.style }
            preferredEngine = .juggleMaster
        }
        patternDidChange(name: item.site, site: item.site, style: item.style, fromLibrary: false, categoryId: "")
        recentSiteswaps.push(item)
        return true
    }

    @discardableResult
    public func applyRecent(_ item: RecentPattern) -> Bool {
        setRandomizing(false)
        return applyRecentPattern(item)
    }

    private func applyRecentPattern(_ item: RecentPattern) -> Bool {
        guard endingPreview({ apply(name: item.name, data: item.data, style: item.style, categoryId: item.categoryId) })
        else { return false }
        recentPatterns.push(item)
        return true
    }

    /// Juggles a library pattern and adds it to recents; false (and nothing changes) if no engine accepts it.
    @discardableResult
    public func apply(_ pattern: Pattern) -> Bool {
        setRandomizing(false)
        guard
            endingPreview({
                apply(
                    name: pattern.name, data: pattern.data, style: pattern.effectiveStyle,
                    categoryId: pattern.categoryId)
            })
        else { return false }
        recentPatterns.push(RecentPattern(pattern))
        return true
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
    public func preview(_ pattern: Pattern) {
        setRandomizing(false)
        if previewOrigin == nil {
            previewOrigin = (state, objectType, selectedStyle)
        }
        restoreOriginObjectType()
        let accepted = apply(
            name: pattern.name, data: pattern.data, style: pattern.effectiveStyle, categoryId: pattern.categoryId)
        previewedPatternId = accepted ? pattern.id : nil
    }

    /// Keeps `pattern` (re-applied unless it is the one being previewed) and adds it to recents; false if no
    /// engine accepts it, in which case the preview continues.
    @discardableResult
    public func commitPreview(_ pattern: Pattern) -> Bool {
        setRandomizing(false)
        if previewedPatternId == pattern.id {
            endPreview()
            recentPatterns.push(RecentPattern(pattern))
            persist()
            return true
        }
        restoreOriginObjectType()
        return apply(pattern)
    }

    /// Returns to the pattern, style and object type from before the first preview.
    public func cancelPreview() {
        guard let origin = previewOrigin else { return }
        endPreview()
        engine.setPattern(name: origin.state.name, site: origin.state.pattern)
        engine.setStyle(origin.state.style)
        engine.objectType = origin.objectType
        objectType = origin.objectType
        selectedStyle = origin.style
        cameraPreset = .front
        state = origin.state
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

    private func apply(name: String, data: String, style: String, categoryId: String) -> Bool {
        // setPattern re-selects the engine per pattern, so the style must follow it
        guard engine.setPattern(name: name, site: data) else { return false }
        engine.setStyle(style)
        // Library styles outside the picker's list (e.g. "Tennis") render as Normal in the engine
        if Self.styles.contains(style) {
            selectedStyle = style
        }
        patternDidChange(name: name, site: data, style: style, fromLibrary: true, categoryId: categoryId)
        return true
    }

    private func patternDidChange(name: String, site: String, style: String, fromLibrary: Bool, categoryId: String) {
        actualEngine = engine.engineType
        // Setting a pattern re-centers the camera
        cameraPreset = .front
        // JuggleSaver patterns carry their own object types
        if actualEngine == .juggleSaver {
            objectType = .default
            engine.objectType = .default
            state.object = .default
        }
        state.name = name
        state.pattern = site
        state.style = style
        state.fromLibrary = fromLibrary
        state.categoryId = categoryId
        syncFromEngine()
        persist()
    }

    // MARK: Settings

    public var isStyleEnabled: Bool { actualEngine == .juggleMaster }
    public var engineMismatch: Bool { preferredEngine != actualEngine }

    public func setStyle(_ style: String) {
        selectedStyle = style
        engine.setStyle(style)
        syncFromEngine()
        state.style = style
        persist()
    }

    public func setPreferredEngine(_ target: EngineType) {
        let style = target == .juggleSaver ? PatternDefaults.juggleSaverStyle : selectedStyle
        engine.setStyle(style)
        preferredEngine = target
        syncFromEngine()
        state.style = style
        persist()
    }

    public func setRenderMode(_ mode: RenderMode) {
        renderMode = mode
        engine.setRenderMode(mode)
        state.mode = mode == .twoD ? .twoD : .threeD
        persist()
    }

    public func setAutoRotate(_ on: Bool) {
        engine.autoRotate = on
        autoRotate = engine.autoRotate
        state.autoRotate = autoRotate
        persist()
    }

    // MARK: Randomize

    /// Juggles a random library pattern every `randomizeInterval` seconds, like the screensaver, until it is
    /// turned off or the user picks a pattern. Camera, speed and the other settings stay usable.
    public private(set) var isRandomizing = false
    /// Seconds per Randomize pattern, within `PatternShuffler.intervalRange`.
    public var randomizeInterval = PatternShuffler.defaultInterval {
        didSet {
            guard randomizeInterval != oldValue else { return }
            state.randomizeInterval = randomizeInterval
            persist()
            if isRandomizing { startRandomizer(showingNow: false) }
        }
    }
    /// The name of the pattern Randomize just picked, for `PatternTitle.duration`.
    public private(set) var randomTitle: String?
    @ObservationIgnored private var randomizer: Task<Void, Never>?
    @ObservationIgnored private var titleTimer: Task<Void, Never>?
    @ObservationIgnored private var shuffler: PatternShuffler?

    /// Turning it on before the library loads or the engine starts takes effect once both are ready.
    public func setRandomizing(_ on: Bool) {
        if state.randomize != on {
            state.randomize = on
            persist()
        }
        guard on != isRandomizing else { return }
        randomizer?.cancel()
        randomizer = nil
        titleTimer?.cancel()
        randomTitle = nil
        isRandomizing = on && library != nil
        if isRandomizing { startRandomizer(showingNow: true) }
    }

    private func resumeRandomizing() {
        if state.randomize && isApplied { setRandomizing(true) }
    }

    private func startRandomizer(showingNow: Bool) {
        randomizer?.cancel()
        randomizer = Task { [weak self] in
            var show = showingNow
            while !Task.isCancelled {
                if show { self?.showRandomPattern() }
                show = true
                guard let seconds = self?.randomizeInterval else { return }
                try? await Task.sleep(for: .seconds(seconds))
            }
        }
    }

    private func showTitle(_ title: String?) {
        randomTitle = title
        titleTimer?.cancel()
        guard title != nil else { return }
        titleTimer = Task { [weak self] in
            try? await Task.sleep(for: PatternTitle.duration)
            guard !Task.isCancelled else { return }
            self?.randomTitle = nil
        }
    }

    public func toggleRandomizing() {
        setRandomizing(!isRandomizing)
    }

    /// Applies the shuffler's next pick (skipping any the engine refuses), with its object type.
    func showRandomPattern() {
        guard let library else { return }
        if shuffler == nil {
            let engine = engine
            shuffler = PatternShuffler(
                patterns: library.patterns, objectCount: { engine.objectCount(of: $0.data) },
                jugglerCount: { engine.jugglerCount(of: $0.data) })
        }
        for _ in 0..<5 {
            guard let pick = shuffler?.next() else { return }
            let pattern = pick.pattern
            guard
                endingPreview({
                    apply(
                        name: pattern.name, data: pattern.data, style: pattern.effectiveStyle,
                        categoryId: pattern.categoryId)
                })
            else { continue }
            if let object = pick.object {
                setObjectType(ObjectType(rawValue: object.engineValue) ?? .default)
            }
            showTitle(pattern.title)
            return
        }
    }

    public func toggleAutoRotate() {
        setAutoRotate(!engine.autoRotate)
    }

    /// Sets the speed, rounded to the 0.1 step and clamped. Without `commit` (slider drags) it is saved once
    /// it stops changing for `speedCommitDelay`.
    public func setSpeed(_ value: Double, commit: Bool = true) {
        let steps = 1 / Self.speedStep
        let clamped = ((value * steps).rounded() / steps).clamped(to: AppState.speedRange)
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

    public func setObjectType(_ type: ObjectType) {
        objectType = type
        engine.objectType = type
        state.object = AppState.Object(engineValue: type.rawValue)
        persist()
    }

    /// Object types offered for the actual engine; Default only exists for JuggleSaver patterns.
    public var availableObjectTypes: [ObjectType] {
        let types: [ObjectType] = [.ball, .club, .ring, .fish]
        return actualEngine == .juggleSaver ? [.default] + types : types
    }

    /// JuggleMaster has no pattern default, so Default shows as Balls.
    public var displayedObjectType: ObjectType {
        actualEngine == .juggleMaster && objectType == .default ? .ball : objectType
    }

    public func setPaused(_ paused: Bool) {
        engine.isPaused = paused
        isPaused = engine.isPaused
    }

    public func togglePause() {
        setPaused(!isPaused)
    }

    // MARK: Camera

    /// Rotates by a drag delta normalized to the view size; dragging stops auto-rotation.
    public func orbit(dx: Float, dy: Float) {
        setIfChanged(\.cameraPreset, nil)
        if autoRotate {
            setAutoRotate(false)
        }
        engine.orbit(dx: dx, dy: dy)
    }

    public func setCameraPreset(_ preset: CameraPreset) {
        cameraPreset = preset
        engine.setCameraPreset(preset)
        autoRotate = engine.autoRotate
        state.autoRotate = autoRotate
        persist()
    }

    public var canZoomIn: Bool { zoom < Self.zoomRange.upperBound - 0.005 }
    public var canZoomOut: Bool { zoom > Self.zoomRange.lowerBound + 0.005 }

    public func zoomIn() { zoom(by: Self.zoomStep) }
    public func zoomOut() { zoom(by: -Self.zoomStep) }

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
        storage.set(saved.query, forKey: Self.stateKey)
    }

    /// Link to the web app with the current settings, including an uncommitted speed.
    public var shareURL: URL {
        var current = state
        current.speed = speed
        return current.webLink
    }
}

extension Comparable {
    fileprivate func clamped(to range: ClosedRange<Self>) -> Self {
        min(max(self, range.lowerBound), range.upperBound)
    }
}
