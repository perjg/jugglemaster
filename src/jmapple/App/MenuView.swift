import JugglerKit
import SwiftUI

/// The web app's menu: siteswap entry or pattern library with mode, objects and recents, all the
/// settings, or About. Shown as the sidebar on iPad and Mac and in a sheet on iPhone.
struct MenuView: View {
    enum Tab: Hashable {
        case siteswap
        case pattern
        case settings
        case about
    }

    @Bindable var model: JugglerModel
    let panels: AppPanels
    /// Previous and next buttons beside the pattern, where the stage does not have its own.
    var stepsPatterns = true
    /// Called after a pattern was picked, so a compact layout can get out of the way.
    var onPatternChosen: () -> Void = {}

    @State private var tab: Tab
    @State private var siteswap = ""
    @FocusState private var focusedField: AppPanels.MenuField?

    init(
        model: JugglerModel, panels: AppPanels, stepsPatterns: Bool = true,
        onPatternChosen: @escaping () -> Void = {}
    ) {
        self.model = model
        self.panels = panels
        self.stepsPatterns = stepsPatterns
        self.onPatternChosen = onPatternChosen
        _tab = State(initialValue: model.state.fromLibrary ? .pattern : .siteswap)
    }

    var body: some View {
        Form {
            Section {
                Picker(jmLocalized("menu.menu"), selection: $tab) {
                    Text(jmLocalized("menu.tabSite")).tag(Tab.siteswap)
                    Text(jmLocalized("menu.tabPattern")).tag(Tab.pattern)
                    Image(systemName: "gearshape")
                        .accessibilityLabel(jmLocalized("menu.settings"))
                        .tag(Tab.settings)
                    Image(systemName: "info.circle")
                        .accessibilityLabel(jmLocalized("about.about"))
                        .tag(Tab.about)
                }
                .pickerStyle(.segmented)
                .labelsHidden()
                .accessibilityIdentifier("menuTab")
            }

            switch tab {
            case .siteswap:
                SiteswapSection(model: model, text: $siteswap, focus: $focusedField, onSubmit: onPatternChosen)
                quickSettingsSection
                GeneratorSection(model: model, onChoose: onPatternChosen)
                recentSiteswaps
            case .pattern:
                PatternSection(
                    model: model, stepsPatterns: stepsPatterns, focus: $focusedField, onChoose: onPatternChosen)
                quickSettingsSection
                recentPatterns
            case .settings:
                settingsSection
            case .about:
                AboutSections()
                LibraryFilesSection(model: model)
            }
        }
        .formStyle(.grouped)
        .task(id: panels.menuRequest) {
            guard let request = panels.menuRequest else { return }
            if request.field == .settings {
                focusedField = nil
                tab = .settings
                panels.menuRequestHandled()
                return
            }
            tab = request.field == .siteswap ? .siteswap : .pattern
            // the tab's field is there once it has been drawn
            try? await Task.sleep(for: .milliseconds(150))
            guard !Task.isCancelled else { return }
            focusedField = request.field
            panels.menuRequestHandled()
        }
    }

    /// Style, engine, mode and objects, at hand next to the pattern.
    private var quickSettingsSection: some View {
        Section {
            Picker(
                jmLocalized("menu.style"),
                selection: Binding(get: { model.selectedStyle }, set: { model.setStyle($0) })
            ) {
                ForEach(model.styleChoices, id: \.self) { Text(model.styleTitle($0)).tag($0) }
            }
            .accessibilityIdentifier("style")

            Toggle(
                isOn: Binding(
                    get: { model.actualEngine == .juggleSaver },
                    set: { model.setEngine($0 ? .juggleSaver : .juggleMaster) })
            ) {
                LabeledContent(jmLocalized("menu.engine"), value: model.actualEngine.title)
            }
            .disabled(!model.canSwitchEngine)
            .help(model.canSwitchEngine ? "" : jmLocalized("menu.engineFixed"))
            .accessibilityIdentifier("engine")

            modeToggle
            objectsPicker
        }
    }

