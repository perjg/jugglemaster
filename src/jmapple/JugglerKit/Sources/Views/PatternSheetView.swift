import JMKit
import SwiftUI

#if os(iOS)
import UIKit
#elseif os(macOS)
import AppKit
import PDFKit
#endif

/// What a pattern sheet shows, read from the engine when it opens.
public struct PatternSheetSource: Identifiable {
    public let id = UUID()
    public var name: String
    public var site: String
    public var notation: String
    public var url: URL
    public var sheet: PatternSheet
    public var diagram: Diagram
    /// Per juggler, the colour its body is drawn in (nil when the jugglers are not coloured).
    public var jugglerColors: [Int?]

    @MainActor
    public init?(model: JugglerModel) {
        guard let current = model.patternSheet, let diagram = model.diagram else { return nil }
        name = current.name
        site = current.site
        notation = model.state.pattern
        url = model.shareURL
        sheet = current.sheet
        self.diagram = diagram
        jugglerColors = (0..<current.sheet.jugglers).map { model.jugglerColor($0) }
    }
}

/// The pattern's start, throws, passing names and causal diagram (web: PatternSheet.tsx). `print` lays it out
/// for paper, black on white with the QR code and link; `scale` sizes it for the Apple TV.
public struct PatternSheetContent: View {
    let source: PatternSheetSource
    var print = false
    var scale: CGFloat = 1

    public init(source: PatternSheetSource, print: Bool = false, scale: CGFloat = 1) {
        self.source = source
        self.print = print
        self.scale = scale
    }

    private var sheet: PatternSheet { source.sheet }
    private var passing: Bool { sheet.jugglers > 1 }
    private func font(_ size: CGFloat, mono: Bool = false) -> Font {
        .system(size: size * scale, design: mono ? .monospaced : .default)
    }
    private var textSize: CGFloat { print ? 11 : 12 }

    public var body: some View {
        VStack(alignment: .leading, spacing: 12 * scale) {
            HStack(alignment: .top, spacing: 16) {
                VStack(alignment: .leading, spacing: 3 * scale) {
                    Text(verbatim: source.name).font(font(print ? 18 : 16).bold())
                    if source.site != source.name {
                        Text(verbatim: source.site).font(font(11, mono: true))
                    }
                    Text(verbatim: facts).font(font(textSize, mono: true)).foregroundStyle(.secondary)
                    Text(verbatim: startText).font(font(textSize, mono: true))
                }
                .frame(maxWidth: .infinity, alignment: .leading)
                if print, let qr = ShareQRCode.makeImage(for: source.url) {
                    VStack(spacing: 4) {
                        Image(decorative: qr, scale: 1).interpolation(.none).resizable().frame(width: 96, height: 96)
                        Text(jmLocalized("share.scanHint")).font(.system(size: 8)).foregroundStyle(.secondary)
                    }
                }
            }
            if print {
                table
            } else {
                ScrollView(.horizontal) { table.fixedSize() }.scrollBounceBehavior(.basedOnSize, axes: .horizontal)
            }
            legend
            if print {
                SheetCausalDiagram(diagram: source.diagram, colors: diagramColors, scale: scale)
            } else {
                // narrow screens scroll the diagram rather than crowd its labels
                ScrollView(.horizontal) {
                    SheetCausalDiagram(diagram: source.diagram, colors: diagramColors, scale: scale)
                        .containerRelativeFrame(.horizontal) { width, _ in
                            max(width, SheetCausalDiagram.minWidth(source.diagram, scale: scale))
                        }
                }
                .scrollBounceBehavior(.basedOnSize, axes: .horizontal)
            }
            if print {
                Text(verbatim: source.url.absoluteString).font(.system(size: 8, design: .monospaced))
                    .foregroundStyle(.secondary)
            }
        }
    }

