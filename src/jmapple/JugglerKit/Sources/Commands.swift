import Foundation

/// Everything the quick bar, the keyboard and the help screen can do, in one table (web: lib/commands.ts, with
/// the same ids and keys): the key handling, the buttons' tooltips and the help all read it.
public enum Command: String, CaseIterable, Identifiable, Sendable {
    case patternBrowser, siteswapEntry, previousPattern, nextPattern, previousCategory, nextCategory, randomize
    case pause, slower, faster, baseSpeed, nextObject
    case camera1, camera2, camera3, camera4, camera5, camera6
    case zoomIn, zoomOut, zoomReset, autoRotate, fullScreen
    case info, share, nextDiagram, siteswapOverlay, help

    public enum Group: String, CaseIterable, Sendable {
        case patterns, playback, view, panels

        public var title: String { jmLocalized(key: "commandGroups.\(rawValue)") }
    }

    public var id: String { rawValue }

    public var group: Group {
        switch self {
        case .patternBrowser, .siteswapEntry, .previousPattern, .nextPattern, .previousCategory, .nextCategory,
            .randomize:
            .patterns
        case .pause, .slower, .faster, .baseSpeed, .nextObject: .playback
        case .camera1, .camera2, .camera3, .camera4, .camera5, .camera6, .zoomIn, .zoomOut, .zoomReset, .autoRotate,
            .fullScreen:
            .view
        case .info, .share, .nextDiagram, .siteswapOverlay, .help: .panels
        }
    }

    /// The keys that run it; the first is the one shown.
    public var keys: [Character] {
        switch self {
        case .patternBrowser: ["p"]
        case .siteswapEntry: ["s"]
        case .previousPattern: ["["]
        case .nextPattern: ["]"]
        case .previousCategory: ["{"]
        case .nextCategory: ["}"]
        case .randomize: ["r"]
        case .pause: [" "]
        case .slower: [","]
        case .faster: ["."]
        case .baseSpeed: ["/"]
        case .nextObject: ["o"]
        case .camera1: ["1"]
        case .camera2: ["2"]
        case .camera3: ["3"]
        case .camera4: ["4"]
        case .camera5: ["5"]
        case .camera6: ["6"]
        case .zoomIn: ["+", "="]
        case .zoomOut: ["-"]
        case .zoomReset: ["0"]
        case .autoRotate: ["a"]
        case .fullScreen: ["f"]
        case .info: ["i"]
        case .share: ["l"]
        case .nextDiagram: ["d"]
        case .siteswapOverlay: ["t"]
        case .help: ["?"]
        }
    }

    /// The commands this platform has: full screen is the Mac's.
    public static var available: [Command] {
        #if os(macOS)
        allCases
        #else
        allCases.filter { $0 != .fullScreen }
        #endif
    }

    private static let byKey: [Character: Command] = Dictionary(
        allCases.flatMap { command in command.keys.map { ($0, command) } }, uniquingKeysWith: { first, _ in first })

    /// The command a key runs, or nil; letters in either case.
    public static func forKey(_ key: Character) -> Command? {
        let command = byKey[Character(key.lowercased())] ?? byKey[key]
        return command.flatMap { available.contains($0) ? $0 : nil }
    }

    public var title: String { jmLocalized(key: "commands.\(rawValue)") }

    /// The key shown for it: Space for " ", letters in capitals.
    public var keyLabel: String {
        let key = keys[0]
        return key == " " ? jmLocalized("quickbar.space") : key.uppercased()
    }

    /// Its title with its key, for tooltips.
    public var tooltip: String { "\(title) (\(keyLabel))" }

    /// The camera preset a camera command chooses, in the order the presets are shown.
    public var cameraPreset: CameraPreset? {
        let cameras: [Command] = [.camera1, .camera2, .camera3, .camera4, .camera5, .camera6]
        return cameras.firstIndex(of: self).map { CameraPreset.displayOrder[$0] }
    }

    public static func camera(for preset: CameraPreset) -> Command {
        let cameras: [Command] = [.camera1, .camera2, .camera3, .camera4, .camera5, .camera6]
        return cameras[CameraPreset.displayOrder.firstIndex(of: preset) ?? 2]
    }
}