    @ViewBuilder private var settingsSection: some View {
        Section {
            modeToggle
            Picker(
                jmLocalized("menu.fixEngine"),
                selection: Binding(get: { model.fixedEngine }, set: { model.setFixedEngine($0) })
            ) {
                Text(jmLocalized("menu.fixEngineOwn")).tag(EngineType?.none)
                Text(jmLocalized("menu.fixEngineJuggleSaver")).tag(Optional(EngineType.juggleSaver))
                Text(jmLocalized("menu.fixEngineJuggleMaster")).tag(Optional(EngineType.juggleMaster))
            }
            .accessibilityIdentifier("fixEngine")
            Picker(jmLocalized("camera.motion"), selection: $model.camera) {
                ForEach(AppState.CameraMotion.allCases, id: \.self) {
                    Text(JugglerModel.cameraMotionTitle($0)).tag($0)
                }
            }
            .accessibilityIdentifier("cameraMotion")
            if model.jugglerCount > 1 {
                Picker(jmLocalized("camera.follow"), selection: $model.follow) {
                    ForEach(model.followChoices, id: \.self) { Text(JugglerModel.followTitle($0)).tag($0) }
                }
                .accessibilityIdentifier("follow")
            }
            Toggle(jmLocalized("menu.showSiteswap"), isOn: $model.showSiteswap)
                .accessibilityIdentifier("showSiteswap")
            Picker(jmLocalized("menu.diagram"), selection: $model.diagramMode) {
                ForEach(JugglerModel.diagramModes, id: \.self) { mode in
                    Text(JugglerModel.diagramTitle(mode)).tag(mode)
                }
            }
            .accessibilityIdentifier("diagram")
            if model.diagramMode != nil {
                Picker(jmLocalized("menu.diagramColors"), selection: $model.diagramColoring) {
                    ForEach(DiagramColoring.allCases, id: \.self) { coloring in
                        Text(JugglerModel.diagramColoringTitle(coloring)).tag(coloring)
                    }
                }
                .accessibilityIdentifier("diagramColors")
                Picker(jmLocalized("menu.diagramSide"), selection: $model.diagramSide) {
                    ForEach(DiagramSide.allCases, id: \.self) { side in
                        Text(JugglerModel.diagramSideTitle(side)).tag(side)
                    }
                }
                .accessibilityIdentifier("diagramSide")
            }
            Picker(jmLocalized("menu.body"), selection: $model.body) {
                ForEach(AppState.Body.allCases, id: \.self) { Text(JugglerModel.bodyTitle($0)).tag($0) }
            }
            .help(jmLocalized("menu.bodyAutoHint"))
            .accessibilityIdentifier("body")
            Toggle(jmLocalized("menu.hands"), isOn: $model.hands)
                .accessibilityIdentifier("hands")
            Picker(jmLocalized("menu.stage"), selection: $model.stage) {
                ForEach(AppState.Stage.allCases, id: \.self) { Text(JugglerModel.stageTitle($0)).tag($0) }
            }
            .help(JugglerModel.stageHint(model.stage))
            .accessibilityIdentifier("stage")
            Picker(jmLocalized("menu.trails"), selection: $model.trails) {
                ForEach(AppState.Trails.allCases, id: \.self) { Text(JugglerModel.trailsTitle($0)).tag($0) }
            }
            .help(jmLocalized(model.trails == .full ? "menu.trailsFullHint" : "menu.trailsAirHint"))
            .accessibilityIdentifier("trails")
            Picker(jmLocalized("menu.floor"), selection: $model.floor) {
                ForEach(AppState.Scene.allCases, id: \.self) { Text(JugglerModel.sceneTitle($0)).tag($0) }
            }
            .help(jmLocalized("menu.sceneAutoHint"))
            .accessibilityIdentifier("floor")
            Picker(jmLocalized("menu.shadows"), selection: $model.shadows) {
                ForEach(AppState.Scene.allCases, id: \.self) { Text(JugglerModel.sceneTitle($0)).tag($0) }
            }
            .help(jmLocalized("menu.shadowsAutoHint"))
            .accessibilityIdentifier("shadows")
            Picker(jmLocalized("menu.objectColors"), selection: $model.objectColoring) {
                ForEach(AppState.ObjectColoring.allCases, id: \.self) {
                    Text(JugglerModel.objectColoringTitle($0)).tag($0)
                }
            }
            .help(
                jmLocalized(
                    model.objectColoring == .thrower ? "menu.objectColorThrowerHint" : "menu.objectColorThrowHint")
            )
            .accessibilityIdentifier("objectColoring")
            if model.jugglerCount > 1 {
                Toggle(jmLocalized("menu.colorJugglers"), isOn: $model.colorJugglers)
                    .accessibilityIdentifier("colorJugglers")
            }
            if model.isFeed {
                FeedWidthControl(model: model)
            }
            VStack(alignment: .leading) {
                LabeledContent(jmLocalized("menu.speed")) {
                    Text(SpeedMultiple.label(model.speedMultiple)).monospacedDigit()
                }
                Slider(
                    value: Binding(
                        get: { model.speedMultiple }, set: { model.setSpeedMultiple($0, commit: false) }),
                    in: SpeedMultiple.sliderRange, step: SpeedMultiple.sliderStep
                ) { editing in
                    if !editing { model.setSpeedMultiple(model.speedMultiple) }
                }
                .accessibilityLabel(jmLocalized("menu.speed"))
                .accessibilityIdentifier("speed")
            }
            RandomizeIntervalControl(model: model)
            objectsPicker
        }
        Section(jmLocalized("menu.experimental")) {
            Toggle(jmLocalized("menu.smoothChanges"), isOn: $model.smoothChanges)
                .help(jmLocalized("menu.smoothChangesHint"))
                .accessibilityIdentifier("smoothChanges")
        }
    }

