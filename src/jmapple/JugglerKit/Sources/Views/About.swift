import SwiftUI

/// Who made JuggleMaster and its patterns. Kept in step with CREDITS and the web app's About tab.
public enum Credits {
    public struct Author: Identifiable {
        public let name: String
        public let role: String
        public var id: String { name }
    }

    public static var authors: [Author] {
        [
            Author(name: "Per Johan Groland", role: jmLocalized("about.roleJmlib")),
            Author(name: "Ken Matsuoka", role: jmLocalized("about.roleJuggleMaster")),
            Author(name: "Brian Apps", role: jmLocalized("about.roleJuggleSaver")),
            Author(name: "Gary Briggs (Chunky Kibbles)", role: jmLocalized("about.roleJmdlx")),
        ]
    }

    public static let contributors = [
        "Barton Chittenden", "Aidan Burns", "Jorgen Cederlof", "Paul Norton", "Tim Gradwell",
        "Tom Davie (Scotch Tom)", "Simon Elliston Ball", "Arkanes", "Greg Gilbert", "catstar",
    ]

    public static let juggleMasterPatternAuthors = [
        "Isaac Orr", "Barton Chittenden (JMPatt)", "JAG", "Toshiyuki Mori", "Paul Norton", "Chunky Kibbles",
        "Tim Andrews", "Ryuhan", "Tom Davie",
    ]

    public static let juggleSaverPatternAuthors = [
        "Isaac Orr", "Greg Kennedy", "Brian Apps", "Matt Macauley", "Matt Shacklady", "Bendy Dan",
        "Bruce Tiemann", "Guy Tavori", "Steve Nagosky", "JAG", "Henrik Nilsson", "Duncan Hoyle",
    ]

    public static let passingSources = [
        "Madison Area Jugglers' Pattern Book (Michael Newton and the Madison Area Jugglers; "
            + "madjugglers.com/majpatternbook; CC BY 3.0, creativecommons.org/licenses/by/3.0)",
        "Modern Club Passing (Christian Kästner; modernpassing.com; CC BY 4.0, creativecommons.org/licenses/by/4.0)",
        "Juggling Lab's pattern lists (Jack Boyce and the Juggling Lab contributors)", "Juggloid",
        "Passing Patterns Compendium (Mark Weston)",
    ]

    public static var copyrights: [String] {
        [
            "JuggleMaster 1.60 © 1995–1996 Ken Matsuoka",
            "JuggleSaver, Juggler3D © 2005–2008 Brian Apps",
            "jmlib © 2000–2008, 2025–2026 Per Johan Groland, © 2003 Gary Briggs",
            "JMDlx © 2002–2008 Per Johan Groland, © 2003–2004 Gary Briggs",
            "\(jmLocalized("about.copyrightApps")) © 2025–2026 Per Johan Groland",
            "\(jmLocalized("about.copyrightPatterns")) © 1999 Isaac Orr",
            "gltrackball © 2002, 2005 Jamie Zawinski; trackball © 1993, 1994 Silicon Graphics, Inc.",
        ]
    }

    public static var patternLines: [String] {
        [
            "\(jmLocalized("about.jmLibrary")) \(juggleMasterPatternAuthors.joined(separator: ", ")).",
            "\(jmLocalized("about.jsLibrary")) \(juggleSaverPatternAuthors.joined(separator: ", ")).",
            "\(jmLocalized("about.passingPatterns")) Per Johan Groland.",
            "\(jmLocalized("about.passingSources")) \(passingSources.joined(separator: "; ")). "
                + jmLocalized("about.passingSourcesNote"),
        ]
    }
}

/// The engines' history and what is new. Kept in step with the web app's HowItWorksDialog and index.html.
public enum HowItWorks {
    public static let projectURL = URL(string: "https://github.com/perjg/jugglemaster")!
    public static let webURL = URL(string: "https://jugglemaster.net")!

    public static var paragraphs: [String] { (1...12).map { jmLocalized(key: "history.p\($0)") } }
    public static var enhancements: [String] { (1...8).map { jmLocalized(key: "history.e\($0)") } }
}

/// The Details text, to scroll through.
public struct HowItWorksView: View {
    public init() {}

