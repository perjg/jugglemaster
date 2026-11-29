import CoreGraphics
import Foundation

/// Ladder diagram layout: two rails per juggler (right hand above left), time running left to right, each
/// throw a curve from its hand at the throw to the catching hand at the catch (port of `ladder.ts`).
public struct LadderLayout: Equatable, Sendable {
    public enum CurveKind: Sendable {
        case `self`, cross, hold, pass
    }

    public struct Rail: Equatable, Sendable {
        public var juggler: Int
        public var hand: Int
        public var y: Double
    }

    public struct Curve: Equatable, Sendable {
        public var kind: CurveKind
        /// The throw's beats in the air and in the hand.
        public var beats: Double
        public var from: CGPoint
        public var control: CGPoint
        public var to: CGPoint
        /// Where the object is along the curve now, if it is in the air.
        public var object: CGPoint?
        /// The colour (0xRRGGBB) of the object thrown, when the objects are given.
        public var objectColor: Int?
    }

    public struct Node: Equatable, Sendable, DiagramNode {
        public var at: CGPoint
        public var time: Double
        public var label: String
        /// The throw being made now.
        public var current: Bool
        /// Which side of the rail the label goes: -1 above, 1 below.
        public var labelSide: Double
    }

    public var rails: [Rail] = []
    /// x of each visible beat: the ladder's rungs.
    public var rungs: [Double] = []
    public var curves: [Curve] = []
    public var nodes: [Node] = []
    public var nowX: Double = 0

    /// Room above the top rail and below the bottom one for same-hand arcs, as a share of a juggler's block;
    /// more when several pass, so each juggler's rails stand apart from the next juggler's.
    static func arcRoom(jugglers: Int) -> Double { jugglers > 1 ? 0.3 : 0.24 }
    /// A same-hand arc this many beats long or more uses all of the room.
    static let tallestArc = 6.0

    /// The ladder for `now` (beats, on the engine's clock) in a strip of the given size; `objects` colours each
    /// throw by the object thrown.
    public init(diagram: Diagram, now: Double, width: Double, height: Double, objects: [Diagram.Object]? = nil) {
        let timeline = Diagram.timeline(period: diagram.period, width: width)
        nowX = timeline.nowX
        let block = height / Double(diagram.jugglers)
        let room = block * Self.arcRoom(jugglers: diagram.jugglers)
        func x(_ t: Double) -> Double { timeline.nowX + (t - now) * timeline.beatWidth }
        func y(_ juggler: Int, _ hand: Int) -> Double {
            Double(juggler) * block + (hand == 0 ? room : block - room)
        }

        for juggler in 0..<diagram.jugglers {
            for hand in [0, 1] { rails.append(Rail(juggler: juggler, hand: hand, y: y(juggler, hand))) }
        }

        var beat = (now - timeline.before).rounded(.up)
        while beat <= now + timeline.after {
            rungs.append(x(beat))
            beat += 1
        }

        let throwList = diagram.repeatedThrows(from: now - timeline.before, to: now + timeline.after)
        let colors = objects.map { Diagram.objectColors(of: throwList, objects: $0) }
        for (index, t) in throwList.enumerated() {
            let from = CGPoint(x: x(t.time), y: y(t.juggler, t.hand))
            let to = CGPoint(x: x(t.catchTime), y: y(t.toJuggler, t.toHand))
            let kind: CurveKind =
                t.toJuggler != t.juggler ? .pass : t.toHand != t.hand ? .cross : t.isHold ? .hold : .self
            var control = CGPoint(x: (from.x + to.x) / 2, y: (from.y + to.y) / 2)
            if kind == .self {
                // Bulges away from the other rail; the curve's peak is half the control point's offset
                let rise = 2 * room * min(1, (t.catchTime - t.time) / Self.tallestArc) * 0.9
                control.y = from.y + (t.hand == 0 ? -rise : rise)
            }
            let flying = now >= t.time && now < t.catchTime
            let object =
                flying
                ? Diagram.curvePoint(
                    from: from, control: control, to: to, at: (now - t.time) / (t.catchTime - t.time)) : nil
            curves.append(
                Curve(
                    kind: kind, beats: t.catchTime - t.time, from: from, control: control, to: to, object: object,
                    objectColor: colors?[index]))

            guard t.time >= now - timeline.before, t.time <= now + timeline.after else { continue }
            // A multiplex is one node with all its throws: "[34]"
            if let same = nodes.firstIndex(where: { $0.at == from }) {
                let inner = nodes[same].label.trimmingCharacters(in: CharacterSet(charactersIn: "[]"))
                nodes[same].label = "[\(inner)\(t.label)]"
                continue
            }
            nodes.append(
                Node(
                    at: from, time: t.time, label: t.label, current: now >= t.time && now < t.time + 1,
                    labelSide: t.hand == 0 ? 1 : -1))
        }
    }
}