    private var facts: String {
        var parts = [
            sheet.objects == 1
                ? jmLocalized("sheet.objectsOne") : String(format: jmLocalized("sheet.objects"), sheet.objects)
        ]
        if passing { parts.append(String(format: jmLocalized("sheet.jugglers"), sheet.jugglers)) }
        parts.append(String(format: jmLocalized("sheet.period"), sheet.period))
        return parts.joined(separator: " · ")
    }

    /// Who throws first: "A starts with the right hand", or for one juggler "Start with the right hand".
    private var startText: String {
        func hands(_ first: Int) -> String {
            first == 3
                ? jmLocalized("sheet.bothHands")
                : first == 2 ? jmLocalized("sheet.leftHand") : jmLocalized("sheet.rightHand")
        }
        if !passing { return String(format: jmLocalized("sheet.startSolo"), hands(sheet.rows[0].first)) }
        var groups: [(first: Int, who: [String])] = []
        for (j, row) in sheet.rows.enumerated() where row.first != 0 {
            if let i = groups.firstIndex(where: { $0.first == row.first }) {
                groups[i].who.append(PatternSheet.letter(j))
            } else {
                groups.append((row.first, [PatternSheet.letter(j)]))
            }
        }
        return groups.map { group in
            let who =
                group.who.count == 1
                ? group.who[0]
                : String(
                    format: jmLocalized("sheet.and"), group.who.dropLast().joined(separator: ", "), group.who.last ?? ""
                )
            return String(
                format: jmLocalized(group.who.count == 1 ? "sheet.startsOne" : "sheet.startsMany"), who,
                hands(group.first))
        }.joined(separator: ". ")
    }

    private var table: some View {
        Grid(alignment: .leading, horizontalSpacing: 14 * scale, verticalSpacing: 2 * scale) {
            GridRow {
                if passing { Text(verbatim: "") }
                Text(jmLocalized("sheet.start"))
                Text(jmLocalized("sheet.throws"))
                if passing { Text(jmLocalized("sheet.words")) }
            }
            .foregroundStyle(.secondary)
            ForEach(sheet.rows.indices, id: \.self) { j in
                let row = sheet.rows[j]
                GridRow(alignment: .firstTextBaseline) {
                    if passing {
                        Text(verbatim: PatternSheet.letter(j)).bold().foregroundStyle(jugglerColor(j))
                    }
                    Text(verbatim: "\(row.start[0])|\(row.start[1])")
                    throwsText(row)
                    if passing {
                        Text(
                            verbatim: row.beats.map { PatternSheet.text($0) { $0.word.isEmpty ? $0.value : $0.word } }
                                .joined(separator: "  ")
                        )
                        .font(font(textSize))
                    }
                }
            }
        }
        .font(font(textSize, mono: true))
    }

    /// The throws with their pass marks lowered: "4.5pₓ"
    private func throwsText(_ row: PatternSheet.Row) -> Text {
        let small = font(textSize * 0.75, mono: true)
        var text = Text(verbatim: "")
        for (k, beat) in row.beats.enumerated() {
            if k > 0 { text = text + Text(verbatim: "  ") }
            let pieces = beatPieces(beat)
            for piece in pieces {
                text =
                    text
                    + (piece.lowered
                        ? Text(verbatim: piece.text).font(small).baselineOffset(-3 * scale)
                        : Text(verbatim: piece.text))
            }
        }
        return text
    }

    private func beatPieces(_ beat: PatternSheet.Beat) -> [(text: String, lowered: Bool)] {
        func throwPieces(_ t: PatternSheet.Throw) -> [(String, Bool)] {
            var out = [(t.value + (t.pass ? "p" : ""), false)]
            if !t.to.isEmpty || !t.mark.isEmpty { out.append((t.to + t.mark, true)) }
            return out
        }
        func hand(_ list: [PatternSheet.Throw]) -> [(String, Bool)] {
            switch list.count {
            case 0: return [("0", false)]
            case 1: return throwPieces(list[0])
            default:
                var out: [(String, Bool)] = [("[", false)]
                for (i, t) in list.enumerated() {
                    if i > 0 { out.append(("/", false)) }
                    out += throwPieces(t)
                }
                return out + [("]", false)]
            }
        }
        guard beat.count > 1 else { return hand(beat[0]).map { ($0.0, $0.1) } }
        var out: [(String, Bool)] = [("(", false)]
        for (i, h) in beat.enumerated() {
            if i > 0 { out.append((",", false)) }
            out += hand(h)
        }
        return (out + [(")", false)]).map { ($0.0, $0.1) }
    }

