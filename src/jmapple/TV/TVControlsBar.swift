import GameController
import JugglerKit
import SwiftUI

/// Bottom bar shown on click: the pattern browser and the siteswap keypad, then the quick controls pinned as in the
/// other apps' quick bar (App/QuickBar.swift), then More with the remaining controls. Speed,
/// objects, scene, view and More open their choices in a row right above their button.
struct TVControlsBar: View {
    let model: JugglerModel
    let onSelectPanel: (TVPanel) -> Void
    let onInteraction: () -> Void

    /// The groups whose choices open above the bar.
    enum Row: String {
        case speed
        case objects
        case scene
        case view
        case more
    }

    @AppStorage("jm_quickbar") private var saved = QuickControl.saved(QuickControl.defaultPinned)
    @AppStorage("jm_quickbar_known") private var known: String?
    @FocusState private var focused: String?
    @State private var open: Row?
    @State private var isEditing = false
    @State private var moving: QuickControl?
    @State private var draft: [QuickControl] = []
    /// Where each group's button is in the main row, to open its row right above it.
    @State private var buttonFrames: [Row: CGRect] = [:]

    private var pinned: [QuickControl] { QuickControl.pinned(from: saved, known: known) }

    var body: some View {
        VStack(alignment: .leading, spacing: 16) {
            if let open {
                let anchor = rowAnchor(open)
                let editing = isEditing
                row(open)
                    .disabled(moving != nil)
                    .focusSection()
                    .alignmentGuide(.leading) { editing ? 0 : $0.width * anchor.unitX - anchor.x }
            }
            if isEditing { reorderRow.focusSection() } else { mainRow }
        }
        .font(.callout)
        .padding(.horizontal, 32)
        .padding(.vertical, 20)
        .background(.regularMaterial, in: RoundedRectangle(cornerRadius: 24))
        .focusSection()
        .defaultFocus($focused, "patterns")
        // Claims focus even if it is still held elsewhere (the remote input) when the bar appears
        .onAppear { focused = "patterns" }
        .onChange(of: focused) { onInteraction() }
        .onChange(of: open) { if open != .more { isEditing = false } }
    }

    private var reorderRow: some View {
        ScrollView(.horizontal) {
            HStack(spacing: 18) {
                ForEach(moving == nil ? pinned : draft) { control in
                    Button(control.title) {
                        onInteraction()
                        if moving == nil {
                            draft = pinned
                            moving = control
                        } else {
                            saved = QuickControl.saved(draft)
                            known = QuickControl.saved(QuickControl.available)
                            moving = nil
                        }
                    }
                    .disabled(moving != nil && moving != control)
                    .scaleEffect(moving == control ? 1.08 : 1)
                    .accessibilityIdentifier("move-\(control.rawValue)")
                    .focused($focused, equals: "move-\(control.rawValue)")
                    .onMoveCommand(
                        perform: moving == control
                            ? { direction in
                                guard let from = draft.firstIndex(of: control) else { return }
                                let to = from + (direction == .left ? -1 : direction == .right ? 1 : 0)
                                guard draft.indices.contains(to) else { return }
                                withAnimation(.easeInOut(duration: 0.16)) { draft.swapAt(from, to) }
                                onInteraction()
                            } : nil)
                }
            }
            .padding(28)
        }
        .frame(width: 4 * Self.pinWidth + 3 * 18)
        .onExitCommand {
            if moving != nil {
                moving = nil
            } else {
                isEditing = false
                focused = "editQuickBar"
            }
            onInteraction()
        }
    }

    private var mainRow: some View {
        HStack(spacing: 10) {
            iconButton("list.bullet", jmLocalized("menu.patterns"), id: "patterns") { onSelectPanel(.patterns) }
            iconButton("number", jmLocalized("menu.tabSite"), id: "siteswap") { onSelectPanel(.siteswap) }
            Spacer().frame(width: 24)
            ForEach(pinned) { control($0) }
            groupButton(.more, label: jmLocalized("quickbar.more")) {
                Image(systemName: "ellipsis").frame(width: 40, height: 40)
            }
            .buttonBorderShape(.circle)
        }
        .coordinateSpace(.named(Self.mainRowSpace))
    }

    private nonisolated static let mainRowSpace = "mainRow"
    private static let pinWidth: CGFloat = 300

    /// Where a group's row goes: its point `unitX` of the way across sits at `x` in the main row. Centred over the
    /// group's button, or ending at More's right edge for More and the groups under it.
    private func rowAnchor(_ group: Row) -> (unitX: CGFloat, x: CGFloat) {
        guard isPinned(group), group != .more else { return (1, buttonFrames[.more]?.maxX ?? 0) }
        return (0.5, buttonFrames[group]?.midX ?? 0)
    }

