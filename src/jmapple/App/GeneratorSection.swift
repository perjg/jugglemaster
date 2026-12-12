import JugglerKit
import SwiftUI

/// The siteswap generator in the Siteswap tab: the patterns for a number of objects, a period and a highest
/// throw; choosing one juggles it, and the previous and next pattern commands then step through the list.
struct GeneratorSection: View {
    @Bindable var model: JugglerModel
    var onChoose: () -> Void = {}

    @AppStorage("jm_generator_open") private var isOpen = false

    var body: some View {
        Section {
            DisclosureGroup(jmLocalized("generator.title"), isExpanded: $isOpen) {
                choices
                stepper(\.objects, GeneratorOptions.objectsRange, "generator.objects")
                stepper(\.period, GeneratorOptions.periodRange, "generator.period")
                stepper(\.maxThrow, GeneratorOptions.maxThrowRange, "generator.maxThrow")
                Toggle(jmLocalized("generator.prime"), isOn: $model.generatorOptions.prime)
                    .help(jmLocalized("generator.primeHint"))
                Toggle(jmLocalized("generator.ground"), isOn: $model.generatorOptions.ground)
                    .help(jmLocalized("generator.groundHint"))
                Toggle(jmLocalized("generator.no0"), isOn: $model.generatorOptions.no0)
                Toggle(jmLocalized("generator.no2"), isOn: $model.generatorOptions.no2)
                results
            }
            .accessibilityIdentifier("generator")
        }
    }

    @ViewBuilder private var choices: some View {
        Picker(jmLocalized("generator.kind"), selection: $model.generatorOptions.kind) {
            ForEach(GeneratorOptions.Kind.allCases, id: \.self) { kind in
                Text(kind.title).tag(kind)
            }
        }
        .pickerStyle(.segmented)
        Picker(jmLocalized("generator.multiplex"), selection: $model.generatorOptions.multiplex) {
            Text(jmLocalized("generator.off")).tag(false)
            Text(jmLocalized("generator.multiplexTwo")).tag(true)
        }
        .pickerStyle(.segmented)
        Picker(
            jmLocalized("generator.bounce"),
            selection: Binding(
                get: { model.generatorOptions.effectiveBounce }, set: { model.generatorOptions.bounce = $0 })
        ) {
            ForEach(GeneratorOptions.Bounce.allCases, id: \.self) { bounce in
                Text(bounce.title).tag(bounce)
            }
        }
        .pickerStyle(.segmented)
        .disabled(model.generatorOptions.multiplex)
        .help(jmLocalized("generator.bounceHint"))
    }

    private func stepper(
        _ key: WritableKeyPath<GeneratorOptions, Int>, _ range: ClosedRange<Int>, _ label: String.LocalizationValue
    ) -> some View {
        Stepper(value: $model.generatorOptions[dynamicMember: key], in: range) {
            LabeledContent(jmLocalized(label)) {
                Text("\(model.generatorOptions[keyPath: key])").monospacedDigit()
            }
        }
    }

    @ViewBuilder private var results: some View {
        let result = model.generated
        Text(result.countText)
            .font(.caption)
            .foregroundStyle(.secondary)
        let playing = model.isPlayingGenerated ? model.state.pattern : nil
        ForEach(result.patterns) { pattern in
            let favorite = model.isFavoriteSiteswap(pattern.site)
            HStack(spacing: 8) {
                row(pattern, playing: playing)
                Button {
                    model.toggleFavoriteSiteswap(pattern.site)
                } label: {
                    Image(systemName: favorite ? "star.fill" : "star")
                        .foregroundStyle(favorite ? .yellow : .secondary)
                }
                .buttonStyle(.borderless)
                .accessibilityLabel(favorite ? jmLocalized("menu.unfavorite") : jmLocalized("menu.favorite"))
                .accessibilityIdentifier("generated-favorite-\(pattern.site)")
            }
        }
    }

    private func row(_ pattern: GeneratedPattern, playing: String?) -> some View {
        Button {
            if model.chooseGenerated(pattern.site) { onChoose() }
        } label: {
            HStack {
                Image(systemName: "checkmark")
                    .opacity(pattern.site == playing ? 1 : 0)
                    .accessibilityHidden(true)
                Text(pattern.site).font(.body.monospaced())
                Spacer()
                if !pattern.ground {
                    Text(jmLocalized("generator.excited"))
                        .font(.caption)
                        .foregroundStyle(.secondary)
                        .help(jmLocalized("generator.excitedHint"))
                }
            }
            .contentShape(Rectangle())
        }
        .buttonStyle(.plain)
        .accessibilityAddTraits(pattern.site == playing ? .isSelected : [])
    }
}
