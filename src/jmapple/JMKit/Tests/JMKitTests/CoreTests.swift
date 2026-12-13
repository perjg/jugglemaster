import JMCore
import Testing

@testable import JMKit

struct CoreTests {
    @Test func coreIsLinked() {
        #expect(Core.version >= 1)
    }

    @Test func valuesCrossAsJSON() {
        let query = "pattern=531&speed=2.5"
        let state = Core.decode(AppState.self, query.withCString { jm_state_from_query($0) })
        #expect(state?.pattern == "531" && state?.speed == 2.5)
        #expect(Core.encode(["a": 1]) == #"{"a":1}"#)
        #expect(Core.string(nil) == "")
    }
}

struct CommandTableTests {
    @Test func theCoreTableReads() {
        let table = CommandTable.shared
        #expect(table.groups == ["patterns", "playback", "view", "panels"])
        #expect(table.commands.first { $0.id == "zoomIn" }?.keys == ["+", "="])
        #expect(table.commands.first { $0.id == "fullScreen" }?.needs == CommandTable.fullScreenWindow)
        #expect(table.quickControls.first { $0.id == "fullScreen" }?.needs == CommandTable.fullScreenWindow)
        #expect(table.commands.filter { $0.needs != nil }.map(\.id) == ["fullScreen"])
        #expect(Set(table.defaultPinned).isSubset(of: table.quickControls.map(\.id)))
    }
}