    private func isPinned(_ group: Row) -> Bool {
        switch group {
        case .speed: pinned.contains(.speed)
        case .objects: pinned.contains(.objects)
        case .scene: pinned.contains(.scene)
        case .view: pinned.contains(.view)
        case .more: true
        }
    }

    // MARK: Controls

    @ViewBuilder private func control(_ control: QuickControl) -> some View {
        switch control {
        case .speed:
            groupButton(.speed, label: control.title) {
                Label(SpeedMultiple.label(model.speedMultiple), systemImage: "speedometer")
            }
            .accessibilityValue(SpeedMultiple.label(model.speedMultiple))
        case .objects:
            groupButton(.objects, label: control.title) {
                ObjectIcon(model.displayedObjectType)
                    .lineLimit(1)
                    .minimumScaleFactor(0.4)
                    .frame(width: 40, height: 40)
            }
        case .scene:
            groupButton(.scene, label: control.title) {
                Image(systemName: "theatermasks").frame(width: 40, height: 40)
            }
            .buttonBorderShape(.circle)
        case .view:
            groupButton(.view, label: "\(jmLocalized("menu.camera")), \(model.cameraTitle)") {
                Label(model.cameraTitle, systemImage: "video")
            }
        case .category:
            commandButton(.previousCategory, "chevron.left.2")
            commandButton(.nextCategory, "chevron.right.2")
        case .pattern:
            commandButton(.previousPattern, "chevron.left").disabled(!model.canStepPattern)
            commandButton(.nextPattern, "chevron.right").disabled(!model.canStepPattern)
        case .mode:
            let name = model.renderMode == .threeD ? "3D" : "2D"
            textButton(name, control.title, value: name, id: control.rawValue) {
                model.setRenderMode(model.renderMode == .threeD ? .twoD : .threeD)
            }
        case .engine:
            textButton(
                model.actualEngine == .juggleSaver ? "JS" : "JM", control.title, value: model.actualEngine.title,
                id: control.rawValue
            ) {
                model.setEngine(model.actualEngine == .juggleSaver ? .juggleMaster : .juggleSaver)
            }
            .disabled(!model.canSwitchEngine)
        case .trails:
            iconButton(
                "point.topleft.down.to.point.bottomright.curvepath", control.title, id: control.rawValue,
                on: model.trails != .off
            ) {
                let all = AppState.Trails.allCases
                model.trails = all[((all.firstIndex(of: model.trails) ?? 0) + 1) % all.count]
            }
            .accessibilityValue(JugglerModel.trailsTitle(model.trails))
        case .info:
            iconButton("info.circle", jmLocalized("info.title"), id: "patternInfoButton") { onSelectPanel(.info) }
        case .share:
            iconButton("qrcode", jmLocalized("share.share"), id: "share") { onSelectPanel(.share) }
        case .favorite:
            commandButton(.favorite, model.isCurrentFavorite ? "star.fill" : "star", on: model.isCurrentFavorite)
        case .randomize:
            iconButton(
                model.isRandomizing ? "shuffle.circle.fill" : "shuffle", control.title,
                id: "randomizeButton", on: model.isRandomizing
            ) { model.toggleRandomizing() }
            .disabled(model.library == nil)
        case .pause:
            commandButton(.pause, model.isPaused ? "play.fill" : "pause.fill", on: model.isPaused)
            if model.isPaused {
                commandButton(.nextThrow, "forward.end.fill")
                commandButton(.nextFrame, "forward.frame.fill")
            }
        case .diagram:
            commandButton(.nextDiagram, "chart.bar.xaxis", on: model.diagramMode != nil)
        case .siteswap:
            commandButton(.siteswapOverlay, "keyboard", on: model.showSiteswap)
        case .settings:
            iconButton("gearshape", jmLocalized("menu.settings"), id: "settings") { onSelectPanel(.settings) }
        case .help:
            iconButton("questionmark.circle", jmLocalized("remote.title"), id: "remoteHelp") {
                onSelectPanel(.help)
            }
        case .fullScreen:
            EmptyView()
        }
    }

    private func commandButton(_ command: Command, _ symbol: String, on: Bool = false) -> some View {
        iconButton(symbol, command.title, id: command.rawValue, on: on) { model.run(command) }
    }

