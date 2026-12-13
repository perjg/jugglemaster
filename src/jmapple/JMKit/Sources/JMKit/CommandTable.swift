import Foundation
import JMCore

/// What the quick bar, the keyboard and the help screen can do, in the order they are shown (`jm_commands` in
/// jm_core.h): the groups, the commands with their keys, the quick controls and the default pins, by id. Titles are
/// the app's strings.
public struct CommandTable: Decodable, Sendable {
    public struct Command: Decodable, Sendable {
        public var id: String
        public var group: String
        /// The characters that run it; the first is the one shown.
        public var keys: [String]
        /// What the platform must have for it (`fullScreenWindow`), or nil.
        public var needs: String?
    }

    public struct QuickControl: Decodable, Sendable {
        public var id: String
        public var needs: String?
    }

    public var groups: [String]
    public var commands: [Command]
    public var quickControls: [QuickControl]
    public var defaultPinned: [String]

    public static let shared = Core.decode(CommandTable.self, jm_commands())!

    /// The trait `needs` names for a window that can go full screen.
    public static let fullScreenWindow = "fullScreenWindow"
}
