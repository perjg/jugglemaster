import SwiftUI

/// The current pattern as a diagram along the bottom of the stage, scrolling past a "now" line
/// (web: DiagramStrip.tsx). `scale` sizes it for the Apple TV.
public struct DiagramStrip: View {
    let model: JugglerModel
    let scale: CGFloat

    public init(model: JugglerModel, scale: CGFloat = 1) {
        self.model = model
        self.scale = scale
    }

    public var body: some View {
        if let mode = model.diagramMode, let diagram = model.diagram {
            TimelineView(.animation) { _ in
                DiagramCanvas(model: model, mode: mode, diagram: diagram, now: model.diagramTime, scale: scale)
            }
            .frame(height: diagram.stripHeight(mode) * scale)
            .background(overlayBackground, in: RoundedRectangle(cornerRadius: 4))
            #if os(tvOS)
            .allowsHitTesting(false)
            #else
            .overlay {
                GeometryReader { geometry in
                    Color.clear
                    .contentShape(Rectangle())
                    .onTapGesture { location in
                        tap(at: location, size: geometry.size, mode: mode, diagram: diagram)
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
    /// Pauses when the tapped throw is made, or resumes when paused.
    fileprivate func tap(at point: CGPoint, size: CGSize, mode: DiagramMode, diagram: Diagram) {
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

    var body: some View {
        Canvas { context, size in
            var drawing = Drawing(
                context: context, size: size, scale: scale, jugglers: diagram.jugglers,
                coloring: model.diagramColoring)
            drawing.colors = (0..<diagram.jugglers).map {
                model.jugglerColor($0).map(Color.init(rgb:)) ?? .white
            }
            let objects = model.diagramColoring == .object ? model.diagramObjects : nil
            switch mode {
            case .ladder:
                let layout = LadderLayout(
                    diagram: diagram, now: now, width: size.width, height: size.height, objects: objects)
                drawing.draw(layout)
                drawing.ring(layout.nodes, at: model.diagramPauseTarget)
            case .causal:
                let layout = CausalLayout(
                    diagram: diagram, now: now, width: size.width, height: size.height, objects: objects)
                drawing.draw(layout)
                drawing.ring(layout.nodes, at: model.diagramPauseTarget)
            }
        }
    }
}

/// Draws a layout into the strip's canvas.
private struct Drawing {
    let context: GraphicsContext
    let size: CGSize
    let scale: CGFloat
    let jugglers: Int
    let coloring: DiagramColoring
    /// The jugglers' letters are drawn in these when several pass.
    var colors: [Color] = []

    static let rail = Color.white.opacity(0.45)
    static let rung = Color.white.opacity(0.12)
    static let plainThrow = Color.white.opacity(0.75)
    static let pass = Color(rgb: 0x7DD3FC)

    init(context: GraphicsContext, size: CGSize, scale: CGFloat, jugglers: Int, coloring: DiagramColoring) {
        self.context = context
        self.size = size
        self.scale = scale
        self.jugglers = jugglers
        self.coloring = coloring
    }

    private func throwColor(beats: Double, pass: Bool, object: Int? = nil) -> Color {
        switch (coloring, object) {
        case (.throw, _): Color(rgb: Diagram.valueColor(beats: beats))
        case (.object, let rgb?): Color(rgb: rgb)
        default: pass ? Self.pass : Self.plainThrow
        }
    }

    private var gutter: CGFloat { (jugglers > 1 ? 26 : 14) * scale }

    func draw(_ layout: LadderLayout) {
        for i in stride(from: 0, to: layout.rails.count, by: 2) {
            let (right, left) = (layout.rails[i], layout.rails[i + 1])
            var rungs = Path()
            for x in layout.rungs {
                rungs.move(to: CGPoint(x: x, y: right.y))
                rungs.addLine(to: CGPoint(x: x, y: left.y))
            }
            context.stroke(rungs, with: .color(Self.rung), lineWidth: scale)
        }

        for rail in layout.rails {
            line(from: CGPoint(x: gutter, y: rail.y), to: CGPoint(x: size.width, y: rail.y), Self.rail, scale)
            rowLabel(juggler: rail.juggler, hand: rail.hand == 0 ? "R" : "L", y: rail.y)
        }

        for curve in layout.curves {
            var path = Path()
            path.move(to: curve.from)
            path.addQuadCurve(to: curve.to, control: curve.control)
            let style = StrokeStyle(lineWidth: 1.5 * scale, dash: curve.kind == .hold ? [3 * scale, 3 * scale] : [])
            let color = throwColor(beats: curve.beats, pass: curve.kind == .pass, object: curve.objectColor)
            context.stroke(path, with: .color(color), style: style)
        }

        for curve in layout.curves {
            guard let object = curve.object else { continue }
            let color =
                coloring == .plain
                ? Color.white : throwColor(beats: curve.beats, pass: false, object: curve.objectColor)
            context.fill(dot(at: object, radius: 3.5), with: .color(color))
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
            var path = Path()
            path.move(to: arrow.from)
            path.addQuadCurve(to: arrow.to, control: arrow.control)
            context.stroke(path, with: .color(color), lineWidth: 1.5 * scale)
            context.fill(arrowHead(control: arrow.control, to: arrow.to), with: .color(color))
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
            context.stroke(dot(at: node.at, radius: 7), with: .color(activeThrowColor), lineWidth: 1.5 * scale)
        }
    }

    private func rowLabel(juggler: Int, hand: String, y: CGFloat) {
        var x = 3 * scale
        if jugglers > 1, let letter = UnicodeScalar(65 + juggler) {
            context.draw(
                label(String(Character(letter)), color: colors.indices.contains(juggler) ? colors[juggler] : .white),
                at: CGPoint(x: x, y: y), anchor: .leading)
            x += 11 * scale
        }
        context.draw(label(hand, color: Self.rail), at: CGPoint(x: x, y: y), anchor: .leading)
    }

    private func node(at point: CGPoint, label text: String, current: Bool, labelSide: Double) {
        let color = current ? activeThrowColor : .white
        context.fill(dot(at: point, radius: current ? 4 : 2.5), with: .color(color))
        context.draw(label(text, color: color), at: CGPoint(x: point.x, y: point.y + labelSide * 10 * scale))
    }

    private func nowLine(_ x: CGFloat) {
        line(from: CGPoint(x: x, y: 0), to: CGPoint(x: x, y: size.height), activeThrowColor, 1.5 * scale)
    }

    private func line(from: CGPoint, to: CGPoint, _ color: Color, _ width: CGFloat) {
        var path = Path()
        path.move(to: from)
        path.addLine(to: to)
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
