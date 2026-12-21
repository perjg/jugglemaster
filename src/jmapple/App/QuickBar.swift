import JugglerKit
import SwiftUI

#if os(iOS)
import GameController
#endif

/// The controls along the bottom of the juggler, the rest of them under More, each with its shortcut in its
/// tooltip (web: QuickBar.tsx). Which are in the bar is kept on the device; pinned controls that do not fit the
/// width go under More too.
struct QuickBar: View {
    let model: JugglerModel
    let panels: AppPanels

    @AppStorage("jm_quickbar") private var saved = QuickControl.saved(QuickControl.defaultPinned)
    @AppStorage("jm_quickbar_known") private var known: String?
    @AppStorage("jm_help_hint") private var hintSeen = false
    @State private var shownPanel: QuickControl?
    @State private var isMoreShown = false
    @State private var isEditing = false
    @AppStorage("jm_diagram_advance_hint") private var diagramHintSeen = false
    @State private var diagramHint = false
    @State private var isHintShown = false
    @State private var width = CGFloat.infinity
    #if os(iOS)
    @Environment(\.horizontalSizeClass) private var horizontalSizeClass
    #endif

    static let buttonSize: CGFloat = 32
    static let speedWidth: CGFloat = 52
    static let spacing: CGFloat = 2
    static let padding: CGFloat = 3

    private var pinned: [QuickControl] { QuickControl.pinned(from: saved, known: known) }

    /// The pinned controls that fit beside More, in order.
    private var shown: [QuickControl] {
        var room = width - 2 * Self.padding - Self.buttonSize
        var fitting: [QuickControl] = []
        for control in pinned {
            room -= Self.width(of: control) + Self.spacing
            guard room >= 0 else { break }
            fitting.append(control)
        }
        return fitting
    }

    private static func width(of control: QuickControl) -> CGFloat {
        switch control {
        case .category, .pattern: 2 * buttonSize
        case .speed: speedWidth
        default: buttonSize
        }
    }

    private var pausedDiagram: Bool {
        model.isPaused && model.diagramMode != nil && model.diagram != nil && !panels.isMenuOpen
    }

    var body: some View {
        VStack(spacing: 4) {
            if diagramHint || (isHintShown && !pausedDiagram) {
                Text(diagramHint ? jmLocalized("quickbar.diagramHint") : jmLocalized("quickbar.helpHint"))
                    .font(.caption)
                    .foregroundStyle(.white)
                    .padding(.horizontal, 8)
                    .padding(.vertical, 2)
                    .background(overlayBackground, in: RoundedRectangle(cornerRadius: 4))
                    .transition(.opacity)
            }
            if model.isPaused { pausedStrip }
            HStack(spacing: Self.spacing) {
                ForEach(shown) { control($0) }
                moreButton
            }
            .padding(Self.padding)
            .background(overlayBackground, in: RoundedRectangle(cornerRadius: 4))
            .accessibilityElement(children: .contain)
            .accessibilityIdentifier("quickBar")
        }
        // the width given, not the bar's: the controls that fit are worked out from it
        .frame(minWidth: 0, maxWidth: .infinity)
        .onGeometryChange(for: CGFloat.self) {
            $0.size.width
        } action: {
            width = $0
        }
        .animation(.easeInOut(duration: 0.6), value: isHintShown)
        .task { await showHintOnce() }
        .task(id: pausedDiagram) {
            diagramHint = pausedDiagram && !diagramHintSeen
            if diagramHint { diagramHintSeen = true }
        }
    }

    /// Where the shortcuts are, said once on a device with a keyboard.
    private func showHintOnce() async {
        #if os(iOS)
        guard GCKeyboard.coalesced != nil else { return }
        #endif
        guard !hintSeen else { return }
        hintSeen = true
        isHintShown = true
        try? await Task.sleep(for: .seconds(8))
        isHintShown = false
    }

    // MARK: Paused

