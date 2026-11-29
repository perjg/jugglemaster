import CoreGraphics
import Testing

@testable import JMKit

/// Same cases as `src/jmwasm/ui/scripts/check-diagram.mjs`.
struct DiagramTests {
    // What the engine reports (JuggleMaster: even beats from the left hand)
    static let json531 =
        #"{"jugglers":1,"period":6,"sync":[false],"throws":["#
        + #"{"j":0,"h":1,"t":0,"c":5,"tj":0,"th":0,"l":"5"},{"j":0,"h":0,"t":1,"c":4,"tj":0,"th":1,"l":"3"},"#
        + #"{"j":0,"h":1,"t":2,"c":3,"tj":0,"th":0,"l":"1"},{"j":0,"h":0,"t":3,"c":8,"tj":0,"th":1,"l":"5"},"#
        + #"{"j":0,"h":1,"t":4,"c":7,"tj":0,"th":0,"l":"3"},{"j":0,"h":0,"t":5,"c":6,"tj":0,"th":1,"l":"1"}]}"#
    static let jsonMultiplex =
        #"{"jugglers":1,"period":2,"sync":[false],"throws":["#
        + #"{"j":0,"h":1,"t":0,"c":3,"tj":0,"th":0,"l":"3"},{"j":0,"h":1,"t":0,"c":4,"tj":0,"th":1,"l":"4"},"#
        + #"{"j":0,"h":0,"t":1,"c":2,"tj":0,"th":1,"l":"1"}]}"#
    static let jsonHold =
        #"{"jugglers":1,"period":2,"sync":[false],"throws":["#
        + #"{"j":0,"h":0,"t":0,"c":4,"tj":0,"th":0,"l":"4"},{"j":0,"h":1,"t":1,"c":3,"tj":0,"th":1,"l":"2"}]}"#

