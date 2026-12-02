import Testing

@testable import JMKit

struct PatternSheetTests {
    // What the engine reports for J2:975 (tests/engine/diagram_test.cpp)
    static let json975 =
        #"{"jugglers":2,"objects":7,"period":3,"rows":[{"start":[2,2],"first":1,"beats":["#
        + #"[[{"v":"4.5","p":1,"to":"","m":"X","w":"double"}]],[[{"v":"2.5","p":1,"to":"","m":"X","w":"zap"}]],"#
        + #"[[{"v":"3.5","p":1,"to":"","m":"||","w":"single"}]]]},{"start":[1,2],"first":0,"beats":["#
        + #"[[{"v":"3.5","p":1,"to":"","m":"X","w":"single"}]],[[{"v":"4.5","p":1,"to":"","m":"||","w":"double"}]],"#
        + #"[[{"v":"2.5","p":1,"to":"","m":"||","w":"zap"}]]]}]}"#
    static let jsonSync =
        #"{"jugglers":1,"objects":3,"period":2,"rows":[{"start":[2,1],"first":3,"beats":["#
        + #"[[{"v":"4","p":0,"to":"","m":"","w":""},{"v":"3","p":0,"to":"","m":"","w":""}],[]]]}]}"#

    @Test func parsesTheEngineJSON() throws {
        let sheet = try #require(PatternSheet(json: Self.json975))
        #expect(sheet.objects == 7 && sheet.period == 3 && sheet.jugglers == 2)
        #expect(sheet.rows[1].start == [1, 2])
        #expect(sheet.rows[0].beats[2][0][0].mark == "||")
        #expect(sheet.rows[0].beats[2][0][0].pass)
        #expect(PatternSheet(json: "{}") == nil)
    }

    @Test func listsTheWordsAndMarksInLegendOrder() throws {
        let sheet = try #require(PatternSheet(json: Self.json975))
        #expect(sheet.usedWords == ["zap", "single", "double"])
        #expect(sheet.usedMarks == ["X", "||"])
    }

    @Test func writesMultiplexesAndHandsTogether() throws {
        let sheet = try #require(PatternSheet(json: Self.jsonSync))
        #expect(PatternSheet.text(sheet.rows[0].beats[0]) { $0.value } == "([4/3],0)")
    }
}
