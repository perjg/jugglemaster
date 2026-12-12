import Foundation
import Testing

@testable import JMKit

/// The bundled library (data/library) as the apps read it.
struct PatternLibraryTests {
    static let folder = URL(fileURLWithPath: #filePath)
        .deletingLastPathComponent().appendingPathComponent("../../../../../data/library").standardized

    static let library = Result { try PatternLibrary.load(folder: folder) }

    @Test func loadsTheTreeAndPatterns() throws {
        let library = try Self.library.get()
        #expect(library.patterns.count > 800)
        let leaf = try #require(library.category(id: "passing-2-6"))
        #expect(leaf.isLeaf && leaf.path == ["Passing", "2 jugglers", "6 clubs"])
        #expect(leaf.label == "Passing › 2 jugglers › 6 clubs")
        #expect(library.category(id: "passing")?.isLeaf == false)
        #expect(library.children(of: nil).map(\.id).contains("passing"))
        #expect(library.categoryGroups.contains { $0.title == "Passing › 2 jugglers" })
        #expect(library.styles["Mills Mess"]?.count == 12)
        // every pattern sits in categories that hold patterns
        for pattern in library.patterns {
            #expect(pattern.categories.allSatisfy { library.category(id: $0)?.isLeaf == true })
        }
    }

    @Test func versionsAndWhatTheyPlay() throws {
        let library = try Self.library.get()
        let mills = try #require(library.pattern(id: "standard-mills-mess"))
        #expect(mills.prefer == .js && mills.openVersion() == .js)
        #expect(mills.openVersion(fixed: .jm) == .jm)
        #expect(mills.play(.jm) == VersionPlay(site: "3", style: "Mills Mess", hr: 0.13, dr: 0.5))

        var burke = try #require(library.pattern(id: "burkes-barrage"))
        burke.only = .jm
        #expect(burke.openVersion(fixed: .js) == .jm)

        let shower = try #require(library.pattern(id: "five-shower"))
        let ring = try #require(shower.play(.js, object: .ring))
        #expect(ring.site.hasPrefix("9r") && shower.play(.js, object: .ball)?.site == shower.js?.site)
        #expect(shower.version(ofSite: ring.site) == .js)

        let low = try #require(library.pattern(id: "5-ball-low-bounce"))
        #expect(low.play(.js) == VersionPlay(site: "5BHF", hr: 0.05))
        #expect(low.objectStyle == "silicone-ball" && mills.objectStyle == nil)
        #expect(library.pattern(id: "5-ball-hyperforce-bounce")?.play(.js)?.hr == PatternDefaults.hr)
    }

    @Test func findsPatternsBySiteNameCategoryAndStyle() throws {
        let library = try Self.library.get()
        #expect(library.findPattern(site: "3", name: "Standard Mills Mess")?.id == "standard-mills-mess")
        let grail = library.findPattern(site: "J2:9c7c5c")
        #expect(grail?.name == "Holy Grail")
        #expect(library.search("holy grail").contains { $0.id == grail?.id })
        // the same throws in another notation, with a key from outside (the engine's in the apps)
        let found = library.search("3.5p 4.5p 2.5p") { site in
            site == "3.5p 4.5p 2.5p" || site == "J2:9c7c5c" ? "k" : site
        }
        #expect(found.contains { $0.id == grail?.id })
    }

    @Test func exportsTheClassicFormats() throws {
        let library = try Self.library.get()
        let jm = library.exportJuggleMaster()
        let listings = library.patterns.filter { $0.jm != nil }.reduce(0) { $0 + $1.categories.count }
        let lines = jm.split(separator: "\n").filter { line in
            guard let first = line.first else { return false }
            return !"/#%{".contains(first)
        }
        #expect(lines.count == listings)
        #expect(jm.contains("%Mills Mess\n{ -1,  0}{-12,  0}"))
        let js = library.exportJuggleSaver()
        let entries = library.patterns.compactMap(\.js).count
        #expect(js.components(separatedBy: "\r\n").filter { $0.hasPrefix("\"") }.count >= entries)
    }

    @Test func juggleSaverHeightRatioSurvivesChangesAndLibrariesMadeInCode() {
        var pattern = Pattern(
            id: "low", name: "Low bounce", categories: ["c"], js: JsVersion(site: "5B", hr: 0.05))
        #expect(pattern.play(.js)?.hr == 0.05)
        pattern.name = "Lower"
        #expect(pattern.play(.js)?.hr == 0.05)
        let library = PatternLibrary(categories: [Category(id: "c", name: "C")], patterns: [pattern])
        #expect(library.patterns.first?.js?.hr == 0.05 && library.patterns.first?.play(.js)?.hr == 0.05)
        #expect(library.patterns.first == pattern)
    }

    @Test func badFilesAreNamed() {
        let index = Data(#"{"version":1,"files":["a.json"],"categories":[],"styles":{}}"#.utf8)
        #expect {
            try PatternLibrary(index: index, files: [Data("{oops".utf8)])
        } throws: { error in
            ((error as NSError).userInfo[NSLocalizedFailureReasonErrorKey] as? String)?.hasPrefix("a.json") == true
        }
    }
}
