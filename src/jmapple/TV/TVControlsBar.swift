import JugglerKit
import SwiftUI

/// Bottom bar shown on click, in groups like the other apps' quick bar: patterns (the browser, the siteswap
/// keypad, previous and next), then speed, objects and view, whose choices open in a row above the bar, pause, and
/// More (settings, pattern info, share, randomize and the remote's help).
struct TVControlsBar: View {
    let model: JugglerModel
    let onSelectPanel: (TVPanel) -> Void
    let onInteraction: () -> Void

    /// The groups whose choices open above the bar.
    enum Row: String {
        case speed
        case objects
        case view
        case more
    }

    @FocusState private var focused: String?
    @State private var open: Row?

    var body: some View {
        VStack(spacing: 16) {
            if let open {
                row(open)
                    .focusSection()
            }
            mainRow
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
    }

    private var mainRow: some View {
        HStack(spacing: 10) {
            iconButton("list.bullet", jmLocalized("menu.patterns"), id: "patterns") { onSelectPanel(.patterns) }
            iconButton("number", jmLocalized("menu.tabSite"), id: "siteswap") { onSelectPanel(.siteswap) }
            iconButton("chevron.left", Command.previousPattern.title, id: "previousPattern") {
                model.stepPattern(by: -1)
            }
            .disabled(!model.canStepPattern)
            iconButton("chevron.right", Command.nextPattern.title, id: "nextPattern") {
                model.stepPattern(by: 1)
            }
            .disabled(!model.canStepPattern)

            Spacer(minLength: 12)

            groupButton(.speed, label: jmLocalized("quickbar.speed")) {
                Label(SpeedMultiple.label(model.speedMultiple), systemImage: "speedometer")
            }
            .accessibilityValue(SpeedMultiple.label(model.speedMultiple))
            groupButton(.objects, label: jmLocalized("quickbar.objects")) {
                ObjectIcon(model.displayedObjectType)
                    .lineLimit(1)
                    .minimumScaleFactor(0.4)
                    .frame(width: 40, height: 40)
            }
            groupButton(.view, label: "\(jmLocalized("menu.camera")), \((model.cameraPreset ?? .front).title)") {
                Label((model.cameraPreset ?? .front).title, systemImage: "video")
            }

            Spacer(minLength: 12)

            iconButton(
                model.isPaused ? "play.fill" : "pause.fill",
                model.isPaused ? jmLocalized("control.play") : jmLocalized("control.pause"), id: "pause"
            ) { model.togglePause() }
            groupButton(.more, label: jmLocalized("quickbar.more")) {
                Image(systemName: "ellipsis").frame(width: 40, height: 40)
            }
            .buttonBorderShape(.circle)
        }
    }

    /// The button of a group whose choices open above the bar; its id is the one the UI tests use.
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
    }

    /// Closes the row and gives the focus back to its group's button.
    private func close(_ group: Row) {
        open = nil
        focused = group == .view ? "camera" : group.rawValue
        onInteraction()
    }

    @ViewBuilder private func row(_ group: Row) -> some View {
        switch group {
        case .speed: speedRow
        case .objects:
            ObjectTypePicker(model: model, iconSize: 48, looksFirst: true)
                .frame(maxWidth: 640)
        case .view: viewRow
        case .more: moreRow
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

    /// Camera presets (picking one closes the row), zoom and auto-rotate.
    private var viewRow: some View {
        HStack(spacing: 18) {
            ForEach(model.cameraPresets, id: \.self) { preset in
                Button {
                    model.setCameraPreset(preset)
                    close(.view)
                } label: {
                    Text(preset.title).lineLimit(1).fixedSize()
                }
                .focused($focused, equals: "preset-\(preset.rawValue)")
                .accessibilityIdentifier("preset-\(preset.rawValue)")
            }
            Spacer().frame(width: 12)
            iconButton("minus.magnifyingglass", Command.zoomOut.title, id: "zoomOut") { model.zoomOut() }
                .disabled(!model.canZoomOut)
            iconButton("plus.magnifyingglass", Command.zoomIn.title, id: "zoomIn") { model.zoomIn() }
                .disabled(!model.canZoomIn)
            iconButton("arrow.counterclockwise", Command.zoomReset.title, id: "zoomReset") { model.resetZoom() }
            iconButton(
                model.autoRotate ? "rotate.3d.fill" : "rotate.3d", Command.autoRotate.title, id: "autoRotateButton"
            ) { model.toggleAutoRotate() }
        }
    }

    private var moreRow: some View {
        HStack(spacing: 10) {
            iconButton("gearshape", jmLocalized("menu.settings"), id: "settings") { onSelectPanel(.settings) }
            iconButton("info.circle", jmLocalized("info.title"), id: "patternInfoButton") { onSelectPanel(.info) }
            iconButton("qrcode", jmLocalized("share.share"), id: "share") { onSelectPanel(.share) }
            iconButton(
                model.isRandomizing ? "shuffle.circle.fill" : "shuffle", jmLocalized("menu.randomize"),
                id: "randomizeButton"
            ) { model.toggleRandomizing() }
            .disabled(model.library == nil)
            iconButton("questionmark.circle", jmLocalized("remote.title"), id: "remoteHelp") {
                onSelectPanel(.help)
            }
        }
    }

    private func iconButton(_ symbol: String, _ label: String, id: String, action: @escaping () -> Void)
        -> some View
    {
        Button {
            action()
            onInteraction()
        } label: {
            Image(systemName: symbol)
                .frame(width: 40, height: 40)
        }
        .buttonBorderShape(.circle)
        .accessibilityLabel(label)
        .accessibilityIdentifier(id)
        .focused($focused, equals: id)
    }
}

/// What the Siri Remote's buttons do while watching.
struct TVRemoteHelpPanel: View {
    private static let rows: [(button: String, action: String)] = [
        ("remote.leftRight", "remote.leftRightAction"),
        ("remote.upDown", "remote.upDownAction"),
        ("remote.swipe", "remote.swipeAction"),
        ("remote.click", "remote.clickAction"),
        ("remote.hold", "remote.holdAction"),
        ("remote.playPause", "commands.pause"),
        ("remote.back", "remote.backAction"),
    ]

    var body: some View {
        ScrollView {
            VStack(alignment: .leading, spacing: 8) {
                ForEach(Self.rows, id: \.button) { row in
                    HStack(alignment: .firstTextBaseline, spacing: 24) {
                        Text(jmLocalized(key: row.button))
                            .font(.headline)
                            .frame(width: 240, alignment: .leading)
                        Text(jmLocalized(key: row.action))
                            .frame(maxWidth: .infinity, alignment: .leading)
                    }
                    .padding(12)
                    .focusable()
                    .accessibilityElement(children: .combine)
                }
            }
            .frame(maxWidth: .infinity, alignment: .leading)
        }
        .accessibilityIdentifier("remoteHelpPanel")
    }
}