    /// Shown while paused, however it was paused: play on, or step to the next throw or frame (web: QuickBar.tsx).
    private var pausedStrip: some View {
        HStack(spacing: Self.spacing) {
            Text(jmLocalized("quickbar.paused"))
                .font(.caption)
                .foregroundStyle(.white.opacity(0.7))
                .padding(.horizontal, 6)
            stepButton(.pause, "play.fill", label: jmLocalized("control.play"), id: "pausedPlay")
            stepButton(.nextThrow, "forward.end.fill")
            stepButton(.nextFrame, "forward.frame.fill")
        }
        .padding(Self.padding)
        .background(overlayBackground, in: RoundedRectangle(cornerRadius: 4))
        .accessibilityIdentifier("pausedStrip")
    }

    /// Names beside the icons where there is room.
    private var showsStepNames: Bool {
        #if os(iOS)
        horizontalSizeClass == .regular
        #else
        true
        #endif
    }

    private func stepButton(_ command: Command, _ symbol: String, label: String? = nil, id: String? = nil)
        -> some View
    {
        let title = label ?? command.title
        return Button {
            model.noteInput()
            perform(command)
        } label: {
            HStack(spacing: 4) {
                Image(systemName: symbol).font(.system(size: 13))
                if showsStepNames { Text(title).font(.caption) }
            }
            .padding(.horizontal, 6)
            .frame(minWidth: Self.buttonSize, minHeight: Self.buttonSize)
            .contentShape(Rectangle())
        }
        .buttonStyle(.plain)
        .foregroundStyle(.white)
        .accessibilityLabel(title)
        .accessibilityIdentifier(id ?? command.rawValue)
        .help("\(title) (\(command.keyLabel))")
        #if os(iOS)
        .hoverEffect()
        #endif
    }

    // MARK: Controls

    @ViewBuilder private func control(_ control: QuickControl) -> some View {
        switch control {
        case .speed:
            panelButton(.speed, tooltip: "\(control.title) \(SpeedMultiple.label(model.speedMultiple))") {
                Text(SpeedMultiple.label(model.speedMultiple))
                    .font(.system(size: 12, design: .monospaced))
                    .frame(width: Self.speedWidth, height: Self.buttonSize)
            }
        case .objects:
            panelButton(.objects, tooltip: "\(control.title) (\(Command.nextObject.keyLabel))") {
                ObjectIcon(model.displayedObjectType)
                    .font(.system(size: 10))
                    .lineLimit(1)
                    .minimumScaleFactor(0.4)
                    .frame(width: 20, height: 20)
                    .frame(width: Self.buttonSize, height: Self.buttonSize)
            }
        case .scene:
            panelButton(.scene, tooltip: control.title) {
                Image(systemName: "theatermasks")
                    .font(.system(size: 16))
                    .frame(width: Self.buttonSize, height: Self.buttonSize)
            }
        case .view:
            panelButton(.view, tooltip: control.title) {
                Image(systemName: "video")
                    .font(.system(size: 16))
                    .frame(width: Self.buttonSize, height: Self.buttonSize)
            }
        case .mode: modeButton
        case .engine: engineButton
        case .trails: trailsButton
        case .settings: settingsButton
        default:
            HStack(spacing: 0) {
                ForEach(Self.commands(of: control)) { commandButton($0) }
            }
        }
    }

    /// The buttons of a control that is not a panel.
    private static func commands(of control: QuickControl) -> [Command] {
        switch control {
        case .category: [.previousCategory, .nextCategory]
        case .pattern: [.previousPattern, .nextPattern]
        case .info: [.info]
        case .share: [.share]
        case .favorite: [.favorite]
        case .randomize: [.randomize]
        case .pause: [.pause]
        case .diagram: [.nextDiagram]
        case .siteswap: [.siteswapOverlay]
        case .fullScreen: [.fullScreen]
        case .help: [.help]
        case .speed, .objects, .scene, .view, .mode, .engine, .trails, .settings: []
        }
    }

