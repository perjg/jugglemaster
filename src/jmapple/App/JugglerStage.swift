import JugglerKit
import SwiftUI

/// The interactive juggler with the web's overlays: the siteswap on top and the quick bar at the bottom. Keys
/// from the command table run their commands while it is shown (on iPhone and iPad once it has the focus).
struct JugglerStage: View {
    let model: JugglerModel
    let panels: AppPanels
    var compact = false
    /// The siteswap and title across the top, which a side diagram starts below.
    @State private var topOverlayHeight: CGFloat = 0
    @State private var barHeight: CGFloat = 0
    @FocusState private var isFocused: Bool

    var body: some View {
        // Controls stay inside the safe area; the juggler extends under the bars (vertical only on iPad
        // and Mac, where the floating sidebar is a leading inset)
        Color.clear
            .background {
                JugglerView(model: model, interactive: true)
                    .onContinuousHover { _ in model.noteInput() }
                    .simultaneousGesture(
                        DragGesture(minimumDistance: 0).onChanged { _ in
                            model.noteInput()
                            isFocused = true
                        }
                    )
                    .ignoresSafeArea(edges: compact ? .all : .vertical)
            }
            .overlay(alignment: .top) {
                VStack(spacing: 6) {
                    if model.showSiteswap {
                        SiteswapOverlay(rows: model.siteswap)
                            .accessibilityIdentifier("siteswapOverlay")
                    }
                    PatternTitle(model.patternTitle)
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
                    }
                    QuickBar(model: model, panels: panels)
                        // clear of the compact layout's menu button
                        .padding(.leading, compact ? 56 : 6)
                        .padding(.trailing, 6)
                        .onGeometryChange(for: CGFloat.self) {
                            $0.size.height
                        } action: {
                            barHeight = $0
                        }
                        .hiddenWhenIdle(model)
                }
                .padding(.bottom, compact ? 10 : 6)
            }
            .overlay(alignment: model.diagramSide == .left ? .leading : .trailing) {
                // down a side, clear of the sidebar button on the left and above the quick bar
                if model.diagramSide != .bottom {
                    DiagramStrip(model: model)
                        .frame(maxHeight: 760)
                        // below the siteswap and title, and below the paused badge on the left
                        .padding(.top, max(topOverlayHeight + 8, model.diagramSide == .left ? 58 : 10))
                        .padding(.bottom, max(56, barHeight + 18))
                        .padding(.leading, model.diagramSide == .left ? (compact ? 10 : 54) : 0)
                        .padding(.trailing, model.diagramSide == .right ? 10 : 0)
                }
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
            #if os(macOS)
        .background {
            KeyCommandMonitor { characters in
                model.noteInput()
                return runKey(characters)
            }
        }
        #else
        .focusable()
        .focusEffectDisabled()
        .focused($isFocused)
        .onAppear { isFocused = true }
        .onKeyPress(phases: .down) { press in
            model.noteInput()
            guard press.modifiers.isDisjoint(with: [.command, .control, .option]) else { return .ignored }
            return runKey(press.characters) ? .handled : .ignored
        }
        #endif
        .sheet(item: Binding(get: { panels.info }, set: { panels.info = $0 })) { info in
            PatternInfoScreen(info: info)
        }
        .sheet(item: Binding(get: { panels.sheetSource }, set: { panels.sheetSource = $0 })) { source in
            PatternSheetScreen(source: source)
        }
        .sheet(isPresented: Binding(get: { panels.isHelpShown }, set: { panels.isHelpShown = $0 })) {
            HelpView()
        }
    }

    /// Runs the command for a single key; false for other keys, and while a sheet is up.
    private func runKey(_ characters: String) -> Bool {
        guard !panels.isShowingSheet, characters.count == 1, let key = characters.first,
            let command = Command.forKey(key)
        else { return false }
        panels.run(command, model: model)
        return true
    }
}

extension View {
    /// Fades the view out while `model.controlsHidden` (Randomize without input).
    func hiddenWhenIdle(_ model: JugglerModel) -> some View {
        let hidden = model.controlsHidden && !model.isPaused
        return opacity(hidden ? 0 : 1)
            .allowsHitTesting(!hidden)
            .animation(.easeInOut(duration: 0.6), value: hidden)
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
