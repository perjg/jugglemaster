import SwiftUI

extension View {
    public func keepDisplayAwake(whileRandomizing model: JugglerModel) -> some View {
        modifier(RandomizeDisplay(playing: model.isRandomizing && !model.isPaused))
    }
}

private struct RandomizeDisplay: ViewModifier {
    let playing: Bool
    @Environment(\.scenePhase) private var phase
    #if os(macOS)
    @State private var activity: NSObjectProtocol?
    #else
    @State private var disabledByUs = false
    #endif

    func body(content: Content) -> some View {
        content
            .onChange(of: playing && phase == .active, initial: true) { _, awake in
                update(awake)
            }
            .onDisappear { update(false) }
    }

    private func update(_ awake: Bool) {
        #if os(macOS)
        if awake && activity == nil {
            activity = ProcessInfo.processInfo.beginActivity(
                options: .idleDisplaySleepDisabled, reason: jmLocalized("quickbar.randomize"))
        } else if !awake, let activity {
            ProcessInfo.processInfo.endActivity(activity)
            self.activity = nil
        }
        #else
        let app = UIApplication.shared
        if awake && !app.isIdleTimerDisabled {
            app.isIdleTimerDisabled = true
            disabledByUs = true
        } else if !awake && disabledByUs {
            app.isIdleTimerDisabled = false
            disabledByUs = false
        }
        #endif
    }
}