    /// The button of a group whose choices open above it; its id is the one the UI tests use.
    private func groupButton<Label: View>(_ group: Row, label: String, @ViewBuilder content: () -> Label)
        -> some View
    {
        let id = group == .view ? "camera" : group.rawValue
        return Button {
            open = open == group ? nil : group
            onInteraction()
        } label: {
            content().lineLimit(1).fixedSize()
        }
        .accessibilityLabel(label)
        .accessibilityIdentifier(id)
        .focused($focused, equals: id)
        .onGeometryChange(for: CGRect.self) {
            $0.frame(in: .named(Self.mainRowSpace))
        } action: {
            buttonFrames[group] = $0
        }
    }

    /// Closes the row and gives the focus back to its group's button, or to More's when it is not pinned.
    private func close(_ group: Row) {
        open = nil
        focused = isPinned(group) ? (group == .view ? "camera" : group.rawValue) : Row.more.rawValue
        onInteraction()
    }

    @ViewBuilder private func row(_ group: Row) -> some View {
        switch group {
        case .speed: speedRow
        case .objects:
            ObjectTypePicker(model: model, iconSize: 48, stylesFirst: true)
                .frame(maxWidth: 640)
        case .scene: sceneRow
        case .view: viewRow
        case .more: if isEditing { editRow } else { moreRow }
        }
    }

    private var speedRow: some View {
        HStack(spacing: 18) {
            ForEach(SpeedMultiple.choices, id: \.self) { multiple in
                let selected = abs(model.speedMultiple - multiple) < 0.001
                Button {
                    model.setSpeedMultiple(multiple)
                    onInteraction()
                } label: {
                    Text(SpeedMultiple.label(multiple)).monospacedDigit()
                }
                .modifier(SelectedTint(selected: selected))
                .accessibilityIdentifier("speed-\(SpeedMultiple.label(multiple))")
            }
            Spacer().frame(width: 24)
            iconButton("minus", Command.slower.title, id: "slower") { model.stepSpeed(by: -1) }
            Text(SpeedMultiple.label(model.speedMultiple))
                .monospacedDigit()
                .frame(minWidth: 90)
                .accessibilityIdentifier("speedMultiple")
            iconButton("plus", Command.faster.title, id: "faster") { model.stepSpeed(by: 1) }
        }
    }

    /// What the juggling is shown in, each setting a button that goes on to its next value.
    private var sceneRow: some View {
        @Bindable var model = model
        return HStack(spacing: 18) {
            cycleButton(jmLocalized("menu.stage"), $model.stage, AppState.Stage.allCases, JugglerModel.stageTitle)
            cycleButton(jmLocalized("menu.floor"), $model.floor, AppState.Scene.allCases, JugglerModel.sceneTitle)
            cycleButton(jmLocalized("menu.shadows"), $model.shadows, AppState.Scene.allCases, JugglerModel.sceneTitle)
            cycleButton(jmLocalized("menu.body"), $model.body, AppState.Body.allCases, JugglerModel.bodyTitle)
            cycleButton(jmLocalized("menu.hands"), $model.hands, [true, false]) {
                jmLocalized($0 ? "menu.on" : "menu.off")
            }
            if model.jugglerCount > 1 {
                cycleButton(jmLocalized("menu.colorJugglers"), $model.colorJugglers, [true, false]) {
                    jmLocalized($0 ? "menu.on" : "menu.off")
                }
            }
            cycleButton(jmLocalized("menu.trails"), $model.trails, AppState.Trails.allCases, JugglerModel.trailsTitle)
        }
    }

    /// A setting and its value; pressing it chooses the next value.
    private func cycleButton<Value: Equatable>(
        _ label: String, _ value: Binding<Value>, _ choices: [Value], _ title: @escaping (Value) -> String
    ) -> some View {
        Button {
            let index = choices.firstIndex(of: value.wrappedValue) ?? 0
            value.wrappedValue = choices[(index + 1) % choices.count]
            onInteraction()
        } label: {
            VStack(spacing: 2) {
                Text(label).font(.caption).foregroundStyle(.secondary)
                Text(title(value.wrappedValue))
            }
            .lineLimit(1)
            .fixedSize()
        }
        .accessibilityLabel(label)
        .accessibilityValue(title(value.wrappedValue))
    }