    @ViewBuilder private var legend: some View {
        let marks = sheet.usedMarks
        let words = passing ? sheet.usedWords : []
        if !marks.isEmpty || !words.isEmpty {
            Grid(alignment: .leading, horizontalSpacing: 12 * scale, verticalSpacing: 1 * scale) {
                ForEach(marks, id: \.self) { mark in
                    GridRow {
                        Text(verbatim: mark).font(font(textSize, mono: true))
                        Text(jmLocalized(mark == "X" ? "sheet.crossing" : "sheet.straight"))
                    }
                }
                ForEach(words, id: \.self) { word in
                    GridRow {
                        Text(verbatim: word)
                        Text(jmLocalized(String.LocalizationValue(stringLiteral: "sheet.word." + word)))
                    }
                }
            }
            .font(font(textSize))
            .foregroundStyle(.secondary)
        }
    }

    private func jugglerColor(_ juggler: Int) -> Color {
        guard !print, source.jugglerColors.indices.contains(juggler), let rgb = source.jugglerColors[juggler] else {
            return .primary
        }
        return Color(rgb: rgb)
    }

    private var diagramColors: SheetCausalDiagram.Colors {
        SheetCausalDiagram.Colors(
            ink: .primary, rule: .secondary.opacity(0.5), single: .secondary,
            pass: print ? Color(rgb: 0x0369A1) : Color(rgb: 0x0284C7),
            jugglers: (0..<sheet.jugglers).map(jugglerColor))
    }
}

/// The pattern's causal diagram from its first throw, still (the strip's scrolls past "now").
struct SheetCausalDiagram: View {
    struct Colors {
        var ink: Color
        var rule: Color
        var single: Color
        var pass: Color
        var jugglers: [Color]
    }

    let diagram: Diagram
    let colors: Colors
    var scale: CGFloat = 1

    private var rows: Int { diagram.jugglers + diagram.sync.filter { $0 }.count }

    /// Room for each beat's label, over the beats the timeline shows (Diagram.timeline)
    static func minWidth(_ diagram: Diagram, scale: CGFloat) -> CGFloat {
        let timeline = Diagram.timeline(period: diagram.period, width: 1)
        return (42 + 40 * (timeline.before + timeline.after)) * scale
    }

    var body: some View {
        Canvas { context, size in draw(in: context, size: size) }
            .frame(height: (30 + 56 * CGFloat(rows)) * scale)
            .accessibilityHidden(true)
    }

