import SwiftUI

/// The current pattern as a diagram along the bottom of the stage, or down one side, scrolling past a "now"
/// line (web: DiagramStrip.tsx). `scale` sizes it for the Apple TV.
public struct DiagramStrip: View {
    let model: JugglerModel
    let scale: CGFloat

    public init(model: JugglerModel, scale: CGFloat = 1) {
        self.model = model
        self.scale = scale
    }

    public var body: some View {
        if let mode = model.diagramMode, let diagram = model.diagram {
            let thickness = diagram.stripHeight(mode) * scale
            let vertical = model.diagramSide != .bottom
            TimelineView(.animation) { _ in
                DiagramCanvas(
                    model: model, mode: mode, diagram: diagram, now: model.diagramTime, scale: scale,
                    vertical: vertical)
            }
            .frame(width: vertical ? thickness : nil, height: vertical ? nil : thickness)
            .background(overlayBackground, in: RoundedRectangle(cornerRadius: 4))
            #if os(tvOS)
            .allowsHitTesting(false)
            #else
            .overlay {
                GeometryReader { geometry in
                    Color.clear
                    .contentShape(Rectangle())
                    .onTapGesture { location in
                        // layouts run time along x; a vertical strip has it along y
                        let point = vertical ? CGPoint(x: location.y, y: location.x) : location
                        let size =
                            vertical
                            ? CGSize(width: geometry.size.height, height: geometry.size.width) : geometry.size
                        tap(at: point, size: size, mode: mode, diagram: diagram)
                    }
                }
            }
            #endif
            .accessibilityElement()
            .accessibilityLabel(JugglerModel.diagramTitle(mode))
            .accessibilityIdentifier("diagramStrip")
        }
    }
}

extension DiagramStrip {
    /// Only a stationary diagram needs a hit test.
    fileprivate func tap(at point: CGPoint, size: CGSize, mode: DiagramMode, diagram: Diagram) {
        guard model.isPaused else {
            model.tapDiagram(throwAt: nil)
            return
        }
        let now = model.diagramTime
        let time: Double? =
            switch mode {
            case .ladder:
                Diagram.node(
                    in: LadderLayout(diagram: diagram, now: now, width: size.width, height: size.height).nodes,
                    at: point)?.time
            case .causal:
                Diagram.node(
                    in: CausalLayout(diagram: diagram, now: now, width: size.width, height: size.height).nodes,
                    at: point)?.time
            }
        model.tapDiagram(throwAt: time)
    }
}

/// One frame of the strip. `now` is a stored value so that each tick of the timeline redraws the canvas.
private struct DiagramCanvas: View {
    let model: JugglerModel
    let mode: DiagramMode
    let diagram: Diagram
    let now: Double
    let scale: CGFloat
    let vertical: Bool

    var body: some View {
        Canvas { context, canvasSize in
            // the layout's size: along time, then across the rows
            let size = vertical ? CGSize(width: canvasSize.height, height: canvasSize.width) : canvasSize
            var drawing = Drawing(
                context: context, size: size, scale: scale, jugglers: diagram.jugglers,
                coloring: model.diagramColoring, vertical: vertical)
            drawing.colors = (0..<diagram.jugglers).map {
                model.jugglerColor($0).map(Color.init(rgb:)) ?? .white
            }
            let objects = model.diagramColoring == .object ? model.diagramObjects : nil
            switch mode {
            case .ladder:
                let layout = LadderLayout(
                    diagram: diagram, now: now, width: size.width, height: size.height, objects: objects)
                drawing.labelRoom = Drawing.rowGap(layout.rails.map(\.y), across: size.height)
                drawing.draw(layout)
                drawing.ring(layout.nodes, at: model.diagramPauseTarget)
            case .causal:
                let layout = CausalLayout(
                    diagram: diagram, now: now, width: size.width, height: size.height, objects: objects)
                drawing.labelRoom = Drawing.rowGap(layout.rows.map(\.y), across: size.height)
                drawing.draw(layout)
                drawing.ring(layout.nodes, at: model.diagramPauseTarget)
            }
        }
    }
}

/// Draws a layout into the strip's canvas. Layouts run time along x and the rows along y, in `size`; a
/// vertical strip draws them with the axes swapped.
private struct Drawing {
    let context: GraphicsContext
    let size: CGSize
    let scale: CGFloat
    let jugglers: Int
    let coloring: DiagramColoring
    let vertical: Bool
    /// The jugglers' letters are drawn in these when several pass.
    var colors: [Color] = []
    /// Across a vertical strip, the room each row's labels have before they reach the next row's.
    var labelRoom = CGFloat.infinity

