import AppKit
import JugglerKit
import Observation
import ScreenSaver
import SwiftUI

/// The macOS screensaver: a random library pattern every few seconds (set in its options), rotating slowly in 3D (now
/// and then a JuggleMaster pattern in 2D), with the siteswap shown. It drives `Engine.shared` directly, so the app's saved state is left alone.
@objc(JuggleMasterSaverView)
final class JuggleMasterSaverView: ScreenSaverView {
    /// The engine is one per process; when the system shows a preview and the full screen at once, only the
    /// view that started last renders.
    private static weak var current: JuggleMasterSaverView?

    /// The full screen draws straight to the screen; the System Settings preview needs the offscreen copy.
    private let renderView: NSView
    private let siteswap = SaverSiteswap()
    private var shuffler: PatternShuffler?
    private var timer: Timer?
    private var settings = SaverSettings.load()

    override init?(frame: NSRect, isPreview: Bool) {
        renderView = isPreview ? SaverPreviewView(frame: .zero) : GLRenderView(frame: .zero)
        super.init(frame: frame, isPreview: isPreview)
        animationTimeInterval = 1
        wantsLayer = true

        let overlay = NSHostingView(
            rootView: SaverSiteswapOverlay(siteswap: siteswap, fontSize: isPreview ? 9 : 26))
        overlay.frame = bounds
        overlay.autoresizingMask = [.width, .height]
        addSubview(overlay)

        let onStart: () -> Void = { [weak self] in self?.engineDidStart() }
        let onFrame: () -> Void = { [weak self] in
            let rows = Engine.shared.siteRows
            if self?.siteswap.rows != rows { self?.siteswap.rows = rows }
        }
        if let view = renderView as? GLRenderView {
            view.onStart = onStart
            view.onFrame = onFrame
        } else if let view = renderView as? SaverPreviewView {
            view.onStart = onStart
            view.onFrame = onFrame
        }
    }

    @available(*, unavailable)
    required init?(coder: NSCoder) {
        fatalError("init(coder:) is not supported")
    }

    override func startAnimation() {
        super.startAnimation()
        Self.current?.stopRendering()
        Self.current = self
        renderView.frame = bounds
        renderView.autoresizingMask = [.width, .height]
        addSubview(renderView, positioned: .below, relativeTo: subviews.first)
        if Engine.shared.isStarted {
            engineDidStart()
        }
    }

    override func stopAnimation() {
        super.stopAnimation()
        stopRendering()
    }

    /// Rendering happens on the render view's display link.
    override func animateOneFrame() {}

    override var hasConfigureSheet: Bool { true }

    /// Kept here: the system does not always hold on to the sheet it is given.
    private var optionsWindow: NSWindow?

    override var configureSheet: NSWindow? {
        let controller = NSHostingController(
            rootView: SaverOptionsView(settings: SaverSettings.load()) { [weak self] settings in
                settings.save()
                Self.current?.adopt(settings)
                self?.closeOptions()
            })
        let window = NSWindow(contentViewController: controller)
        window.styleMask = [.titled]
        window.isReleasedWhenClosed = false
        window.setContentSize(controller.view.fittingSize)
        optionsWindow = window
        return window
    }

    private func closeOptions() {
        guard let window = optionsWindow else { return }
        if let parent = window.sheetParent {
            parent.endSheet(window)
        } else {
            window.orderOut(nil)
        }
        optionsWindow = nil
    }

    private func adopt(_ newSettings: SaverSettings) {
        let intervalChanged = newSettings.interval != settings.interval
        let stageChanged = newSettings.stage != settings.stage
        let cameraChanged = newSettings.camera != settings.camera
        settings = newSettings
        siteswap.isShown = settings.showSiteswap
        if Engine.shared.isStarted {
            Engine.shared.speed = Float(settings.speed)
            if stageChanged { Engine.shared.stage = settings.stage.pick.engineValue }
            if cameraChanged { moveCamera() }
        }
        if intervalChanged { restartTimer() }
    }

    private func stopRendering() {
        timer?.invalidate()
        timer = nil
        renderView.removeFromSuperview()
    }

    private func engineDidStart() {
        guard timer == nil, Self.current === self else { return }
        let engine = Engine.shared
        adopt(SaverSettings.load())
        if shuffler == nil, let library = try? PatternLibrary.load(from: Bundle(for: Self.self)) {
            // the library's own styles, which setStyle then finds by name
            for (name, rows) in library.styles where !rows.isEmpty {
                engine.defineStyle(name, rows: rows)
            }
            shuffler = PatternShuffler(library: library)
        }
        showNextPattern()
        startTimer()
    }

