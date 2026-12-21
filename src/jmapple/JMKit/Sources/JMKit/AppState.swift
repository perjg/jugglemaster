import Foundation
import JMCore

/// The settings the apps keep in their links (`jm_state_*` in jm_core.h, the same in every port). Used for share
/// links, deep links and restoring the last state on launch.
public struct AppState: Equatable, Sendable, Codable {
    public enum Mode: String, Sendable, Codable {
        case twoD = "2d"
        case threeD = "3d"
    }

    /// The `object` query parameter: the site's own objects, or all of one kind.
    public enum Object: String, Sendable, Codable, CaseIterable {
        case `default` = ""
        case ball, club, ring

        public var engineValue: Int32 { AppState.engineValue("object", rawValue) }

        public init(engineValue: Int32) {
            self = Self.allCases.first { $0.engineValue == engineValue } ?? .default
        }
    }

    /// The `balls` query parameter: how balls look, whatever chose them; random (no parameter) is picked again for
    /// each pattern.
    public enum BallStyle: String, Sendable, Codable, CaseIterable {
        case random, solid, beanbag, stage, silicone

        /// For jm_set_object_style.
        public var engineValue: Int32 { AppState.engineValue("ballStyle", rawValue) }
    }

    /// The `clubs` query parameter: how clubs look, whatever chose them; random (no parameter) is picked again for
    /// each pattern.
    public enum ClubStyle: String, Sendable, Codable, CaseIterable {
        case random, standard, slim, fish

        /// For jm_set_object_style.
        public var engineValue: Int32 { AppState.engineValue("clubStyle", rawValue) }
    }

    /// The `rings` query parameter: how rings look, whatever chose them; random (no parameter) is picked again for
    /// each pattern.
    public enum RingStyle: String, Sendable, Codable, CaseIterable {
        case random, standard
        case twoTone = "two-tone"

        /// For jm_set_object_style.
        public var engineValue: Int32 { AppState.engineValue("ringStyle", rawValue) }
    }

    /// The `engine` query parameter: the engine, when it is not the one picked for the site.
    public enum Engine: String, Sendable, Codable {
        case picked = ""
        case juggleMaster = "jm"
        case juggleSaver = "js"
    }

    /// The `floor` and `shadows` query parameters: `.auto` (no parameter) shows them for patterns that bounce on
    /// the floor.
    public enum Scene: String, Sendable, Codable, CaseIterable {
        case auto, on, off

        /// For jm_set_floor and jm_set_shadows.
        public var engineValue: Int32 { AppState.engineValue("floor", rawValue) }
    }

    /// The `body` query parameter: `.auto` (no parameter) gives patterns that bounce on the floor the full body,
    /// with legs, and the others the torso.
    public enum Body: String, Sendable, Codable, CaseIterable {
        case auto, torso, full

        /// For jm_set_legs.
        public var engineValue: Int32 { AppState.engineValue("body", rawValue) }
    }

    /// The `ocolor` query parameter: what colours the objects, each its own (no parameter), the value of its throw
    /// or the juggler who throws it.
    public enum ObjectColoring: String, Sendable, Codable, CaseIterable {
        case object
        case `throw`
        case thrower

        /// For jm_set_object_coloring.
        public var engineValue: Int32 { AppState.engineValue("objectColoring", rawValue) }
    }

    /// The `stage` query parameter: what the scene stands in, black (no parameter), a studio with a backdrop, a
    /// pool of light on the floor and rim lighting, a night stage with glowing objects that leave trails, or a
    /// place with its own ground: a sports hall, a theatre or a park.
    public enum Stage: String, Sendable, Codable, CaseIterable {
        case plain, studio, night, hall, theatre, park

        /// For jm_set_stage.
        public var engineValue: Int32 { AppState.engineValue("stage", rawValue) }
    }

    /// The `decoration` query parameter: how clubs are decorated, whatever chose them; standard (no parameter),
    /// or a random one for each club.
    public enum Decoration: String, Sendable, Codable, CaseIterable {
        case standard
        case whiteHandle = "white-handle"
        case stripes, bands, single, spiral, glitter, random

        /// For jm_set_club_decoration.
        public var engineValue: Int32 { AppState.engineValue("decoration", rawValue) }
    }

    /// The `trails` query parameter: a dotted line along each object's path, none (no parameter), its flight while
    /// in the air, or on through the hand to its next throw.
    public enum Trails: String, Sendable, Codable, CaseIterable {
        case off, air, full

        /// For jm_set_trails.
        public var engineValue: Int32 { AppState.engineValue("trails", rawValue) }
    }

    /// The `camera` query parameter: how the camera moves on its own while the pattern plays, not at all (no
    /// parameter), turning round (auto-rotate; older links' `autorotate=1`), or on a tour: slowly round, rising and
    /// falling, up over the top and back, or round, in close at the front and out wide at the back; or on those
    /// three tours one after another in a random order.
    public enum CameraMotion: String, Sendable, Codable, CaseIterable {
        case still, rotate, glide, sweep, zoom, random

        /// For jm_set_camera_motion.
        public var engineValue: Int32 { AppState.engineValue("camera", rawValue) }

        public init(engineValue: Int32) {
            self = Self.allCases.first { $0.engineValue == engineValue } ?? .still
        }

        /// A tour, which goes its own way round: not still and not turning steadily.
        public var isTour: Bool { self != .still && self != .rotate }
    }

