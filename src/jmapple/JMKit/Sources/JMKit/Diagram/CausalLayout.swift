import CoreGraphics
import Foundation

/// Causal diagram layout: one row per juggler (two, right above left, when its hands throw together), a node
/// per throw and an arrow from each throw to the throw it forces: the catching hand's throw two beats before
/// the catch. Holds (2s) force themselves and have no arrow; 1s point back (port of `causal.ts`).
public struct CausalLayout: Equatable, Sendable {
    public struct Row: Equatable, Sendable {
        public var juggler: Int
        /// The hand, for a juggler whose hands throw together; nil when the row has both.
        public var hand: Int?
        public var y: Double
    }

    public struct Arrow: Equatable, Sendable {
        /// The throw's beats in the air and in the hand.
        public var beats: Double
        public var from: CGPoint
        public var control: CGPoint
        public var to: CGPoint
        public var pass: Bool
        /// From the throw being made now.
        public var current: Bool
        /// The colour (0xRRGGBB) of the object thrown, when the objects are given.
        public var objectColor: Int?
    }

    public struct Node: Equatable, Sendable, DiagramNode {
        public var at: CGPoint
        public var time: Double
        public var label: String
        public var current: Bool
        /// Which side of the row the label goes, away from the arrows: -1 above, 1 below.
        public var labelSide: Double
    }

    public var rows: [Row] = []
    public var arrows: [Arrow] = []
    public var nodes: [Node] = []
    public var nowX: Double = 0

    /// How far an arrow within a row arcs away from it, per beat it spans, as a share of a juggler's block.
    static let arcPerBeat = 0.12
    static let maxArc = 0.4

    public init(diagram: Diagram, now: Double, width: Double, height: Double, objects: [Diagram.Object]? = nil) {
        let timeline = Diagram.timeline(period: diagram.period, width: width)
        nowX = timeline.nowX
        let block = height / Double(diagram.jugglers)
        func sync(_ juggler: Int) -> Bool { diagram.sync.indices.contains(juggler) && diagram.sync[juggler] }
        func x(_ t: Double) -> Double { timeline.nowX + (t - now) * timeline.beatWidth }
        func y(_ juggler: Int, _ hand: Int) -> Double {
            Double(juggler) * block + (sync(juggler) ? (hand == 0 ? block / 3 : 2 * block / 3) : block / 2)
        }
        // Arrows in the top row of a block arc up, in the bottom row of a sync block down
        func away(_ juggler: Int, _ hand: Int) -> Double { sync(juggler) && hand == 1 ? 1 : -1 }

        for juggler in 0..<diagram.jugglers {
            if sync(juggler) {
                rows.append(Row(juggler: juggler, hand: 0, y: y(juggler, 0)))
                rows.append(Row(juggler: juggler, hand: 1, y: y(juggler, 1)))
            } else {
                rows.append(Row(juggler: juggler, hand: nil, y: y(juggler, 0)))
            }
        }

        let throwList = diagram.repeatedThrows(from: now - timeline.before - 2, to: now + timeline.after + 2)
        let colors = objects.map { Diagram.objectColors(of: throwList, objects: $0) }
        for (index, t) in throwList.enumerated() {
            let from = CGPoint(x: x(t.time), y: y(t.juggler, t.hand))
            let current = now >= t.time && now < t.time + 1
            let forced = t.catchTime - 2
            let to = CGPoint(x: x(forced), y: y(t.toJuggler, t.toHand))
            if !Diagram.sameTime(forced, t.time) || to.y != from.y {
                var control = CGPoint(x: (from.x + to.x) / 2, y: (from.y + to.y) / 2)
                if to.y == from.y {
                    let rise = min(Self.maxArc, Self.arcPerBeat * abs(forced - t.time)) * block
                    control.y = from.y + 2 * rise * away(t.juggler, t.hand)
                }
                arrows.append(
                    Arrow(
                        beats: t.catchTime - t.time, from: from, control: control, to: to,
                        pass: t.toJuggler != t.juggler, current: current, objectColor: colors?[index]))
            }
            guard t.time >= now - timeline.before, t.time <= now + timeline.after else { continue }
            if let same = nodes.firstIndex(where: { $0.at == from }) {
                let inner = nodes[same].label.trimmingCharacters(in: CharacterSet(charactersIn: "[]"))
                nodes[same].label = "[\(inner)\(t.label)]"
                continue
            }
            nodes.append(
                Node(at: from, time: t.time, label: t.label, current: current, labelSide: -away(t.juggler, t.hand)))
        }
    }
}
