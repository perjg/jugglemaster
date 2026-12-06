import JugglerKit
import SwiftUI

/// Every command and its key, from the command table, in its groups (web: HelpOverlay.tsx).
struct HelpView: View {
    @Environment(\.dismiss) private var dismiss

    var body: some View {
        VStack(alignment: .leading, spacing: 0) {
            HStack {
                Text(Command.help.title).font(.title3.weight(.semibold))
                Spacer()
                Button {
                    dismiss()
                } label: {
                    Label(jmLocalized("sheet.close"), systemImage: "xmark").labelStyle(.iconOnly)
                }
                .buttonStyle(.borderless)
                .keyboardShortcut(.cancelAction)
                .accessibilityIdentifier("closeHelp")
            }
            .padding([.horizontal, .top])
            Form {
                ForEach(Command.Group.allCases, id: \.self) { group in
                    Section(group.title) {
                        ForEach(Command.available.filter { $0.group == group }) { command in
                            LabeledContent(command.title) {
                                KeyCap(command.keyLabel)
                            }
                        }
                    }
                }
            }
            .formStyle(.grouped)
        }
        .accessibilityIdentifier("help")
        #if os(macOS)
        .frame(minWidth: 420, idealWidth: 460, minHeight: 480, idealHeight: 640)
        #endif
    }
}

/// A key as printed on the keyboard.
private struct KeyCap: View {
    let label: String

    init(_ label: String) {
        self.label = label
    }

    var body: some View {
        Text(label)
            .font(.caption.monospaced())
            .foregroundStyle(.primary)
            .frame(minWidth: 18)
            .padding(.horizontal, 6)
            .padding(.vertical, 2)
            .background(.quaternary, in: RoundedRectangle(cornerRadius: 4))
            .overlay(RoundedRectangle(cornerRadius: 4).stroke(.secondary.opacity(0.4), lineWidth: 1))
    }
}