    private var modeToggle: some View {
        Toggle(isOn: Binding(get: { model.renderMode == .threeD }, set: { model.setRenderMode($0 ? .threeD : .twoD) }))
        {
            LabeledContent(jmLocalized("menu.mode"), value: model.renderMode == .threeD ? "3D" : "2D")
        }
        .accessibilityIdentifier("mode")
    }

    private var objectsPicker: some View {
        VStack(alignment: .leading) {
            Text(jmLocalized("menu.objects"))
            ObjectTypePicker(model: model, iconSize: 32)
        }
    }

    @ViewBuilder private var recentSiteswaps: some View {
        if !model.recentSiteswaps.items.isEmpty {
            Section(jmLocalized("menu.recent")) {
                if model.recentSiteswaps.items.filter(\.isFavorite).count > 1 || model.favoriteSource == .siteswaps {
                    Button {
                        model.shuffleFavorites(.siteswaps)
                        onPatternChosen()
                    } label: {
                        Label(
                            model.favoriteSource == .siteswaps
                                ? jmLocalized("quickbar.stopShuffle") : jmLocalized("quickbar.shuffleFavorites"),
                            systemImage: "shuffle")
                    }
                    .accessibilityIdentifier("shuffle-siteswaps")
                }
                ForEach(model.recentSiteswaps.items, id: \.self) { item in
                    RecentRow(
                        isFavorite: item.isFavorite,
                        onApply: {
                            if model.applyRecent(item) { onPatternChosen() }
                        },
                        onToggleFavorite: { model.recentSiteswaps.toggleFavorite(item) },
                        onRemove: { model.recentSiteswaps.remove(item) }
                    ) {
                        RecentSiteswapLabel(item)
                    }
                }
            }
        }
    }

