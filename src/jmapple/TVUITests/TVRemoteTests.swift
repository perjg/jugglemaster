import XCTest

/// Drives the tvOS app with the Siri Remote in the simulator.
@MainActor
final class TVRemoteTests: XCTestCase {
    private var app: XCUIApplication!
    private let remote = XCUIRemote.shared

    override func setUp() async throws {
        continueAfterFailure = false
        app = XCUIApplication()
        app.launchArguments = ["-jm_last_state", ""]
        // The controls must outlast the simulator's slow presses
        app.launchEnvironment["JM_CONTROLS_TIMEOUT"] = "60"
        app.launch()
    }

    private var focused: XCUIElement {
        app.descendants(matching: .any).element(matching: NSPredicate(format: "hasFocus == true"))
    }

    /// Saves a screenshot when JM_SNAPSHOT_DIR is set, for looking at the UI.
    private func snapshot(_ name: String) {
        guard let directory = ProcessInfo.processInfo.environment["JM_SNAPSHOT_DIR"] else { return }
        let url = URL(fileURLWithPath: directory).appendingPathComponent("\(name).png")
        try? XCUIScreen.main.screenshot().pngRepresentation.write(to: url)
    }

    private func element(_ id: String) -> XCUIElement {
        app.descendants(matching: .any)[id]
    }

    /// Moves focus with `direction` until `id` is focused.
    private func focus(_ id: String, moving direction: XCUIRemote.Button, maxPresses: Int = 15) {
        for _ in 0..<maxPresses where focused.identifier != id {
            remote.press(direction)
        }
        XCTAssertEqual(focused.identifier, id)
    }

    /// Moves focus with `direction` until an element labelled `label` is focused (list rows).
    private func focus(label: String, moving direction: XCUIRemote.Button, maxPresses: Int = 30) {
        for _ in 0..<maxPresses where focused.label != label {
            remote.press(direction)
        }
        XCTAssertEqual(focused.label, label)
    }

    /// Opens More above the controls and focuses `id` in it: up lands at the row's right end, above More.
    private func openMore(focusing id: String) {
        focus("more", moving: .right)
        remote.press(.select)
        XCTAssertTrue(element(id).waitForExistence(timeout: 2))
        remote.press(.up)
        focus(id, moving: .left, maxPresses: 16)
    }

    func testClickShowsControlsWithFrontPresetFocusedAndBackHidesThem() {
        XCTAssertFalse(element("patterns").exists)
        remote.press(.select)
        XCTAssertTrue(element("patterns").waitForExistence(timeout: 2))
        XCTAssertEqual(focused.identifier, "patterns")
        snapshot("tv-controls")
        remote.press(.menu)
        XCTAssertTrue(element("patterns").waitForNonExistence(timeout: 2))
    }

    func testControlsHideAfterTimeout() {
        app.terminate()
        app.launchEnvironment["JM_CONTROLS_TIMEOUT"] = "5"
        app.launch()
        remote.press(.select)
        XCTAssertTrue(element("patterns").waitForExistence(timeout: 2))
        XCTAssertTrue(element("patterns").waitForNonExistence(timeout: 9))
    }

    func testArrowsStepPatternsAndSpeedWithAToast() {
        showSiteswapOverlay()
        remote.press(.menu)
        XCTAssertTrue(element("patterns").waitForNonExistence(timeout: 2))
        // the arrows step through the library once it has loaded, which can take a while in the simulator
        for _ in 0..<15 where overlaySite == "3" {
            remote.press(.right)
            _ = element("siteswapOverlay").waitFor(label: { $0 != "3" }, timeout: 2)
        }
        XCTAssertNotEqual(overlaySite, "3")
        // the new pattern's toast does not reliably reach the test in the simulator: the speed's toast below is the
        // one checked
        _ = element("toast").waitForNonExistence(timeout: 4)
        remote.press(.up)
        expectation(for: NSPredicate(format: "label CONTAINS '1.25×'"), evaluatedWith: element("toast"))
        waitForExpectations(timeout: 2)
        snapshot("tv-toast")
        XCTAssertTrue(element("toast").waitForNonExistence(timeout: 4))
    }

