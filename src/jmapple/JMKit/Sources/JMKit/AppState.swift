import Foundation

/// The settings the web app keeps in its query string (port of `useUrlParams.ts`). Used for share links,
/// deep links and restoring the last state on launch.
public struct AppState: Equatable, Sendable {
    public enum Mode: String, Sendable {
        case twoD = "2d"
        case threeD = "3d"
    }

    /// The `object` query parameter; raw values of the engine's object types.
    public enum Object: String, Sendable, CaseIterable {
        case `default` = ""
        case ball, club, ring, fish

        public var engineValue: Int32 {
            switch self {
            case .default: 0
            case .ball: 1
            case .club: 2
            case .ring: 3
            case .fish: 6
            }
        }

        public init(engineValue: Int32) {
            self = Self.allCases.first { $0.engineValue == engineValue } ?? .default
        }
    }

    /// The `engine` query parameter: the engine, when it is not the one picked for the site.
    public enum Engine: String, Sendable {
        case picked = ""
        case juggleMaster = "jm"
        case juggleSaver = "js"
    }

    public static let webURL = URL(string: "https://jugglemaster.net/")!
    public static let speedRange = 0.1...10.0
    public static let defaultSpeed = 3.0
    /// The engine's widest feed (jm_get_feed_width_count() - 1), and the default width (about 1.6 m).
    public static let widestFeed = 5
    public static let defaultFeedWidth = 3

    public var pattern = "3"
    public var name = "3 Cascade"
    public var style = PatternDefaults.style
    public var engine = Engine.picked
    /// The engine every pattern opens in where it can (`fixengine=`), `.picked` for each pattern's own.
    public var fixedEngine = Engine.picked
    /// A library pattern's height and dwell ratios (`hr=`, `dr=`; JuggleMaster's #HR and #DR).
    public var hr = PatternDefaults.hr
    public var dr = PatternDefaults.dr
    public var mode = Mode.threeD
    public var showSiteswap = false
    public var autoRotate = false
    public var fromLibrary = false
    public var categoryId = ""
    public var object = Object.default
    public var speed = AppState.defaultSpeed
    /// Several jugglers get different body colours (`jcolors=0` turns it off).
    public var colorJugglers = true
    /// How far apart the jugglers in a feed stand, 0 (narrowest) to `widestFeed` (`feed=<width>`).
    public var feedWidth = AppState.defaultFeedWidth
    /// Randomize mode: a random library pattern every `randomizeInterval` seconds (`random=1`).
    public var randomize = false
    /// Seconds per Randomize pattern, within `PatternShuffler.intervalRange` (`interval=<seconds>`).
    public var randomizeInterval = PatternShuffler.defaultInterval
    /// The diagram under the juggler, or nil for none (`diagram=ladder`).
    public var diagram: DiagramMode?
    /// How the diagram colours throws (`dcolor=throw`).
    public var diagramColoring = DiagramColoring.plain
    /// Where the diagram goes (`dside=left`); a link without it means the bottom on every platform.
    public var diagramSide = DiagramSide.platformDefault

    public init() {}

    /// Reads a query string (with or without the leading "?"); missing or invalid values take the defaults.
    public init(query: String) {
        let params = Self.decodeQuery(query)
        func value(_ key: String) -> String? { params.first { $0.key == key }?.value }

        if let pattern = value("pattern") { self.pattern = pattern }
        name = value("name") ?? value("pattern") ?? name
        if let style = value("style") { self.style = style }
        engine = value("engine").flatMap { $0.isEmpty ? nil : Engine(rawValue: $0) } ?? .picked
        fixedEngine = value("fixengine").flatMap { $0.isEmpty ? nil : Engine(rawValue: $0) } ?? .picked
        if let raw = value("hr"), let hr = Double(raw), PatternDefaults.hrRange.contains(hr) { self.hr = hr }
        if let raw = value("dr"), let dr = Double(raw), PatternDefaults.drRange.contains(dr) { self.dr = dr }
        mode = value("mode") == "2d" ? .twoD : .threeD
        showSiteswap = value("siteswap") == "1"
        autoRotate = value("autorotate") == "1"
        fromLibrary = value("lib") == "1"
        categoryId = value("cat") ?? ""
        object = value("object").flatMap { $0.isEmpty ? nil : Object(rawValue: $0) } ?? .default
        if let raw = value("speed"), let speed = Double(raw.trimmingCharacters(in: .whitespaces)),
            Self.speedRange.contains(speed)
        {
            self.speed = speed
        }
        colorJugglers = value("jcolors") != "0"
        if let raw = value("feed"), let width = Int(raw), (0...Self.widestFeed).contains(width) {
            feedWidth = width
        }
        randomize = value("random") == "1"
        if let raw = value("interval"), let seconds = Int(raw), PatternShuffler.intervalRange.contains(seconds) {
            randomizeInterval = seconds
        }
        diagram = value("diagram").flatMap(DiagramMode.init(rawValue:))
        diagramColoring = value("dcolor").flatMap(DiagramColoring.init(rawValue:)) ?? .plain
        diagramSide = value("dside").flatMap(DiagramSide.init(rawValue:)) ?? .bottom
    }

