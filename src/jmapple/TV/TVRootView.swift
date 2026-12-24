import JugglerKit
import SwiftUI

/// What is shown over the juggler. `.watching` shows nothing and gives the remote to `RemoteInput`.
enum TVPanel: Equatable {
    case watching
    case controls
    case patterns
    case siteswap
    case generator
    case search
    case settings
    case share
    case info
    case about
    case help

    /// Panels on the leading side; the juggler renders in the space to their right.
    var isSidePanel: Bool {
        switch self {
        case .patterns, .siteswap, .generator, .settings, .share, .info, .about, .help: true
        case .watching, .controls, .search: false
        }
    }
}

struct TVRootView: View {
    @Bindable var model: JugglerModel
    @State private var panel = TVPanel.watching
    @State private var lastInteraction = Date.now
    /// The siteswap and title across the top, which a side diagram starts below.
    @State private var topOverlayHeight: CGFloat = 0
    /// What the remote's arrows just changed, shown for `toastDuration`.
    @State private var toast: TVToast?
    @State private var gamepad = GamepadInput()

    static let toastDuration: Duration = .seconds(2)

    static let panelWidth: CGFloat = 760
    static let panelGap: CGFloat = 40

    /// JM_CONTROLS_TIMEOUT (seconds) shortens it for UI tests.
    static let controlsTimeout: Duration = .seconds(
        Double(ProcessInfo.processInfo.environment["JM_CONTROLS_TIMEOUT"] ?? "") ?? 8)

    /// Remote tests edit the bar. Give each launch a fresh bar without touching the viewer's pins.
    private static let barDefaults: UserDefaults = {
        guard ProcessInfo.processInfo.environment["JM_TEST_QUICKBAR"] == "1",
            let defaults = UserDefaults(suiteName: "net.jugglemaster.JuggleMaster.quickbarTests")
        else { return .standard }
        defaults.removeObject(forKey: "jm_quickbar")
        defaults.removeObject(forKey: "jm_quickbar_known")
        return defaults
    }()

    var body: some View {
        GeometryReader { geometry in
            let reserved =
                panel.isSidePanel ? geometry.safeAreaInsets.leading + Self.panelWidth + Self.panelGap : 0
            ZStack {
                stage(reserved: reserved, safeArea: geometry.safeAreaInsets)
                remoteInput
                overlays
            }
        }
        .onPlayPauseCommand { model.togglePause() }
        .onExitCommand(perform: exitAction)
        .onAppear(perform: startGamepad)
        .onChange(of: panel) { gamepad.buttonsActive = panel == .watching || panel == .controls }
        .task(id: toast) {
            guard toast != nil else { return }
            try? await Task.sleep(for: Self.toastDuration)
            if !Task.isCancelled { toast = nil }
        }
        .task(id: lastInteraction) {
            guard panel == .controls else { return }
            try? await Task.sleep(for: Self.controlsTimeout)
            if !Task.isCancelled, panel == .controls {
                panel = .watching
            }
        }
    }

