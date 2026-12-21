import JugglerKit
import SwiftUI

/// Mode, engine, style, auto-rotate, siteswap display, speed and objects, the experimental settings, and About
/// at the end.
struct TVSettingsPanel: View {
    @Bindable var model: JugglerModel
    let onInteraction: () -> Void
    let onAbout: () -> Void

    var body: some View {
        ScrollView {
            VStack(alignment: .leading, spacing: 16) {
                valueRow(jmLocalized("menu.mode"), value: model.renderMode == .threeD ? "3D" : "2D", id: "mode") {
                    model.setRenderMode(model.renderMode == .threeD ? .twoD : .threeD)
                }

                valueRow(jmLocalized("menu.engine"), value: model.actualEngine.title, id: "engine") {
                    model.setEngine(model.actualEngine == .juggleSaver ? .juggleMaster : .juggleSaver)
                }
                .disabled(!model.canSwitchEngine)

                valueRow(
                    jmLocalized("menu.fixEngine"),
                    value: model.fixedEngine.map {
                        jmLocalized($0 == .juggleSaver ? "menu.fixEngineJuggleSaver" : "menu.fixEngineJuggleMaster")
                    }
                        ?? jmLocalized("menu.fixEngineOwn"), id: "fixEngine"
                ) {
                    let next: [EngineType?] = [nil, .juggleSaver, .juggleMaster]
                    let index = next.firstIndex(of: model.fixedEngine) ?? 0
                    model.setFixedEngine(next[(index + 1) % next.count])
                }

                Menu {
                    Picker(jmLocalized("menu.style"), selection: binding(model.selectedStyle) { model.setStyle($0) }) {
                        ForEach(model.styleChoices, id: \.self) { Text(model.styleTitle($0)).tag($0) }
                    }
                } label: {
                    settingLabel(jmLocalized("menu.style"), value: model.styleTitle(model.selectedStyle))
                }
                .accessibilityIdentifier("style")

                valueRow(
                    jmLocalized("camera.motion"), value: JugglerModel.cameraMotionTitle(model.camera),
                    id: "cameraMotion"
                ) {
                    model.cycleCameraMotion()
                }

                if model.jugglerCount > 1 {
                    valueRow(
                        jmLocalized("camera.follow"), value: JugglerModel.followTitle(model.follow), id: "follow"
                    ) {
                        model.cycleFollow()
                    }
                }

                Toggle(jmLocalized("menu.showSiteswap"), isOn: $model.showSiteswap)
                    .accessibilityIdentifier("showSiteswap")

                valueRow(
                    jmLocalized("menu.diagram"), value: JugglerModel.diagramTitle(model.diagramMode), id: "diagram"
                ) {
                    model.cycleDiagramMode()
                }

                if model.diagramMode != nil {
                    valueRow(
                        jmLocalized("menu.diagramColors"),
                        value: JugglerModel.diagramColoringTitle(model.diagramColoring), id: "diagramColors"
                    ) {
                        model.cycleDiagramColoring()
                    }
                    valueRow(
                        jmLocalized("menu.diagramSide"), value: JugglerModel.diagramSideTitle(model.diagramSide),
                        id: "diagramSide"
                    ) {
                        model.cycleDiagramSide()
                    }
                }

                valueRow(jmLocalized("menu.body"), value: JugglerModel.bodyTitle(model.body), id: "body") {
                    model.body = Self.next(after: model.body)
                }

                Toggle(jmLocalized("menu.hands"), isOn: $model.hands)
                    .accessibilityIdentifier("hands")
                valueRow(jmLocalized("menu.stage"), value: JugglerModel.stageTitle(model.stage), id: "stage") {
                    model.stage = Self.next(after: model.stage)
                }

                valueRow(jmLocalized("menu.trails"), value: JugglerModel.trailsTitle(model.trails), id: "trails") {
                    model.trails = Self.next(after: model.trails)
                }

                valueRow(jmLocalized("menu.floor"), value: JugglerModel.sceneTitle(model.floor), id: "floor") {
                    model.floor = Self.next(after: model.floor)
                }

                valueRow(jmLocalized("menu.shadows"), value: JugglerModel.sceneTitle(model.shadows), id: "shadows") {
                    model.shadows = Self.next(after: model.shadows)
                }

                valueRow(
                    jmLocalized("menu.objectColors"), value: JugglerModel.objectColoringTitle(model.objectColoring),
                    id: "objectColoring"
                ) {
                    model.objectColoring = Self.next(after: model.objectColoring)
                }

                if model.jugglerCount > 1 {
                    Toggle(jmLocalized("menu.colorJugglers"), isOn: $model.colorJugglers)
                        .accessibilityIdentifier("colorJugglers")
                }

                if model.isFeed {
                    FeedWidthControl(model: model)
                }

                HStack(spacing: 16) {
                    Text(jmLocalized("menu.speed"))
                    Spacer()
                    Button {
                        model.stepSpeed(by: -1)
                    } label: {
                        Image(systemName: "minus")
                    }
                    .accessibilityLabel("\(jmLocalized("menu.speed")) −")
                    .accessibilityIdentifier("speedDown")
                    Text(SpeedMultiple.label(model.speedMultiple))
                        .monospacedDigit()
                        .frame(minWidth: 70)
                        .accessibilityIdentifier("speedValue")
                    Button {
                        model.stepSpeed(by: 1)
                    } label: {
                        Image(systemName: "plus")
                    }
                    .accessibilityLabel("\(jmLocalized("menu.speed")) +")
                    .accessibilityIdentifier("speedUp")
                }

                RandomizeIntervalControl(model: model)

                Text(jmLocalized("menu.objects"))
                ObjectTypePicker(model: model, iconSize: 48)

                Text(jmLocalized("menu.experimental")).font(.headline).padding(.top, 16)
                Toggle(jmLocalized("menu.smoothChanges"), isOn: $model.smoothChanges)
                    .accessibilityIdentifier("smoothChanges")

                Button(action: onAbout) {
                    HStack {
                        Text(jmLocalized("about.about"))
                        Spacer()
                        Image(systemName: "chevron.right").foregroundStyle(.secondary)
                    }
                }
                .accessibilityIdentifier("aboutRow")
            }
            .padding(.vertical, 8)
        }
        .focusSection()
    }

