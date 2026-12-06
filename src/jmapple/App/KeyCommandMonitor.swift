#if os(macOS)
import AppKit
import SwiftUI

/// The juggler window's single-key shortcuts (`Command.forKey`): keys pressed in its window, without Command,
/// Control or Option, while no text is being edited and no sheet is up, go to `onKey`, which says whether it
/// used the key.
struct KeyCommandMonitor: NSViewRepresentable {
    let onKey: (String) -> Bool

    func makeNSView(context: Context) -> MonitorView {
        MonitorView()
    }

    func updateNSView(_ view: MonitorView, context: Context) {
        view.onKey = onKey
    }

    final class MonitorView: NSView {
        var onKey: (String) -> Bool = { _ in false }
        private var monitor: Any?

        override func viewDidMoveToWindow() {
            super.viewDidMoveToWindow()
            if let monitor {
                NSEvent.removeMonitor(monitor)
                self.monitor = nil
            }
            guard window != nil else { return }
            monitor = NSEvent.addLocalMonitorForEvents(matching: .keyDown) { [weak self] event in
                let used = MainActor.assumeIsolated {
                    guard let self, let window = self.window, event.window === window, window.attachedSheet == nil,
                        !(window.firstResponder is NSText),
                        event.modifierFlags.isDisjoint(with: [.command, .control, .option]),
                        let characters = event.characters
                    else { return false }
                    return self.onKey(characters)
                }
                return used ? nil : event
            }
        }
    }
}
#endif
