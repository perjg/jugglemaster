import JugglerKit
import SwiftUI

/// What the app shows beside the juggler: the menu, the pattern info, the share sheet and the help. The quick
/// bar, the keyboard and the menu bar run commands through `run(_:model:)`.
@MainActor
@Observable
final class AppPanels {
    /// Where to open the menu, focusing a field for text entry.
    enum MenuField: Hashable {
        case siteswap
        case search
        case settings
    }

    struct MenuRequest: Equatable {
        var field: MenuField
        var serial: Int
    }

    /// The compact layout's menu (a sheet, or a side panel in landscape).
    var isMenuOpen = false
    /// The pending destination until the menu displays it.
    private(set) var menuRequest: MenuRequest?
    var info: PatternInfo?
    var sheetSource: PatternSheetSource?
    var isHelpShown = false

    @ObservationIgnored private var requests = 0

    /// While a sheet is up the juggler's keys are left alone.
    var isShowingSheet: Bool { info != nil || sheetSource != nil || isHelpShown }

    func run(_ command: Command, model: JugglerModel) {
        model.noteInput()
        guard !model.run(command) else { return }
        switch command {
        case .patternBrowser: openMenu(on: .search)
        case .siteswapEntry: openMenu(on: .siteswap)
        case .info: info = model.patternInfo
        case .share: sheetSource = PatternSheetSource(model: model)
        case .help: isHelpShown = true
        case .fullScreen:
            #if os(macOS)
            NSApp.mainWindow?.toggleFullScreen(nil)
            #endif
        default: break
        }
    }

    func openMenu(on field: MenuField) {
        requests += 1
        isMenuOpen = true
        menuRequest = MenuRequest(field: field, serial: requests)
    }

    func menuRequestHandled() {
        menuRequest = nil
    }
}
