internal import CJMLib

public enum RenderMode: Int32, Sendable, CaseIterable {
    case twoD = 1
    case threeD = 2
}

public enum EngineType: Int32, Sendable {
    case juggleMaster = 0
    case juggleSaver = 1
}

public enum ObjectType: Int32, Sendable, CaseIterable {
    case `default` = 0
    case ball = 1
    case club = 2
    case ring = 3
    /// Clubs drawn as fish, whatever the clubs' style.
    case fish = 6

    /// The kinds of object the picker offers.
    public static let kinds: [ObjectType] = [.ball, .club, .ring]

    /// The kind of this type (ball, club or ring), or default for the site's own objects.
    public var kind: ObjectType {
        self == .fish ? .club : Self.kinds.contains(self) ? self : .default
    }
}

public enum CameraPreset: Int32, Sendable, CaseIterable {
    case front = 0
    case left = 1
    case back = 2
    case right = 3
    case high = 4
    /// Straight down, for passing patterns.
    case top = 5
}

/// Swift face of `jm_capi.h`. Every call makes `GLContext.shared` current
/// first, because setters may create or delete GL objects.
@MainActor
public final class Engine {
    public static let shared = Engine()

    public static let speedRange: ClosedRange<Float> = 0.1...10
    public static let defaultSpeed: Float = 3

    public private(set) var isStarted = false

    private init() {}

    private func gl<T>(_ body: () -> T) -> T {
        GLContext.shared.makeCurrent()
        return body()
    }

    /// Creates the engine on first use, resizes afterwards.
    @discardableResult
    public func start(width: Int, height: Int) -> Bool {
        isStarted = gl { jm_capi_init(Int32(width), Int32(height)) } == 1
        return isStarted
    }

    public func resize(width: Int, height: Int) {
        gl { jm_resize(Int32(width), Int32(height)) }
    }

    // MARK: Frames

    /// Advances and draws, or only draws while paused.
    public func frame() { gl { jm_frame() } }
    public func draw() { gl { jm_draw() } }
    public func render() { gl { jm_render() } }
    public func step(frames: Int) { gl { jm_step_frames(Int32(frames)) } }
    /// Pauses, then plays on with each frame until the next throw has been made.
    public func playToNextThrow() { gl { jm_play_to_next_throw() } }
    /// Pauses and moves on one frame at 60 a second.
    public func nextFrame() { gl { jm_next_frame() } }
    /// The throw chosen on the paused diagram, in beats on its scrolling timeline.
    public var diagramPauseTarget: Double? {
        let target = jm_get_diagram_target()
        return target < 0 ? nil : Double(target)
    }

    public func tapDiagram(throwAt time: Double?) {
        gl { jm_tap_diagram(time == nil ? 0 : 1, Float(time ?? 0)) }
    }

    /// Still advancing to a throw.
    public var isStepping: Bool { jm_get_stepping() != 0 }

    public var isPaused: Bool {
        get { jm_get_paused() != 0 }
        set { jm_set_paused(newValue ? 1 : 0) }
    }

    /// Pins the animation clock (fps > 0) for reproducible frames; 0 restores wall-clock time.
    public func setFixedFrameRate(_ fps: Float) { gl { jm_set_fixed_framerate(fps) } }

    // MARK: Pattern

    /// False (keeping the current pattern) if no engine juggles `site`. `hr` and `dr` are a library pattern's
    /// height and dwell ratios (JuggleMaster's #HR and #DR).
    @discardableResult
    public func setPattern(
        name: String, site: String, hr: Double = PatternDefaults.hr, dr: Double = PatternDefaults.dr
    ) -> Bool {
        gl { jm_set_pattern_ex(name, site, Float(hr), Float(dr)) } == 1
    }
    public func setStyle(_ style: String) { gl { jm_set_style(style) } }
    public var patternName: String { String(cString: jm_get_pattern_name()) }
    public var style: String { String(cString: jm_get_style()) }
    public var engineType: EngineType { EngineType(rawValue: jm_get_engine()) ?? .juggleMaster }
    /// The engine `setPattern` picked for the current pattern.
    public var patternEngineType: EngineType { EngineType(rawValue: jm_get_pattern_engine()) ?? .juggleMaster }
    /// Whether both engines juggle the current pattern.
    public var canSwitchEngine: Bool { jm_can_switch_engine() == 1 }