    @ViewBuilder private func commandButton(_ command: Command) -> some View {
        switch command {
        case .previousCategory: button(command, "chevron.left.2")
        case .nextCategory: button(command, "chevron.right.2")
        case .previousPattern: button(command, "chevron.left", enabled: model.canStepPattern)
        case .nextPattern: button(command, "chevron.right", enabled: model.canStepPattern)
        case .info: button(command, "info.circle", id: "patternInfoButton")
        case .share: button(command, "square.and.arrow.up")
        case .favorite:
            button(command, model.isCurrentFavorite ? "star.fill" : "star", on: model.isCurrentFavorite)
        case .randomize:
            // an on/off toggle, unlike the command, which always picks again
            button(
                command, model.isRandomizing ? "shuffle.circle.fill" : "shuffle", on: model.isRandomizing,
                enabled: model.library != nil, label: QuickControl.randomize.title
            ) {
                model.noteInput()
                model.toggleRandomizing()
            }
        case .pause: button(command, model.isPaused ? "play.fill" : "pause.fill", on: model.isPaused)
        case .nextDiagram: button(command, "chart.bar.xaxis", on: model.diagramMode != nil)
        case .siteswapOverlay: button(command, "keyboard", on: model.showSiteswap)
        case .fullScreen: button(command, "arrow.up.left.and.arrow.down.right")
        case .help: button(command, "questionmark.circle")
        default: EmptyView()
        }
    }

    private var settingsButton: some View {
        Button {
            model.noteInput()
            afterClosingMore { panels.openMenu(on: .settings) }
        } label: {
            Image(systemName: "gearshape")
                .font(.system(size: 16))
                .frame(width: Self.buttonSize, height: Self.buttonSize)
                .contentShape(Rectangle())
        }
        .buttonStyle(.plain)
        .foregroundStyle(.white)
        .accessibilityLabel(QuickControl.settings.title)
        .accessibilityIdentifier("settings")
        .help(QuickControl.settings.title)
        #if os(iOS)
        .hoverEffect()
        #endif
    }

    private var modeButton: some View {
        let name = model.renderMode == .threeD ? "3D" : "2D"
        return Button {
            model.noteInput()
            model.setRenderMode(model.renderMode == .threeD ? .twoD : .threeD)
        } label: {
            Text(name)
                .font(.system(size: 12, design: .monospaced))
                .frame(width: Self.buttonSize, height: Self.buttonSize)
                .contentShape(Rectangle())
        }
        .buttonStyle(.plain)
        .foregroundStyle(.white)
        .accessibilityLabel(QuickControl.mode.title)
        .accessibilityValue(name)
        .accessibilityIdentifier(QuickControl.mode.rawValue)
        .help("\(QuickControl.mode.title): \(name)")
        #if os(iOS)
        .hoverEffect()
        #endif
    }

    private var engineButton: some View {
        let name = model.actualEngine.title
        return Button {
            model.noteInput()
            model.setEngine(model.actualEngine == .juggleSaver ? .juggleMaster : .juggleSaver)
        } label: {
            Text(model.actualEngine == .juggleSaver ? "JS" : "JM")
                .font(.system(size: 12, design: .monospaced))
                .frame(width: Self.buttonSize, height: Self.buttonSize)
                .contentShape(Rectangle())
        }
        .buttonStyle(.plain)
        .foregroundStyle(.white)
        .disabled(!model.canSwitchEngine)
        .opacity(model.canSwitchEngine ? 1 : 0.35)
        .accessibilityLabel(QuickControl.engine.title)
        .accessibilityValue(name)
        .accessibilityIdentifier(QuickControl.engine.rawValue)
        .help(
            "\(QuickControl.engine.title): "
                + (model.canSwitchEngine ? name : String(format: jmLocalized("menu.engineOnly"), name))
        )
        #if os(iOS)
        .hoverEffect()
        #endif
    }