    /// Reads the query of a web share link or a `jugglemaster://` deep link.
    public init(url: URL) {
        self.init(query: URLComponents(url: url, resolvingAgainstBaseURL: false)?.percentEncodedQuery ?? "")
    }

    /// Query string without "?", omitting defaults exactly like the web app.
    public var query: String {
        let defaults = AppState()
        var params: [(String, String)] = []
        if pattern != defaults.pattern { params.append(("pattern", pattern)) }
        if name != pattern && name != defaults.name { params.append(("name", name)) }
        if style != defaults.style { params.append(("style", style)) }
        if engine != .picked { params.append(("engine", engine.rawValue)) }
        if fixedEngine != .picked { params.append(("fixengine", fixedEngine.rawValue)) }
        if hr != defaults.hr { params.append(("hr", Self.formatNumber(hr))) }
        if dr != defaults.dr { params.append(("dr", Self.formatNumber(dr))) }
        if mode != defaults.mode { params.append(("mode", mode.rawValue)) }
        if showSiteswap { params.append(("siteswap", "1")) }
        if autoRotate { params.append(("autorotate", "1")) }
        if fromLibrary { params.append(("lib", "1")) }
        if !categoryId.isEmpty { params.append(("cat", categoryId)) }
        if object != .default { params.append(("object", object.rawValue)) }
        if speed != defaults.speed { params.append(("speed", Self.formatNumber(speed))) }
        if !colorJugglers { params.append(("jcolors", "0")) }
        if feedWidth != Self.defaultFeedWidth { params.append(("feed", String(feedWidth))) }
        if randomize { params.append(("random", "1")) }
        if randomizeInterval != defaults.randomizeInterval {
            params.append(("interval", String(randomizeInterval)))
        }
        if let diagram { params.append(("diagram", diagram.rawValue)) }
        if diagramColoring != .plain { params.append(("dcolor", diagramColoring.rawValue)) }
        if diagramSide != .bottom { params.append(("dside", diagramSide.rawValue)) }
        return params.map { "\(Self.formEncode($0.0))=\(Self.formEncode($0.1))" }.joined(separator: "&")
    }

    /// Link to the web app with this state.
    public var webLink: URL {
        let query = query
        return query.isEmpty ? Self.webURL : URL(string: "\(Self.webURL.absoluteString)?\(query)")!
    }

    /// `String(number)` in JavaScript for the speed range: no trailing ".0".
    static func formatNumber(_ value: Double) -> String {
        value == value.rounded() && abs(value) < 1e15 ? String(Int(value)) : String(value)
    }

    /// `application/x-www-form-urlencoded`, as `URLSearchParams.toString()` writes it.
    static func formEncode(_ text: String) -> String {
        var result = ""
        for byte in text.utf8 {
            switch byte {
            case UInt8(ascii: "a")...UInt8(ascii: "z"), UInt8(ascii: "A")...UInt8(ascii: "Z"),
                UInt8(ascii: "0")...UInt8(ascii: "9"), UInt8(ascii: "*"), UInt8(ascii: "-"), UInt8(ascii: "."),
                UInt8(ascii: "_"):
                result.unicodeScalars.append(Unicode.Scalar(byte))
            case UInt8(ascii: " "):
                result.append("+")
            default:
                result += String(format: "%%%02X", byte)
            }
        }
        return result
    }

    /// Pairs in order, decoded like `URLSearchParams`: "+" is a space, then percent-decoding.
    static func decodeQuery(_ query: String) -> [(key: String, value: String)] {
        let trimmed = query.hasPrefix("?") ? String(query.dropFirst()) : query
        return trimmed.split(separator: "&", omittingEmptySubsequences: true).map { pair in
            let parts = pair.split(separator: "=", maxSplits: 1, omittingEmptySubsequences: false)
            let decode = { (part: Substring) -> String in
                let spaced = part.replacingOccurrences(of: "+", with: " ")
                return spaced.removingPercentEncoding ?? spaced
            }
            return (decode(parts[0]), parts.count > 1 ? decode(parts[1]) : "")
        }
    }
}
