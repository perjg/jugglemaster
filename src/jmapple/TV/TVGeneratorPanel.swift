import JugglerKit
import SwiftUI

/// The siteswap generator: the patterns for a number of objects, a period and a highest throw. Focus previews a
/// pattern after a short pause, Select keeps it, and ◀ ▶ then step through the list; long press stars it among the
/// recent siteswaps.
struct TVGeneratorPanel: View {
    @Bindable var model: JugglerModel
    let onCommit: () -> Void

    @FocusState private var focused: String?

    var body: some View {
        ScrollView {
            VStack(alignment: .leading, spacing: 20) {
                Picker(jmLocalized("generator.kind"), selection: $model.generatorOptions.kind) {
                    ForEach(GeneratorOptions.Kind.allCases, id: \.self) { Text($0.title).tag($0) }
                }
                .pickerStyle(.segmented)

                stepper(\.objects, GeneratorOptions.objectsRange, "generator.objects", id: "objects")
                stepper(\.period, GeneratorOptions.periodRange, "generator.period", id: "period")
                stepper(\.maxThrow, GeneratorOptions.maxThrowRange, "generator.maxThrow", id: "maxThrow")

                labeled("generator.multiplex") {
                    Picker(jmLocalized("generator.multiplex"), selection: $model.generatorOptions.multiplex) {
                        Text(jmLocalized("generator.off")).tag(false)
                        Text(jmLocalized("generator.multiplexTwo")).tag(true)
                    }
                    .pickerStyle(.segmented)
                }
                labeled("generator.bounce") {
                    Picker(
                        jmLocalized("generator.bounce"),
                        selection: Binding(
                            get: { model.generatorOptions.effectiveBounce },
                            set: { model.generatorOptions.bounce = $0 })
                    ) {
                        ForEach(GeneratorOptions.Bounce.allCases, id: \.self) { Text($0.title).tag($0) }
                    }
                    .pickerStyle(.segmented)
                    .disabled(model.generatorOptions.multiplex)
                }

                Toggle(jmLocalized("generator.prime"), isOn: $model.generatorOptions.prime)
                Toggle(jmLocalized("generator.ground"), isOn: $model.generatorOptions.ground)
                Toggle(jmLocalized("generator.no0"), isOn: $model.generatorOptions.no0)
                Toggle(jmLocalized("generator.no2"), isOn: $model.generatorOptions.no2)

                results
            }
            .padding(.vertical, 8)
        }
    }

    private func labeled(_ label: String.LocalizationValue, @ViewBuilder content: () -> some View) -> some View {
        VStack(alignment: .leading, spacing: 8) {
            Text(jmLocalized(label)).font(.callout).foregroundStyle(.secondary)
            content()
        }
    }

    private func stepper(
        _ key: WritableKeyPath<GeneratorOptions, Int>, _ range: ClosedRange<Int>, _ label: String.LocalizationValue,
        id: String
    ) -> some View {
        let value = model.generatorOptions[keyPath: key]
        let name = jmLocalized(label)
        return HStack(spacing: 16) {
            Text(name)
            Spacer()
            Button {
                model.generatorOptions[keyPath: key] = value - 1
            } label: {
                Image(systemName: "minus")
            }
            .disabled(value <= range.lowerBound)
            .accessibilityLabel(String(format: jmLocalized("generator.less"), name))
            .accessibilityIdentifier("\(id)-less")
            Text("\(value)")
                .font(.title3.monospacedDigit())
                .frame(minWidth: 50)
                .accessibilityIdentifier("\(id)-value")
            Button {
                model.generatorOptions[keyPath: key] = value + 1
            } label: {
                Image(systemName: "plus")
            }
            .disabled(value >= range.upperBound)
            .accessibilityLabel(String(format: jmLocalized("generator.more"), name))
            .accessibilityIdentifier("\(id)-more")
        }
    }

    @ViewBuilder private var results: some View {
        let result = model.generated
        Text(result.countText).font(.headline)
        let playing = model.isPlayingGenerated ? model.state.pattern : nil
        LazyVStack(alignment: .leading, spacing: 8) {
            ForEach(result.patterns) { pattern in
                let favorite = model.isFavoriteSiteswap(pattern.site)
                Button {
                    if model.commitGeneratedPreview(pattern.site) { onCommit() }
                } label: {
                    HStack {
                        Image(systemName: "checkmark").opacity(pattern.site == playing ? 1 : 0)
                        Text(pattern.site).font(.body.monospaced())
                        Spacer()
                        if !pattern.ground {
                            Text(jmLocalized("generator.excited")).font(.caption).foregroundStyle(.secondary)
                        }
                        Image(systemName: "star.fill").foregroundStyle(.yellow).opacity(favorite ? 1 : 0)
                    }
                }
                .contextMenu {
                    Button(favorite ? jmLocalized("menu.unfavorite") : jmLocalized("menu.favorite")) {
                        model.toggleFavoriteSiteswap(pattern.site)
                    }
                }
                .focused($focused, equals: pattern.site)
                .accessibilityIdentifier("generated-\(pattern.site)")
            }
        }
        .task(id: focused) {
            guard let site = focused else { return }
            try? await Task.sleep(for: TVPatternList.previewDelay)
            if !Task.isCancelled {
                model.previewGenerated(site)
            }
        }
    }
}