    private var trailsButton: some View {
        Button {
            model.noteInput()
            let all = AppState.Trails.allCases
            model.trails = all[((all.firstIndex(of: model.trails) ?? 0) + 1) % all.count]
        } label: {
            Image(systemName: "point.topleft.down.to.point.bottomright.curvepath")
                .font(.system(size: 16))
                .frame(width: Self.buttonSize, height: Self.buttonSize)
                .background(
                    model.trails != .off ? Color.purple.opacity(0.85) : .clear, in: RoundedRectangle(cornerRadius: 3)
                )
                .contentShape(Rectangle())
        }
        .buttonStyle(.plain)
        .foregroundStyle(.white)
        .accessibilityLabel(QuickControl.trails.title)
        .accessibilityValue(JugglerModel.trailsTitle(model.trails))
        .accessibilityIdentifier(QuickControl.trails.rawValue)
        .help("\(QuickControl.trails.title): \(JugglerModel.trailsTitle(model.trails))")
        #if os(iOS)
        .hoverEffect()
        #endif
    }

    private func button(
        _ command: Command, _ symbol: String, id: String? = nil, on: Bool = false, enabled: Bool = true,
        label: String? = nil, action: (() -> Void)? = nil
    ) -> some View {
        Button {
            if let action { action() } else { perform(command) }
        } label: {
            Image(systemName: symbol)
                .font(.system(size: 16))
                .frame(width: Self.buttonSize, height: Self.buttonSize)
                .background(on ? Color.purple.opacity(0.85) : .clear, in: RoundedRectangle(cornerRadius: 3))
                .contentShape(Rectangle())
        }
        .buttonStyle(.plain)
        .foregroundStyle(.white)
        .disabled(!enabled)
        .opacity(enabled ? 1 : 0.35)
        .accessibilityLabel(label ?? command.title)
        .accessibilityValue(on ? jmLocalized("menu.on") : "")
        .accessibilityIdentifier(id ?? command.rawValue)
        .help(label ?? command.tooltip)
        #if os(iOS)
        .hoverEffect()
        #endif
    }

    /// Runs a command; one that opens a sheet waits for More to close first, as iOS shows one at a time.
    private func perform(_ command: Command) {
        if [.info, .share, .help].contains(command) {
            afterClosingMore { panels.run(command, model: model) }
        } else {
            panels.run(command, model: model)
        }
    }

    private func afterClosingMore(_ action: @escaping @MainActor () -> Void) {
        guard isMoreShown else {
            action()
            return
        }
        isMoreShown = false
        Task {
            try? await Task.sleep(for: .milliseconds(400))
            action()
        }
    }

    /// A control whose choices open above it.
    private func panelButton<Label: View>(
        _ control: QuickControl, tooltip: String, @ViewBuilder label: () -> Label
    ) -> some View {
        Button {
            model.noteInput()
            shownPanel = control
        } label: {
            label().contentShape(Rectangle())
        }
        .buttonStyle(.plain)
        .foregroundStyle(.white)
        .accessibilityLabel(control.title)
        .accessibilityIdentifier(control.rawValue)
        .help(tooltip)
        #if os(iOS)
        .hoverEffect()
        #endif
        .popover(
            isPresented: Binding(
                get: { shownPanel == control },
                set: { if !$0, shownPanel == control { shownPanel = nil } })
        ) {
            VStack(alignment: .leading, spacing: 8) {
                Text(control.title).font(.caption.weight(.medium)).foregroundStyle(.secondary)
                panel(control)
            }
            .padding()
            .presentationCompactAdaptation(.popover)
        }
    }

    // MARK: Panels

    @ViewBuilder private func panel(_ control: QuickControl) -> some View {
        switch control {
        case .speed: speedPanel
        case .objects: objectsPanel
        case .scene: scenePanel
        case .view: viewPanel
        default: EmptyView()
        }
    }

