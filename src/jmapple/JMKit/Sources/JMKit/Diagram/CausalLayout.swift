import CoreGraphics
import Foundation
import JMCore

/// Causal diagram layout: one row per juggler (two, right above left, when its hands throw together), a node
/// per throw and an arrow from each throw to the throw it forces: the catching hand's throw two beats before
/// the catch. Holds (2s) force themselves and have no arrow; 1s point back (`jm_layout_diagram` in jm_core.h).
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

    private struct Json: Decodable {
        struct RowJson: Decodable {
            var juggler: Int
            var hand: Int?
            var y: Double
        }
        struct ArrowJson: Decodable {
            var beats: Double
            var from: CorePoint
            var control: CorePoint
            var to: CorePoint
            var pass: Bool
            var current: Bool
            var objectColor: Int?
        }
        struct NodeJson: Decodable {
            var at: CorePoint
            var time: Double
            var label: String
            var current: Bool
            var labelSide: Double
        }
        var rows: [RowJson]
        var arrows: [ArrowJson]
        var nodes: [NodeJson]
        var nowX: Double
    }

    /// The causal diagram for `now` (beats, on the engine's clock) in a strip of the given size
    /// (`jm_layout_diagram` in jm_core.h); `objects` colours each arrow by the object thrown.
    public init(diagram: Diagram, now: Double, width: Double, height: Double, objects: [Diagram.Object]? = nil) {
        guard let json = diagram.layout(Json.self, "causal", now, width, height, objects) else { return }
        rows = json.rows.map { Row(juggler: $0.juggler, hand: $0.hand, y: $0.y) }
        arrows = json.arrows.map {
            Arrow(
                beats: $0.beats, from: $0.from.point, control: $0.control.point, to: $0.to.point, pass: $0.pass,
                current: $0.current, objectColor: $0.objectColor)
        }
        nodes = json.nodes.map {
            Node(at: $0.at.point, time: $0.time, label: $0.label, current: $0.current, labelSide: $0.labelSide)
        }
        nowX = json.nowX
    }
}