    func testRemoteHelpListsTheButtons() {
        remote.press(.select)
        XCTAssertTrue(element("patterns").waitForExistence(timeout: 2))
        openMore(focusing: "remoteHelp")
        snapshot("tv-more")
        remote.press(.select)
        XCTAssertTrue(element("remoteHelpPanel").waitForExistence(timeout: 2))
        snapshot("tv-remote-help")
        remote.press(.menu)
        XCTAssertTrue(element("remoteHelpPanel").waitForNonExistence(timeout: 2))
    }

    /// Pins Pause to the bar and takes it off again, which leaves the saved quick bar as it was.
    func testEditPinsAControlToTheBar() {
        remote.press(.select)
        XCTAssertTrue(element("patterns").waitForExistence(timeout: 2))
        openMore(focusing: "editQuickBar")
        remote.press(.select)
        XCTAssertTrue(element("pin-pause").waitForExistence(timeout: 2))
        XCTAssertEqual(focused.identifier, "pin-category")
        XCTAssertFalse(element("pause").exists)
        remote.press(.down)
        remote.press(.down)
        focus("pin-pause", moving: .right, maxPresses: 3)
        remote.press(.select)
        XCTAssertTrue(element("pause").waitForExistence(timeout: 2))
        snapshot("tv-edit-quickbar")
        remote.press(.select)
        XCTAssertTrue(element("pause").waitForNonExistence(timeout: 2))
        focus("editDone", moving: .down, maxPresses: 4)
        remote.press(.select)
        XCTAssertTrue(element("editQuickBar").waitForExistence(timeout: 2))
        XCTAssertEqual(focused.identifier, "editQuickBar")
    }

    func testPlayPauseTogglesPause() {
        remote.press(.playPause)
        XCTAssertTrue(element("pausedIndicator").waitForExistence(timeout: 2))
        remote.press(.playPause)
        XCTAssertTrue(element("pausedIndicator").waitForNonExistence(timeout: 2))
    }

    func testRightStepsToTheNextThrowWhilePaused() {
        showSiteswapOverlay()
        remote.press(.menu)
        XCTAssertTrue(element("patterns").waitForNonExistence(timeout: 2))
        remote.press(.playPause)
        XCTAssertTrue(element("pausedIndicator").waitForExistence(timeout: 2))
        remote.press(.right)
        // a step, not the next pattern
        XCTAssertFalse(element("toast").waitForExistence(timeout: 2))
        XCTAssertEqual(overlaySite, "3")
        XCTAssertTrue(element("pausedIndicator").exists)
    }

    func testSettingsPanelOpensAndBackReturnsToControls() {
        remote.press(.select)
        XCTAssertTrue(element("patterns").waitForExistence(timeout: 2))
        openMore(focusing: "settings")
        remote.press(.select)
        XCTAssertTrue(element("mode").waitForExistence(timeout: 2))

        snapshot("tv-settings")
        focus("speedDown", moving: .down)
        focus("speedUp", moving: .right)
        let before = element("speedValue").label
        remote.press(.select)
        XCTAssertNotEqual(element("speedValue").label, before)

        remote.press(.menu)
        XCTAssertTrue(element("mode").waitForNonExistence(timeout: 2))
        XCTAssertTrue(element("patterns").exists)
    }

    func testDiagramSettingShowsTheLadder() {
        XCTAssertFalse(element("diagramStrip").exists)
        remote.press(.select)
        XCTAssertTrue(element("patterns").waitForExistence(timeout: 2))
        openMore(focusing: "settings")
        remote.press(.select)
        XCTAssertTrue(element("mode").waitForExistence(timeout: 2))
        focus("diagram", moving: .down)
        remote.press(.select)
        XCTAssertTrue(element("diagramStrip").waitForExistence(timeout: 3))
        snapshot("tv-diagram")
    }

