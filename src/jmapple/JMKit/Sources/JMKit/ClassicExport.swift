import Foundation
import JMCore

/// The library in the classic file formats (`jm_library_export_*` in jm_core.h): JuggleMaster's patterns.jm
/// (patterns with a JuggleMaster version) and JuggleSaver's pattern list (patterns with a JuggleSaver version). A
/// pattern in several categories is listed in each.
extension PatternLibrary {
    /// JuggleMaster's built-in Normal (jmlib.cpp), which a classic file defines like any other style.
    public static let normalRows: [Int8] = (Core.decode([Int].self, jm_library_style_rows(nil, "Normal")) ?? [])
        .map { Int8(clamping: $0) }

    /// A style as a classic file writes it: %name, then {catch x, catch y}{throw x, throw y} a row.
    public static func styleBlock(_ name: String, _ rows: [Int8]) -> [String] {
        Core.decode([String].self, jm_style_block(name, Core.encode(rows.map(Int.init)))) ?? []
    }

    public func exportJuggleMaster() -> String {
        Core.string(jm_library_export_jm(core.pointer))
    }

    public func exportJuggleSaver() -> String {
        Core.string(jm_library_export_js(core.pointer))
    }
}
