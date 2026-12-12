import CoreGraphics
import Foundation
import JMCore

/// Ladder diagram layout (`jm_layout_diagram` in jm_core.h): two rails per juggler (right hand above left), time
/// running left to right, each throw a curve from its hand at the throw to the catching hand at the catch.
public struct LadderLayout: Equatable, Sendable {
    public enum CurveKind: String, Sendable {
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

    private struct Json: Decodable {
        struct CurveJson: Decodable {
            var kind: String
            var beats: Double
            var from: CorePoint
            var control: CorePoint
            var to: CorePoint
            var object: CorePoint?
            var objectColor: Int?
        }
        struct NodeJson: Decodable {
            var at: CorePoint
            var time: Double
            var label: String
            var current: Bool
            var labelSide: Double
        }
        struct RailJson: Decodable {
            var juggler: Int
            var hand: Int
            var y: Double
        }
        var rails: [RailJson]
        var rungs: [Double]
        var curves: [CurveJson]
        var nodes: [NodeJson]
        var nowX: Double
    }

    /// The ladder for `now` (beats, on the engine's clock) in a strip of the given size (`jm_layout_diagram` in
    /// jm_core.h); `objects` colours each throw by the object thrown.
    public init(diagram: Diagram, now: Double, width: Double, height: Double, objects: [Diagram.Object]? = nil) {
        guard let json = diagram.layout(Json.self, "ladder", now, width, height, objects) else { return }
        rails = json.rails.map { Rail(juggler: $0.juggler, hand: $0.hand, y: $0.y) }
        rungs = json.rungs
        curves = json.curves.map {
            Curve(
                kind: CurveKind(rawValue: $0.kind) ?? .cross, beats: $0.beats, from: $0.from.point,
                control: $0.control.point, to: $0.to.point, object: $0.object?.point, objectColor: $0.objectColor)
        }
        nodes = json.nodes.map {
            Node(at: $0.at.point, time: $0.time, label: $0.label, current: $0.current, labelSide: $0.labelSide)
        }
        nowX = json.nowX
    }
}