    private func draw(in context: GraphicsContext, size: CGSize) {
        let gutter = (diagram.jugglers > 1 ? 26 : 14) * scale
        let inset = gutter + 16 * scale
        let width = size.width / scale - inset / scale - 4
        let height = size.height / scale
        // "now" placed so that time 0 is at the left edge, then moved past the row labels
        let before = Diagram.timeline(period: diagram.period, width: width).before
        let layout = CausalLayout(diagram: diagram, now: before, width: width, height: height)
        func at(_ p: CGPoint) -> CGPoint { CGPoint(x: p.x * scale + inset, y: p.y * scale) }
        func label(_ text: String, _ color: Color) -> Text {
            Text(verbatim: text).font(.system(size: 11 * scale, design: .monospaced)).foregroundStyle(color)
        }

        for row in layout.rows {
            var path = Path()
            path.move(to: CGPoint(x: gutter, y: row.y * scale))
            path.addLine(to: CGPoint(x: size.width, y: row.y * scale))
            context.stroke(path, with: .color(colors.rule), lineWidth: 1)
            var x = 3 * scale
            if diagram.jugglers > 1 {
                let color = colors.jugglers.indices.contains(row.juggler) ? colors.jugglers[row.juggler] : colors.ink
                context.draw(
                    label(PatternSheet.letter(row.juggler), color), at: CGPoint(x: x, y: row.y * scale),
                    anchor: .leading)
                x += 9 * scale
            }
            if let hand = row.hand {
                context.draw(
                    label(hand == 0 ? "R" : "L", colors.ink), at: CGPoint(x: x, y: row.y * scale), anchor: .leading)
            }
        }

        var clipped = context
        clipped.clip(to: Path(CGRect(x: gutter, y: 0, width: size.width - gutter, height: size.height)))
        for arrow in layout.arrows {
            let color = arrow.pass ? colors.pass : colors.single
            let (from, control, to) = (at(arrow.from), at(arrow.control), at(arrow.to))
            var path = Path()
            path.move(to: from)
            path.addQuadCurve(to: to, control: control)
            clipped.stroke(path, with: .color(color), lineWidth: 1.5 * scale)
            let angle = atan2(to.y - control.y, to.x - control.x)
            let tip = CGPoint(x: to.x - 4 * scale * cos(angle), y: to.y - 4 * scale * sin(angle))
            var head = Path()
            head.move(to: tip)
            for side in [-0.4, 0.4] {
                head.addLine(
                    to: CGPoint(x: tip.x - 7 * scale * cos(angle + side), y: tip.y - 7 * scale * sin(angle + side)))
            }
            head.closeSubpath()
            clipped.fill(head, with: .color(color))
        }
        for node in layout.nodes {
            let point = at(node.at)
            let r = 2.5 * scale
            clipped.fill(
                Path(ellipseIn: CGRect(x: point.x - r, y: point.y - r, width: 2 * r, height: 2 * r)),
                with: .color(colors.ink))
            // labels away from the arrows between jugglers: above the rows in the top half, below in the bottom half
            let side = diagram.jugglers > 1 ? (node.at.y < height / 2 ? -1 : 1) : node.labelSide
            clipped.draw(label(node.label, colors.ink), at: CGPoint(x: point.x, y: point.y + side * 10 * scale))
        }
    }
}

#if os(iOS) || os(macOS)
/// The pattern sheet with the link, QR code, copy and print buttons, shown from Share.
public struct PatternSheetScreen: View {
    let source: PatternSheetSource

    @Environment(\.dismiss) private var dismiss
    @State private var copied: String?

    public init(source: PatternSheetSource) {
        self.source = source
    }

    public var body: some View {
        VStack(alignment: .leading, spacing: 12) {
            HStack {
                Spacer()
                Button {
                    dismiss()
                } label: {
                    Label(jmLocalized("sheet.close"), systemImage: "xmark").labelStyle(.iconOnly)
                }
                .buttonStyle(.borderless)
                .keyboardShortcut(.cancelAction)
                .accessibilityIdentifier("closePatternSheet")
            }
            ScrollView {
                PatternSheetContent(source: source)
                    .frame(maxWidth: .infinity, alignment: .leading)
            }
            Divider()
            HStack(alignment: .top, spacing: 12) {
                ShareQRCode(url: source.url)
                    .frame(width: 80, height: 80)
                    .accessibilityIdentifier("shareQR")
                Text(verbatim: source.url.absoluteString)
                    .font(.caption2.monospaced())
                    .foregroundStyle(.secondary)
                    .textSelection(.enabled)
                    .frame(maxWidth: .infinity, alignment: .leading)
            }
            buttons
                .lineLimit(1)
                .frame(maxWidth: .infinity, alignment: .trailing)
        }
        .padding()
        #if os(macOS)
        .frame(minWidth: 680, idealWidth: 720, minHeight: 520, idealHeight: 620)
        #endif
    }