    private var speedPanel: some View {
        let steps = SpeedMultiple.steps
        return VStack(spacing: 12) {
            HStack(spacing: 4) {
                ForEach(SpeedMultiple.choices, id: \.self) { multiple in
                    ChoiceButton(
                        SpeedMultiple.label(multiple), selected: abs(model.speedMultiple - multiple) < 0.001,
                        help: multiple == 1 ? Command.baseSpeed.tooltip : nil
                    ) {
                        model.setSpeedMultiple(multiple)
                    }
                }
            }
            HStack(spacing: 8) {
                ChoiceButton("−", help: Command.slower.tooltip) { model.stepSpeed(by: -1) }
                    .frame(width: 44)
                Slider(
                    value: Binding(
                        get: { Double(SpeedMultiple.index(of: model.speedMultiple)) },
                        set: { model.setSpeedMultiple(steps[Int($0.rounded())]) }),
                    in: 0...Double(steps.count - 1), step: 1
                )
                .accessibilityLabel(jmLocalized("quickbar.speed"))
                .accessibilityValue(SpeedMultiple.label(model.speedMultiple))
                ChoiceButton("+", help: Command.faster.tooltip) { model.stepSpeed(by: 1) }
                    .frame(width: 44)
            }
        }
        .frame(width: 260)
    }

    /// The objects and how they are coloured.
    private var objectsPanel: some View {
        @Bindable var model = model
        return VStack(alignment: .leading, spacing: 12) {
            choiceRow(
                jmLocalized("menu.objectColors"), $model.objectColoring, AppState.ObjectColoring.allCases,
                JugglerModel.objectColoringTitle)
            ObjectTypePicker(model: model, iconSize: 32, stylesFirst: true)
        }
        .frame(width: 280)
    }

    /// What the juggling is shown in: the stage nearest the bar.
    private var scenePanel: some View {
        @Bindable var model = model
        return VStack(alignment: .leading, spacing: 12) {
            choiceRow(jmLocalized("menu.trails"), $model.trails, AppState.Trails.allCases, JugglerModel.trailsTitle)
            if model.jugglerCount > 1 {
                choiceRow(jmLocalized("menu.colorJugglers"), $model.colorJugglers, [true, false]) {
                    jmLocalized($0 ? "menu.on" : "menu.off")
                }
            }
            choiceRow(jmLocalized("menu.body"), $model.body, AppState.Body.allCases, JugglerModel.bodyTitle)
            choiceRow(jmLocalized("menu.hands"), $model.hands, [true, false]) {
                jmLocalized($0 ? "menu.on" : "menu.off")
            }
            choiceRow(jmLocalized("menu.shadows"), $model.shadows, AppState.Scene.allCases, JugglerModel.sceneTitle)
            choiceRow(jmLocalized("menu.floor"), $model.floor, AppState.Scene.allCases, JugglerModel.sceneTitle)
            choiceRow(jmLocalized("menu.stage"), $model.stage, AppState.Stage.allCases, JugglerModel.stageTitle)
        }
        .frame(width: 280)
    }

    /// One of a few values, as a row of buttons under its label.
    private func choiceRow<Value: Hashable>(
        _ label: String, _ value: Binding<Value>, _ choices: [Value], _ title: @escaping (Value) -> String
    ) -> some View {
        VStack(alignment: .leading, spacing: 4) {
            Text(label).font(.caption.weight(.medium)).foregroundStyle(.secondary)
            let buttons = ForEach(choices, id: \.self) { choice in
                ChoiceButton(title(choice), selected: value.wrappedValue == choice) { value.wrappedValue = choice }
            }
            if choices.count > 4 {
                LazyVGrid(columns: Array(repeating: GridItem(.flexible(), spacing: 4), count: 3), spacing: 4) {
                    buttons
                }
            } else {
                HStack(spacing: 4) { buttons }
            }
        }
    }