    @ViewBuilder private var recentPatterns: some View {
        if !model.recentPatterns.items.isEmpty {
            Section(jmLocalized("menu.recent")) {
                if model.recentPatterns.items.filter(\.isFavorite).count > 1 || model.favoriteSource == .patterns {
                    Button {
                        model.shuffleFavorites(.patterns)
                        onPatternChosen()
                    } label: {
                        Label(
                            model.favoriteSource == .patterns
                                ? jmLocalized("quickbar.stopShuffle") : jmLocalized("quickbar.shuffleFavorites"),
                            systemImage: "shuffle")
                    }
                    .accessibilityIdentifier("shuffle-patterns")
                }
                ForEach(model.recentPatterns.items, id: \.self) { item in
                    RecentRow(
                        isFavorite: item.isFavorite,
                        onApply: {
                            if model.applyRecent(item) { onPatternChosen() }
                        },
                        onToggleFavorite: { model.toggleFavorite(item) },
                        onRemove: { model.recentPatterns.remove(item) }
                    ) {
                        RecentPatternLabel(item, category: model.categoryLabel(of: item))
                    }
                }
            }
        }
    }
}

/// Typed siteswap with live validation, style and engine preference.
private struct SiteswapSection: View {
    @Bindable var model: JugglerModel
    @Binding var text: String
    var focus: FocusState<AppPanels.MenuField?>.Binding
    let onSubmit: () -> Void

    @State private var selection: TextSelection?

    var body: some View {
        let validation = model.validate(text)
        Section {
            HStack {
                Text(jmLocalized("menu.enterSiteswap")).font(.subheadline.weight(.medium))
                NotationHelpButton()
                Spacer()
                if let validation, validation.isValid {
                    if validation.juggleMaster { Badge(text: jmLocalized("menu.filterJm")) }
                    if validation.juggleSaver { Badge(text: jmLocalized("menu.filterJs")) }
                }
            }
            field
                .font(.body.monospaced())
                .autocorrectionDisabled()
                #if os(iOS)
            .textInputAutocapitalization(.never)
            .keyboardType(.asciiCapable)
            .submitLabel(.go)
            .toolbar {
                ToolbarItemGroup(placement: .keyboard) {
                    ForEach(["[", "]", "(", ")", ",", "x"], id: \.self) { symbol in
                        Button(symbol) { insert(symbol) }
                        .font(.body.monospaced())
                    }
                }
            }
                #endif
                .padding(6)
                .background(tint(validation).opacity(0.15), in: RoundedRectangle(cornerRadius: 6))
                .overlay(
                    RoundedRectangle(cornerRadius: 6).stroke(tint(validation), lineWidth: validation == nil ? 0 : 1)
                )
                .onSubmit {
                    if model.submitSiteswap(text) {
                        text = ""
                        onSubmit()
                    }
                }
                .focused(focus, equals: .siteswap)
                .accessibilityIdentifier("siteswapField")

        }
    }

    /// The selection is only for the iOS symbol keys; on macOS a field bound to one keeps showing its
    /// placeholder after a paste.
    @ViewBuilder private var field: some View {
        #if os(iOS)
        TextField(jmLocalized("menu.siteswapPlaceholder"), text: $text, selection: $selection)
        #else
        TextField(jmLocalized("menu.siteswapPlaceholder"), text: $text)
        #endif
    }

    /// Replaces the selection (or inserts at the cursor) like typing would.
    private func insert(_ symbol: String) {
        guard let selection, case .selection(let range) = selection.indices else {
            text.append(symbol)
            return
        }
        let offset = text.distance(from: text.startIndex, to: range.lowerBound)
        text.replaceSubrange(range, with: symbol)
        let cursor = text.index(text.startIndex, offsetBy: offset + symbol.count)
        self.selection = TextSelection(insertionPoint: cursor)
    }

    private func tint(_ validation: SiteswapValidation?) -> Color {
        switch validation?.isValid {
        case true: .green
        case false: .red
        case nil: .clear
        }
    }
}

/// Library search and category browsing.
private struct PatternSection: View {
    let model: JugglerModel
    let stepsPatterns: Bool
    var focus: FocusState<AppPanels.MenuField?>.Binding
    let onChoose: () -> Void

    static let maxSearchResults = 50

    @State private var query = ""
    /// A category picked that starts nothing ("Select category"), until another pattern is juggled; the picker then
    /// shows that pattern's category again (web: userSelection).
    @State private var picked: String??

    private var juggling: [String] {
        let state = model.state
        return [state.name, state.pattern, state.categoryId, state.style, String(state.fromLibrary)]
    }

