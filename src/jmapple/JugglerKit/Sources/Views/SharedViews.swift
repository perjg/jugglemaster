import CoreImage
import CoreImage.CIFilterBuiltins
import JMKit
import SwiftUI

/// Translucent backing used by the overlays on top of the juggler (web: rgba(0,0,0,0.45)).
public let overlayBackground = Color.black.opacity(0.45)
/// The highlighted throw in the siteswap overlay (web: #ff4444).
public let activeThrowColor = Color(red: 1, green: 0x44 / 255, blue: 0x44 / 255)

/// The current siteswap with the throw being animated in red, and in a routine the part being juggled on a
/// faint red ground; passing patterns written per juggler get a row per juggler, labelled A, B, … in the
/// juggler's colour.
public struct SiteswapOverlay: View {
    let rows: [SiteswapDisplay]
    let fontSize: CGFloat

    public init(rows: [SiteswapDisplay], fontSize: CGFloat = 16) {
        self.rows = rows
        self.fontSize = fontSize
    }

    public var body: some View {
        if let first = rows.first, !first.site.isEmpty {
            VStack(alignment: .leading, spacing: 0) {
                ForEach(rows.indices, id: \.self) { index in
                    text(for: rows[index])
                }
            }
            .font(.system(size: fontSize, design: .monospaced))
            .foregroundStyle(.white)
            .padding(.horizontal, fontSize * 0.75)
            .padding(.vertical, fontSize * 0.25)
            .background(overlayBackground, in: RoundedRectangle(cornerRadius: 4))
            .accessibilityElement(children: .ignore)
            .accessibilityLabel(rows.map(\.site).joined(separator: "\n"))
        }
    }

    private func text(for row: SiteswapDisplay) -> Text {
        let line = Text(
            row.pieces.reduce(into: AttributedString()) { line, piece in
                var text = AttributedString(piece.text)
                if piece.thrown { text.foregroundColor = activeThrowColor }
                if piece.inPart { text.backgroundColor = activeThrowColor.opacity(0.22) }
                line += text
            })
        guard let juggler = row.juggler, let scalar = UnicodeScalar(65 + juggler) else { return line }
        let label = Text(verbatim: String(Character(scalar)) + " ").bold()
            .foregroundStyle(Color(rgb: row.color ?? 0xFFFFFF))
        return label + line
    }
}

extension Color {
    /// A colour from 0xRRGGBB.
    init(rgb: Int) {
        self.init(
            red: Double((rgb >> 16) & 0xFF) / 255, green: Double((rgb >> 8) & 0xFF) / 255,
            blue: Double(rgb & 0xFF) / 255)
    }
}

/// The name of a pattern Randomize or the screensaver just picked, shown under the siteswap for `duration`
/// and then faded out.
public struct PatternTitle: View {
    public static let duration: Duration = .seconds(5)

    let title: String?
    let fontSize: CGFloat

    public init(_ title: String?, fontSize: CGFloat = 16) {
        self.title = title
        self.fontSize = fontSize
    }

    public var body: some View {
        ZStack {
            if let title {
                Text(title)
                    .font(.system(size: fontSize * 0.85))
                    .foregroundStyle(.white)
                    .lineLimit(1)
                    .padding(.horizontal, fontSize * 0.75)
                    .padding(.vertical, fontSize * 0.2)
                    .background(overlayBackground, in: RoundedRectangle(cornerRadius: 4))
                    .transition(.opacity)
                    .accessibilityIdentifier("patternTitle")
            }
        }
        .animation(.easeInOut(duration: 1), value: title)
    }
}

/// The kinds of object as icons (Default only for JuggleSaver patterns), and under them the styles of the kinds
/// juggled (Random last), for clubs then their decorations; with stylesFirst the styles are above, so the kind is
/// chosen nearest a bar below.
public struct ObjectTypePicker: View {
    let model: JugglerModel
    let iconSize: CGFloat
    let stylesFirst: Bool

    public init(model: JugglerModel, iconSize: CGFloat = 36, stylesFirst: Bool = false) {
        self.model = model
        self.iconSize = iconSize
        self.stylesFirst = stylesFirst
    }

    public var body: some View {
        VStack(alignment: .leading, spacing: 8) {
            if stylesFirst {
                ForEach(styledKinds.reversed(), id: \.self) { styles(of: $0, decorationsFirst: true) }
                kinds
            } else {
                kinds
                ForEach(styledKinds, id: \.self) { styles(of: $0, decorationsFirst: false) }
            }
        }
    }

    /// The kind chosen, or while the site's own objects are, the kinds juggled.
    private var styledKinds: [ObjectType] {
        let kind = model.displayedObjectType.kind
        return kind == .default ? model.juggledKinds : [kind]
    }