    /// Juggles the current pattern with `engine` if it can, keeping the style; true if it does.
    @discardableResult
    public func setEngine(_ engine: EngineType) -> Bool { gl { jm_set_engine(engine.rawValue) } == 1 }

    /// A pattern file's style, as rows of catch x, catch y, throw x, throw y, for `setStyle` to find by name.
    public func defineStyle(_ name: String, rows: [Int8]) {
        rows.withUnsafeBufferPointer { buffer in
            guard let base = buffer.baseAddress else { return }
            gl { jm_define_style(name, base, Int32(rows.count / 4)) }
        }
    }

    public var speed: Float {
        get { jm_get_speed() }
        set { gl { jm_set_speed(newValue) } }
    }

    /// Objects in `pattern`, 0 if no engine juggles it; changes nothing.
    public func objectCount(of pattern: String) -> Int { Int(jm_get_object_count(pattern)) }
    /// Jugglers sharing `pattern`, 0 if no engine juggles it; changes nothing.
    public func jugglerCount(of pattern: String) -> Int { Int(jm_get_pattern_juggler_count(pattern)) }

    /// Whether `setPattern` would accept `pattern`.
    public func isValidPattern(_ pattern: String) -> Bool { jm_is_valid_pattern(pattern) == 1 }
    public func isValidJuggleMasterPattern(_ pattern: String) -> Bool { jm_is_valid_jm_pattern(pattern) == 1 }
    public func isValidJuggleSaverPattern(_ pattern: String) -> Bool { jm_is_valid_js_pattern(pattern) == 1 }
    /// The pattern's throws as text, equal for two sites that juggle the same pattern in any notation;
    /// "" for an invalid site.
    public func patternKey(of pattern: String) -> String { String(cString: jm_get_pattern_key(pattern)) }
    /// The patterns the generator lists for `options`; changes nothing.
    public func generate(_ options: GeneratorOptions) -> GeneratorResult {
        let a = options.engineArguments
        return GeneratorResult(
            json: String(
                cString: jm_generate(
                    a.kind, a.objects, a.maxPeriod, a.maxThrow, a.multiplex, a.bounce, a.flags, a.limit)))
    }

    /// Jugglers passing the current pattern (`J2:966`); 1 for solo patterns.
    public var jugglerCount: Int { Int(jm_get_juggler_count()) }

    /// Whether the current pattern is a feed (one juggler passing to several).
    public var isFeed: Bool { jm_get_is_feed() == 1 }

    /// How far apart the jugglers being fed stand: 0 (narrowest) to `feedWidths - 1` (widest, the default).
    public var feedWidth: Int {
        get { Int(jm_get_feed_width()) }
        set { gl { jm_set_feed_width(Int32(newValue)) } }
    }
    public var feedWidths: Int { Int(jm_get_feed_width_count()) }

    /// That distance in metres.
    public func feedWidthMetres(_ width: Int) -> Double { Double(jm_get_feed_width_metres(Int32(width))) }

    /// Whether several jugglers get different body colours.
    public var colorsJugglers: Bool {
        get { jm_get_juggler_colors() == 1 }
        set { gl { jm_set_juggler_colors(newValue ? 1 : 0) } }
    }

    public var hands: Bool {
        get { jm_get_hands() == 1 }
        set { gl { jm_set_hands(newValue ? 1 : 0) } }
    }

    /// The floor, the shadows on it and the jugglers' legs: off (0), on (1) or on for patterns that bounce on the
    /// floor (2). The view frames down to the floor while it or the legs show.
    public var floorMode: Int32 {
        get { jm_get_floor() }
        set { gl { jm_set_floor(newValue) } }
    }
    public var shadowsMode: Int32 {
        get { jm_get_shadows() }
        set { gl { jm_set_shadows(newValue) } }
    }
    public var legsMode: Int32 {
        get { jm_get_legs() }
        set { gl { jm_set_legs(newValue) } }
    }

    /// What colours the objects: each its own (0), the value of its throw (1) or the juggler who throws it (2).
    public var objectColoring: Int32 {
        get { jm_get_object_coloring() }
        set { gl { jm_set_object_coloring(newValue) } }
    }