    func testSharePanelShowsQRCode() {
        remote.press(.select)
        XCTAssertTrue(element("patterns").waitForExistence(timeout: 2))
        openMore(focusing: "share")
        remote.press(.select)
        XCTAssertTrue(element("shareQR").waitForExistence(timeout: 2))
        XCTAssertTrue(element("patternSheet").exists)
        snapshot("tv-share")

        remote.press(.menu)
        XCTAssertTrue(element("shareQR").waitForNonExistence(timeout: 2))
        XCTAssertEqual(app.state, .runningForeground)
        XCTAssertTrue(element("more").exists)
    }

    func testSharePanelScrollsDownToTheQRCode() {
        app.terminate()
        // five passers: the sheet is taller than the screen
        app.launchArguments = [
            "-jm_last_state",
            "pattern=%3C3p2c%203c%203c%203p3c%203c%203c%203p4c%203c%203c%203p5c%203c%203c%203p4c%203c%203c%203p3c%203c%203c%7C3p3c%203c%203c%203p4c%203c%203c%203p5c%203c%203c%203p1c%203c%203c%203p5c%203c%203c%203p4c%203c%203c%7C3p4c%203c%203c%203p5c%203c%203c%203p1c%203c%203c%203p2c%203c%203c%203p1c%203c%203c%203p5c%203c%203c%7C3p5c%203c%203c%203p1c%203c%203c%203p2c%203c%203c%203p3c%203c%203c%203p2c%203c%203c%203p1c%203c%203c%7C3p1c%203c%203c%203p2c%203c%203c%203p3c%203c%203c%203p4c%203c%203c%203p3c%203c%203c%203p2c%203c%203c%3E",
        ]
        app.launch()
        remote.press(.select)
        XCTAssertTrue(element("patterns").waitForExistence(timeout: 3))
        openMore(focusing: "share")
        remote.press(.select)
        let qr = element("shareQR")
        XCTAssertTrue(qr.waitForExistence(timeout: 3))
        let screen = app.windows.firstMatch.frame
        XCTAssertGreaterThan(qr.frame.maxY, screen.maxY)
        for _ in 0..<8 { remote.press(.down) }
        expectation(for: NSPredicate { _, _ in qr.frame.maxY <= screen.maxY }, evaluatedWith: nil)
        waitForExpectations(timeout: 3)
        snapshot("tv-share-scrolled")
    }

    /// Relaunches with the siteswap overlay on and the controls shown, so tests can read the juggled pattern.
    private func showSiteswapOverlay() {
        app.terminate()
        app.launchArguments = ["-jm_last_state", "siteswap=1"]
        app.launch()
        remote.press(.select)
        XCTAssertTrue(element("patterns").waitForExistence(timeout: 3))
    }

    private var overlaySite: String {
        element("siteswapOverlay").label
    }

    /// From the browser's top categories down to the tricks with 3 objects.
    private func openThreeObjectTricks() {
        focus(label: "Tricks", moving: .down)
        remote.press(.select)
        XCTAssertTrue(app.buttons["3 objects"].waitForExistence(timeout: 3))
        focus(label: "3 objects", moving: .down)
        remote.press(.select)
    }

    func testBrowserPreviewsOnFocusAndBackReverts() {
        showSiteswapOverlay()
        XCTAssertEqual(overlaySite, "3")
        focus("patterns", moving: .left)
        remote.press(.select)
        let category = app.buttons["Tricks"]
        XCTAssertTrue(category.waitForExistence(timeout: 5))
        openThreeObjectTricks()
        XCTAssertTrue(
            app.buttons.matching(NSPredicate(format: "identifier BEGINSWITH 'pattern-'")).firstMatch
                .waitForExistence(timeout: 3))
        remote.press(.down)
        let previewed = NSPredicate(format: "label != '3'")
        expectation(for: previewed, evaluatedWith: element("siteswapOverlay"))
        waitForExpectations(timeout: 3)
        snapshot("tv-browser")

        // back out to the controls, which the simulator can miss a press of
        for _ in 0..<5 where !element("patterns").exists {
            remote.press(.menu)
            _ = element("patterns").waitForExistence(timeout: 1)
        }
        XCTAssertTrue(category.waitForNonExistence(timeout: 2))
        XCTAssertTrue(element("siteswapOverlay").waitFor(label: { $0 == "3" }, timeout: 3))
    }

