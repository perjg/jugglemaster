import SwiftUI

/// The details of the pattern being juggled: its site as written and as juggled, and its style
/// (web: PatternInfo.tsx).
public struct PatternInfo: Identifiable, Sendable {
    public let id = UUID()
    public var name: String
    /// The library category it is browsed in, nil for a typed siteswap.
    public var category: String?
    public var credits: [String]
    public var engine: EngineType
    public var objects: Int
    public var jugglers: Int
    /// The library version's height and dwell ratios for the engine juggling it.
    public var ratios: (hr: Double, dr: Double)?
    public var site: String
    public var shownSite: String
    public var juggledSite: String
    public var style: String
    /// The style's rows as a classic pattern file writes them.
    public var styleRows: [String]

    /// One labelled value of the info.
    public struct Item: Identifiable, Sendable {
        public var label: String
        public var text: String
        /// A site or style data, shown in a fixed-width font.
        public var isCode = false

        public var id: String { label }
    }

    /// What the info lists, in order: the shown and juggled sites only where they differ from the site.
    public var items: [Item] {
        var items: [Item] = []
        if let category { items.append(Item(label: jmLocalized("info.category"), text: category)) }
        if !credits.isEmpty {
            items.append(Item(label: jmLocalized("info.credits"), text: credits.joined(separator: ", ")))
        }
        items.append(
            Item(label: jmLocalized("info.engine"), text: engine == .juggleSaver ? "JuggleSaver" : "JuggleMaster"))
        if objects > 0 { items.append(Item(label: jmLocalized("info.objects"), text: String(objects))) }
        items.append(Item(label: jmLocalized("info.jugglers"), text: String(jugglers)))
        if let ratios {
            items.append(
                Item(label: jmLocalized("info.ratios"), text: "\(Self.number(ratios.hr)) / \(Self.number(ratios.dr))"))
        }
        items.append(Item(label: jmLocalized("info.site"), text: site, isCode: true))
        if shownSite != site { items.append(Item(label: jmLocalized("info.shownSite"), text: shownSite, isCode: true)) }
        if juggledSite != site && juggledSite != shownSite {
            items.append(Item(label: jmLocalized("info.juggledSite"), text: juggledSite, isCode: true))
        }
        items.append(Item(label: jmLocalized("info.style"), text: style))
        if !styleRows.isEmpty {
            items.append(
                Item(label: jmLocalized("info.styleData"), text: styleRows.joined(separator: "\n"), isCode: true))
        }
        return items
    }

    private static func number(_ value: Double) -> String {
        value.formatted(.number.precision(.fractionLength(0...3)))
    }
}

/// The pattern info's items under its name.
public struct PatternInfoContent: View {
    let info: PatternInfo
    var scale: CGFloat

    public init(info: PatternInfo, scale: CGFloat = 1) {
        self.info = info
        self.scale = scale
    }

    public var body: some View {
        VStack(alignment: .leading, spacing: 12 * scale) {
            Text(info.name).font(.headline)
            ForEach(info.items) { PatternInfoRow(item: $0) }
        }
    }
}

/// A labelled value of the pattern info.
public struct PatternInfoRow: View {
    let item: PatternInfo.Item

    public init(item: PatternInfo.Item) {
        self.item = item
    }

    public var body: some View {
        VStack(alignment: .leading, spacing: 2) {
            Text(item.label).font(.caption.weight(.medium)).foregroundStyle(.secondary)
            if item.isCode {
                Text(verbatim: item.text)
                    .font(.caption.monospaced())
                    .padding(.horizontal, 8)
                    .padding(.vertical, 4)
                    .frame(maxWidth: .infinity, alignment: .leading)
                    .background(.quaternary, in: RoundedRectangle(cornerRadius: 6))
                    #if !os(tvOS)
                .textSelection(.enabled)
                    #endif
            } else {
                Text(verbatim: item.text)
            }
        }
        .accessibilityElement(children: .combine)
    }
}

#if !os(tvOS)
/// The pattern info in a sheet with a close button.
public struct PatternInfoScreen: View {
    let info: PatternInfo

    @Environment(\.dismiss) private var dismiss

    public init(info: PatternInfo) {
        self.info = info
    }

    public var body: some View {
        VStack(alignment: .leading, spacing: 12) {
            HStack {
                Text(jmLocalized("info.title")).font(.title3.weight(.semibold))
                Spacer()
                Button {
                    dismiss()
                } label: {
                    Label(jmLocalized("sheet.close"), systemImage: "xmark").labelStyle(.iconOnly)
                }
                .buttonStyle(.borderless)
                .keyboardShortcut(.cancelAction)
                .accessibilityIdentifier("closePatternInfo")
            }
            ScrollView {
                PatternInfoContent(info: info)
                    .frame(maxWidth: .infinity, alignment: .leading)
            }
        }
        .padding()
        .accessibilityIdentifier("patternInfo")
        #if os(macOS)
        .frame(minWidth: 480, idealWidth: 560, minHeight: 360, idealHeight: 480)
        #endif
    }
}
#endif