    /// The narrowest gap between neighbouring rows, or all of `across` for a single row.
    static func rowGap(_ ys: [Double], across: CGFloat) -> CGFloat {
        let sorted = Set(ys).sorted()
        return zip(sorted, sorted.dropFirst()).map { CGFloat($1 - $0) }.reduce(across, min)
    }

    static let rail = Color.white.opacity(0.45)
    static let rung = Color.white.opacity(0.12)
    static let plainThrow = Color.white.opacity(0.75)
    static let pass = Color(rgb: 0x7DD3FC)

    init(
        context: GraphicsContext, size: CGSize, scale: CGFloat, jugglers: Int, coloring: DiagramColoring,
        vertical: Bool
    ) {
        self.context = context
        self.size = size
        self.scale = scale
        self.jugglers = jugglers
        self.coloring = coloring
        self.vertical = vertical
    }

    /// A layout point where it is drawn.
    private func at(_ point: CGPoint) -> CGPoint {
        vertical ? CGPoint(x: point.y, y: point.x) : point
    }

    private func quadCurve(from: CGPoint, control: CGPoint, to: CGPoint) -> Path {
        var path = Path()
        path.move(to: at(from))
        path.addQuadCurve(to: at(to), control: at(control))
        return path
    }

    private func throwColor(beats: Double, pass: Bool, object: Int? = nil) -> Color {
        switch (coloring, object) {
        case (.throw, _): Color(rgb: Diagram.valueColor(beats: beats))
        case (.object, let rgb?): Color(rgb: rgb)
        default: pass ? Self.pass : Self.plainThrow
        }
    }

    /// Room for the row labels before the rows start: at the left, or at the top of a vertical strip.
    private var gutter: CGFloat { (vertical ? 16 : jugglers > 1 ? 26 : 14) * scale }

    func draw(_ layout: LadderLayout) {
        for i in stride(from: 0, to: layout.rails.count, by: 2) {
            let (right, left) = (layout.rails[i], layout.rails[i + 1])
            var rungs = Path()
            for x in layout.rungs {
                rungs.move(to: at(CGPoint(x: x, y: right.y)))
                rungs.addLine(to: at(CGPoint(x: x, y: left.y)))
            }
            context.stroke(rungs, with: .color(Self.rung), lineWidth: scale)
        }

        for rail in layout.rails {
            line(from: CGPoint(x: gutter, y: rail.y), to: CGPoint(x: size.width, y: rail.y), Self.rail, scale)
            rowLabel(juggler: rail.juggler, hand: rail.hand == 0 ? "R" : "L", y: rail.y)
        }

        for curve in layout.curves {
            let path = quadCurve(from: curve.from, control: curve.control, to: curve.to)
            let style = StrokeStyle(lineWidth: 1.5 * scale, dash: curve.kind == .hold ? [3 * scale, 3 * scale] : [])
            let color = throwColor(beats: curve.beats, pass: curve.kind == .pass, object: curve.objectColor)
            context.stroke(path, with: .color(color), style: style)
        }

        for curve in layout.curves {
            guard let object = curve.object else { continue }
            let color =
                coloring == .plain
                ? Color.white : throwColor(beats: curve.beats, pass: false, object: curve.objectColor)
            context.fill(dot(at: at(object), radius: 3.5), with: .color(color))
        }

        for node in layout.nodes {
            self.node(at: node.at, label: node.label, current: node.current, labelSide: node.labelSide)
        }
        nowLine(layout.nowX)
    }

    func draw(_ layout: CausalLayout) {
        for row in layout.rows {
            line(from: CGPoint(x: gutter, y: row.y), to: CGPoint(x: size.width, y: row.y), Self.rung, scale)
            rowLabel(juggler: row.juggler, hand: row.hand.map { $0 == 0 ? "R" : "L" } ?? "", y: row.y)
        }

        for arrow in layout.arrows {
            let color =
                arrow.current
                ? activeThrowColor : throwColor(beats: arrow.beats, pass: arrow.pass, object: arrow.objectColor)
            let path = quadCurve(from: arrow.from, control: arrow.control, to: arrow.to)
            context.stroke(path, with: .color(color), lineWidth: 1.5 * scale)
            context.fill(arrowHead(control: at(arrow.control), to: at(arrow.to)), with: .color(color))
        }

        for node in layout.nodes {
            self.node(at: node.at, label: node.label, current: node.current, labelSide: node.labelSide)
        }
        nowLine(layout.nowX)
    }

