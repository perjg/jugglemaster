import JugglerKit
import SwiftUI

/// iPhone (and narrow iPad windows): full-screen juggler with a floating menu button. The menu is a
/// sheet in portrait, keeping the juggler visible and interactive above its medium detent, and a side
/// panel in landscape.
struct CompactRootView: View {
    let model: JugglerModel
    @Bindable var panels: AppPanels

    static let mediumDetent = PresentationDetent.fraction(0.45)

    @Environment(\.verticalSizeClass) private var verticalSizeClass
    @State private var detent = CompactRootView.mediumDetent

    private var isLandscape: Bool { verticalSizeClass == .compact }

    var body: some View {
        GeometryReader { geometry in
            HStack(spacing: 0) {
                if isLandscape && panels.isMenuOpen {
                    NavigationStack {
                        MenuView(model: model, panels: panels, stepsPatterns: false)
                            .navigationTitle(jmLocalized("title"))
                            .toolbar {
                                Button(jmLocalized("menu.close"), systemImage: "xmark") { panels.isMenuOpen = false }
                            }
                    }
                    .frame(width: min(360, geometry.size.width * 0.45))
                    .transition(.move(edge: .leading))
                }
                JugglerStage(model: model, panels: panels, compact: true)
                    .frame(height: stageHeight(in: geometry), alignment: .top)
                    .frame(maxHeight: .infinity, alignment: .top)
                    .overlay(alignment: .bottomLeading) {
                        if !(isLandscape && panels.isMenuOpen) {
                            OverlayIconButton("line.3.horizontal", label: jmLocalized("menu.menu")) {
                                panels.isMenuOpen = true
                            }
                            .padding(10)
                            .accessibilityIdentifier("menuButton")
                            .hiddenWhenIdle(model)
                        }
                    }
            }
        }
        .background(.black)
        .animation(.easeInOut(duration: 0.2), value: panels.isMenuOpen)
        // Rotating to landscape dismisses the sheet; the menu stays open as the side panel
        .sheet(
            isPresented: Binding(
                get: { panels.isMenuOpen && !isLandscape }, set: { if !isLandscape { panels.isMenuOpen = $0 } })
        ) {
            MenuView(model: model, panels: panels, stepsPatterns: false) {
                if detent == .large { panels.isMenuOpen = false }
            }
            .presentationDetents([Self.mediumDetent, .large], selection: $detent)
            .presentationBackgroundInteraction(.enabled(upThrough: Self.mediumDetent))
            .presentationDragIndicator(.visible)
        }
        .sensoryFeedback(.selection, trigger: model.objectType)
        .sensoryFeedback(.selection, trigger: model.cameraPreset) { _, preset in preset != nil }
        .sensoryFeedback(.selection, trigger: model.renderMode)
    }

    /// Above the sheet at its medium detent, so the juggler stays centered in what is visible.
    private func stageHeight(in geometry: GeometryProxy) -> CGFloat {
        guard panels.isMenuOpen, !isLandscape, detent == Self.mediumDetent else { return geometry.size.height }
        return (geometry.size.height + geometry.safeAreaInsets.bottom) * 0.55
    }
}