    var body: some View {
        Section {
            if let library = model.library {
                content(library)
            } else if model.libraryFailed {
                Text(jmLocalized("menu.patternsLoadError")).foregroundStyle(.red)
            } else {
                Text(jmLocalized("menu.patternsLoading")).foregroundStyle(.secondary)
            }
        }
        .onChange(of: juggling) { picked = nil }
    }

    @ViewBuilder private func content(_ library: PatternLibrary) -> some View {
        TextField(jmLocalized("menu.searchPlaceholder"), text: $query)
            .autocorrectionDisabled()
            .focused(focus, equals: .search)
            .accessibilityIdentifier("patternSearch")

        if query.trimmingCharacters(in: .whitespaces).isEmpty {
            categoryPicker(library)
            if let id = categorySelection(library).wrappedValue {
                patternPicker(library.patterns(in: id), categoryId: id)
            } else {
                Text(jmLocalized("menu.patternsNoCategory")).foregroundStyle(.secondary)
            }
        } else {
            let results = model.searchLibrary(query)
            if results.isEmpty {
                Text(jmLocalized("menu.searchNoResults")).foregroundStyle(.secondary)
            }
            patternRows(Array(results.prefix(Self.maxSearchResults)))
            if results.count > Self.maxSearchResults {
                Text(
                    String(
                        format: jmLocalized("menu.searchTruncated"), Self.maxSearchResults, results.count)
                )
                .font(.caption)
                .foregroundStyle(.secondary)
            }
        }
    }

    /// The category the juggled library pattern is browsed in, unless one was just picked that starts nothing. A
    /// picked category starts juggling its first pattern.
    private func categorySelection(_ library: PatternLibrary) -> Binding<String?> {
        Binding(
            get: {
                let id = if let picked { picked } else { model.currentCategoryId }
                return library.category(id: id ?? "")?.isLeaf == true ? id : nil
            },
            set: { id in
                if let id, let first = library.patterns(in: id).first {
                    picked = nil
                    model.apply(first, categoryId: id)
                } else {
                    picked = .some(id)
                }
            })
    }

    /// The categories, as a drop-down, with buttons either side that step through them where patterns are
    /// stepped too.
    @ViewBuilder private func categoryPicker(_ library: PatternLibrary) -> some View {
        if stepsPatterns {
            HStack {
                Button(Command.previousCategory.title, systemImage: "chevron.left.2") { stepCategory(by: -1) }
                    .labelStyle(.iconOnly)
                    .accessibilityIdentifier("previousCategory")
                categoryMenu(library)
                Button(Command.nextCategory.title, systemImage: "chevron.right.2") { stepCategory(by: 1) }
                    .labelStyle(.iconOnly)
                    .accessibilityIdentifier("nextCategory")
            }
            .buttonStyle(.borderless)
        } else {
            categoryMenu(library)
        }
    }

    private func categoryMenu(_ library: PatternLibrary) -> some View {
        Picker(jmLocalized("menu.category"), selection: categorySelection(library)) {
            Text(jmLocalized("menu.patternsSelectCategory")).tag(String?.none)
            ForEach(library.categoryGroups, id: \.title) { group in
                Section(group.title) {
                    ForEach(group.categories) { Text($0.name).tag(Optional($0.id)) }
                }
            }
        }
        .accessibilityIdentifier("category")
    }

    private func stepCategory(by step: Int) {
        picked = nil
        model.stepCategory(by: step)
    }

    private func isCurrent(_ pattern: JMKit.Pattern) -> Bool {
        // the model keeps the pattern it found until the state changes
        model.currentLibraryPattern?.id == pattern.id
    }