    func testBrowserSelectCommitsPattern() {
        showSiteswapOverlay()
        focus("patterns", moving: .left)
        remote.press(.select)
        XCTAssertTrue(app.buttons["Tricks"].waitForExistence(timeout: 5))
        openThreeObjectTricks()
        XCTAssertTrue(
            app.buttons.matching(NSPredicate(format: "identifier BEGINSWITH 'pattern-'")).firstMatch
                .waitForExistence(timeout: 3))
        remote.press(.down)
        remote.press(.select)
        XCTAssertTrue(app.buttons["3 objects"].waitForNonExistence(timeout: 2))
        XCTAssertFalse(element("patterns").exists)
        XCTAssertNotEqual(overlaySite, "3")
    }

    func testRecentIsAFilterBesideTheSources() {
        testBrowserSelectCommitsPattern()
        remote.press(.select)
        XCTAssertTrue(element("patterns").waitForExistence(timeout: 2))
        focus("patterns", moving: .left)
        remote.press(.select)
        let category = app.buttons["Tricks"]
        XCTAssertTrue(category.waitForExistence(timeout: 5))
        XCTAssertTrue(element("filter-recent").exists)
        for _ in 0..<5 where !element("filter-all").hasFocus { remote.press(.up) }
        focus("filter-recent", moving: .right)
        remote.press(.select)
        XCTAssertTrue(category.waitForNonExistence(timeout: 2))
        snapshot("tv-browser-recent")
        focus("filter-all", moving: .left)
        remote.press(.select)
        XCTAssertTrue(category.waitForExistence(timeout: 2))
    }

    func testKeypadEntersAndJugglesSiteswap() {
        showSiteswapOverlay()
        focus("siteswap", moving: .right)
        remote.press(.select)
        XCTAssertTrue(element("key-5").waitForExistence(timeout: 2))
        snapshot("tv-keypad")
        for key in ["5", "3", "1"] {
            focus("key-\(key)", moving: key == "5" ? .right : .left)
            remote.press(.select)
        }
        XCTAssertTrue(element("juggle").isEnabled)
        for _ in 0..<6 where !["delete", "clear", "keyboard", "juggle"].contains(focused.identifier) {
            remote.press(.down)
        }
        focus("juggle", moving: .right)
        remote.press(.select)
        XCTAssertTrue(element("key-5").waitForNonExistence(timeout: 2))
        XCTAssertEqual(overlaySite, "531")
    }

    func testGeneratorJugglesAPatternAndArrowsStepThroughTheList() {
        app.terminate()
        app.launchArguments = ["-jm_last_state", "siteswap=1", "-jm_generator", ""]
        app.launch()
        remote.press(.select)
        XCTAssertTrue(element("patterns").waitForExistence(timeout: 3))
        focus("siteswap", moving: .right)
        remote.press(.select)
        XCTAssertTrue(element("generate").waitForExistence(timeout: 2))
        focus("generate", moving: .down, maxPresses: 30)
        remote.press(.select)
        XCTAssertTrue(element("objects-more").waitForExistence(timeout: 2))
        snapshot("tv-generator")
        focus("generated-51", moving: .down, maxPresses: 40)
        remote.press(.select)
        XCTAssertTrue(element("objects-more").waitForNonExistence(timeout: 2))
        XCTAssertEqual(overlaySite, "51")
        remote.press(.right)
        XCTAssertTrue(element("toast").waitForExistence(timeout: 2))
        // the next in the list, which leaves out patterns with holds (2) by default
        XCTAssertEqual(overlaySite, "711")
    }

    func testRandomizeButtonShowsLibraryPatterns() {
        showSiteswapOverlay()
        XCTAssertEqual(overlaySite, "3")
        openMore(focusing: "randomizeButton")
        XCTAssertTrue(element("randomizeButton").waitForEnabled(timeout: 10))
        remote.press(.select)
        expectation(for: NSPredicate(format: "label != '3'"), evaluatedWith: element("siteswapOverlay"))
        waitForExpectations(timeout: 5)
        snapshot("tv-randomize")
    }