    private var viewPanel: some View {
        @Bindable var model = model
        return VStack(alignment: .leading, spacing: 8) {
            choiceRow(
                jmLocalized("menu.mode"),
                Binding(get: { model.renderMode }, set: { model.setRenderMode($0) }), [.twoD, .threeD]
            ) {
                jmLocalized($0 == .threeD ? "menu.mode3D" : "menu.mode2D")
            }
            LazyVGrid(columns: Array(repeating: GridItem(.flexible(), spacing: 4), count: 3), spacing: 4) {
                ForEach(model.cameraPresets, id: \.self) { preset in
                    ChoiceButton(
                        preset.title, selected: model.cameraPreset == preset,
                        help: Command.camera(for: preset).tooltip
                    ) {
                        panels.run(Command.camera(for: preset), model: model)
                    }
                }
            }
            HStack(spacing: 4) {
                ChoiceButton(
                    systemImage: "minus.magnifyingglass", label: Command.zoomOut.title, help: Command.zoomOut.tooltip
                ) {
                    model.zoomOut()
                }
                .disabled(!model.canZoomOut)
                ChoiceButton(
                    systemImage: "plus.magnifyingglass", label: Command.zoomIn.title, help: Command.zoomIn.tooltip
                ) {
                    model.zoomIn()
                }
                .disabled(!model.canZoomIn)
                ChoiceButton(
                    systemImage: "arrow.counterclockwise", label: Command.zoomReset.title,
                    help: Command.zoomReset.tooltip
                ) {
                    model.resetZoom()
                }
            }
            choiceRow(
                jmLocalized("camera.motion"), $model.camera, AppState.CameraMotion.allCases,
                JugglerModel.cameraMotionTitle)
            if model.jugglerCount > 1 {
                choiceRow(jmLocalized("camera.follow"), $model.follow, model.followChoices, JugglerModel.followTitle)
            }
        }
        .frame(width: 270)
    }

    // MARK: More

    private var moreButton: some View {
        Button {
            model.noteInput()
            isMoreShown = true
        } label: {
            Image(systemName: "ellipsis")
                .font(.system(size: 16))
                .frame(width: Self.buttonSize, height: Self.buttonSize)
                .contentShape(Rectangle())
        }
        .buttonStyle(.plain)
        .foregroundStyle(.white)
        .accessibilityLabel(jmLocalized("quickbar.more"))
        .accessibilityIdentifier("quickBarMore")
        .help(jmLocalized("quickbar.more"))
        #if os(iOS)
        .hoverEffect()
        #endif
        .popover(isPresented: $isMoreShown) {
            Group {
                if isEditing {
                    editor
                } else {
                    ScrollView { more.padding() }
                }
            }
            .frame(width: 300)
            .frame(maxHeight: 520)
            .fixedSize(horizontal: false, vertical: true)
            .presentationCompactAdaptation(.popover)
            .onDisappear { isEditing = false }
        }
    }

    /// The controls not in the bar: buttons together, then the panels' choices.
    private var more: some View {
        let rest = Array(pinned.dropFirst(shown.count)) + QuickControl.available.filter { !pinned.contains($0) }
        let buttons = rest.filter { ![.speed, .objects, .scene, .view].contains($0) }
        return VStack(alignment: .leading, spacing: 12) {
            if !buttons.isEmpty {
                LazyVGrid(
                    columns: [GridItem(.adaptive(minimum: Self.buttonSize, maximum: Self.buttonSize), spacing: 4)],
                    alignment: .leading, spacing: 4
                ) {
                    ForEach(buttons.flatMap(Self.commands(of:))) { commandButton($0) }
                    if buttons.contains(.mode) { modeButton }
                    if buttons.contains(.engine) { engineButton }
                    if buttons.contains(.trails) { trailsButton }
                    if buttons.contains(.settings) { settingsButton }
                }
                .padding(4)
                .background(.black.opacity(0.75), in: RoundedRectangle(cornerRadius: 4))
            }
            ChoiceButton(jmLocalized("quickbar.edit")) { isEditing = true }
                .accessibilityIdentifier("editQuickBar")
            ForEach(rest.filter { [.speed, .objects, .scene, .view].contains($0) }) { control in
                VStack(alignment: .leading, spacing: 8) {
                    Text(control.title).font(.caption.weight(.medium)).foregroundStyle(.secondary)
                    panel(control)
                }
            }
        }
    }