    /// A category's patterns, as a drop-down like the category, so what follows stays in reach.
    @ViewBuilder private func patternPicker(_ patterns: [JMKit.Pattern], categoryId: String) -> some View {
        if stepsPatterns {
            HStack {
                Button(jmLocalized("menu.patternPrevious"), systemImage: "chevron.left") { model.stepPattern(by: -1) }
                    .labelStyle(.iconOnly)
                    .disabled(!model.canStepPattern)
                    .accessibilityIdentifier("previousPattern")
                patternMenu(patterns, categoryId: categoryId)
                Button(jmLocalized("menu.patternNext"), systemImage: "chevron.right") { model.stepPattern(by: 1) }
                    .labelStyle(.iconOnly)
                    .disabled(!model.canStepPattern)
                    .accessibilityIdentifier("nextPattern")
            }
            .buttonStyle(.borderless)
        } else {
            patternMenu(patterns, categoryId: categoryId)
        }
    }

    private func patternMenu(_ patterns: [JMKit.Pattern], categoryId: String) -> some View {
        Picker(
            jmLocalized("menu.pattern"),
            selection: Binding(
                get: { patterns.first(where: isCurrent)?.id },
                set: { id in
                    guard let pattern = patterns.first(where: { $0.id == id }) else { return }
                    if model.apply(pattern, categoryId: categoryId) { onChoose() }
                })
        ) {
            if !patterns.contains(where: isCurrent) {
                Text(jmLocalized("menu.patternsSelectPattern")).tag(String?.none)
            }
            ForEach(patterns) { Text($0.name).tag(Optional($0.id)) }
        }
        .accessibilityIdentifier("pattern")
    }

    private func patternRows(_ patterns: [JMKit.Pattern]) -> some View {
        ForEach(patterns) { pattern in
            let current = isCurrent(pattern)
            Button {
                picked = nil
                if model.apply(pattern) { onChoose() }
            } label: {
                HStack {
                    VStack(alignment: .leading, spacing: 2) {
                        OneLineText(pattern.name)
                        if let site = pattern.shownSite {
                            OneLineText(site).font(.caption.monospaced()).foregroundStyle(.secondary)
                        }
                        if let home = pattern.categories.first.flatMap({ model.library?.category(id: $0) }) {
                            OneLineText(home.label).font(.caption).foregroundStyle(.secondary)
                        }
                    }
                    Spacer()
                    if current {
                        Image(systemName: "checkmark").foregroundStyle(.tint)
                    }
                }
                .contentShape(Rectangle())
            }
            .buttonStyle(.plain)
            .accessibilityAddTraits(current ? .isSelected : [])
        }
    }
}

/// A recent entry with favorite and remove actions (inline, in the context menu and as swipe actions).
private struct RecentRow<Label: View>: View {
    let isFavorite: Bool
    let onApply: () -> Void
    let onToggleFavorite: () -> Void
    let onRemove: () -> Void
    @ViewBuilder let label: Label

    var body: some View {
        HStack(spacing: 8) {
            Button(action: onApply) {
                label.contentShape(Rectangle())
            }
            .buttonStyle(.plain)
            Button(action: onToggleFavorite) {
                Image(systemName: isFavorite ? "star.fill" : "star")
                    .foregroundStyle(isFavorite ? .yellow : .secondary)
            }
            .buttonStyle(.borderless)
            .accessibilityLabel(isFavorite ? jmLocalized("menu.unfavorite") : jmLocalized("menu.favorite"))
            Button(action: onRemove) {
                Image(systemName: "xmark").foregroundStyle(.secondary)
            }
            .buttonStyle(.borderless)
            .accessibilityLabel(jmLocalized("menu.remove"))
        }
        .contextMenu {
            Button(isFavorite ? jmLocalized("menu.unfavorite") : jmLocalized("menu.favorite"), action: onToggleFavorite)
            Button(jmLocalized("menu.remove"), role: .destructive, action: onRemove)
        }
        #if os(iOS)
        .swipeActions {
            Button(jmLocalized("menu.remove"), role: .destructive, action: onRemove)
        }
        #endif
    }
}

private struct Badge: View {
    let text: String

    var body: some View {
        Text(text)
            .font(.caption2.weight(.medium))
            .padding(.horizontal, 6)
            .padding(.vertical, 2)
            .background(.quaternary, in: RoundedRectangle(cornerRadius: 4))
            .foregroundStyle(.secondary)
    }
}