    public var body: some View {
        ScrollView {
            VStack(alignment: .leading, spacing: 12) {
                HStack(spacing: 4) {
                    Text("\(jmLocalized("history.projectPage")):")
                    #if os(tvOS)
                    Text(HowItWorks.projectURL.absoluteString)
                    #else
                    Link(HowItWorks.projectURL.absoluteString, destination: HowItWorks.projectURL)
                    #endif
                }
                HStack(spacing: 4) {
                    Text("\(jmLocalized("history.webVersion")):")
                    #if os(tvOS)
                    Text(HowItWorks.webURL.absoluteString)
                    #else
                    Link(HowItWorks.webURL.absoluteString, destination: HowItWorks.webURL)
                    #endif
                }
                ForEach(HowItWorks.paragraphs, id: \.self) { Text($0) }
                Text(jmLocalized("history.enhancements")).font(.headline)
                ForEach(HowItWorks.enhancements, id: \.self) { Text("• \($0)") }
            }
            .frame(maxWidth: .infinity, alignment: .leading)
            .padding()
        }
        .accessibilityIdentifier("howItWorks")
    }
}

/// The About page as sections of a `Form` or `List`.
public struct AboutSections: View {
    @State private var showsHowItWorks = false

    public init() {}

    public var body: some View {
        Section {
            Text(jmLocalized("about.tagline"))
            Button(jmLocalized("history.title"), systemImage: "info.circle") { showsHowItWorks = true }
                .accessibilityIdentifier("howItWorksButton")
        }
        .sheet(isPresented: $showsHowItWorks) {
            NavigationStack {
                HowItWorksView()
                    .navigationTitle(jmLocalized("history.title"))
                    .toolbar {
                        ToolbarItem(placement: .confirmationAction) {
                            Button(jmLocalized("sheet.close")) { showsHowItWorks = false }
                        }
                    }
            }
            #if os(macOS)
            .frame(width: 560, height: 600)
            #endif
        }
        Section(jmLocalized("about.authors")) {
            ForEach(Credits.authors) { author in
                VStack(alignment: .leading, spacing: 2) {
                    Text(author.name)
                    Text(author.role).font(.caption).foregroundStyle(.secondary)
                }
            }
        }
        Section(jmLocalized("about.contributors")) {
            VStack(alignment: .leading, spacing: 2) {
                Text("\(jmLocalized("about.contributorsNote")):").font(.caption).foregroundStyle(.secondary)
                Text(Credits.contributors.joined(separator: ", "))
            }
        }
        Section(jmLocalized("about.patterns")) {
            ForEach(Credits.patternLines, id: \.self) { Text($0) }
        }
        Section(jmLocalized("about.copyright")) {
            ForEach(Credits.copyrights, id: \.self) { Text($0).font(.caption) }
            Text(jmLocalized("about.license")).font(.caption).foregroundStyle(.secondary)
        }
    }
}

#if os(iOS) || os(macOS)
/// The library in the classic file formats, and the original files it was made from, to share or save.
public struct LibraryFilesSection: View {
    let model: JugglerModel

    @State private var files: [(title: String, url: URL)] = []

    public init(model: JugglerModel) {
        self.model = model
    }

    public var body: some View {
        Section {
            Text("\(jmLocalized("about.libraryFilesNote")):").font(.caption).foregroundStyle(.secondary)
            ForEach(files, id: \.url) { file in
                ShareLink(item: file.url) {
                    Label(file.title, systemImage: "square.and.arrow.down")
                }
            }
        } header: {
            Text(jmLocalized("about.libraryFiles"))
        }
        // written once the library is there, not every time the page shows
        .task(id: model.library?.patterns.count) {
            if files.count < 4 { files = makeFiles() }
        }
    }

    /// The exports, written to the temporary folder, and the bundled originals.
    private func makeFiles() -> [(title: String, url: URL)] {
        var files: [(title: String, url: URL)] = []
        if let library = model.library {
            let folder = FileManager.default.temporaryDirectory
            for (title, name, text) in [
                (jmLocalized("about.exportJm"), "patterns.jm", library.exportJuggleMaster()),
                (jmLocalized("about.exportJs"), "moresites.txt", library.exportJuggleSaver()),
            ] {
                let url = folder.appendingPathComponent(name)
                if (try? text.write(to: url, atomically: true, encoding: .utf8)) != nil {
                    files.append((title, url))
                }
            }
        }
        for (title, name, ext) in [
            (jmLocalized("about.originalJm"), "patterns", "jm"), (jmLocalized("about.originalJs"), "moresites", "txt"),
        ] {
            if let url = Bundle.main.url(forResource: name, withExtension: ext) {
                files.append((title, url))
            }
        }
        return files
    }
}
#endif