    private var kinds: some View {
        HStack(spacing: 4) {
            ForEach(model.availableObjectTypes, id: \.self) { type in
                let selected = model.displayedObjectType.kind == type
                Button {
                    model.chooseObjectType(type)
                } label: {
                    ObjectIcon(type)
                        .frame(width: iconSize, height: iconSize)
                        .frame(maxWidth: .infinity)
                        .overlay(alignment: .bottom) {
                            if selected {
                                Capsule().frame(width: iconSize * 0.6, height: 3).offset(y: 6)
                            }
                        }
                }
                .accessibilityLabel(type.kindTitle)
                .help(type.kindTitle)
                .accessibilityAddTraits(selected ? .isSelected : [])
                .modifier(SelectableButtonStyle(selected: selected))
            }
        }
    }

    @ViewBuilder private func styles(of kind: ObjectType, decorationsFirst: Bool) -> some View {
        switch kind {
        case .ball:
            choices(
                kind.stylesTitle, Self.randomLast(AppState.BallStyle.allCases), chosen: model.ballStyle, name: \.title
            ) {
                model.ballStyle = $0
            }
        case .club:
            if decorationsFirst { decorations }
            choices(
                kind.stylesTitle, Self.randomLast(AppState.ClubStyle.allCases), chosen: model.clubStyle, name: \.title
            ) {
                model.clubStyle = $0
            }
            if !decorationsFirst { decorations }
        case .ring:
            choices(
                kind.stylesTitle, Self.randomLast(AppState.RingStyle.allCases), chosen: model.ringStyle, name: \.title
            ) {
                model.ringStyle = $0
            }
        default:
            EmptyView()
        }
    }

    /// A kind's styles with Random, the first, moved last.
    private static func randomLast<Style>(_ styles: [Style]) -> [Style] { Array(styles.dropFirst()) + styles.prefix(1) }

    private var decorations: some View {
        choices(
            jmLocalized("menu.objectDecoration"), AppState.Decoration.allCases, chosen: model.decoration, name: \.title
        ) {
            model.decoration = $0
        }
    }

    private func choices<Item: Hashable>(
        _ title: String, _ items: [Item], chosen: Item, name: @escaping (Item) -> String,
        choose: @escaping (Item) -> Void
    ) -> some View {
        VStack(alignment: .leading, spacing: 4) {
            Text(title).font(.caption).foregroundStyle(.secondary)
            LazyVGrid(columns: Array(repeating: GridItem(.flexible(), spacing: 4), count: 3), spacing: 4) {
                ForEach(items, id: \.self) { item in
                    let selected = chosen == item
                    Button {
                        choose(item)
                    } label: {
                        Text(name(item))
                            .lineLimit(1)
                            .minimumScaleFactor(0.7)
                            .frame(maxWidth: .infinity)
                    }
                    .accessibilityLabel(name(item))
                    .accessibilityAddTraits(selected ? .isSelected : [])
                    .modifier(SelectableButtonStyle(selected: selected))
                }
            }
        }
    }
}

/// Prominent when selected, bordered otherwise (the web's default/outline buttons).
struct SelectableButtonStyle: ViewModifier {
    let selected: Bool

    func body(content: Content) -> some View {
        if selected {
            content.buttonStyle(.borderedProminent)
        } else {
            content.buttonStyle(.bordered)
        }
    }
}

/// Title and detail of a recent siteswap.
public struct RecentSiteswapLabel: View {
    let item: RecentSiteswap

    public init(_ item: RecentSiteswap) {
        self.item = item
    }

    public var body: some View {
        HStack {
            OneLineText(item.site).font(.body.monospaced())
            Spacer(minLength: 8)
            Text(item.style).font(.caption).foregroundStyle(.secondary)
        }
    }
}

/// Title and category of a recent library pattern.
public struct RecentPatternLabel: View {
    let item: RecentPattern
    let category: String

    /// `category` is the library's label for it (`JugglerModel.categoryLabel(of:)`).
    public init(_ item: RecentPattern, category: String) {
        self.item = item
        self.category = category
    }

    // a long site, or one that places its throws, is left out
    private var shownSite: String? {
        let placed = item.data.contains("@(") || item.data.contains(">(")
        return item.name == item.data || item.data.count > 24 || placed ? nil : item.data
    }

    public var body: some View {
        VStack(alignment: .leading, spacing: 2) {
            OneLineText(shownSite.map { "\(item.name) (\($0))" } ?? item.name)
            OneLineText(category).font(.caption).foregroundStyle(.secondary)
        }
    }
}

/// One line of text that shows all of it in a tooltip (Mac, or a pointer on iPad) when it is cut short.
public struct OneLineText: View {
    let text: String

    public init(_ text: String) {
        self.text = text
    }

    public var body: some View {
        ViewThatFits(in: .horizontal) {
            Text(text).lineLimit(1).fixedSize(horizontal: true, vertical: false)
            Text(text).lineLimit(1).help(text)
        }
    }
}

