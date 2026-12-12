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
        case solidBall = "solid-ball"
        case beanbag
        case stageBall = "stage-ball"
        case siliconeBall = "silicone-ball"
        case slimClub = "slim-club"
        case twoToneRing = "two-tone-ring"
        case randomBall = "random-ball"
        case randomClub = "random-club"
        case randomRing = "random-ring"

        public var engineValue: Int32 {
            switch self {
            case .default: 0
            case .ball: 1
            case .club: 2
            case .ring: 3
            case .fish: 6
            case .solidBall: 7
            case .beanbag: 8
            case .stageBall: 9
            case .siliconeBall: 10
            case .slimClub: 11
            case .twoToneRing: 12
            case .randomBall: 13
            case .randomClub: 14
            case .randomRing: 15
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

    /// The `floor` and `shadows` query parameters: `.auto` (no parameter) shows them for patterns that bounce on
    /// the floor.
    public enum Scene: String, Sendable, CaseIterable {
        case auto = ""
        case on = "1"
        case off = "0"

        /// For jm_set_floor and jm_set_shadows.
        public var engineValue: Int32 {
            switch self {
            case .off: 0
            case .on: 1
            case .auto: 2
            }
        }
    }

    /// The `body` query parameter: `.auto` (no parameter) gives patterns that bounce on the floor the full body,
    /// with legs, and the others the torso.
    public enum Body: String, Sendable, CaseIterable {
        case auto = ""
        case torso
        case full

        /// For jm_set_legs.
        public var engineValue: Int32 {
            switch self {
            case .torso: 0
            case .full: 1
            case .auto: 2
            }
        }
    }

    /// The `ocolor` query parameter: what colours the objects, each its own (no parameter), the value of its throw
    /// or the juggler who throws it.
    public enum ObjectColoring: String, Sendable, CaseIterable {
        case object = ""
        case `throw`
        case thrower

        /// For jm_set_object_coloring.
        public var engineValue: Int32 {
            switch self {
            case .object: 0
            case .throw: 1
            case .thrower: 2
            }
        }
    }

    /// The `stage` query parameter: what the scene stands in, black (no parameter), a studio with a backdrop, a
    /// pool of light on the floor and rim lighting, a night stage with glowing objects that leave trails, or a
    /// place with its own ground: a sports hall, a theatre or a park.
    public enum Stage: String, Sendable, CaseIterable {
        case plain = ""
        case studio
        case night
        case hall
        case theatre
        case park

        /// For jm_set_stage.
        public var engineValue: Int32 {
            switch self {
            case .plain: 0
            case .studio: 1
            case .night: 2
            case .hall: 3
            case .theatre: 4
            case .park: 5
            }
        }
    }

    /// The `decoration` query parameter: how clubs are decorated, whatever chose them; standard (no parameter),
    /// or a random one for each club.
    public enum Decoration: String, Sendable, CaseIterable {
        case standard = ""
        case whiteHandle = "white-handle"
        case stripes, bands, single, spiral, glitter, random

        /// For jm_set_club_decoration.
        public var engineValue: Int32 {
            switch self {
            case .standard: 0
            case .whiteHandle: 1
            case .stripes: 2
            case .bands: 3
            case .single: 4
            case .spiral: 5
            case .glitter: 6
            case .random: 7
            }
        }
    }

    /// The `trails` query parameter: a dotted line along each object's path, none (no parameter), its flight while
    /// in the air, or on through the hand to its next throw.
    public enum Trails: String, Sendable, CaseIterable {
        case off = ""
        case air
        case full

        /// For jm_set_trails.
        public var engineValue: Int32 {
            switch self {
            case .off: 0
            case .air: 1
            case .full: 2
            }
        }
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
    /// A new pattern is juggled into from the one playing, where JuggleSaver can (`smooth=1`).
    public var smooth = false
    /// A library pattern's height and dwell ratios (`hr=`, `dr=`; JuggleMaster's #HR and #DR).
    public var hr = PatternDefaults.hr
    public var dr = PatternDefaults.dr
    public var mode = Mode.threeD
    public var showSiteswap = false
    public var autoRotate = false
    public var fromLibrary = false
    public var categoryId = ""
    public var object = Object.default
    public var decoration = Decoration.standard
    public var speed = AppState.defaultSpeed
    /// Several jugglers get different body colours (`jcolors=0` turns it off).
    public var colorJugglers = true
    /// The floor (`floor=1` or `floor=0`), the shadows on it (`shadows=`) and the jugglers' bodies (`body=`).
    public var floor = Scene.auto
    public var shadows = Scene.auto
    public var body = Body.auto
    public var objectColoring = ObjectColoring.object
    public var stage = Stage.plain
    public var trails = Trails.off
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
        smooth = value("smooth") == "1"
        if let raw = value("hr"), let hr = Double(raw), PatternDefaults.hrRange.contains(hr) { self.hr = hr }
        if let raw = value("dr"), let dr = Double(raw), PatternDefaults.drRange.contains(dr) { self.dr = dr }
        mode = value("mode") == "2d" ? .twoD : .threeD
        showSiteswap = value("siteswap") == "1"
        autoRotate = value("autorotate") == "1"
        fromLibrary = value("lib") == "1"
        categoryId = value("cat") ?? ""
        object = value("object").flatMap { $0.isEmpty ? nil : Object(rawValue: $0) } ?? .default
        decoration = value("decoration").flatMap { $0.isEmpty ? nil : Decoration(rawValue: $0) } ?? .standard
        if let raw = value("speed"), let speed = Double(raw.trimmingCharacters(in: .whitespaces)),
            Self.speedRange.contains(speed)
        {
            self.speed = speed
        }
        colorJugglers = value("jcolors") != "0"
        floor = value("floor").flatMap { $0.isEmpty ? nil : Scene(rawValue: $0) } ?? .auto
        shadows = value("shadows").flatMap { $0.isEmpty ? nil : Scene(rawValue: $0) } ?? .auto
        body = value("body").flatMap { $0.isEmpty ? nil : Body(rawValue: $0) } ?? .auto
        objectColoring = value("ocolor").flatMap { $0.isEmpty ? nil : ObjectColoring(rawValue: $0) } ?? .object
        stage = value("stage").flatMap { $0.isEmpty ? nil : Stage(rawValue: $0) } ?? .plain
        trails = value("trails").flatMap { $0.isEmpty ? nil : Trails(rawValue: $0) } ?? .off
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
        if smooth { params.append(("smooth", "1")) }
        if hr != defaults.hr { params.append(("hr", Self.formatNumber(hr))) }
        if dr != defaults.dr { params.append(("dr", Self.formatNumber(dr))) }
        if mode != defaults.mode { params.append(("mode", mode.rawValue)) }
        if showSiteswap { params.append(("siteswap", "1")) }
        if autoRotate { params.append(("autorotate", "1")) }
        if fromLibrary { params.append(("lib", "1")) }
        if !categoryId.isEmpty { params.append(("cat", categoryId)) }
        if object != .default { params.append(("object", object.rawValue)) }
        if decoration != .standard { params.append(("decoration", decoration.rawValue)) }
        if speed != defaults.speed { params.append(("speed", Self.formatNumber(speed))) }
        if !colorJugglers { params.append(("jcolors", "0")) }
        if floor != .auto { params.append(("floor", floor.rawValue)) }
        if shadows != .auto { params.append(("shadows", shadows.rawValue)) }
        if body != .auto { params.append(("body", body.rawValue)) }
        if objectColoring != .object { params.append(("ocolor", objectColoring.rawValue)) }
        if stage != .plain { params.append(("stage", stage.rawValue)) }
        if trails != .off { params.append(("trails", trails.rawValue)) }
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