    /// The juggler beside any side panel, so a preview is never hidden behind it. The resize is not
    /// animated: every intermediate size would rebuild the render buffers.
    private func stage(reserved: CGFloat, safeArea: EdgeInsets) -> some View {
        HStack(spacing: 0) {
            Color.black.frame(width: reserved)
            JugglerView(model: model)
                .overlay(alignment: .top) {
                    VStack(spacing: 12) {
                        if model.showSiteswap {
                            SiteswapOverlay(rows: model.siteswap, fontSize: 38)
                                .accessibilityIdentifier("siteswapOverlay")
                        }
                        PatternTitle(model.patternTitle, fontSize: 38)
                    }
                    .padding(.top, safeArea.top)
                    .onGeometryChange(for: CGFloat.self) {
                        $0.size.height
                    } action: {
                        topOverlayHeight = $0
                    }
                }
                .overlay(alignment: .bottom) {
                    if model.diagramSide == .bottom {
                        DiagramStrip(model: model, scale: 2)
                            .padding(.bottom, safeArea.bottom)
                            .padding(.horizontal, max(safeArea.leading, safeArea.trailing))
                    }
                }
                .overlay(alignment: model.diagramSide == .left ? .leading : .trailing) {
                    // below the siteswap and title, and on the right below the paused indicator
                    if model.diagramSide != .bottom {
                        DiagramStrip(model: model, scale: 2)
                            .padding(
                                .top,
                                max(topOverlayHeight + 16, safeArea.top + (model.diagramSide == .right ? 100 : 0))
                            )
                            .padding(.bottom, safeArea.bottom)
                            .padding(.leading, model.diagramSide == .left ? safeArea.leading : 0)
                            .padding(.trailing, model.diagramSide == .right ? safeArea.trailing : 0)
                    }
                }
                .overlay(alignment: .bottom) {
                    ZStack {
                        if let toast {
                            TVToastView(toast: toast)
                                .transition(.opacity)
                        }
                    }
                    .padding(.bottom, safeArea.bottom + 160)
                    .animation(.easeInOut(duration: 0.4), value: toast)
                }
                .overlay(alignment: .topTrailing) {
                    if model.isPaused {
                        HStack(spacing: 16) {
                            Image(systemName: "pause.fill").font(.system(size: 36))
                            // what the remote's right does while paused
                            Label(Command.nextThrow.title, systemImage: "arrow.right")
                                .font(.callout)
                                .foregroundStyle(.white.opacity(0.75))
                        }
                        .foregroundStyle(.white)
                        .padding(16)
                        .background(overlayBackground, in: RoundedRectangle(cornerRadius: 8))
                        .padding(.top, safeArea.top)
                        .padding(.trailing, safeArea.trailing)
                        .accessibilityIdentifier("pausedIndicator")
                    }
                }
        }
        .ignoresSafeArea()
        .transaction { $0.animation = nil }
    }

    private var remoteInput: some View {
        RemoteInput(
            isActive: panel == .watching,
            onSelect: { show(.controls) },
            onLongSelect: { model.toggleAutoRotate() },
            onPlayPause: { model.togglePause() },
            onArrow: { handleArrow($0) },
            onOrbit: { dx, dy in model.orbit(dx: dx, dy: dy) }
        )
        .ignoresSafeArea()
        .accessibilityIdentifier("remote")
    }

    /// Nil while watching, so Back reaches the system and returns to the Home screen.
    private var exitAction: (() -> Void)? {
        panel == .watching ? nil : { goBack() }
    }

    private var overlays: some View {
        VStack(spacing: 0) {
            HStack(alignment: .top, spacing: 0) {
                switch panel {
                case .settings:
                    TVPanelContainer(title: jmLocalized("menu.settings")) {
                        TVSettingsPanel(model: model, onInteraction: touch) { show(.about) }
                    }
                case .share:
                    TVPanelContainer(title: jmLocalized("share.share")) {
                        TVSharePanel(model: model)
                    }
                case .info:
                    TVPanelContainer(title: jmLocalized("info.title")) {
                        TVInfoPanel(info: model.patternInfo)
                    }
                case .about:
                    TVPanelContainer(title: jmLocalized("about.about")) {
                        TVAboutPanel()
                    }
                case .help:
                    TVPanelContainer(title: jmLocalized("remote.title")) {
                        TVRemoteHelpPanel(gamepad: gamepad.gamepad)
                    }
                case .patterns:
                    TVPanelContainer(title: jmLocalized("menu.patterns")) {
                        TVPatternBrowser(
                            model: model, onSearch: { show(.search) },
                            onCommit: { panel = .watching })
                    }
                case .siteswap:
                    TVPanelContainer(title: jmLocalized("menu.tabSite")) {
                        TVSiteswapPanel(model: model, onGenerate: { show(.generator) }) { panel = .watching }
                    }
                case .generator:
                    TVPanelContainer(title: jmLocalized("generator.title")) {
                        TVGeneratorPanel(model: model) { panel = .watching }
                    }
                case .search:
                    TVPatternSearch(model: model) { panel = .watching }
                        .background(.regularMaterial, in: RoundedRectangle(cornerRadius: 24))
                case .watching, .controls:
                    EmptyView()
                }
                Spacer(minLength: 0)
            }
            .frame(maxHeight: .infinity, alignment: .top)
            .padding(.top, 24)

            if panel == .controls {
                TVControlsBar(model: model, onSelectPanel: show, onInteraction: touch)
                    .defaultAppStorage(Self.barDefaults)
                    .transition(.move(edge: .bottom).combined(with: .opacity))
            }
        }
        .animation(.easeInOut(duration: 0.2), value: panel)
    }

