import JugglerKit
import SwiftUI

@main
struct JuggleMasterApp: App {
    @State private var model = JugglerModel()

    var body: some Scene {
        // One window: the engine and its GL state are process-wide
        #if os(macOS)
        Window(jmLocalized("title"), id: "main") {
            content
                .frame(minWidth: 820, minHeight: 520)
        }
        .windowResizability(.contentMinSize)
        .commands { JugglerCommands(model: model) }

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
        .commands { JugglerCommands(model: model) }
        #endif
    }

    private var content: some View {
        RootView(model: model)
            .task { await model.loadLibrary() }
            .onOpenURL { url in model.load(AppState(url: url)) }
    }
}

/// Menu bar (Mac) and hardware keyboard (iPad) commands.
struct JugglerCommands: Commands {
    let model: JugglerModel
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
            Divider()
            Button(model.isPaused ? jmLocalized("control.play") : jmLocalized("control.pause")) {
                model.togglePause()
            }
            .keyboardShortcut("p", modifiers: [.command, .option])
            Button(jmLocalized("menu.autoRotate")) { model.toggleAutoRotate() }
                .keyboardShortcut("r", modifiers: [.command, .option])
            Toggle(
                jmLocalized("menu.randomize"), isOn: Binding(get: { model.isRandomizing }, set: model.setRandomizing)
            )
            .keyboardShortcut("s", modifiers: [.command, .option])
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
            Divider()
            Button(jmLocalized("zoom.zoomIn")) { model.zoomIn() }
                .keyboardShortcut("+", modifiers: .command)
            Button(jmLocalized("zoom.zoomOut")) { model.zoomOut() }
                .keyboardShortcut("-", modifiers: .command)
            Button(jmLocalized("zoom.zoomReset")) { model.resetZoom() }
                .keyboardShortcut("0", modifiers: .command)
        }
    }
}
