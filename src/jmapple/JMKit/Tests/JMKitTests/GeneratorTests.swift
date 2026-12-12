import Foundation
import Testing

@testable import JMKit

struct GeneratorTests {
    @Test func optionsReadTheWebsJsonAndKeepToTheirRanges() throws {
        let storage = MemoryStore()
        storage.set(
            #"{"kind":"sync","objects":40,"period":0,"maxThrow":9,"multiplex":true,"bounce":"force","prime":false,"#
                + #""ground":true,"no0":true,"no2":false,"extra":1}"#,
            forKey: GeneratorOptions.storageKey)
        let options = GeneratorOptions(storage: storage)
        #expect(options.kind == .sync && options.objects == 12 && options.period == 1 && options.maxThrow == 9)
        #expect(options.multiplex && options.bounce == .force && options.effectiveBounce == .off)
        #expect(options.engineFlags == 1 | 4)
    }

    @Test func optionsRoundTripAndFallBackToTheDefaults() {
        let storage = MemoryStore()
        #expect(GeneratorOptions(storage: storage) == GeneratorOptions())
        var options = GeneratorOptions()
        options.kind = .passing
        options.objects = 7
        options.save(to: storage)
        #expect(GeneratorOptions(storage: storage) == options)
        storage.set("not json", forKey: GeneratorOptions.storageKey)
        #expect(GeneratorOptions(storage: storage) == GeneratorOptions())
    }

    @Test func resultReadsTheEnginesJson() {
        let result = GeneratorResult(json: #"{"patterns":[{"site":"3","ground":1},{"site":"51","ground":0}],"more":1}"#)
        #expect(result.sites == ["3", "51"] && result.patterns[1].ground == false && result.more)
        #expect(GeneratorResult(json: "{") == GeneratorResult())
    }
}
