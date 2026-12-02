import Foundation

/// The current pattern as a sheet to read and print (`jm_get_pattern_sheet`, PatternSheetToJson in
/// src/jmlib/diagram.h): each juggler's start, throws and the passers' names for them (port of
/// `src/jmwasm/ui/src/lib/diagram/sheet.ts`; keep the two in step).
public struct PatternSheet: Equatable, Sendable, Decodable {
    public struct Throw: Equatable, Sendable, Decodable {
        /// Beats in the air: "4.5", "3", "4x".
        public var value: String
        public var pass: Bool
        /// The catcher's letter, with more than two jugglers.
        public var to: String
        /// "X" to the partner's same hand, "||" to the other hand, "" for a self.
        public var mark: String
        /// The passers' name: "zap", "single", "heff"; "" when it has none.
        public var word: String

        enum CodingKeys: String, CodingKey {
            case value = "v"
            case pass = "p"
            case to
            case mark = "m"
            case word = "w"
        }

        public init(from decoder: Decoder) throws {
            let c = try decoder.container(keyedBy: CodingKeys.self)
            value = try c.decode(String.self, forKey: .value)
            pass = try c.decode(Int.self, forKey: .pass) != 0
            to = try c.decode(String.self, forKey: .to)
            mark = try c.decode(String.self, forKey: .mark)
            word = try c.decode(String.self, forKey: .word)
        }
    }

    /// The throws a juggler makes at one moment: one hand, or two for a juggler whose hands throw together;
    /// several throws from a hand are a multiplex, none a 0.
    public typealias Beat = [[Throw]]

    public struct Row: Equatable, Sendable, Decodable {
        /// Objects in the left and right hand before the first throw.
        public var start: [Int]
        /// Hands that make the pattern's first throw: 1 right, 2 left, 3 both.
        public var first: Int
        public var beats: [Beat]
    }

    public var jugglers: Int
    public var objects: Int
    public var period: Int
    public var rows: [Row]

    /// Nil for the engine's "{}" (no pattern) or anything that does not decode.
    public init?(json: String) {
        guard let sheet = try? JSONDecoder().decode(PatternSheet.self, from: Data(json.utf8)), !sheet.rows.isEmpty
        else { return nil }
        self = sheet
    }

    public static func letter(_ juggler: Int) -> String { String(UnicodeScalar(UInt8(65 + juggler))) }

    /// The words in the order passers learn them, for the legend.
    public static let words = ["zip", "flip", "zap", "self", "single", "heff", "double", "trelf", "triple"]

    private var allThrows: [Throw] { rows.flatMap { $0.beats.flatMap { $0.flatMap { $0 } } } }

    /// The words the sheet uses, in legend order.
    public var usedWords: [String] {
        let used = Set(allThrows.map(\.word))
        return Self.words.filter(used.contains)
    }

    /// The pass marks the sheet uses, "X" before "||".
    public var usedMarks: [String] {
        let used = Set(allThrows.map(\.mark))
        return ["X", "||"].filter(used.contains)
    }

    /// A beat's throws as one piece of text, each from `part`: "3", "[3/3p]", "(4,2x)", and `empty` for a 0.
    public static func text(_ beat: Beat, empty: String = "0", part: (Throw) -> String) -> String {
        func hand(_ throwList: [Throw]) -> String {
            switch throwList.count {
            case 0: empty
            case 1: part(throwList[0])
            default: "[" + throwList.map(part).joined(separator: "/") + "]"
            }
        }
        return beat.count == 1 ? hand(beat[0]) : "(" + beat.map(hand).joined(separator: ",") + ")"
    }
}
