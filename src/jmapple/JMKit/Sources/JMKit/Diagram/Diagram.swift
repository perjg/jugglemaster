import CoreGraphics
import Foundation
import JMCore

/// The diagram drawn under the juggler (`diagram` query parameter).
public enum DiagramMode: String, Sendable, Codable, CaseIterable {
    case ladder, causal
}

/// How the diagram colours throws (`dcolor` query parameter; plain is the default and not written).
public enum DiagramColoring: String, Sendable, Codable, CaseIterable {
    case plain
    case `throw`
    case object
}

/// Where the diagram goes (`dside` query parameter; bottom is not written): along the bottom with time left to
/// right, or down one side with time top to bottom. The Apple TV starts with it on the right.
public enum DiagramSide: String, Sendable, Codable, CaseIterable {
    case left, bottom, right

    #if os(tvOS)
    public static let platformDefault = DiagramSide.right
    #else
    public static let platformDefault = DiagramSide.bottom
    #endif
}

/// A throw drawn in a diagram, which a click or tap can pick.
public protocol DiagramNode {
    var at: CGPoint { get }
    /// When the throw is made, on the diagram's clock.
    var time: Double { get }
}

/// The current pattern as the engine describes it (`jm_get_diagram`, src/jmlib/diagram.h): one period of
/// throws, in beats of one juggler. The layouts are the shared core's (`jm_layout_*` in jm_core.h).
public struct Diagram: Equatable, Sendable, Codable {
    public struct Throw: Equatable, Sendable, Codable {
        public var juggler: Int
        /// 0 is the juggler's right hand.
        public var hand: Int
        public var time: Double
        public var catchTime: Double
        public var toJuggler: Int
        public var toHand: Int
        /// The throw as written: "5", "4x", "3p".
        public var label: String

        public init(
            juggler: Int, hand: Int, time: Double, catchTime: Double, toJuggler: Int, toHand: Int, label: String
        ) {
            self.juggler = juggler
            self.hand = hand
            self.time = time
            self.catchTime = catchTime
            self.toJuggler = toJuggler
            self.toHand = toHand
            self.label = label
        }

        enum CodingKeys: String, CodingKey {
            case juggler = "j"
            case hand = "h"
            case time = "t"
            case catchTime = "c"
            case toJuggler = "tj"
            case toHand = "th"
            case label = "l"
        }
    }

    /// An object as it is juggled now (`jm_get_diagram_objects`): the throw it is on, on the diagram's clock
    /// relative to the current period (so possibly negative), and the colour the engine draws it in.
    public struct Object: Equatable, Sendable, Codable {
        public var juggler: Int
        public var hand: Int
        /// Who catches it, and with which hand.
        public var toJuggler: Int
        public var toHand: Int
        public var time: Double
        public var catchTime: Double
        /// 0xRRGGBB.
        public var rgb: Int

        public init(juggler: Int, hand: Int, toJuggler: Int, toHand: Int, time: Double, catchTime: Double, rgb: Int) {
            self.juggler = juggler
            self.hand = hand
            self.toJuggler = toJuggler
            self.toHand = toHand
            self.time = time
            self.catchTime = catchTime
            self.rgb = rgb
        }

        enum CodingKeys: String, CodingKey {
            case juggler = "j"
            case hand = "h"
            case toJuggler = "tj"
            case toHand = "th"
            case time = "t"
            case catchTime = "c"
            case rgb
        }

        public static func list(json: String) -> [Object] {
            (try? JSONDecoder().decode([Object].self, from: Data(json.utf8))) ?? []
        }
    }

    public var jugglers: Int
    /// Beats; the throws repeat every period.
    public var period: Double
    /// Per juggler: both hands throw at the same moments.
    public var sync: [Bool]
    public var `throws`: [Throw]
    /// The engine's JSON it was read from, which the layouts are given.
    private var source: String?

    enum CodingKeys: String, CodingKey {
        case jugglers, period, sync, `throws`
    }

    /// Times come as decimals (thirds of a beat in three-person patterns), so compare them with some slack.
    public static func sameTime(_ a: Double, _ b: Double) -> Bool { abs(a - b) < 1e-3 }

    /// Nil for the engine's "{}" (no pattern) or anything that does not decode.
    public init?(json: String) {
        guard let diagram = try? JSONDecoder().decode(Diagram.self, from: Data(json.utf8)),
            !diagram.throws.isEmpty, diagram.period > 0, diagram.jugglers > 0
        else { return nil }
        self = diagram
        source = json
    }

    /// Where a strip shows `now`, and how many points a beat takes.
    public struct Timeline: Equatable, Sendable, Decodable {
        public var nowX: Double
        public var beatWidth: Double
        /// Beats shown before and after now.
        public var before: Double
        public var after: Double
    }

    /// About two periods, at least 8 and at most 16 beats, with now 0.3 of the way across (`jm_layout_timeline`).
    public static func timeline(period: Double, width: Double) -> Timeline {
        Core.decode(Timeline.self, jm_layout_timeline(period, width))
            ?? Timeline(nowX: 0, beatWidth: 0, before: 0, after: 0)
    }

    /// Points a strip needs: ladders two rails per juggler, causal diagrams one row per juggler and another
    /// for each juggler whose hands throw together.
    public func stripHeight(_ mode: DiagramMode) -> Double {
        jm_layout_strip_height(mode.rawValue, Core.encode(self))
    }

    /// The core's layout of this diagram (`jm_layout_diagram`), or nil when there is none.
    func layout<T: Decodable>(
        _ type: T.Type, _ mode: String, _ now: Double, _ width: Double, _ height: Double, _ objects: [Object]?
    ) -> T? {
        let objectsJson = objects.map { Core.encode($0) } ?? "null"
        return Core.decode(
            T?.self, jm_layout_diagram(mode, source ?? Core.encode(self), objectsJson, now, width, height)) ?? nil
    }

    /// Diagrams are the same when their throws are: `source` is how one was read.
    public static func == (a: Diagram, b: Diagram) -> Bool {
        a.jugglers == b.jugglers && a.period == b.period && a.sync == b.sync && a.throws == b.throws
    }

    /// The colour (0xRRGGBB) for a throw of this many beats: 1 to 9, and everything higher like 9
    /// (`jm_layout_value_color`).
    public static func valueColor(beats: Double) -> Int { Int(jm_layout_value_color(beats)) }

    /// The node a tap at `point` picks: the nearest within `reach` points.
    public static func node<Node: DiagramNode>(in nodes: [Node], at point: CGPoint, reach: Double = 16) -> Node? {
        nodes.map { (node: $0, distance: hypot($0.at.x - point.x, $0.at.y - point.y)) }
            .filter { $0.distance <= reach }
            .min { $0.distance < $1.distance }?.node
    }
}

/// A point as the core writes it: {"x":...,"y":...}.
struct CorePoint: Decodable {
    var x: Double
    var y: Double
    var point: CGPoint { CGPoint(x: x, y: y) }
}
