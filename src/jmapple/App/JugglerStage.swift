import JugglerKit
import SwiftUI

/// The interactive juggler with the web's overlays: siteswap on top, camera presets at the bottom and
/// zoom + share in the top-right corner (pinch-only zoom with a reset button, under the previous and next
/// pattern buttons, when `compact`).
struct JugglerStage: View {
    let model: JugglerModel
    var compact = false
    /// The siteswap and title across the top, which a side diagram starts below.
    @State private var topOverlayHeight: CGFloat = 0

    var body: some View {
        // Controls stay inside the safe area; the juggler extends under the bars (vertical only on iPad
        // and Mac, where the floating sidebar is a leading inset)
        Color.clear
            .background {
                JugglerView(model: model, interactive: true)
                    .onContinuousHover { _ in model.noteInput() }
                    .simultaneousGesture(DragGesture(minimumDistance: 0).onChanged { _ in model.noteInput() })
                    .ignoresSafeArea(edges: compact ? .all : .vertical)
            }
            .overlay(alignment: .top) {
                VStack(spacing: 6) {
                    if model.showSiteswap {
                        SiteswapOverlay(rows: model.siteswap)
                            .accessibilityIdentifier("siteswapOverlay")
                    }
                    PatternTitle(model.randomTitle)
                }
                .padding(.top, 12)
                .onGeometryChange(for: CGFloat.self) {
                    $0.size.height
                } action: {
                    topOverlayHeight = $0
                }
                .allowsHitTesting(false)
            }
            .overlay(alignment: .bottom) {
                VStack(spacing: 8) {
                    if model.diagramSide == .bottom {
                        DiagramStrip(model: model)
                            .frame(maxWidth: 900)
                            .padding(.horizontal, 10)
                            .padding(.trailing, compact ? 42 : 0)
                    }
                    CameraPresetsBar(model: model)
                        .hiddenWhenIdle(model)
                }
                .padding(.bottom, 10)
            }
            .overlay(alignment: model.diagramSide == .left ? .leading : .trailing) {
                // down a side, clear of the zoom buttons on the right and the sidebar button on the left, and
                // above the camera presets
                if model.diagramSide != .bottom {
                    DiagramStrip(model: model)
                        .frame(maxHeight: 760)
                        // below the siteswap and title, and below the paused badge on the left
                        .padding(.top, max(topOverlayHeight + 8, model.diagramSide == .left ? 58 : 10))
                        .padding(.bottom, 56)
                        .padding(.leading, model.diagramSide == .left ? (compact ? 10 : 54) : 0)
                        .padding(.trailing, model.diagramSide == .right ? 62 : 0)
                }
            }
            .overlay(alignment: compact ? .bottomTrailing : .topTrailing) {
                VStack(alignment: .trailing, spacing: 8) {
                    if compact {
                        VStack(spacing: 8) {
                            OverlayIconButton("chevron.left", label: jmLocalized("menu.patternPrevious")) {
                                model.stepPattern(by: -1)
                            }
                            .accessibilityIdentifier("previousPattern")
                            OverlayIconButton("chevron.right", label: jmLocalized("menu.patternNext")) {
                                model.stepPattern(by: 1)
                            }
                            .accessibilityIdentifier("nextPattern")
                        }
                        .disabled(!model.canStepPattern)
                        .opacity(model.canStepPattern ? 1 : 0.4)
                        OverlayIconButton("arrow.counterclockwise", label: jmLocalized("zoom.zoomReset")) {
                            model.resetZoom()
                        }
                    } else {
                        ZoomControls(model: model)
                    }
                    ShareButton(model: model)
                    OverlayIconButton(
                        model.isRandomizing ? "shuffle.circle.fill" : "shuffle", label: jmLocalized("menu.randomize")
                    ) {
                        model.toggleRandomizing()
                    }
                    .accessibilityValue(model.isRandomizing ? jmLocalized("menu.on") : jmLocalized("menu.off"))
                    .accessibilityIdentifier("randomize")
                    .disabled(model.library == nil)
                }
                .padding(10)
                .padding(.bottom, compact ? 44 : 0)
                .hiddenWhenIdle(model)
            }
            .overlay(alignment: .topLeading) {
                if model.isPaused {
                    Image(systemName: "pause.fill")
                        .foregroundStyle(.white)
                        .padding(8)
                        .background(overlayBackground, in: RoundedRectangle(cornerRadius: 4))
                        .padding(10)
                        .padding(.leading, compact ? 0 : 44)
                }
            }
            .focusable()
            .focusEffectDisabled()
            .onKeyPress(phases: .down) { _ in
                model.noteInput()
                return .ignored
            }
            .onKeyPress(.space) {
                model.togglePause()
                return .handled
            }
    }
}

extension View {
    /// Fades the view out while `model.controlsHidden` (Randomize without input).
    func hiddenWhenIdle(_ model: JugglerModel) -> some View {
        opacity(model.controlsHidden ? 0 : 1)
            .allowsHitTesting(!model.controlsHidden)
            .animation(.easeInOut(duration: 0.6), value: model.controlsHidden)
    }
}

/// A single icon button styled like the web overlay controls.
struct OverlayIconButton: View {
    let symbol: String
    let label: String
    let action: () -> Void

    init(_ symbol: String, label: String, action: @escaping () -> Void) {
        self.symbol = symbol
        self.label = label
        self.action = action
    }

    var body: some View {
        Button(action: action) {
            Image(systemName: symbol)
                .font(.system(size: 16))
                .frame(width: 26, height: 26)
                .padding(3)
                .background(overlayBackground, in: RoundedRectangle(cornerRadius: 4))
                .foregroundStyle(.white)
        }
        .buttonStyle(.plain)
        .accessibilityLabel(label)
        .help(label)
        #if os(iOS)
        .hoverEffect()
        #endif
    }
}

/// Opens the pattern sheet with the share link, QR code, copy and print (web: ShareButton.tsx).
struct ShareButton: View {
    let model: JugglerModel

    @State private var sheetSource: PatternSheetSource?

    var body: some View {
        OverlayIconButton("square.and.arrow.up", label: jmLocalized("share.share")) {
            sheetSource = PatternSheetSource(model: model)
        }
        .accessibilityIdentifier("share")
        .sheet(item: $sheetSource) { source in
            PatternSheetScreen(source: source)
        }
    }
}
