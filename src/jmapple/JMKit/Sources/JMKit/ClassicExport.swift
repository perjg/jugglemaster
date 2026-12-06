import Foundation

/// The library in the classic file formats: JuggleMaster's patterns.jm (patterns with a JuggleMaster version)
/// and JuggleSaver's pattern list (patterns with a JuggleSaver version). A pattern in several categories is
/// listed in each. Port of src/jmwasm/ui/src/lib/patterns/export.ts; keep the two in step.
extension PatternLibrary {
    /// JuggleMaster's built-in Normal (jmlib.cpp), which a classic file defines like any other style.
    public static let normalRows: [Int8] = [13, 0, 4, 0]

    private var leaves: [Category] { categories.filter(\.isLeaf) }

    private static func title(_ category: Category) -> String { category.path.joined(separator: " - ") }

    private static func number(_ value: Double) -> String {
        let rounded = (value * 1000).rounded() / 1000
        return rounded == rounded.rounded() ? String(Int(rounded)) : String(rounded)
    }

    /// A style as a classic file writes it: %name, then {catch x, catch y}{throw x, throw y} a row.
    public static func styleBlock(_ name: String, _ rows: [Int8]) -> [String] {
        let pad = { (v: Int8) in String(repeating: " ", count: max(0, 3 - String(v).count)) + String(v) }
        return ["%\(name)"]
            + stride(from: 0, to: rows.count - 3, by: 4).map { i in
                "{\(pad(rows[i])),\(pad(rows[i + 1]))}{\(pad(rows[i + 2])),\(pad(rows[i + 3]))}"
            }
    }

    public func exportJuggleMaster() -> String {
        var lines = [
            "/-------------------------------------",
            "/ JuggleMaster pattern library, exported from the JuggleMaster apps (jugglemaster.net)",
            "/ The original library: JuggleMaster Version 1.60, Copyright (c) 1995-1996 Ken Matsuoka",
            "/-------------------------------------",
            "",
        ]
        var defined = Set<String>()
        for category in leaves {
            let versions = patterns(in: category.id).compactMap { p in p.jm.map { (p, $0) } }
            if versions.isEmpty { continue }
            lines += ["/[ \(Self.title(category)) ]", ""]
            // a category starts with Normal at the default height and dwell
            var style = PatternDefaults.style
            var hr = PatternDefaults.hr
            var dr = PatternDefaults.dr
            for (pattern, version) in versions {
                if version.dr != dr { lines.append("#DR=\(Self.number(version.dr))") }
                if version.hr != hr { lines.append("#HR=\(Self.number(version.hr))") }
                if version.style != style {
                    let rows = version.style == PatternDefaults.style ? Self.normalRows : styles[version.style] ?? []
                    lines +=
                        defined.contains(version.style) ? ["%\(version.style)"] : Self.styleBlock(version.style, rows)
                    defined.insert(version.style)
                }
                (style, hr, dr) = (version.style, version.hr, version.dr)
                lines.append(pattern.name == version.site ? version.site : "\(version.site)\t\(pattern.name)")
            }
            lines.append("")
        }
        return lines.joined(separator: "\n")
    }

    /// A JuggleSaver entry's parentheses hold its authors and its quotes delimit it.
    private static func entryName(_ pattern: Pattern, object: ObjectName? = nil) -> String {
        let name = pattern.name.replacingOccurrences(of: "(", with: "[").replacingOccurrences(of: ")", with: "]")
            .replacingOccurrences(of: "\"", with: "'")
        let objectPart = object.map { ", \($0.rawValue)s" } ?? ""
        let credits = pattern.credits.isEmpty ? "" : " (\(pattern.credits.joined(separator: " + ")))"
        return name + objectPart + credits
    }

    public func exportJuggleSaver() -> String {
        var lines = [
            "$ ====================================================================== $",
            "$   JuggleSaver pattern library, exported from the JuggleMaster apps     $",
            "$   (jugglemaster.net). Each pattern names its author.                   $",
            "$ ====================================================================== $",
            "",
        ]
        for category in leaves {
            let versions = patterns(in: category.id).compactMap { p in p.js.map { (p, $0) } }
            if versions.isEmpty { continue }
            let title = Self.title(category)
            let entries = versions.reduce(0) { $0 + 1 + $1.1.sites.count }
            lines += [
                "", "$ \(title)", "$ \(String(repeating: "-", count: title.count))", "$ (\(entries) entries)", "",
            ]
            for (pattern, version) in versions {
                lines.append("\"\(Self.entryName(pattern))\" \(version.site);")
                for object in ObjectName.allCases {
                    if let site = version.sites[object] {
                        lines.append("\"\(Self.entryName(pattern, object: object))\" \(site);")
                    }
                }
            }
        }
        return lines.joined(separator: "\r\n") + "\r\n"
    }
}