/// Speed as a multiple of the base speed (1× is `AppState.defaultSpeed`).
public enum SpeedMultiple {
    /// The steps slower and faster go through.
    public static let steps = [0.1, 0.25, 0.5, 0.75, 1, 1.25, 1.5, 2, 2.5, 3]
    /// The quick choices.
    public static let choices = [0.25, 0.5, 1]
    /// The Settings slider's range and step (inside `AppState.speedRange`).
    public static let sliderRange = 0.05...3.3
    public static let sliderStep = 0.05

    /// The next step up (`direction` 1) or down (-1) from a multiple, which may lie between steps.
    public static func step(from multiple: Double, by direction: Int) -> Double {
        let epsilon = 0.001
        if direction > 0 { return steps.first { $0 > multiple + epsilon } ?? steps[steps.count - 1] }
        return steps.last { $0 < multiple - epsilon } ?? steps[0]
    }

    /// The index of the step at or above a multiple, for a stepped slider.
    public static func index(of multiple: Double) -> Int {
        steps.firstIndex { $0 >= multiple - 0.001 } ?? steps.count - 1
    }

    /// "1×", "0.5×", "1.25×".
    public static func label(_ multiple: Double) -> String {
        let rounded = (multiple * 100).rounded() / 100
        let number = rounded == rounded.rounded() ? String(Int(rounded)) : String(rounded)
        return "\(number)×"
    }
}

/// The controls the quick bar can show; those not pinned to it are under More.
public enum QuickControl: String, CaseIterable, Identifiable, Sendable {
    case category, pattern, speed, objects, view, mode, engine, info, share, randomize, pause, diagram, siteswap, trails
    case fullScreen, help

    public static let defaultPinned: [QuickControl] = [.category, .pattern, .speed, .objects, .view, .engine]

    public var id: String { rawValue }

    /// The controls this platform has: full screen is the Mac's.
    public static var available: [QuickControl] {
        #if os(macOS)
        allCases
        #else
        allCases.filter { $0 != .fullScreen }
        #endif
    }

    public var title: String {
        switch self {
        case .category: jmLocalized("quickbar.category")
        case .pattern: jmLocalized("quickbar.pattern")
        case .speed: jmLocalized("quickbar.speed")
        case .objects: jmLocalized("quickbar.objects")
        case .view: jmLocalized("quickbar.view")
        case .mode: jmLocalized("menu.mode")
        case .engine: jmLocalized("menu.engine")
        case .info: Command.info.title
        case .share: Command.share.title
        case .randomize: Command.randomize.title
        case .pause: Command.pause.title
        case .diagram: Command.nextDiagram.title
        case .siteswap: Command.siteswapOverlay.title
        case .trails: jmLocalized("menu.trails")
        case .fullScreen: Command.fullScreen.title
        case .help: Command.help.title
        }
    }

    /// The pinned controls as saved: their ids, comma-separated.
    public static func pinned(from saved: String) -> [QuickControl] {
        let ids = Set(saved.split(separator: ",").map(String.init))
        return available.filter { ids.contains($0.rawValue) }
    }

    public static func saved(_ pinned: [QuickControl]) -> String {
        pinned.map(\.rawValue).joined(separator: ",")
    }
}

extension JugglerModel {
    /// Runs a command that changes the juggler; false for those that open a panel or a window, which the app
    /// handles.
    @discardableResult
    public func run(_ command: Command) -> Bool {
        switch command {
        case .previousPattern: stepPattern(by: -1)
        case .nextPattern: stepPattern(by: 1)
        case .previousCategory: stepCategory(by: -1)
        case .nextCategory: stepCategory(by: 1)
        case .randomize: if library != nil { toggleRandomizing() }
        case .pause: togglePause()
        case .slower: stepSpeed(by: -1)
        case .faster: stepSpeed(by: 1)
        case .baseSpeed: setSpeedMultiple(1)
        case .nextObject: nextObjectType()
        case .camera1, .camera2, .camera3, .camera4, .camera5, .camera6:
            if let preset = command.cameraPreset { setCameraPreset(preset) }
        case .zoomIn: zoomIn()
        case .zoomOut: zoomOut()
        case .zoomReset: resetZoom()
        case .autoRotate: toggleAutoRotate()
        case .nextDiagram: cycleDiagramMode()
        case .siteswapOverlay: showSiteswap.toggle()
        case .patternBrowser, .siteswapEntry, .fullScreen, .info, .share, .help: return false
        }
        return true
    }
}