    private func binding<Value>(_ value: Value, set: @escaping (Value) -> Void) -> Binding<Value> {
        Binding(
            get: { value },
            set: {
                set($0)
                onInteraction()
            })
    }

    private func settingLabel(_ title: String, value: String) -> some View {
        HStack {
            Text(title)
            Spacer()
            Text(value).foregroundStyle(.secondary)
        }
    }

    /// A row that shows its current value and switches to the next one on click.
    private static func next<Value: CaseIterable & Equatable>(after value: Value) -> Value {
        let all = Array(Value.allCases)
        return all[((all.firstIndex(of: value) ?? 0) + 1) % all.count]
    }

    private func valueRow(_ title: String, value: String, id: String, action: @escaping () -> Void) -> some View {
        Button {
            action()
            onInteraction()
        } label: {
            settingLabel(title, value: value)
        }
        .accessibilityIdentifier(id)
    }
}

/// The pattern sheet, and the QR code and link to the web app with the current settings. The panel takes focus
/// itself: with nothing focused, Back would go to the system and leave the app.
struct TVSharePanel: View {
    let model: JugglerModel

    @FocusState private var isFocused: Bool
    @State private var position = ScrollPosition(edge: .top)
    @State private var offset: CGFloat = 0
    @State private var maxOffset: CGFloat = 0

    /// How far one press of up or down scrolls.
    private static let step: CGFloat = 320