    /// Whether a new pattern is juggled into from the one playing (JuggleSaver), not cut to.
    public var smoothChanges: Bool {
        get { jm_get_smooth_changes() != 0 }
        set { gl { jm_set_smooth_changes(newValue ? 1 : 0) } }
    }

    /// A dotted line along each object's path: none (0), its flight while in the air (1), or on through the hand
    /// to its next throw (2).
    public var trails: Int32 {
        get { jm_get_trails() }
        set { gl { jm_set_trails(newValue) } }
    }

    /// What the scene stands in: black (0), a studio (1), a night stage (2), a sports hall (3), a theatre (4) or a
    /// park (5).
    public var stage: Int32 {
        get { jm_get_stage() }
        set { gl { jm_set_stage(newValue) } }
    }

    public var site: String { String(cString: jm_get_site()) }
    /// Always inside `site`, whatever the engine reports.
    public var siteRange: Range<Int> {
        Self.clamped(Int(jm_get_sitepos_start()), Int(jm_get_sitepos_stop()), to: site.count)
    }

    /// A JuggleSaver site as the siteswap display shows it: the throws without what styles them (object
    /// letters, positions, spins, the formation); unchanged for JuggleMaster.
    public func shownSite(of site: String) -> String { String(cString: jm_shown_site(site)) }

    /// The siteswap display: `site` with `siteRange` (in a routine, each juggler's throw in the part being
    /// juggled), or one row per juggler for passing patterns written per juggler, each as `shownSite(of:)`
    /// shows it.
    public var siteRows: [SiteswapDisplay] {
        let count = Int(jm_get_site_rows())
        guard count > 1 else {
            let part = (Int(jm_get_part_start()), Int(jm_get_part_stop()))
            let site = site
            guard part.1 > part.0 else {
                return [shown(site, start: Int(jm_get_sitepos_start()), stop: Int(jm_get_sitepos_stop()))]
            }
            // each juggler's throw in the part, or the part itself where there are none
            let throwsMade = (0..<jm_get_juggler_count()).map {
                (Int(jm_get_part_throw_start($0)), Int(jm_get_part_throw_stop($0)))
            }.filter { $0.1 > $0.0 }
            guard let first = throwsMade.first else { return [shown(site, start: part.0, stop: part.1)] }
            var display = shown(site, start: first.0, stop: first.1)
            display.otherThrows = throwsMade.dropFirst().map { shownRange(site, start: $0.0, stop: $0.1) }
            display.part = shownRange(site, start: part.0, stop: part.1)
            return [display]
        }
        return (0..<Int32(count)).map { row in
            var display = shown(
                String(cString: jm_get_row_site(row)), start: Int(jm_get_row_sitepos_start(row)),
                stop: Int(jm_get_row_sitepos_stop(row)))
            display.juggler = Int(row)
            display.color = Int(jm_get_juggler_color(row))
            return display
        }
    }

    /// A site as shown, with where its positions fall in it; worked out once a site (rows are read every frame).
    private struct ShownSite {
        var text: String
        var positions: [Int: Int] = [:]
    }
    private var shownSites: [String: ShownSite] = [:]

    private func shown(_ site: String, start: Int, stop: Int) -> SiteswapDisplay {
        SiteswapDisplay(site: shownText(site), range: shownRange(site, start: start, stop: stop))
    }

    private func shownText(_ site: String) -> String {
        // JuggleMaster shows its sites as they are
        let key = "\(jm_get_engine())|\(site)"
        if shownSites[key] == nil {
            if shownSites.count > 32 { shownSites.removeAll() }
            shownSites[key] = ShownSite(text: shownSite(of: site))
        }
        return shownSites[key]?.text ?? site
    }

    /// Where site[start, stop) is in `shownText(site)`.
    private func shownRange(_ site: String, start: Int, stop: Int) -> Range<Int> {
        let text = shownText(site)
        let key = "\(jm_get_engine())|\(site)"
        let position = { (pos: Int) -> Int in
            if let known = self.shownSites[key]?.positions[pos] { return known }
            let mapped = Int(jm_shown_site_pos(site, Int32(pos)))
            self.shownSites[key]?.positions[pos] = mapped
            return mapped
        }
        return Self.clamped(position(start), position(stop), to: text.count)
    }