    private func show(_ next: TVPanel) {
        model.holdsRandomSelection = next == .share
        panel = next
        touch()
    }

    private func touch() {
        lastInteraction = .now
    }

    private func goBack() {
        switch panel {
        case .patterns:
            model.cancelPreview()
            show(.controls)
        case .search: show(.patterns)
        case .about: show(.settings)
        case .generator:
            model.cancelPreview()
            show(.siteswap)
        case .siteswap, .settings, .share, .info, .help: show(.controls)
        case .controls, .watching: panel = .watching
        }
    }

    private func startGamepad() {
        gamepad.onOrbit = { dx, dy in model.orbit(dx: dx, dy: dy) }
        gamepad.onZoom = { model.zoom(by: $0) }
        gamepad.onFront = {
            model.setCameraPreset(.front)
            model.resetZoom()
        }
        gamepad.onCategory = { step in
            guard model.stepCategory(by: step) else { return }
            touch()
            showPatternToast()
        }
        gamepad.onPause = {
            touch()
            model.togglePause()
        }
        gamepad.onCameraMotion = {
            touch()
            model.cycleCameraMotion()
            toast = TVToast(title: JugglerModel.cameraMotionTitle(model.camera), detail: jmLocalized("camera.motion"))
        }
        gamepad.onHelp = { show(.help) }
        gamepad.start()
    }

    private func showPatternToast() {
        let category = model.currentCategoryId.flatMap { model.library?.category(id: $0)?.label }
        toast = TVToast(title: model.state.name, detail: category ?? model.generatedPosition)
    }

    /// Left and right step through the category or the generator's list (from a typed siteswap, into the first or
    /// last category), up and down
    /// step the speed; each shows what it changed.
    private func handleArrow(_ type: UIPress.PressType) {
        switch type {
        case .rightArrow where model.isPaused:
            model.playToNextThrow()
        case .leftArrow, .rightArrow:
            let step = type == .rightArrow ? 1 : -1
            guard model.canStepPattern ? model.stepPattern(by: step) : model.stepCategory(by: step) else { return }
            showPatternToast()
        case .upArrow, .downArrow:
            model.stepSpeed(by: type == .upArrow ? 1 : -1)
            toast = TVToast(title: SpeedMultiple.label(model.speedMultiple), detail: jmLocalized("quickbar.speed"))
        default:
            break
        }
    }
}

/// A pattern or speed the remote just chose.
struct TVToast: Equatable {
    var id = UUID()
    var title: String
    var detail: String?
}

struct TVToastView: View {
    let toast: TVToast

    var body: some View {
        VStack(spacing: 6) {
            Text(toast.title).font(.title3.weight(.semibold)).lineLimit(1)
            if let detail = toast.detail {
                Text(detail).font(.callout).foregroundStyle(.secondary).lineLimit(1)
            }
        }
        .padding(.horizontal, 32)
        .padding(.vertical, 16)
        .background(.regularMaterial, in: RoundedRectangle(cornerRadius: 20))
        .accessibilityElement(children: .combine)
        .accessibilityIdentifier("toast")
    }
}

/// Side panel over the juggler, which stays visible on the right.
struct TVPanelContainer<Content: View>: View {
    let title: String
    @ViewBuilder var content: Content

    var body: some View {
        VStack(alignment: .leading, spacing: 24) {
            Text(title).font(.title2.bold())
            content
        }
        .padding(40)
        .frame(width: TVRootView.panelWidth, alignment: .topLeading)
        .frame(maxHeight: .infinity, alignment: .top)
        .background(.regularMaterial, in: RoundedRectangle(cornerRadius: 24))
    }
}
