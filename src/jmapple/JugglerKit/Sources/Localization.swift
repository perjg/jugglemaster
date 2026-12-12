import Foundation
import JMKit

private final class BundleToken {}

extension Bundle {
    /// Holds `Localizable.xcstrings` shared by all apps.
    public static let jugglerKit = Bundle(for: BundleToken.self)
}

/// Localized string from JugglerKit's catalog; keys mirror the web app's i18n keys.
public func jmLocalized(_ key: String.LocalizationValue) -> String {
    String(localized: key, bundle: .jugglerKit)
}

/// The same for a key built at run time (an interpolated LocalizationValue looks up "key%lld" instead).
public func jmLocalized(key: String) -> String {
    Bundle.jugglerKit.localizedString(forKey: key, value: nil, table: nil)
}

extension CameraPreset {
    /// Left to right as shown in the presets bar (web order).
    public static let displayOrder: [CameraPreset] = [.left, .front, .right, .high, .back, .top]

    public var title: String {
        switch self {
        case .left: jmLocalized("camera.left")
        case .back: jmLocalized("camera.back")
        case .front: jmLocalized("camera.front")
        case .high: jmLocalized("camera.high")
        case .right: jmLocalized("camera.right")
        case .top: jmLocalized("camera.top")
        }
    }
}

extension ObjectType {
    /// The name of the kind.
    public var kindTitle: String {
        switch kind {
        case .ball: jmLocalized("menu.objectBalls")
        case .club: jmLocalized("menu.objectClubs")
        case .ring: jmLocalized("menu.objectRings")
        default: jmLocalized("menu.objectDefault")
        }
    }

    /// The heading over the styles of the kind.
    public var stylesTitle: String {
        switch kind {
        case .club: jmLocalized("menu.objectLookClubs")
        case .ring: jmLocalized("menu.objectLookRings")
        default: jmLocalized("menu.objectLookBalls")
        }
    }

    /// The library's name for objects of this type, whose site made for them it plays.
    public var siteName: String? {
        self == .fish ? "fish" : kind == .ball ? "ball" : kind == .club ? "club" : kind == .ring ? "ring" : nil
    }
}

extension AppState.BallStyle {
    public var title: String {
        switch self {
        case .random: jmLocalized("menu.lookRandom")
        case .solid: jmLocalized("menu.lookSolid")
        case .beanbag: jmLocalized("menu.lookBeanbag")
        case .stage: jmLocalized("menu.lookStage")
        case .silicone: jmLocalized("menu.lookSilicone")
        }
    }
}

extension AppState.ClubStyle {
    public var title: String {
        switch self {
        case .random: jmLocalized("menu.lookRandom")
        case .standard: jmLocalized("menu.lookStandard")
        case .slim: jmLocalized("menu.lookSlim")
        case .fish: jmLocalized("menu.lookFish")
        }
    }
}

extension AppState.RingStyle {
    public var title: String {
        switch self {
        case .random: jmLocalized("menu.lookRandom")
        case .standard: jmLocalized("menu.lookStandard")
        case .twoTone: jmLocalized("menu.lookTwoTone")
        }
    }
}

extension EngineType {
    public var title: String {
        switch self {
        case .juggleMaster: jmLocalized("menu.engineJuggleMaster")
        case .juggleSaver: jmLocalized("menu.engineJuggleSaver")
        }
    }
}

extension GeneratorOptions.Kind {
    public var title: String {
        switch self {
        case .async: jmLocalized("generator.async")
        case .sync: jmLocalized("generator.sync")
        case .passing: jmLocalized("generator.passing")
        }
    }
}

extension GeneratorOptions.Bounce {
    public var title: String {
        switch self {
        case .off: jmLocalized("generator.off")
        case .lift: jmLocalized("generator.lift")
        case .force: jmLocalized("generator.force")
        }
    }
}

extension GeneratorResult {
    /// "93 patterns", or "The first 500 patterns" when the list stops short.
    public var countText: String {
        let count = patterns.count
        if count == 0 { return more ? jmLocalized("generator.timedOut") : jmLocalized("generator.none") }
        if more { return String(format: jmLocalized("generator.first"), count) }
        return count == 1 ? jmLocalized("generator.countOne") : String(format: jmLocalized("generator.count"), count)
    }
}

extension AppState.Decoration {
    /// The name of the decoration.
    public var title: String {
        switch self {
        case .standard: jmLocalized("menu.lookStandard")
        case .whiteHandle: jmLocalized("menu.decorationWhiteHandle")
        case .stripes: jmLocalized("menu.decorationStripes")
        case .bands: jmLocalized("menu.decorationBands")
        case .single: jmLocalized("menu.decorationSingle")
        case .spiral: jmLocalized("menu.decorationSpiral")
        case .glitter: jmLocalized("menu.decorationGlitter")
        case .random: jmLocalized("menu.lookRandom")
        }
    }
}
