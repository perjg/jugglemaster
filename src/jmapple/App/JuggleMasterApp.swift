import JugglerKit
import SwiftUI

@main
struct JuggleMasterApp: App {
    @State private var model = JugglerModel()
    @State private var panels = AppPanels()

    var body: some Scene {
        // One window: the engine and its GL state are process-wide
        #if os(macOS)
        Window(jmLocalized("title"), id: "main") {
            content
                .frame(minWidth: 820, minHeight: 520)
        }
        .windowResizability(.contentMinSize)
        .commands { JugglerCommands(model: model, panels: panels) }

        Window(jmLocalized("about.aboutApp"), id: "about") {
            Form { AboutSections() }
                .formStyle(.grouped)
                .frame(width: 480, height: 600)
        }
        .windowResizability(.contentSize)
        #else
        WindowGroup {
            content
        }
        .commands { JugglerCommands(model: model, panels: panels) }
        #endif
    }

    private var content: some View {
        RootView(model: model, panels: panels)
            .keepDisplayAwake(whileRandomizing: model)
            .task { await model.loadLibrary() }
            .onOpenURL { url in model.load(AppState(url: url)) }
    }
}

/// Menu bar (Mac) and hardware keyboard (iPad) commands.
struct JugglerCommands: Commands {
    let model: JugglerModel
    let panels: AppPanels
    #if os(macOS)
    @Environment(\.openWindow) private var openWindow
    #endif

    var body: some Commands {
        #if os(macOS)
        CommandGroup(replacing: .appInfo) {
            Button(jmLocalized("about.aboutApp")) { openWindow(id: "about") }
        }
        #endif
        CommandMenu(jmLocalized("commands.juggler")) {
            Button(jmLocalized("menu.patternPrevious")) { model.stepPattern(by: -1) }
                .keyboardShortcut("[", modifiers: .command)
                .disabled(!model.canStepPattern)
            Button(jmLocalized("menu.patternNext")) { model.stepPattern(by: 1) }
                .keyboardShortcut("]", modifiers: .command)
                .disabled(!model.canStepPattern)
            item(.previousCategory, "[", [.command, .shift])
                .disabled(model.library == nil)
            item(.nextCategory, "]", [.command, .shift])
                .disabled(model.library == nil)
            Divider()
            Button(model.isPaused ? jmLocalized("control.play") : jmLocalized("control.pause")) {
                model.togglePause()
            }
            .keyboardShortcut("p", modifiers: [.command, .option])
            item(.nextThrow, "n", [.command, .option])
            item(.nextFrame, ";", [.command, .option])
            item(.slower, ",", [.command, .option])
            item(.faster, ".", [.command, .option])
            item(.baseSpeed, "/", [.command, .option])
            item(.nextObject, "o", [.command, .option])
            Button(jmLocalized("menu.autoRotate")) { model.toggleAutoRotate() }
                .keyboardShortcut("r", modifiers: [.command, .option])
            item(.favorite, "b", [.command, .option])
            item(.randomize, "s", [.command, .option])
                .disabled(model.library == nil)
            Divider()
            Button("2D") { model.setRenderMode(.twoD) }
                .keyboardShortcut("2", modifiers: .command)
            Button("3D") { model.setRenderMode(.threeD) }
                .keyboardShortcut("3", modifiers: .command)
            Divider()
            ForEach(Array(model.cameraPresets.enumerated()), id: \.element) { index, preset in
                Button(preset.title) { model.setCameraPreset(preset) }
                    .keyboardShortcut(KeyEquivalent(Character("\(index + 1)")), modifiers: [.command, .option])
            }
            Picker(
                jmLocalized("camera.motion"), selection: Binding(get: { model.camera }, set: { model.camera = $0 })
            ) {
                ForEach(AppState.CameraMotion.allCases, id: \.self) {
                    Text(JugglerModel.cameraMotionTitle($0)).tag($0)
                }
            }
            item(.cameraMotion, "v", [.command, .option])
            Picker(
                jmLocalized("camera.follow"), selection: Binding(get: { model.follow }, set: { model.follow = $0 })
            ) {
                ForEach(model.followChoices, id: \.self) { Text(JugglerModel.followTitle($0)).tag($0) }
            }
            .disabled(model.jugglerCount < 2)
            item(.follow, "j", [.command, .option])
                .disabled(model.jugglerCount < 2)
            Divider()
            Button(jmLocalized("zoom.zoomIn")) { model.zoomIn() }
                .keyboardShortcut("+", modifiers: .command)
            Button(jmLocalized("zoom.zoomOut")) { model.zoomOut() }
                .keyboardShortcut("-", modifiers: .command)
            Button(jmLocalized("zoom.zoomReset")) { model.resetZoom() }
                .keyboardShortcut("0", modifiers: .command)
            Divider()
            item(.info, "i", .command)
            item(.share, "l", [.command, .option])
            item(.help, "/", .command)
        }
    }

    /// A command from the command table, with a shortcut for the menu bar and the iPad's keyboard.
    private func item(_ command: Command, _ key: KeyEquivalent, _ modifiers: EventModifiers) -> some View {
        Button(command.title) { panels.run(command, model: model) }
            .keyboardShortcut(key, modifiers: modifiers)
    }
}