    private func startTimer() {
        timer = Timer.scheduledTimer(withTimeInterval: Double(settings.interval), repeats: true) {
            [weak self] _ in
            MainActor.assumeIsolated { self?.showNextPattern() }
        }
    }

    private func restartTimer() {
        guard timer != nil else { return }
        timer?.invalidate()
        startTimer()
    }

    private var titleTimer: Timer?

    private func showTitle(_ title: String?) {
        siteswap.title = title
        titleTimer?.invalidate()
        guard title != nil else { return }
        titleTimer = Timer.scheduledTimer(
            withTimeInterval: Double(PatternTitle.duration.components.seconds), repeats: false
        ) { [weak self] _ in
            MainActor.assumeIsolated { self?.siteswap.title = nil }
        }
    }

    /// The camera motion the pattern showing has.
    private var patternCamera: AppState.CameraMotion?

    /// Turns the camera round, or has it go on the tour chosen, which goes on through the patterns. With Random,
    /// each pattern has one of them, another than the pattern before, for as long as it shows.
    private func moveCamera() {
        var camera = settings.camera
        if camera == .random {
            camera = SaverSettings.patternCameras.filter { $0 != patternCamera }.randomElement() ?? .rotate
        }
        patternCamera = camera
        Engine.shared.cameraMotion = camera.engineValue
    }

    /// The shuffler's next pick, skipping any the engine refuses.
    private func showNextPattern() {
        let engine = Engine.shared
        for _ in 0..<5 {
            guard let pick = shuffler?.next() else { return }
            let pattern = pick.pattern
            let object = pick.object.flatMap { ObjectName(rawValue: $0.rawValue) }
            guard let play = pattern.play(pick.version, object: object),
                engine.setPattern(name: pattern.name, site: play.site, hr: play.hr, dr: play.dr)
            else { continue }
            engine.setStyle(play.style)
            engine.setEngine(pick.version == .js ? .juggleSaver : .juggleMaster)
            if pick.switchEngine, engine.canSwitchEngine {
                engine.setEngine(pick.version == .js ? .juggleMaster : .juggleSaver)
            }
            engine.objectType = pick.object.flatMap { ObjectType(rawValue: $0.engineValue) } ?? .default
            engine.setPatternObjectStyle(pattern.objectStyle)
            engine.setRenderMode(pick.twoD && engine.engineType == .juggleMaster ? .twoD : .threeD)
            moveCamera()
            engine.speed = Float(settings.speed)
            engine.stage = settings.stage.pick.engineValue
            showTitle(pattern.title(site: play.site))
            return
        }
    }
}

/// The siteswap rows the overlay shows, updated every frame.
@MainActor
@Observable
final class SaverSiteswap {
    var rows: [SiteswapDisplay] = []
    var title: String?
    var isShown = true
}

struct SaverSiteswapOverlay: View {
    let siteswap: SaverSiteswap
    let fontSize: CGFloat

    var body: some View {
        VStack {
            if siteswap.isShown {
                SiteswapOverlay(rows: siteswap.rows, fontSize: fontSize)
            }
            PatternTitle(siteswap.title, fontSize: fontSize)
            Spacer()
        }
        .padding(.top, fontSize)
        .allowsHitTesting(false)
    }
}

/// What the options sheet sets, kept in the screensaver's own defaults.
struct SaverSettings: Equatable {
    /// One of the app's stages, or a different one picked for every pattern.
    enum Stage: String, CaseIterable {
        case plain, studio, night, hall, theatre, park, random

        var title: String {
            switch self {
            case .plain: jmLocalized("menu.stagePlain")
            case .studio: jmLocalized("menu.stageStudio")
            case .night: jmLocalized("menu.stageNight")
            case .hall: jmLocalized("menu.stageHall")
            case .theatre: jmLocalized("menu.stageTheatre")
            case .park: jmLocalized("menu.stagePark")
            case .random: jmLocalized("saver.stageRandom")
            }
        }

        /// The stage to show the next pattern on.
        var pick: AppState.Stage {
            switch self {
            case .plain: .plain
            case .studio: .studio
            case .night: .night
            case .hall: .hall
            case .theatre: .theatre
            case .park: .park
            case .random: AppState.Stage.allCases.randomElement() ?? .plain
            }
        }
    }

