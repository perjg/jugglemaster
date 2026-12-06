import JugglerKit
import SwiftUI

/// Sidebar + juggler on iPad and Mac; the compact layout on iPhone (also large iPhones in landscape, which
/// report a regular width) and narrow iPad windows.
struct RootView: View {
    let model: JugglerModel
    let panels: AppPanels

    #if os(iOS)
    @Environment(\.horizontalSizeClass) private var horizontalSizeClass
    @Environment(\.verticalSizeClass) private var verticalSizeClass
    #endif
    @State private var columns = NavigationSplitViewVisibility.all

    var body: some View {
        #if os(iOS)
        if horizontalSizeClass == .compact || verticalSizeClass == .compact {
            CompactRootView(model: model, panels: panels)
        } else {
            splitView
        }
        #else
        splitView
        #endif
    }

    private var splitView: some View {
        NavigationSplitView(columnVisibility: $columns) {
            MenuView(model: model, panels: panels)
                .navigationTitle(jmLocalized("title"))
                .navigationSplitViewColumnWidth(min: 280, ideal: 320, max: 400)
        } detail: {
            JugglerStage(model: model, panels: panels)
                .background(.black)
                #if os(iOS)
            .toolbar(.hidden, for: .navigationBar)
                #endif
        }
        .navigationSplitViewStyle(.balanced)
        .onChange(of: panels.menuRequest) {
            if panels.menuRequest != nil { columns = .all }
        }
    }
}
