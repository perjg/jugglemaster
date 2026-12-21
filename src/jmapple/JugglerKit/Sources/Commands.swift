import Foundation
import JMKit

/// The traits of this platform that a command or quick control may need (`CommandTable`): a window that can go
/// full screen is the Mac's.
private let platformTraits: Set<String> = {
    #if os(macOS)
    [CommandTable.fullScreenWindow]
    #else
    []
    #endif
}()

private func onPlatform(_ needs: String?) -> Bool {
    needs.map(platformTraits.contains) ?? true
}

/// Everything the quick bar, the keyboard and the help screen can do: the key handling, the buttons' tooltips and
/// the help all read it. The groups, the commands' order and keys, the quick controls and the default pins are the
/// shared core's (`CommandTable`, jm_commands); the titles are the app's strings.
public enum Command: String, CaseIterable, Identifiable, Sendable {
    case patternBrowser, siteswapEntry, previousPattern, nextPattern, previousCategory, nextCategory, favorite,
        randomize
    case pause, nextThrow, nextFrame, slower, faster, baseSpeed, nextObject
    case camera1, camera2, camera3, camera4, camera5, camera6
    case zoomIn, zoomOut, zoomReset, autoRotate, cameraMotion, follow, fullScreen
    case info, share, nextDiagram, siteswapOverlay, help

    public enum Group: String, CaseIterable, Sendable {
        case patterns, playback, view, panels

        /// The groups in the order they are shown.
        public static let ordered: [Group] = CommandTable.shared.groups.compactMap(Group.init(rawValue:))

        public var title: String { jmLocalized(key: "commandGroups.\(rawValue)") }
    }

    public var id: String { rawValue }

    private static let entries: [Command: CommandTable.Command] = Dictionary(
        CommandTable.shared.commands.compactMap { entry in Command(rawValue: entry.id).map { ($0, entry) } },
        uniquingKeysWith: { first, _ in first })

    private var entry: CommandTable.Command {
        guard let entry = Self.entries[self] else { preconditionFailure("jm_commands has no command \(rawValue)") }
        return entry
    }

    public var group: Group {
        guard let group = Group(rawValue: entry.group) else {
            preconditionFailure("jm_commands puts \(rawValue) in an unknown group \(entry.group)")
        }
        return group
    }

    /// The keys that run it; the first is the one shown.
    public var keys: [Character] {
        entry.keys.compactMap { $0.count == 1 ? $0.first : nil }
    }

    /// The commands this platform has, in the order they are shown.
    public static let available: [Command] = CommandTable.shared.commands
        .filter { onPlatform($0.needs) }
        .compactMap { Command(rawValue: $0.id) }

    private static let byKey: [Character: Command] = Dictionary(
        available.flatMap { command in command.keys.map { ($0, command) } }, uniquingKeysWith: { first, _ in first })

    /// The command a key runs, or nil; letters in either case.
    public static func forKey(_ key: Character) -> Command? {
        byKey[Character(key.lowercased())] ?? byKey[key]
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
    public static let choices = [0.25, 0.5, 0.75, 1]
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
    case category, pattern, speed, objects, scene, view, mode, engine, info, share, favorite, randomize, pause, diagram,
        siteswap
    case trails, fullScreen, help, settings

    /// The controls pinned to the quick bar at first.
    public static let defaultPinned: [QuickControl] = CommandTable.shared.defaultPinned
        .compactMap(QuickControl.init(rawValue:))

    public var id: String { rawValue }

    /// The controls this platform has, in the order they are shown.
    public static let available: [QuickControl] = CommandTable.shared.quickControls
        .filter { onPlatform($0.needs) }
        .compactMap { QuickControl(rawValue: $0.id) }

    public var title: String {
        switch self {
        case .category: jmLocalized("quickbar.category")
        case .pattern: jmLocalized("quickbar.pattern")
        case .speed: jmLocalized("quickbar.speed")
        case .objects: jmLocalized("quickbar.objects")
        case .scene: jmLocalized("quickbar.scene")
        case .view: jmLocalized("quickbar.view")
        case .mode: jmLocalized("menu.mode")
        case .engine: jmLocalized("menu.engine")
        case .info: Command.info.title
        case .share: Command.share.title
        case .favorite: jmLocalized("quickbar.favorite")
        case .randomize: jmLocalized("quickbar.randomize")
        case .pause: Command.pause.title
        case .diagram: Command.nextDiagram.title
        case .siteswap: Command.siteswapOverlay.title
        case .trails: jmLocalized("menu.trails")
        case .fullScreen: Command.fullScreen.title
        case .help: Command.help.title
        case .settings: jmLocalized("menu.settings")
        }
    }

    /// The pinned controls as saved: their ids, comma-separated. A control the app did not have when they were
    /// saved (`known`, saved the same way; pins saved without it knew all but Scene) is pinned if it is by default.
    public static func pinned(from saved: String, known: String? = nil) -> [QuickControl] {
        var seen = Set<QuickControl>()
        var result = saved.split(separator: ",").compactMap { QuickControl(rawValue: String($0)) }
            .filter { available.contains($0) && seen.insert($0).inserted }
        let knew = known.map { Set($0.split(separator: ",").map(String.init)) }
        for control in defaultPinned where !(knew?.contains(control.rawValue) ?? (control != .scene)) {
            if available.contains(control), seen.insert(control).inserted { result.append(control) }
        }
        return result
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
        case .favorite: toggleCurrentFavorite()
        case .randomize: nextRandomPattern()
        case .pause: togglePause()
        case .nextThrow: playToNextThrow()
        case .nextFrame: nextFrame()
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
        case .cameraMotion: cycleCameraMotion()
        case .follow: cycleFollow()
        case .nextDiagram: cycleDiagramMode()
        case .siteswapOverlay: showSiteswap.toggle()
        case .patternBrowser, .siteswapEntry, .fullScreen, .info, .share, .help: return false
        }
        return true
    }
}
