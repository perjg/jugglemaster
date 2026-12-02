import CoreGraphics
import Foundation

/// The diagram drawn under the juggler (`diagram` query parameter).
public enum DiagramMode: String, Sendable, CaseIterable {
    case ladder, causal
}

/// How the diagram colours throws (`dcolor` query parameter; plain is the default and not written).
public enum DiagramColoring: String, Sendable, CaseIterable {
    case plain
    case `throw`
    case object
}

/// Where the diagram goes (`dside` query parameter; bottom is not written): along the bottom with time left to
/// right, or down one side with time top to bottom. The Apple TV starts with it on the right.
public enum DiagramSide: String, Sendable, CaseIterable {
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
/// throws, in beats of one juggler (port of `src/jmwasm/ui/src/lib/diagram/diagram.ts`; keep the two in step).
public struct Diagram: Equatable, Sendable, Decodable {
    public struct Throw: Equatable, Sendable, Decodable {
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

        public var isHold: Bool {
            toJuggler == juggler && toHand == hand && Diagram.sameTime(catchTime - time, 2)
        }
    }

    /// An object as it is juggled now (`jm_get_diagram_objects`): the throw it is on, on the diagram's clock
    /// relative to the current period (so possibly negative), and the colour the engine draws it in.
    public struct Object: Equatable, Sendable, Decodable {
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

    /// Times come as decimals (thirds of a beat in three-person patterns), so compare them with some slack.
    public static func sameTime(_ a: Double, _ b: Double) -> Bool { abs(a - b) < 1e-3 }

    /// Nil for the engine's "{}" (no pattern) or anything that does not decode.
    public init?(json: String) {
        guard let diagram = try? JSONDecoder().decode(Diagram.self, from: Data(json.utf8)),
            !diagram.throws.isEmpty, diagram.period > 0, diagram.jugglers > 0
        else { return nil }
        self = diagram
    }

    /// Where a strip shows `now`, and how many points a beat takes.
    public struct Timeline: Equatable, Sendable {
        public var nowX: Double
        public var beatWidth: Double
        /// Beats shown before and after now.
        public var before: Double
        public var after: Double
    }

    static let minBeats = 8.0
    static let maxBeats = 16.0
    /// "Now" sits this far across the strip, so most of it shows what comes next.
    static let nowAt = 0.3

    /// About two periods, at least `minBeats` and at most `maxBeats`.
    public static func timeline(period: Double, width: Double) -> Timeline {
        let beats = min(maxBeats, max(minBeats, 2 * period))
        return Timeline(
            nowX: width * nowAt, beatWidth: width / beats, before: beats * nowAt, after: beats * (1 - nowAt))
    }

    /// Points a strip needs: ladders two rails per juggler, causal diagrams one row per juggler and another
    /// for each juggler whose hands throw together.
    public func stripHeight(_ mode: DiagramMode) -> Double {
        switch mode {
        case .ladder: return jugglers == 1 ? 110 : min(240, 70 * Double(jugglers))
        case .causal: return min(240, 30 + 40 * Double(jugglers + sync.filter { $0 }.count))
        }
    }

    /// The throws of every period that overlaps `from...to`, with their times moved to that period.
    public func repeatedThrows(from: Double, to: Double) -> [Throw] {
        let longest = self.throws.map { $0.catchTime - $0.time }.max() ?? 0
        let first = Int(((from - longest) / period).rounded(.down)) - 1
        let last = Int((to / period).rounded(.up))
        var out: [Throw] = []
        for k in first...last {
            let shift = Double(k) * period
            for t in self.throws where t.catchTime + shift >= from && t.time + shift <= to {
                var moved = t
                moved.time += shift
                moved.catchTime += shift
                out.append(moved)
            }
        }
        return out
    }

    /// The colour of the object making each throw of `list` (as listed by `repeatedThrows`), where known: each
    /// object is followed from the throw it is on, forward (the catching hand's throw at the catch is its next
    /// throw) and back (its previous throw is the one caught by this hand when this one is made).
    public static func objectColors(of list: [Throw], objects: [Object]) -> [Int?] {
        var colors = [Int?](repeating: nil, count: list.count)
        func find(_ match: (Throw) -> Bool) -> Int? {
            list.indices.first { colors[$0] == nil && match(list[$0]) }
        }
        // Every object takes its own throw first: in a multiplex several throws leave one hand together
        let starts = objects.map { o -> Int? in
            let start = find {
                $0.juggler == o.juggler && $0.hand == o.hand && $0.toJuggler == o.toJuggler && $0.toHand == o.toHand
                    && sameTime($0.time, o.time) && sameTime($0.catchTime, o.catchTime)
            }
            if let start { colors[start] = o.rgb }
            return start
        }
        for (o, start) in zip(objects, starts) {
            guard let start else { continue }
            var next: Int? = start
            while let i = next {
                let t = list[i]
                next = find { $0.juggler == t.toJuggler && $0.hand == t.toHand && sameTime($0.time, t.catchTime) }
                if let n = next { colors[n] = o.rgb }
            }
            var previous: Int? = start
            while let i = previous {
                let t = list[i]
                previous = find { $0.toJuggler == t.juggler && $0.toHand == t.hand && sameTime($0.catchTime, t.time) }
                if let p = previous { colors[p] = o.rgb }
            }
        }
        return colors
    }

    /// One colour (0xRRGGBB) per throw value in beats, fractional passes taking the nearest; 1 to 9, and
    /// everything higher like 9 (keep in step with `diagram.ts`).
    static let valueColors = [0xF472B6, 0xA3A3A3, 0x60A5FA, 0x4ADE80, 0xFACC15, 0xFB923C, 0xF87171, 0xC084FC, 0x2DD4BF]

    public static func valueColor(beats: Double) -> Int {
        valueColors[min(valueColors.count, max(1, Int(beats.rounded()))) - 1]
    }

    /// The node a tap at `point` picks: the nearest within `reach` points.
    public static func node<Node: DiagramNode>(in nodes: [Node], at point: CGPoint, reach: Double = 16) -> Node? {
        nodes.map { (node: $0, distance: hypot($0.at.x - point.x, $0.at.y - point.y)) }
            .filter { $0.distance <= reach }
            .min { $0.distance < $1.distance }?.node
    }

    /// Point on the quadratic curve from-control-to at `p` in 0...1.
    public static func curvePoint(from: CGPoint, control: CGPoint, to: CGPoint, at p: Double) -> CGPoint {
        let q = 1 - p
        return CGPoint(
            x: q * q * from.x + 2 * q * p * control.x + p * p * to.x,
            y: q * q * from.y + 2 * q * p * control.y + p * p * to.y)
    }
}