    var body: some View {
        let url = model.shareURL
        ScrollView {
            VStack(alignment: .leading, spacing: 24) {
                if let source = PatternSheetSource(model: model) {
                    PatternSheetContent(source: source, scale: 1.6)
                        .accessibilityIdentifier("patternSheet")
                }
                HStack(alignment: .top, spacing: 24) {
                    ShareQRCode(url: url)
                        .frame(width: 240, height: 240)
                        .accessibilityIdentifier("shareQR")
                    VStack(alignment: .leading, spacing: 12) {
                        Text(jmLocalized("share.scanHint"))
                        Text(url.absoluteString)
                            .font(.caption.monospaced())
                            .foregroundStyle(.secondary)
                            .lineLimit(4)
                    }
                }
            }
            .frame(maxWidth: .infinity, alignment: .leading)
        }
        .scrollPosition($position)
        .accessibilityElement(children: .contain)
        .onScrollGeometryChange(for: [CGFloat].self) { geometry in
            [geometry.contentOffset.y, geometry.contentSize.height - geometry.containerSize.height]
        } action: { _, value in
            offset = value[0]
            maxOffset = max(0, value[1])
        }
        // the panel is one focus target, so up and down scroll it
        .focusable()
        .focused($isFocused)
        .defaultFocus($isFocused, true)
        .onMoveCommand { direction in
            // Repeated presses advance from the destination of an in-flight scroll.
            let origin = min(maxOffset, position.point?.y ?? offset)
            let target: CGFloat
            switch direction {
            case .down: target = min(maxOffset, origin + Self.step)
            case .up: target = max(0, origin - Self.step)
            default: return
            }
            withAnimation { position.scrollTo(point: CGPoint(x: 0, y: target)) }
        }
        .onAppear { isFocused = true }
    }
}

/// The pattern info, one focusable block per item so the remote can scroll through them.
struct TVInfoPanel: View {
    let info: PatternInfo

    var body: some View {
        ScrollView {
            VStack(alignment: .leading, spacing: 16) {
                Text(info.name).font(.headline)
                ForEach(info.items) { item in
                    PatternInfoRow(item: item)
                        .padding(12)
                        .frame(maxWidth: .infinity, alignment: .leading)
                        .focusable()
                }
            }
            .frame(maxWidth: .infinity, alignment: .leading)
        }
        .accessibilityIdentifier("patternInfo")
    }
}

/// The details and the credits, one focusable block per section so the remote can scroll through them.
struct TVAboutPanel: View {
    var body: some View {
        ScrollView {
            VStack(alignment: .leading, spacing: 32) {
                block {
                    Text(jmLocalized("about.tagline"))
                }
                block(jmLocalized("history.title")) {
                    Text("\(jmLocalized("history.projectPage")): \(HowItWorks.projectURL.absoluteString)")
                    Text("\(jmLocalized("history.webVersion")): \(HowItWorks.webURL.absoluteString)")
                }
                ForEach(HowItWorks.paragraphs, id: \.self) { paragraph in
                    block { Text(paragraph) }
                }
                block(jmLocalized("history.enhancements")) {
                    ForEach(HowItWorks.enhancements, id: \.self) { Text("• \($0)") }
                }
                block(jmLocalized("about.authors")) {
                    ForEach(Credits.authors) { author in
                        VStack(alignment: .leading, spacing: 4) {
                            Text(author.name)
                            Text(author.role).font(.caption).foregroundStyle(.secondary)
                        }
                    }
                }
                block(jmLocalized("about.contributors")) {
                    Text("\(jmLocalized("about.contributorsNote")):").font(.caption).foregroundStyle(.secondary)
                    Text(Credits.contributors.joined(separator: ", "))
                }
                block(jmLocalized("about.patterns")) {
                    ForEach(Credits.patternLines, id: \.self) { Text($0).font(.callout) }
                }
                block(jmLocalized("about.copyright")) {
                    ForEach(Credits.copyrights, id: \.self) { Text($0).font(.caption) }
                    Text(jmLocalized("about.license")).font(.caption).foregroundStyle(.secondary)
                }
            }
            .frame(maxWidth: .infinity, alignment: .leading)
        }
        .accessibilityIdentifier("about")
    }

    private func block(_ title: String? = nil, @ViewBuilder content: () -> some View) -> some View {
        VStack(alignment: .leading, spacing: 12) {
            if let title { Text(title).font(.headline) }
            content()
        }
        .frame(maxWidth: .infinity, alignment: .leading)
        .padding(16)
        .focusable()
    }
}
