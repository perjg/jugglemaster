import JugglerKit
import SwiftUI

/// The pattern library: categories, recents and search. Focusing a pattern previews it on the
/// juggler; Select keeps it.
struct TVPatternBrowser: View {
    let model: JugglerModel
    let onSearch: () -> Void
    let onCommit: () -> Void

    @State private var path: [JMKit.Category] = []
    @State private var showRecent = false

    var body: some View {
        NavigationStack(path: $path) {
            Group {
                if let library = model.library {
                    root(library)
                } else if model.libraryFailed {
                    Text(jmLocalized("menu.patternsLoadError"))
                } else {
                    ProgressView(jmLocalized("menu.patternsLoading"))
                }
            }
            .navigationDestination(for: JMKit.Category.self) { category in
                if category.isLeaf {
                    TVPatternList(
                        title: category.name, patterns: model.library?.patterns(in: category.id) ?? [],
                        categoryId: category.id, model: model, onCommit: onCommit)
                } else {
                    List(model.library?.children(of: category.id) ?? []) { child in
                        categoryLink(child)
                    }
                    .navigationTitle(category.name)
                }
            }
        }
    }

    private func root(_ library: PatternLibrary) -> some View {
        VStack(alignment: .leading, spacing: 16) {
            HStack(spacing: 12) {
                Button(jmLocalized("menu.categories")) { showRecent = false }
                    .modifier(SelectedTint(selected: !recentShown))
                    .accessibilityIdentifier("filter-all")
                if !model.recentPatterns.items.isEmpty {
                    Button(jmLocalized("menu.recent")) { showRecent = true }
                        .modifier(SelectedTint(selected: recentShown))
                        .accessibilityIdentifier("filter-recent")
                }
                Button(action: onSearch) {
                    Image(systemName: "magnifyingglass")
                }
                .accessibilityLabel(jmLocalized("menu.search"))
                .accessibilityIdentifier("search")
            }
            .focusSection()
            rootList(library)
        }
    }

    private var recentShown: Bool { showRecent && !model.recentPatterns.items.isEmpty }

    private func rootList(_ library: PatternLibrary) -> some View {
        List {
            if recentShown {
                Section {
                    if model.recentPatterns.items.filter(\.isFavorite).count > 1 || model.favoriteSource == .patterns {
                        Button {
                            model.shuffleFavorites(.patterns)
                            onCommit()
                        } label: {
                            Label(
                                model.favoriteSource == .patterns
                                    ? jmLocalized("quickbar.stopShuffle") : jmLocalized("quickbar.shuffleFavorites"),
                                systemImage: "shuffle")
                        }
                        .accessibilityIdentifier("shuffle-patterns")
                    }
                    ForEach(model.recentPatterns.items, id: \.self) { item in
                        Button {
                            if model.applyRecent(item) { onCommit() }
                        } label: {
                            HStack {
                                if item.isFavorite {
                                    Image(systemName: "star.fill").foregroundStyle(.yellow)
                                }
                                RecentPatternLabel(item, category: model.categoryLabel(of: item))
                            }
                        }
                        .contextMenu {
                            Button(item.isFavorite ? jmLocalized("menu.unfavorite") : jmLocalized("menu.favorite")) {
                                model.toggleFavorite(item)
                            }
                            Button(jmLocalized("menu.remove"), role: .destructive) {
                                model.recentPatterns.remove(item)
                            }
                        }
                    }
                }
            } else {
                Section(jmLocalized("menu.category")) {
                    ForEach(library.children(of: nil)) { category in
                        categoryLink(category)
                    }
                }
            }
        }
    }

    private func categoryLink(_ category: JMKit.Category) -> some View {
        NavigationLink(category.name, value: category)
            .accessibilityIdentifier("category-\(category.id)")
    }
}

/// Patterns of a category or search; focus previews after a short pause, Select commits.
struct TVPatternList: View {
    let title: String
    let patterns: [Pattern]
    /// The category browsed, or nil for search results (each in its home category)
    var categoryId: String?
    let model: JugglerModel
    let onCommit: () -> Void

    static let previewDelay: Duration = .milliseconds(500)

    @FocusState private var focused: Pattern.ID?

    var body: some View {
        List(patterns) { pattern in
            Button {
                if model.commitPreview(pattern, categoryId: categoryId) { onCommit() }
            } label: {
                VStack(alignment: .leading, spacing: 4) {
                    Text(pattern.name).lineLimit(1)
                    if let site = pattern.shownSite {
                        Text(site).font(.caption.monospaced()).foregroundStyle(.secondary).lineLimit(1)
                    }
                }
            }
            .focused($focused, equals: pattern.id)
            .accessibilityIdentifier("pattern-\(pattern.id)")
        }
        .navigationTitle(title)
        .task(id: focused) {
            guard let id = focused, let pattern = patterns.first(where: { $0.id == id }) else { return }
            try? await Task.sleep(for: Self.previewDelay)
            if !Task.isCancelled {
                model.preview(pattern, categoryId: categoryId)
            }
        }
    }
}

/// Full-screen search across the library: the tvOS search keyboard needs the whole width (it also takes
/// dictation and the iPhone's Continuity Keyboard). Select juggles a result.
struct TVPatternSearch: View {
    let model: JugglerModel
    let onCommit: () -> Void

    @State private var query = ""

    var body: some View {
        let results = query.isEmpty ? [] : model.searchLibrary(query)
        NavigationStack {
            List(results) { pattern in
                Button {
                    if model.apply(pattern) { onCommit() }
                } label: {
                    HStack {
                        Text(pattern.name).lineLimit(1)
                        Spacer()
                        if let site = pattern.shownSite {
                            Text(site).font(.caption.monospaced()).foregroundStyle(.secondary).lineLimit(1)
                        }
                        Text(pattern.categories.first.flatMap { model.library?.category(id: $0)?.label } ?? "")
                            .font(.caption).foregroundStyle(.secondary).lineLimit(1)
                            .frame(maxWidth: 520, alignment: .trailing)
                    }
                }
                .accessibilityIdentifier("result-\(pattern.id)")
            }
            .searchable(text: $query, prompt: jmLocalized("menu.searchPlaceholder"))
            .overlay {
                if !query.isEmpty && results.isEmpty {
                    Text(jmLocalized("menu.searchNoResults")).foregroundStyle(.secondary)
                }
            }
        }
    }
}

/// Marks the selected option of a button group.
struct SelectedTint: ViewModifier {
    let selected: Bool

    func body(content: Content) -> some View {
        content
            .overlay(alignment: .bottom) {
                if selected {
                    Capsule().frame(height: 4).padding(.horizontal, 12).offset(y: 4)
                }
            }
            .accessibilityAddTraits(selected ? .isSelected : [])
    }
}