    /// How the camera moves: the app's camera motions but still, Random being one of the others for each pattern.
    static let cameras = AppState.CameraMotion.allCases.filter { $0 != .still }
    static let patternCameras = cameras.filter { $0 != .random }

    var interval = PatternShuffler.defaultInterval
    var showSiteswap = true
    var speed = AppState.defaultSpeed
    var stage = Stage.plain
    var camera = AppState.CameraMotion.random

    private static var defaults: ScreenSaverDefaults? {
        ScreenSaverDefaults(forModuleWithName: Bundle(for: JuggleMasterSaverView.self).bundleIdentifier ?? "")
    }

    static func load() -> SaverSettings {
        var settings = SaverSettings()
        guard let defaults else { return settings }
        let interval = defaults.integer(forKey: "interval")
        if PatternShuffler.intervalRange.contains(interval) { settings.interval = interval }
        if defaults.object(forKey: "siteswap") != nil { settings.showSiteswap = defaults.bool(forKey: "siteswap") }
        let speed = defaults.double(forKey: "speed")
        if AppState.speedRange.contains(speed) { settings.speed = speed }
        if let stage = defaults.string(forKey: "stage").flatMap(Stage.init(rawValue:)) { settings.stage = stage }
        if let camera = defaults.string(forKey: "camera").flatMap(AppState.CameraMotion.init(rawValue:)),
            camera != .still
        {
            settings.camera = camera
        }
        return settings
    }

    func save() {
        guard let defaults = Self.defaults else { return }
        defaults.set(interval, forKey: "interval")
        defaults.set(showSiteswap, forKey: "siteswap")
        defaults.set(speed, forKey: "speed")
        defaults.set(stage.rawValue, forKey: "stage")
        defaults.set(camera.rawValue, forKey: "camera")
        defaults.synchronize()
    }
}

/// The options sheet: how long each pattern stays, the speed, the stage, the camera and the siteswap.
struct SaverOptionsView: View {
    @State var settings: SaverSettings
    let onDone: (SaverSettings) -> Void

    var body: some View {
        VStack(alignment: .trailing, spacing: 16) {
            Grid(alignment: .leading, verticalSpacing: 12) {
                GridRow {
                    Text(jmLocalized("saver.interval"))
                    Slider(
                        value: Binding(
                            get: { Double(settings.interval) }, set: { settings.interval = Int($0.rounded()) }),
                        in: Double(
                            PatternShuffler.intervalRange.lowerBound)...Double(
                                PatternShuffler.intervalRange.upperBound),
                        step: Double(PatternShuffler.intervalStep)
                    )
                    .frame(width: 200)
                    Text("\(settings.interval) s")
                        .monospacedDigit()
                        .frame(width: 40, alignment: .trailing)
                }
                GridRow {
                    Text(jmLocalized("menu.speed"))
                    Slider(
                        value: Binding(
                            get: { settings.speed / AppState.defaultSpeed },
                            set: { settings.speed = ($0 * AppState.defaultSpeed * 100).rounded() / 100 }),
                        in: SpeedMultiple.sliderRange, step: SpeedMultiple.sliderStep
                    )
                    .frame(width: 200)
                    Text(SpeedMultiple.label(settings.speed / AppState.defaultSpeed))
                        .monospacedDigit()
                        .frame(width: 40, alignment: .trailing)
                }
                GridRow {
                    Text(jmLocalized("menu.stage"))
                    Picker("", selection: $settings.stage) {
                        ForEach(SaverSettings.Stage.allCases, id: \.self) { Text($0.title).tag($0) }
                    }
                    .labelsHidden()
                    .pickerStyle(.segmented)
                    .fixedSize()
                    .gridCellColumns(2)
                }
                GridRow {
                    Text(jmLocalized("saver.camera"))
                    Picker("", selection: $settings.camera) {
                        ForEach(SaverSettings.cameras, id: \.self) { Text(JugglerModel.cameraMotionTitle($0)).tag($0) }
                    }
                    .labelsHidden()
                    .pickerStyle(.segmented)
                    .fixedSize()
                    .gridCellColumns(2)
                }
                GridRow {
                    Text(jmLocalized("menu.showSiteswap"))
                    Toggle("", isOn: $settings.showSiteswap)
                        .labelsHidden()
                        .toggleStyle(.switch)
                }
            }
            Button(jmLocalized("menu.close")) { onDone(settings) }
                .keyboardShortcut(.defaultAction)
        }
        .padding(20)
    }
}