    private func savePins(_ next: [QuickControl]) {
        saved = QuickControl.saved(next)
        known = QuickControl.saved(QuickControl.available)
    }

    private func pinButton(_ control: QuickControl, pinned isPinned: Bool) -> some View {
        Button {
            savePins(isPinned ? pinned.filter { $0 != control } : pinned + [control])
        } label: {
            Label(control.title, systemImage: isPinned ? "minus.circle.fill" : "plus.circle.fill")
                .frame(maxWidth: .infinity, alignment: .leading)
                .contentShape(Rectangle())
        }
        .buttonStyle(.plain)
        .accessibilityAddTraits(isPinned ? .isSelected : [])
        .accessibilityIdentifier("pin-\(control.rawValue)")
    }

    private var editor: some View {
        VStack(spacing: 8) {
            Text(jmLocalized("quickbar.editHint")).font(.caption).foregroundStyle(.secondary)
            List {
                Section(jmLocalized("quickbar.onBar")) {
                    ForEach(pinned) { control in
                        VStack(alignment: .leading) {
                            if pinned.dropFirst(shown.count).first == control {
                                Text(jmLocalized("quickbar.overflow")).font(.caption).foregroundStyle(.secondary)
                            }
                            HStack {
                                pinButton(control, pinned: true)
                                #if os(macOS)
                                Image(systemName: "line.3.horizontal").foregroundStyle(.secondary)
                                #endif
                            }
                        }
                        .accessibilityAction(named: Text(jmLocalized("quickbar.moveUp"))) {
                            movePin(control, by: -1)
                        }
                        .accessibilityAction(named: Text(jmLocalized("quickbar.moveDown"))) {
                            movePin(control, by: 1)
                        }
                    }
                    .onMove { offsets, destination in
                        var order = pinned
                        order.move(fromOffsets: offsets, toOffset: destination)
                        savePins(order)
                    }
                }
                Section(jmLocalized("quickbar.more")) {
                    ForEach(QuickControl.available.filter { !pinned.contains($0) }) { control in
                        pinButton(control, pinned: false)
                    }
                }
            }
            .listStyle(.plain)
            #if os(iOS)
            .environment(\.editMode, .constant(.active))
            #endif
            HStack {
                ChoiceButton(jmLocalized("quickbar.resetOrder")) { savePins(QuickControl.defaultPinned) }
                ChoiceButton(jmLocalized("quickbar.done"), selected: true) { isEditing = false }
            }
            .padding(.horizontal)
        }
        .padding(.vertical)
        .frame(height: 440)
    }

    private func movePin(_ control: QuickControl, by step: Int) {
        var order = pinned
        guard let i = order.firstIndex(of: control), order.indices.contains(i + step) else { return }
        order.swapAt(i, i + step)
        savePins(order)
    }

}

/// One of a row of choices: prominent when selected, bordered otherwise (the web's popover buttons).
private struct ChoiceButton: View {
    let title: String
    let systemImage: String?
    let selected: Bool
    let helpText: String?
    let action: () -> Void

    init(_ title: String, selected: Bool = false, help: String? = nil, action: @escaping () -> Void) {
        self.title = title
        systemImage = nil
        self.selected = selected
        helpText = help
        self.action = action
    }

    init(
        systemImage: String, label: String, selected: Bool = false, help: String? = nil,
        action: @escaping () -> Void
    ) {
        title = label
        self.systemImage = systemImage
        self.selected = selected
        helpText = help
        self.action = action
    }

    var body: some View {
        Group {
            if selected {
                content.buttonStyle(.borderedProminent)
            } else {
                content.buttonStyle(.bordered)
            }
        }
        .accessibilityAddTraits(selected ? .isSelected : [])
        .help(helpText ?? title)
    }

    private var content: some View {
        Button(action: action) {
            Group {
                if let systemImage {
                    Image(systemName: systemImage).accessibilityLabel(title)
                } else {
                    Text(title).lineLimit(1)
                }
            }
            .font(.callout)
            .frame(maxWidth: .infinity)
        }
    }
}