    private var buttons: some View {
        ViewThatFits(in: .horizontal) {
            HStack {
                copyButtons
                shareButtons
            }.fixedSize(horizontal: true, vertical: false)
            VStack(alignment: .trailing) {
                HStack { copyButtons }
                HStack { shareButtons }
            }
            VStack(alignment: .trailing) {
                copyButtons
                shareButtons
            }
        }
        .task(id: copied) {
            guard copied != nil else { return }
            try? await Task.sleep(for: .seconds(2))
            if !Task.isCancelled { copied = nil }
        }
    }

    private var copyButtons: some View {
        ForEach(["share.copyLink", "share.copySite"], id: \.self) { key in
            Button {
                if key == "share.copyLink" {
                    copyToPasteboard(source.url)
                } else {
                    #if os(iOS)
                    UIPasteboard.general.string = source.notation
                    #else
                    NSPasteboard.general.clearContents()
                    NSPasteboard.general.setString(source.notation, forType: .string)
                    #endif
                }
                copied = key
            } label: {
                Label(
                    jmLocalized(key: copied == key ? "share.copied" : key),
                    systemImage: copied == key ? "checkmark" : "doc.on.doc")
            }
            .buttonStyle(.bordered)
            .accessibilityIdentifier(key)
        }
    }

    private var shareButtons: some View {
        Group {
            ShareLink(item: source.url) {
                Label(jmLocalized("share.share"), systemImage: "square.and.arrow.up")
            }
            .buttonStyle(.bordered)
            Button {
                printSheet(source)
            } label: {
                Label(jmLocalized("sheet.print"), systemImage: "printer")
            }
            .buttonStyle(.borderedProminent)
            .accessibilityIdentifier("printPatternSheet")
        }
    }
}

public func copyToPasteboard(_ url: URL) {
    #if os(iOS)
    UIPasteboard.general.url = url
    #else
    NSPasteboard.general.clearContents()
    NSPasteboard.general.setString(url.absoluteString, forType: .string)
    #endif
}

/// A4 in points, and the margin round the sheet.
private let pageSize = CGSize(width: 595, height: 842)
private let pageMargin: CGFloat = 40

/// The printed sheet as a one-page PDF, black on white.
@MainActor
func patternSheetPDF(_ source: PatternSheetSource) -> Data? {
    let content = PatternSheetContent(source: source, print: true)
        .frame(width: pageSize.width - 2 * pageMargin, alignment: .topLeading)
        .environment(\.colorScheme, .light)
        .foregroundStyle(.black)
    let renderer = ImageRenderer(content: content)
    renderer.proposedSize = ProposedViewSize(width: pageSize.width - 2 * pageMargin, height: nil)
    let data = NSMutableData()
    renderer.render { size, render in
        var box = CGRect(
            origin: .zero,
            size: CGSize(width: pageSize.width, height: max(pageSize.height, size.height + 2 * pageMargin)))
        guard let consumer = CGDataConsumer(data: data as CFMutableData),
            let pdf = CGContext(consumer: consumer, mediaBox: &box, nil)
        else { return }
        pdf.beginPDFPage(nil)
        pdf.translateBy(x: pageMargin, y: box.height - pageMargin - size.height)
        render(pdf)
        pdf.endPDFPage()
        pdf.closePDF()
    }
    return data.length > 0 ? data as Data : nil
}

/// Opens the system print dialog for the sheet.
@MainActor
func printSheet(_ source: PatternSheetSource) {
    guard let pdf = patternSheetPDF(source) else { return }
    #if os(iOS)
    let controller = UIPrintInteractionController.shared
    let info = UIPrintInfo(dictionary: nil)
    info.outputType = .general
    info.jobName = source.name
    controller.printInfo = info
    controller.printingItem = pdf
    controller.present(animated: true)
    #else
    guard let document = PDFDocument(data: pdf),
        let operation = document.printOperation(
            for: NSPrintInfo.shared, scalingMode: .pageScaleDownToFit, autoRotate: false)
    else { return }
    operation.jobTitle = source.name
    operation.runModal(for: NSApp.keyWindow ?? NSWindow(), delegate: nil, didRun: nil, contextInfo: nil)
    #endif
}
#endif