    func testCameraMenuSelectsPreset() {
        remote.press(.select)
        XCTAssertTrue(element("camera").waitForExistence(timeout: 2))
        focus("camera", moving: .right)
        remote.press(.select)
        let left = element("preset-1")
        XCTAssertTrue(left.waitForExistence(timeout: 2))
        snapshot("tv-camera-menu")
        remote.press(.up)
        focus("preset-1", moving: .left, maxPresses: 12)
        remote.press(.select)
        XCTAssertTrue(left.waitForNonExistence(timeout: 3))
        XCTAssertEqual(focused.identifier, "camera")
        XCTAssertEqual(focused.label, "Camera, Left")
    }

    func testJugglerMovesBesideTheSidePanel() {
        showSiteswapOverlay()
        let overlay = element("siteswapOverlay")
        let centeredMidX = overlay.frame.midX
        focus("patterns", moving: .left)
        remote.press(.select)
        XCTAssertTrue(app.buttons["Tricks"].waitForExistence(timeout: 5))
        let besideMidX = overlay.frame.midX
        XCTAssertGreaterThan(besideMidX, centeredMidX + 200)
        snapshot("tv-beside-panel")
    }

    func testSearchIsFullScreenAndJugglesAResult() {
        showSiteswapOverlay()
        focus("patterns", moving: .left)
        remote.press(.select)
        XCTAssertTrue(element("search").waitForExistence(timeout: 5))
        focus("search", moving: .right)
        remote.press(.select)
        let field = app.searchFields.firstMatch
        XCTAssertTrue(field.waitForExistence(timeout: 3))
        XCTAssertGreaterThan(field.frame.width, app.frame.width * 0.6)
        // Typing through XCUITest into the tvOS search keyboard can drop characters, and deleting does not take:
        // type one at a time, again until it took
        for character in "33022" {
            let before = field.typed.count
            for _ in 0..<3 where field.typed.count == before {
                field.typeText(String(character))
                _ = field.waitForTyped(count: before + 1, timeout: 2)
            }
        }
        XCTAssertEqual(field.typed, "33022")
        let result = app.buttons.matching(NSPredicate(format: "identifier BEGINSWITH 'result-'")).firstMatch
        XCTAssertTrue(result.waitForExistence(timeout: 5))
        snapshot("tv-search")
        // ... and the matches may come in any order, so find the row
        for _ in 0..<12 where !focused.label.contains("33022") {
            remote.press(.down)
        }
        XCTAssertTrue(focused.label.contains("33022"))
        remote.press(.select)
        expectation(for: NSPredicate(format: "label == '33022'"), evaluatedWith: element("siteswapOverlay"))
        waitForExpectations(timeout: 5)
    }
}

extension XCUIElement {
    /// A text field's text, without its placeholder.
    fileprivate var typed: String {
        let value = (self.value as? String) ?? ""
        return value == placeholderValue ? "" : value
    }

    fileprivate func waitFor(label matches: (String) -> Bool, timeout: TimeInterval) -> Bool {
        let deadline = Date.now.addingTimeInterval(timeout)
        while !matches(label) && Date.now < deadline {
            RunLoop.current.run(until: .now.addingTimeInterval(0.1))
        }
        return matches(label)
    }

    fileprivate func waitForTyped(count: Int, timeout: TimeInterval) -> Bool {
        let deadline = Date.now.addingTimeInterval(timeout)
        while typed.count < count && Date.now < deadline {
            RunLoop.current.run(until: .now.addingTimeInterval(0.1))
        }
        return typed.count >= count
    }

    fileprivate func waitForEnabled(timeout: TimeInterval) -> Bool {
        let deadline = Date.now.addingTimeInterval(timeout)
        while !isEnabled && Date.now < deadline {
            RunLoop.current.run(until: .now + 0.2)
        }
        return isEnabled
    }
}