    /// Camera presets (picking one closes the row), zoom, how the camera moves, whom it follows and 2D or 3D.
    private var viewRow: some View {
        @Bindable var model = model
        return HStack(spacing: 18) {
            ForEach(model.cameraPresets, id: \.self) { preset in
                Button {
                    model.setCameraPreset(preset)
                    close(.view)
                } label: {
                    Text(preset.title).lineLimit(1).fixedSize()
                }
                .focused($focused, equals: "preset-\(preset.rawValue)")
                .modifier(SelectedTint(selected: model.cameraPreset == preset))
                .accessibilityIdentifier("preset-\(preset.rawValue)")
            }
            Spacer().frame(width: 12)
            iconButton("minus.magnifyingglass", Command.zoomOut.title, id: "zoomOut") { model.zoomOut() }
                .disabled(!model.canZoomOut)
            iconButton("plus.magnifyingglass", Command.zoomIn.title, id: "zoomIn") { model.zoomIn() }
                .disabled(!model.canZoomIn)
            iconButton("arrow.counterclockwise", Command.zoomReset.title, id: "zoomReset") { model.resetZoom() }
            cycleButton(
                jmLocalized("camera.motion"), $model.camera, AppState.CameraMotion.allCases,
                JugglerModel.cameraMotionTitle
            )
            .accessibilityIdentifier("cameraMotionButton")
            if model.jugglerCount > 1 {
                cycleButton(
                    jmLocalized("camera.follow"), $model.follow, model.followChoices, JugglerModel.followTitle)
            }
            let mode = model.renderMode == .threeD ? "3D" : "2D"
            textButton(mode, jmLocalized("menu.mode"), value: mode, id: "viewMode") {
                model.setRenderMode(model.renderMode == .threeD ? .twoD : .threeD)
            }
        }
    }

    /// The quick controls not pinned to the bar, and Edit.
    private var moreRow: some View {
        HStack(spacing: 10) {
            ForEach(QuickControl.available.filter { !pinned.contains($0) }) { control($0) }
            iconButton("pencil", jmLocalized("quickbar.edit"), id: "editQuickBar") {
                isEditing = true
                focused = "pin-\(QuickControl.available[0].rawValue)"
            }
        }
    }

    /// A button per quick control: underlined ones are in the bar.
    private var editRow: some View {
        VStack(alignment: .leading, spacing: 12) {
            Text(jmLocalized("quickbar.editHintTV")).foregroundStyle(.secondary)
            LazyVGrid(columns: Array(repeating: GridItem(.fixed(Self.pinWidth), spacing: 18), count: 4), spacing: 18) {
                ForEach(QuickControl.available) { control in
                    let isPinned = pinned.contains(control)
                    Button {
                        saved = QuickControl.saved(
                            isPinned ? pinned.filter { $0 != control } : pinned + [control])
                        known = QuickControl.saved(QuickControl.available)
                        onInteraction()
                    } label: {
                        Text(control == .help ? jmLocalized("remote.title") : control.title).lineLimit(1)
                            .minimumScaleFactor(0.6).frame(maxWidth: .infinity)
                    }
                    .modifier(SelectedTint(selected: isPinned))
                    .accessibilityIdentifier("pin-\(control.rawValue)")
                    .focused($focused, equals: "pin-\(control.rawValue)")
                }
            }
            Button {
                saved = QuickControl.saved(QuickControl.defaultPinned)
                known = QuickControl.saved(QuickControl.available)
                onInteraction()
            } label: {
                Text(jmLocalized("quickbar.resetOrder")).frame(maxWidth: .infinity)
            }
            .accessibilityIdentifier("resetOrder")
            .focused($focused, equals: "resetOrder")
            Button {
                isEditing = false
                focused = "editQuickBar"
                onInteraction()
            } label: {
                Text(jmLocalized("quickbar.done")).frame(maxWidth: .infinity)
            }
            .accessibilityIdentifier("editDone")
            .focused($focused, equals: "editDone")
            Text(jmLocalized("quickbar.moveTV")).foregroundStyle(.secondary)
        }
        .frame(width: 4 * Self.pinWidth + 3 * 18)
    }

    private func iconButton(
        _ symbol: String, _ label: String, id: String, on: Bool = false, action: @escaping () -> Void
    ) -> some View {
        Button {
            action()
            onInteraction()
        } label: {
            Image(systemName: symbol)
                .frame(width: 40, height: 40)
        }
        .buttonBorderShape(.circle)
        .modifier(SelectedTint(selected: on))
        .accessibilityLabel(label)
        .accessibilityIdentifier(id)
        .focused($focused, equals: id)
    }

    /// A control whose label is its short value: "3D", "JM".
    private func textButton(
        _ text: String, _ label: String, value: String, id: String, action: @escaping () -> Void
    ) -> some View {
        Button {
            action()
            onInteraction()
        } label: {
            Text(text).monospaced().frame(width: 40, height: 40)
        }
        .buttonBorderShape(.circle)
        .accessibilityLabel(label)
        .accessibilityValue(value)
        .accessibilityIdentifier(id)
        .focused($focused, equals: id)
    }
}
/// What the Siri Remote's buttons do while watching, and a game controller's, with the names and symbols of the one
/// connected.
struct TVRemoteHelpPanel: View {
    var gamepad: GCExtendedGamepad?