    /// The `follow` query parameter: whom the camera follows in a pattern with several jugglers, nobody (no
    /// parameter), the middle of them all, or juggler A to H.
    public enum Follow: String, Sendable, Codable, CaseIterable {
        case off, all, a, b, c, d, e, f, g, h

        /// For jm_set_follow.
        public var engineValue: Int32 { AppState.engineValue("follow", rawValue) }

        /// The follows a pattern with that many jugglers offers, in order.
        public static func choices(jugglers: Int) -> [Follow] {
            jugglers > 1 ? Array(allCases.prefix(2 + min(jugglers, 8))) : [.off]
        }
    }

    public static let webURL = URL(string: "https://jugglemaster.net/")!
    public static let speedRange = schema.ranges.speed.min...schema.ranges.speed.max
    public static let defaultSpeed = schema.defaults.speed
    /// The engine's widest feed (jm_get_feed_width_count() - 1), and the default width (about 1.6 m).
    public static let widestFeed = Int(schema.ranges.feedWidth.max)
    public static let defaultFeedWidth = schema.defaults.feedWidth

    public var pattern: String
    public var name: String
    public var style: String
    public var engine: Engine
    /// The engine every pattern opens in where it can (`fixengine=`), `.picked` for each pattern's own.
    public var fixedEngine: Engine
    /// A new pattern is juggled into from the one playing, where JuggleSaver can (`smooth=1`).
    public var smooth: Bool
    /// A library pattern's height and dwell ratios (`hr=`, `dr=`; JuggleMaster's #HR and #DR).
    public var hr: Double
    public var dr: Double
    public var mode: Mode
    public var showSiteswap: Bool
    /// How the camera moves (`camera=rotate`) and whom it follows (`follow=b`).
    public var camera: CameraMotion
    public var follow: Follow
    public var fromLibrary: Bool
    public var categoryId: String
    public var object: Object
    /// How each kind of object looks, whatever chose them (`balls=`, `clubs=`, `rings=`).
    public var ballStyle: BallStyle
    public var clubStyle: ClubStyle
    public var ringStyle: RingStyle
    /// How clubs are decorated, whatever chose them (`decoration=`).
    public var decoration: Decoration
    public var speed: Double
    /// Several jugglers get different body colours (`jcolors=0` turns it off).
    public var colorJugglers: Bool
    public var hands: Bool
    /// The floor (`floor=1` or `floor=0`), the shadows on it (`shadows=`) and the jugglers' bodies (`body=`).
    public var floor: Scene
    public var shadows: Scene
    public var body: Body
    public var objectColoring: ObjectColoring
    public var stage: Stage
    public var trails: Trails
    /// How far apart the jugglers in a feed stand, 0 (narrowest) to `widestFeed` (`feed=<width>`).
    public var feedWidth: Int
    /// Randomize mode: a random library pattern every `randomizeInterval` seconds (`random=1`).
    public var randomize: Bool
    /// Seconds per Randomize pattern, within `PatternShuffler.intervalRange` (`interval=<seconds>`).
    public var randomizeInterval: Int
    /// The diagram under the juggler, or nil for none (`diagram=ladder`).
    public var diagram: DiagramMode?
    /// How the diagram colours throws (`dcolor=throw`).
    public var diagramColoring: DiagramColoring
    /// Where the diagram goes (`dside=left`); a link without it means the bottom on every platform.
    public var diagramSide: DiagramSide

    /// The defaults, with the diagram on this platform's side.
    public init() {
        self = Self.schema.defaults
        diagramSide = .platformDefault
    }

    /// Reads a query string (with or without the leading "?"); missing or invalid values take the defaults.
    public init(query: String) {
        self = Core.decode(AppState.self, jm_state_from_query(query)) ?? Self.schema.defaults
    }

    /// Reads the query of a web share link or a `jugglemaster://` deep link.
    public init(url: URL) {
        self.init(query: URLComponents(url: url, resolvingAgainstBaseURL: false)?.percentEncodedQuery ?? "")
    }

    /// Query string without "?", omitting defaults exactly like the web app.
    public var query: String {
        Core.string(jm_state_to_query(Core.encode(self)))
    }

    /// Link to the web app with this state.
    public var webLink: URL {
        let query = query
        return query.isEmpty ? Self.webURL : URL(string: "\(Self.webURL.absoluteString)?\(query)")!
    }

    struct Schema: Decodable, Sendable {
        struct Range: Decodable, Sendable {
            var min: Double
            var max: Double
            var step: Double?
        }
        struct Ranges: Decodable, Sendable {
            var hr: Range
            var dr: Range
            var speed: Range
            var feedWidth: Range
            var randomizeInterval: Range
        }
        struct Choice: Decodable, Sendable {
            var value: String?
            var engine: Int32?
        }
        var defaults: AppState
        var ranges: Ranges
        var choices: [String: [Choice]]
    }

    /// Every link setting's default, the numbers' ranges and the engine's values (jm_state_schema).
    static let schema = Core.decode(Schema.self, jm_state_schema())!

    /// The engine's value for a setting's value (jm_set_floor, jm_set_stage, ...).
    private static func engineValue(_ setting: String, _ value: String) -> Int32 {
        schema.choices[setting]?.first { $0.value == value }?.engine ?? 0
    }
}