    /// A ring around the throw the animation will pause at.
    func ring(_ nodes: [some DiagramNode], at target: Double?) {
        guard let target else { return }
        for node in nodes where Diagram.sameTime(node.time, target) {
            context.stroke(dot(at: at(node.at), radius: 7), with: .color(activeThrowColor), lineWidth: 1.5 * scale)
        }
    }

    /// The row's letters: at the left of a row, or across the top of a vertical strip above it.
    private func rowLabel(juggler: Int, hand: String, y: CGFloat) {
        let letter = jugglers > 1 ? UnicodeScalar(65 + juggler).map { String(Character($0)) } : nil
        var x = vertical ? y - (letter == nil ? 0 : 3.5 * scale) : 3 * scale
        let top = vertical ? 8 * scale : y
        let anchor: UnitPoint = vertical ? .center : .leading
        if let letter {
            let color = colors.indices.contains(juggler) ? colors[juggler] : .white
            context.draw(label(letter, color: color), at: CGPoint(x: x, y: top), anchor: anchor)
            x += (vertical ? 7 : 11) * scale
        }
        context.draw(label(hand, color: Self.rail), at: CGPoint(x: x, y: top), anchor: anchor)
    }

    /// A vertical strip's rows are too close for labels beside them, so its labels go just before the throw, below
    /// the row labels and inside the strip, smaller if wider than it.
    private func node(at layoutPoint: CGPoint, label text: String, current: Bool, labelSide: Double) {
        let point = at(layoutPoint)
        let color = current ? activeThrowColor : .white
        context.fill(dot(at: point, radius: current ? 4 : 2.5), with: .color(color))
        guard vertical else {
            context.draw(
                label(text, color: color), at: CGPoint(x: point.x, y: point.y + labelSide * 10 * scale))
            return
        }
        guard point.y - 9 * scale >= gutter + 6 * scale else { return }
        let across = size.height
        let room = min(across, labelRoom) - 4 * scale
        let unbounded = CGSize(width: CGFloat.infinity, height: .infinity)
        var resolved = context.resolve(label(text, color: color))
        var width = resolved.measure(in: unbounded).width
        if width > room {
            let fontSize = max(6 * scale, (11 * scale * room / width).rounded(.down))
            resolved = context.resolve(
                Text(verbatim: text).font(.system(size: fontSize, design: .monospaced)).foregroundStyle(color))
            width = resolved.measure(in: unbounded).width
        }
        let half = min(width, room) / 2 + 2 * scale
        context.draw(resolved, at: CGPoint(x: min(max(point.x, half), across - half), y: point.y - 9 * scale))
    }

    private func nowLine(_ x: CGFloat) {
        line(from: CGPoint(x: x, y: 0), to: CGPoint(x: x, y: size.height), activeThrowColor, 1.5 * scale)
    }

    /// A straight line between two layout points.
    private func line(from: CGPoint, to: CGPoint, _ color: Color, _ width: CGFloat) {
        var path = Path()
        path.move(to: at(from))
        path.addLine(to: at(to))
        context.stroke(path, with: .color(color), lineWidth: width)
    }

    private func dot(at point: CGPoint, radius: CGFloat) -> Path {
        let r = radius * scale
        return Path(ellipseIn: CGRect(x: point.x - r, y: point.y - r, width: 2 * r, height: 2 * r))
    }

    /// A head at `to`, pointing along the curve's last direction and stopping short of the node there.
    private func arrowHead(control: CGPoint, to: CGPoint) -> Path {
        let angle = atan2(to.y - control.y, to.x - control.x)
        let tip = CGPoint(x: to.x - 4 * scale * cos(angle), y: to.y - 4 * scale * sin(angle))
        var path = Path()
        path.move(to: tip)
        for side in [-0.4, 0.4] {
            path.addLine(
                to: CGPoint(x: tip.x - 7 * scale * cos(angle + side), y: tip.y - 7 * scale * sin(angle + side)))
        }
        path.closeSubpath()
        return path
    }

    private func label(_ text: String, color: Color) -> Text {
        Text(verbatim: text).font(.system(size: 11 * scale, design: .monospaced)).foregroundStyle(color)
    }
}