    private static let rows: [(button: String, action: String)] = [
        ("remote.leftRight", "remote.leftRightAction"),
        ("remote.rightPaused", "commands.nextThrow"),
        ("remote.upDown", "remote.upDownAction"),
        ("remote.swipe", "remote.swipeAction"),
        ("remote.click", "remote.clickAction"),
        ("remote.hold", "remote.holdAction"),
        ("remote.playPause", "commands.pause"),
        ("remote.back", "remote.backAction"),
    ]

    private struct GamepadRow: Identifiable {
        var symbols: [String]
        var button: String
        var action: String
        var id: String { action + button }
    }

    var body: some View {
        ScrollView {
            VStack(alignment: .leading, spacing: 8) {
                ForEach(Self.rows, id: \.button) { row in
                    helpRow(action: jmLocalized(key: row.action)) { Text(jmLocalized(key: row.button)) }
                }
                Text(jmLocalized("remote.gamepad")).font(.title3.bold()).padding(.top, 24)
                if gamepad == nil {
                    Text(jmLocalized("remote.gamepadNone"))
                        .foregroundStyle(.secondary)
                        .padding(12)
                        .focusable()
                }
                ForEach(gamepadRows) { row in
                    helpRow(action: row.action) {
                        HStack(spacing: 6) {
                            ForEach(row.symbols, id: \.self) { Image(systemName: $0) }
                            Text(row.button)
                        }
                    }
                }
            }
            .frame(maxWidth: .infinity, alignment: .leading)
        }
        .accessibilityIdentifier("remoteHelpPanel")
    }

    private func helpRow(action: String, @ViewBuilder button: () -> some View) -> some View {
        HStack(alignment: .firstTextBaseline, spacing: 24) {
            button()
                .font(.headline)
                .frame(width: 300, alignment: .leading)
            Text(action)
                .frame(maxWidth: .infinity, alignment: .leading)
        }
        .padding(12)
        .focusable()
        .accessibilityElement(children: .combine)
    }

    private var gamepadRows: [GamepadRow] {
        let pad = gamepad
        func row(_ elements: [GCControllerElement?], _ fallback: String, _ action: String) -> GamepadRow {
            let found = elements.compactMap { $0 }
            let names = found.compactMap(\.localizedName)
            return GamepadRow(
                symbols: found.compactMap(\.sfSymbolsName),
                button: names.count == elements.count ? names.joined(separator: " / ") : fallback, action: action)
        }
        let a = row([pad?.buttonA], "A", jmLocalized("remote.clickAction"))
        var rows = [
            a,
            GamepadRow(
                symbols: a.symbols, button: String(format: jmLocalized("remote.gamepadHold"), a.button),
                action: jmLocalized("remote.holdAction")),
            row([pad?.buttonB], "B", jmLocalized("remote.backAction")),
            GamepadRow(
                symbols: [pad?.dpad.sfSymbolsName].compactMap { $0 },
                button: jmLocalized("remote.leftRight"), action: jmLocalized("remote.leftRightAction")),
            GamepadRow(
                symbols: [pad?.dpad.sfSymbolsName].compactMap { $0 },
                button: jmLocalized("remote.upDown"), action: jmLocalized("remote.upDownAction")),
            row([pad?.rightThumbstick], jmLocalized("remote.gamepadRightStick"), jmLocalized("remote.swipeAction")),
        ]
        if let pad, let touchpad = GamepadInput.touchpad(pad) {
            rows.append(row([touchpad], jmLocalized("remote.swipe"), jmLocalized("remote.swipeAction")))
        }
        rows += [
            row([pad?.leftTrigger, pad?.rightTrigger], "L2 / R2", jmLocalized("remote.gamepadZoomAction")),
            row([pad?.rightThumbstickButton], "R3", jmLocalized("remote.gamepadFrontAction")),
            row([pad?.leftShoulder, pad?.rightShoulder], "L1 / R1", jmLocalized("remote.gamepadCategoryAction")),
            row([pad?.buttonX], "X", Command.pause.title),
            row([pad?.buttonY], "Y", Command.cameraMotion.title),
        ]
        if pad == nil || pad?.buttonOptions != nil {
            rows.append(row([pad?.buttonOptions], "Options", jmLocalized("remote.gamepadHelpAction")))
        }
        return rows
    }
}