/// QR code for `url`, black on white.
public struct ShareQRCode: View {
    let url: URL

    @State private var image: CGImage?

    public init(url: URL) {
        self.url = url
    }

    public var body: some View {
        Group {
            if let image {
                Image(image, scale: 1, label: Text(jmLocalized("share.scanHint")))
                    .interpolation(.none)
                    .resizable()
                    .aspectRatio(1, contentMode: .fit)
                    .padding(8)
                    .background(.white)
            } else {
                Color.clear
            }
        }
        .task(id: url) { image = Self.makeImage(for: url) }
    }

    private static let context = CIContext()

    static func makeImage(for url: URL) -> CGImage? {
        let filter = CIFilter.qrCodeGenerator()
        filter.message = Data(url.absoluteString.utf8)
        filter.correctionLevel = "M"
        guard let output = filter.outputImage else { return nil }
        return context.createCGImage(output, from: output.extent)
    }
}

/// Seconds per Randomize pattern: a slider, or minus/plus buttons on tvOS, which has none.
public struct RandomizeIntervalControl: View {
    @Bindable var model: JugglerModel

    public init(model: JugglerModel) {
        self.model = model
    }

    private var range: ClosedRange<Int> { PatternShuffler.intervalRange }
    private var step: Int { PatternShuffler.intervalStep }
    private var title: String { "\(model.randomizeInterval) s" }

    public var body: some View {
        #if os(tvOS)
        HStack(spacing: 16) {
            Text(jmLocalized("menu.randomizeInterval"))
            Spacer()
            Button {
                model.randomizeInterval = max(range.lowerBound, model.randomizeInterval - step)
            } label: {
                Image(systemName: "minus")
            }
            .disabled(model.randomizeInterval <= range.lowerBound)
            .accessibilityLabel("\(jmLocalized("menu.randomizeInterval")) −")
            .accessibilityIdentifier("intervalDown")
            Text(title)
                .monospacedDigit()
                .frame(minWidth: 110)
                .accessibilityIdentifier("intervalValue")
            Button {
                model.randomizeInterval = min(range.upperBound, model.randomizeInterval + step)
            } label: {
                Image(systemName: "plus")
            }
            .disabled(model.randomizeInterval >= range.upperBound)
            .accessibilityLabel("\(jmLocalized("menu.randomizeInterval")) +")
            .accessibilityIdentifier("intervalUp")
        }
        #else
        VStack(alignment: .leading) {
            LabeledContent(jmLocalized("menu.randomizeInterval")) {
                Text(title).monospacedDigit()
            }
            Slider(
                value: Binding(
                    get: { Double(model.randomizeInterval) },
                    set: { model.randomizeInterval = Int($0.rounded()) }),
                in: Double(range.lowerBound)...Double(range.upperBound), step: Double(step)
            )
            .accessibilityLabel(jmLocalized("menu.randomizeInterval"))
            .accessibilityIdentifier("randomizeInterval")
        }
        .help(jmLocalized("menu.randomizeIntervalHint"))
        #endif
    }
}

/// How far apart the jugglers being fed stand: a slider, or minus/plus buttons on tvOS, which has none.
public struct FeedWidthControl: View {
    @Bindable var model: JugglerModel

    public init(model: JugglerModel) {
        self.model = model
    }

    public var body: some View {
        #if os(tvOS)
        HStack(spacing: 16) {
            Text(jmLocalized("menu.feedWidth"))
            Spacer()
            Button {
                model.feedWidth = max(0, model.feedWidth - 1)
            } label: {
                Image(systemName: "minus")
            }
            .disabled(model.feedWidth == 0)
            .accessibilityLabel("\(jmLocalized("menu.feedWidth")) −")
            .accessibilityIdentifier("feedNarrower")
            Text(model.feedWidthTitle(model.feedWidth))
                .monospacedDigit()
                .frame(minWidth: 110)
                .accessibilityIdentifier("feedWidthValue")
            Button {
                model.feedWidth = min(AppState.widestFeed, model.feedWidth + 1)
            } label: {
                Image(systemName: "plus")
            }
            .disabled(model.feedWidth == AppState.widestFeed)
            .accessibilityLabel("\(jmLocalized("menu.feedWidth")) +")
            .accessibilityIdentifier("feedWider")
        }
        #else
        VStack(alignment: .leading) {
            LabeledContent(jmLocalized("menu.feedWidth")) {
                Text(model.feedWidthTitle(model.feedWidth)).monospacedDigit()
            }
            Slider(
                value: Binding(get: { Double(model.feedWidth) }, set: { model.feedWidth = Int($0.rounded()) }),
                in: 0...Double(AppState.widestFeed), step: 1
            )
            .accessibilityLabel(jmLocalized("menu.feedWidth"))
            .accessibilityIdentifier("feedWidth")
        }
        #endif
    }
}