    @Test func parsesTheEngineJSON() throws {
        let diagram = try #require(Diagram(json: Self.json531))
        #expect(diagram.period == 6)
        #expect(
            diagram.throws[0]
                == Diagram.Throw(juggler: 0, hand: 1, time: 0, catchTime: 5, toJuggler: 0, toHand: 0, label: "5"))
        #expect(Diagram(json: "{}") == nil)
    }

    @Test func showsAboutTwoPeriods() {
        #expect(
            Diagram.timeline(period: 2, width: 800)
                == Diagram.Timeline(nowX: 240, beatWidth: 100, before: 2.4, after: 5.6))
        #expect(Diagram.timeline(period: 6, width: 1200).beatWidth == 100)
        #expect(Diagram.timeline(period: 30, width: 1600).beatWidth == 100)
    }

    @Test func repeatsCoverTheWindow() throws {
        let diagram = try #require(Diagram(json: Self.json531))
        let repeated = diagram.repeatedThrows(from: 10, to: 14)
        #expect(repeated.contains { $0.time == 9 && $0.catchTime == 14 })
        #expect(repeated.allSatisfy { $0.catchTime >= 10 && $0.time <= 14 })
    }

    @Test func curvePoint() {
        let point = Diagram.curvePoint(
            from: CGPoint(x: 0, y: 0), control: CGPoint(x: 5, y: 10), to: CGPoint(x: 10, y: 0), at: 0.5)
        #expect(point == CGPoint(x: 5, y: 5))
    }

    /// 531 at beat 0.5 in a 1200 x 100 strip: rails at 24 and 76, 12 beats of 100 points, now at 360.
    @Test func ladderOf531() throws {
        let layout = LadderLayout(
            diagram: try #require(Diagram(json: Self.json531)), now: 0.5, width: 1200, height: 100)
        #expect(layout.rails.map { [Double($0.hand), $0.y] } == [[0, 24], [1, 76]])
        #expect(layout.nowX == 360)
        #expect(layout.curves.allSatisfy { $0.kind == .cross })
        let five = try #require(layout.curves.first { $0.from.x == 310 && $0.to.x == 810 })
        #expect(five.from == CGPoint(x: 310, y: 76))
        #expect(five.to == CGPoint(x: 810, y: 24))
        let object = try #require(five.object)
        #expect(abs(object.x - 360) < 1e-9 && abs(object.y - 70.8) < 1e-9)
        #expect(layout.nodes.filter(\.current).map { [$0.at.x] } == [[310]])
        #expect(layout.nodes.filter(\.current).map(\.label) == ["5"])
        #expect(layout.curves.filter { $0.object != nil }.count == 3)
        #expect(Array(layout.rungs.prefix(3)) == [10, 110, 210])
    }

    @Test func multiplexIsOneNode() throws {
        let layout = LadderLayout(
            diagram: try #require(Diagram(json: Self.jsonMultiplex)), now: 0, width: 800, height: 100)
        #expect(layout.nodes.filter { $0.at.x == 240 }.map(\.label) == ["[34]"])
        let kinds = layout.curves.filter { $0.from.x == 240 }.map(\.kind)
        #expect(kinds.count == 2 && kinds.contains(.cross) && kinds.contains(.self))
    }

    @Test func sameHandThrowsArcAwayAndHoldsStayOnTheRail() throws {
        let layout = LadderLayout(diagram: try #require(Diagram(json: Self.jsonHold)), now: 0, width: 800, height: 100)
        let four = try #require(layout.curves.first { $0.kind == .self && $0.from.x == 240 })
        #expect(four.control.y < 24)
        let hold = try #require(layout.curves.first { $0.kind == .hold })
        #expect(hold.control.y == 76)
    }
    static let json3 =
        #"{"jugglers":1,"period":2,"sync":[false],"throws":["#
        + #"{"j":0,"h":0,"t":0,"c":3,"tj":0,"th":1,"l":"3"},{"j":0,"h":1,"t":1,"c":4,"tj":0,"th":0,"l":"3"}]}"#
    static let json441 =
        #"{"jugglers":1,"period":6,"sync":[false],"throws":["#
        + #"{"j":0,"h":1,"t":0,"c":4,"tj":0,"th":1,"l":"4"},{"j":0,"h":0,"t":1,"c":5,"tj":0,"th":0,"l":"4"},"#
        + #"{"j":0,"h":1,"t":2,"c":3,"tj":0,"th":0,"l":"1"},{"j":0,"h":0,"t":3,"c":7,"tj":0,"th":0,"l":"4"},"#
        + #"{"j":0,"h":1,"t":4,"c":8,"tj":0,"th":1,"l":"4"},{"j":0,"h":0,"t":5,"c":6,"tj":0,"th":1,"l":"1"}]}"#
    static let jsonSync =
        #"{"jugglers":1,"period":4,"sync":[true],"throws":["#
        + #"{"j":0,"h":0,"t":0,"c":4,"tj":0,"th":0,"l":"4"},{"j":0,"h":1,"t":0,"c":2,"tj":0,"th":0,"l":"2x"},"#
        + #"{"j":0,"h":0,"t":2,"c":4,"tj":0,"th":1,"l":"2x"},{"j":0,"h":1,"t":2,"c":6,"tj":0,"th":1,"l":"4"}]}"#
    static let jsonPass =
        #"{"jugglers":2,"period":2,"sync":[false,false],"throws":["#
        + #"{"j":0,"h":0,"t":0,"c":3,"tj":1,"th":1,"l":"3p"},{"j":1,"h":0,"t":0,"c":3,"tj":0,"th":1,"l":"3p"},"#
        + #"{"j":0,"h":1,"t":1,"c":4,"tj":1,"th":0,"l":"3p"},{"j":1,"h":1,"t":1,"c":4,"tj":0,"th":0,"l":"3p"}]}"#

    private func arrows(_ layout: CausalLayout, from x: Double, _ y: Double) -> [CausalLayout.Arrow] {
        layout.arrows.filter { $0.from == CGPoint(x: x, y: y) }
    }

    /// 3 at beat 0 in 800 x 100: one row at 50, 100 points per beat, now at 240.
    @Test func causalThreeForcesTheNextThrow() throws {
        let layout = CausalLayout(diagram: try #require(Diagram(json: Self.json3)), now: 0, width: 800, height: 100)
        #expect(layout.rows == [CausalLayout.Row(juggler: 0, hand: nil, y: 50)])
        let arrow = try #require(arrows(layout, from: 240, 50).first)
        #expect(arrow.to == CGPoint(x: 340, y: 50))
        #expect(arrow.control == CGPoint(x: 290, y: 26))
        #expect(arrow.current && !arrow.pass)
        #expect(
            layout.nodes.first(where: \.current)
                == CausalLayout.Node(at: CGPoint(x: 240, y: 50), time: 0, label: "3", current: true, labelSide: 1))
    }

    @Test func causalOnePointsBack() throws {
        let layout = CausalLayout(diagram: try #require(Diagram(json: Self.json441)), now: 0, width: 1200, height: 100)
        let one = arrows(layout, from: 560, 50).map(\.to.x)
        let four = arrows(layout, from: 360, 50).map(\.to.x)
        #expect(one == [460])
        #expect(four == [560])
    }

    @Test func causalSyncHasARowPerHand() throws {
        let layout = CausalLayout(diagram: try #require(Diagram(json: Self.jsonSync)), now: 0, width: 800, height: 90)
        #expect(layout.rows.map { [Double($0.hand ?? -1), $0.y] } == [[0, 30], [1, 60]])
        let twoX = try #require(arrows(layout, from: 240, 60).first)
        #expect(twoX.to == CGPoint(x: 240, y: 30) && twoX.control == CGPoint(x: 240, y: 45))
        let four = try #require(arrows(layout, from: 240, 30).first)
        #expect(four.to.x == 440 && four.control.y < 30)
        let fourLeft = try #require(arrows(layout, from: 440, 60).first)
        #expect(fourLeft.control.y > 60)
    }

    @Test func causalPassesGoAcross() throws {
        let layout = CausalLayout(diagram: try #require(Diagram(json: Self.jsonPass)), now: 0, width: 800, height: 100)
        #expect(layout.rows.map(\.y) == [25, 75])
        let pass = try #require(arrows(layout, from: 240, 25).first)
        #expect(pass.to == CGPoint(x: 340, y: 75) && pass.pass)
    }

    @Test func causalHoldsHaveNoArrow() throws {
        let layout = CausalLayout(diagram: try #require(Diagram(json: Self.jsonHold)), now: 0, width: 800, height: 100)
        #expect(arrows(layout, from: 340, 50).isEmpty)
    }

    @Test func stripHeights() throws {
        #expect(try #require(Diagram(json: Self.json531)).stripHeight(.ladder) == 110)
        #expect(try #require(Diagram(json: Self.jsonPass)).stripHeight(.ladder) == 140)
        #expect(try #require(Diagram(json: Self.json531)).stripHeight(.causal) == 70)
        #expect(try #require(Diagram(json: Self.jsonSync)).stripHeight(.causal) == 110)
        #expect(try #require(Diagram(json: Self.jsonPass)).stripHeight(.causal) == 110)
    }

    @Test func passingLadderHasABlockPerJuggler() throws {
        let layout = LadderLayout(diagram: try #require(Diagram(json: Self.jsonPass)), now: 0, width: 800, height: 140)
        let rails = layout.rails.map { [Double($0.juggler), Double($0.hand), $0.y] }
        #expect(rails.count == 4)
        let expectedRails: [[Double]] = [[0, 0, 21], [0, 1, 49], [1, 0, 91], [1, 1, 119]]
        for (rail, expected) in zip(rails, expectedRails) {
            #expect(rail[0] == expected[0] && rail[1] == expected[1] && abs(rail[2] - expected[2]) < 1e-9)
        }
        let pass = try #require(layout.curves.first { $0.from.x == 240 && abs($0.from.y - 21) < 1e-9 })
        #expect(pass.kind == .pass && pass.to.x == 540 && abs(pass.to.y - 119) < 1e-9)
    }

    @Test func valueColors() {
        #expect(Diagram.valueColor(beats: 3) == 0x60A5FA)
        #expect(Diagram.valueColor(beats: 4.5) == 0xFACC15)
        #expect(Diagram.valueColor(beats: 12) == 0x2DD4BF)
        #expect(Diagram.valueColor(beats: 0.5) == 0xF472B6)
    }

    /// J3:86: thirds of a beat; the 2s are holds even though their times are rounded.
    @Test func fractionalHolds() throws {
        let json =
            #"{"jugglers":3,"period":2,"sync":[false,false,false],"throws":[{"j":0,"h":0,"t":0,"c":2.66667,"tj":2,"th":0,"l":"2.67p"},{"j":1,"h":0,"t":0.333333,"c":2.33333,"tj":1,"th":0,"l":"2"},{"j":2,"h":0,"t":0.666667,"c":3.33333,"tj":1,"th":1,"l":"2.67p"},{"j":0,"h":1,"t":1,"c":3,"tj":0,"th":1,"l":"2"},{"j":1,"h":1,"t":1.33333,"c":4,"tj":0,"th":0,"l":"2.67p"},{"j":2,"h":1,"t":1.66667,"c":3.66667,"tj":2,"th":1,"l":"2"}]}"#
        let diagram = try #require(Diagram(json: json))
        let ladder = LadderLayout(diagram: diagram, now: 0, width: 800, height: 210)
        let twos = ladder.curves.filter { abs($0.beats - 2) < 0.01 }
        #expect(!twos.isEmpty && twos.allSatisfy { $0.kind == .hold })
        let causal = CausalLayout(diagram: diagram, now: 0, width: 800, height: 210)
        #expect(causal.arrows.allSatisfy { abs($0.beats - 2) >= 0.01 })
    }

    /// Same as the colour-by-object check in check-diagram.mjs.
    @Test func objectColorsFollowEachObject() throws {
        let objects = Diagram.Object.list(
            json: #"[{"j":0,"h":0,"tj":0,"th":1,"t":0,"c":3,"rgb":16711680},"#
                + #"{"j":0,"h":1,"tj":0,"th":0,"t":-1,"c":2,"rgb":65280},"#
                + #"{"j":0,"h":0,"tj":0,"th":1,"t":-2,"c":1,"rgb":255}]"#)
        #expect(
            objects[1]
                == Diagram.Object(juggler: 0, hand: 1, toJuggler: 0, toHand: 0, time: -1, catchTime: 2, rgb: 0x00FF00))
        let diagram = try #require(Diagram(json: Self.json3))
        let throwList = diagram.repeatedThrows(from: -1.9, to: 6.1)
        let colors = Diagram.objectColors(of: throwList, objects: objects)
        let byTime = Dictionary(uniqueKeysWithValues: zip(throwList.map(\.time), colors))
        let expected: [Double: Int] = [
            -4: 0x00FF00, -3: 0xFF0000, -2: 0x0000FF, -1: 0x00FF00, 0: 0xFF0000, 1: 0x0000FF, 2: 0x00FF00, 3: 0xFF0000,
            4: 0x0000FF, 5: 0x00FF00,
            6: 0xFF0000,
        ]
        #expect(byTime == expected)
        let ladder = LadderLayout(diagram: diagram, now: 0.5, width: 800, height: 100, objects: objects)
        #expect(ladder.curves.allSatisfy { $0.objectColor != nil })
        #expect(ladder.curves.first { $0.object != nil && $0.objectColor == 0xFF0000 }?.from.x == 190)
        let causal = CausalLayout(diagram: diagram, now: 0.5, width: 800, height: 100, objects: objects)
        #expect(causal.arrows.allSatisfy { $0.objectColor != nil })
        #expect(Diagram.Object.list(json: "[]").isEmpty)
    }

    @Test func tapPicksTheNearestNodeInReach() throws {
        let layout = LadderLayout(
            diagram: try #require(Diagram(json: Self.json531)), now: 0.5, width: 1200, height: 100)
        #expect(Diagram.node(in: layout.nodes, at: CGPoint(x: 415, y: 30))?.time == 1)
        #expect(Diagram.node(in: layout.nodes, at: CGPoint(x: 360, y: 50)) == nil)
    }
}
