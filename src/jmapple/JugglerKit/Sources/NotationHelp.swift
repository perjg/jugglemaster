import SwiftUI

/// Keeps the entry view and its draft in place while the reference is open.
public struct NotationHelpButton: View {
    @State private var isPresented = false

    public init() {}

    public var body: some View {
        Button {
            isPresented = true
        } label: {
            Image(systemName: "questionmark.circle")
                .contentShape(Rectangle())
        }
        .accessibilityLabel(jmLocalized("notation.title"))
        .accessibilityIdentifier("notationHelp")
        #if os(tvOS)
        .buttonBorderShape(.circle)
        .fullScreenCover(isPresented: $isPresented) { NotationHelp() }
        #else
        .buttonStyle(.borderless)
        .help(jmLocalized("notation.title"))
        .sheet(isPresented: $isPresented) { NotationHelp() }
        #endif
    }
}

private struct NotationHelp: View {
    @Environment(\.dismiss) private var dismiss
    @Environment(\.dynamicTypeSize) private var typeSize
    @ScaledMetric(relativeTo: .callout) private var exampleWidth = 148

    var body: some View {
        VStack(spacing: 0) {
            HStack {
                Text(jmLocalized("notation.title")).font(.title3.weight(.semibold))
                Spacer()
                Button {
                    dismiss()
                } label: {
                    Label(jmLocalized("sheet.close"), systemImage: "xmark").labelStyle(.iconOnly)
                }
                .accessibilityIdentifier("closeNotation")
                #if !os(tvOS)
                .buttonStyle(.borderless)
                .keyboardShortcut(.cancelAction)
                #endif
            }
            .padding()
            Divider()
            ScrollView {
                VStack(alignment: .leading, spacing: 18) {
                    group(jmLocalized("notation.basics")) {
                        row("531", jmLocalized("notation.beats"))
                        row("0 · 2", jmLocalized("notation.hold"))
                        row("[33]", jmLocalized("notation.multiplex"))
                        row("(4,4)", jmLocalized("notation.sync"))
                        row("(4x,4x)", jmLocalized("notation.cross"))
                    }
                    group(jmLocalized("notation.objects")) {
                        row("3b · 3c · 3r", jmLocalized("notation.props"))
                        row("5c*2", jmLocalized("notation.spins"))
                        row("3r!", jmLocalized("notation.pancake"))
                        row("4B · 4BB", jmLocalized("notation.bounce"))
                    }
                    group(jmLocalized("notation.passing")) {
                        row("J2:966", jmLocalized("notation.two"))
                        row("J3:8", jmLocalized("notation.three"))
                        row("3p 3", jmLocalized("notation.pass"))
                        row("4.5p 3 3", jmLocalized("notation.fraction"))
                        row("<3p 3 3|3p 3 3>", jmLocalized("notation.separate"))
                    }
                }
                .frame(maxWidth: .infinity, alignment: .leading)
                .padding()
            }
        }
        #if os(macOS)
        .frame(minWidth: 420, idealWidth: 510, minHeight: 360, idealHeight: 610)
        #elseif os(tvOS)
        .frame(maxWidth: 1380)
        .onExitCommand { dismiss() }
        #endif
    }

    private func group(_ title: String, @ViewBuilder rows: () -> some View) -> some View {
        VStack(alignment: .leading, spacing: 8) {
            Text(title).font(.headline).accessibilityAddTraits(.isHeader)
            rows()
        }
        #if os(tvOS)
        .focusable()
        #endif
    }

    private func row(_ example: String, _ description: String) -> some View {
        #if os(tvOS)
        let width: CGFloat = 350
        #else
        let width = exampleWidth
        #endif
        let layout =
            typeSize.isAccessibilitySize
            ? AnyLayout(VStackLayout(alignment: .leading, spacing: 4))
            : AnyLayout(HStackLayout(alignment: .firstTextBaseline, spacing: 12))
        return layout {
            Text(verbatim: example)
                .font(.callout.monospaced())
                .padding(.horizontal, 5).padding(.vertical, 2)
                .background(.quaternary, in: RoundedRectangle(cornerRadius: 4))
                .frame(minWidth: typeSize.isAccessibilitySize ? 0 : width, alignment: .leading)
            Text(description).font(.callout).foregroundStyle(.secondary)
                .fixedSize(horizontal: false, vertical: true)
        }
        .accessibilityElement(children: .combine)
    }
}