    /// Body colour of a juggler as 0xRRGGBB.
    public func jugglerColor(_ juggler: Int) -> Int { Int(jm_get_juggler_color(Int32(juggler))) }

    /// The current pattern as a ladder/causal diagram, or nil when nothing is juggled.
    public var diagram: Diagram? { Diagram(json: String(cString: jm_get_diagram())) }
    /// The current pattern as a sheet to read and print, or nil when nothing is juggled.
    public var patternSheet: PatternSheet? { PatternSheet(json: String(cString: jm_get_pattern_sheet())) }
    /// Where the animation is on the diagram's clock: beats into the period.
    public var diagramTime: Double { Double(jm_get_diagram_time()) }
    /// The objects as they are juggled now, for colouring the diagram by object.
    public var diagramObjects: [Diagram.Object] { Diagram.Object.list(json: String(cString: jm_get_diagram_objects())) }

    private static func clamped(_ start: Int, _ stop: Int, to count: Int) -> Range<Int> {
        let start = min(max(0, start), count)
        return start..<min(max(start, stop), count)
    }

    // MARK: Rendering

    public func setRenderMode(_ mode: RenderMode) { gl { jm_set_render_mode(mode.rawValue) } }

    public var objectType: ObjectType {
        get { ObjectType(rawValue: jm_get_object_type()) ?? .default }
        set { gl { jm_set_object_type(newValue.rawValue) } }
    }

    /// How the objects of a kind look, whatever chose them: 0 random (picked again for each pattern), else one of
    /// the kind's styles (the engine values of AppState.BallStyle, ClubStyle and RingStyle).
    public func setObjectStyle(_ style: Int32, of kind: ObjectType) { gl { jm_set_object_style(kind.rawValue, style) } }
    public func objectStyle(of kind: ObjectType) -> Int32 { jm_get_object_style(kind.rawValue) }

    /// The style a library pattern gives its objects of the style's kind while that kind's style is random (its
    /// objectStyle); nil for none. Setting a pattern clears it.
    public func setPatternObjectStyle(_ style: String?) { gl { jm_set_pattern_object_style(style ?? "") } }

    /// The kinds of object juggled now.
    public var objectKinds: [ObjectType] {
        let bits = jm_get_object_kinds()
        return ObjectType.kinds.filter { bits & (1 << $0.rawValue) != 0 }
    }

    /// How clubs are decorated, whatever chose them (AppState.Decoration's engine values).
    public var clubDecoration: Int32 {
        get { jm_get_club_decoration() }
        set { gl { jm_set_club_decoration(newValue) } }
    }

    // MARK: Camera

    /// Rotates the camera by a drag delta normalized to the view size.
    public func orbit(dx: Float, dy: Float) { gl { jm_orbit_camera(dx, dy) } }
    /// Slides the scene by a drag delta normalized to the view height, keeping the camera's angle.
    public func pan(dx: Float, dy: Float) { gl { jm_pan_camera(dx, dy) } }
    public func setCameraPreset(_ preset: CameraPreset) { gl { jm_set_camera_preset(preset.rawValue) } }
    public func resetCamera() { gl { jm_reset_camera() } }

    public var autoRotate: Bool {
        get { jm_get_autorotate() != 0 }
        set { gl { jm_set_autorotate(newValue ? 1 : 0) } }
    }

    public func zoom(by delta: Float) { gl { jm_zoom(delta) } }
    public func resetZoom() { gl { jm_reset_zoom() } }
    public var zoom: Float { jm_get_zoom() }

    /// How the camera moves (jm_set_camera_motion, AppState.CameraMotion's engine values); a preset and orbiting
    /// stop it.
    public var cameraMotion: Int32 {
        get { jm_get_camera_motion() }
        set { gl { jm_set_camera_motion(newValue) } }
    }

    /// Whom the camera follows (jm_set_follow, AppState.Follow's engine values).
    public var follow: Int32 {
        get { jm_get_follow() }
        set { gl { jm_set_follow(newValue) } }
    }
}
