import XCTest

/// Main flows on iPad (sidebar) and iPhone (menu sheet).
@MainActor
final class AppFlowTests: XCTestCase {
    private var app: XCUIApplication!

    override func setUp() async throws {
        continueAfterFailure = false
        app = XCUIApplication()
        app.launchArguments = ["-jm_last_state", ""]
        app.launch()
    }

    private var isPhone: Bool { UIDevice.current.userInterfaceIdiom == .phone }

    private func element(_ id: String) -> XCUIElement {
        app.descendants(matching: .any)[id]
    }

    /// Saves a screenshot when JM_SNAPSHOT_DIR is set, for looking at the UI.
    private func snapshot(_ name: String) {
        guard let directory = ProcessInfo.processInfo.environment["JM_SNAPSHOT_DIR"] else { return }
        let device = isPhone ? "iphone" : "ipad"
        let url = URL(fileURLWithPath: directory).appendingPathComponent("\(device)-\(name).png")
        try? XCUIScreen.main.screenshot().pngRepresentation.write(to: url)
    }

    private func openMenu() {
        if isPhone {
            element("menuButton").tap()
        }
        XCTAssertTrue(element("siteswapField").waitForExistence(timeout: 3))
    }

    /// Relaunches with the siteswap overlay on, so tests can read the juggled pattern.
    private func relaunchShowingSiteswap() {
        app.terminate()
        app.launchArguments = ["-jm_last_state", "siteswap=1"]
        app.launch()
    }

    func testTypedSiteswapIsJuggled() {
        relaunchShowingSiteswap()
        openMenu()
        let field = element("siteswapField")
        field.tap()
        field.typeText("531\n")
        let overlay = element("siteswapOverlay")
        XCTAssertTrue(overlay.waitForExistence(timeout: 3))
        expectation(for: NSPredicate(format: "label == '531'"), evaluatedWith: overlay)
        waitForExpectations(timeout: 8)
        snapshot("menu")
    }

    func testNotationHelpKeepsTheDraft() {
        openMenu()
        let field = element("siteswapField")
        field.tap()
        field.typeText("531")
        element("notationHelp").tap()
        XCTAssertTrue(element("closeNotation").waitForExistence(timeout: 5))
        XCTAssertTrue(
            app.staticTexts["J2:966"].exists
                || app.staticTexts.containing(
                    NSPredicate(format: "label CONTAINS 'J2:966'")
                ).firstMatch.exists)
        element("closeNotation").tap()
        XCTAssertTrue(field.waitForExistence(timeout: 4))
        XCTAssertEqual(field.value as? String, "531")
    }

    func testQuickSettingsOpensTheSettingsTab() {
        element("quickBarMore").tap()
        let settings = element("settings")
        XCTAssertTrue(settings.waitForExistence(timeout: 5))
        settings.tap()
        XCTAssertTrue(element("cameraMotion").waitForExistence(timeout: 6))
        XCTAssertFalse(element("siteswapField").exists)
    }

    func testSettingsTabHoldsTheSettingsAndThePatternTabsModeAndObjects() {
        openMenu()
        if isPhone { element("siteswapField").swipeUp() }
        XCTAssertTrue(element("mode").waitForExistence(timeout: 3), "mode on the siteswap tab")
        XCTAssertFalse(element("cameraMotion").exists, "no camera motion on the siteswap tab")
        app.buttons["Settings"].tap()
        XCTAssertTrue(element("cameraMotion").waitForExistence(timeout: 3), "camera motion on the settings tab")
        XCTAssertTrue(element("mode").exists, "mode on the settings tab")
        XCTAssertFalse(element("siteswapField").exists, "no siteswapField on the settings tab")
        snapshot("settings")
    }

    func testLibraryPatternIsJuggled() {
        relaunchShowingSiteswap()
        openMenu()
        app.buttons["Pattern"].tap()
        let category = element("category")
        XCTAssertTrue(category.waitForExistence(timeout: 5))
        category.tap()
        app.buttons["3 objects"].firstMatch.tap()
        let pattern = element("pattern")
        XCTAssertTrue(pattern.waitForExistence(timeout: 3))
        pattern.tap()
        let row = app.buttons.containing(NSPredicate(format: "label CONTAINS '3-ball Flash'")).firstMatch
        XCTAssertTrue(row.waitForExistence(timeout: 3))
        row.tap()
        expectation(for: NSPredicate(format: "label == '333355500'"), evaluatedWith: element("siteswapOverlay"))
        waitForExpectations(timeout: 8)
        snapshot("library")
    }

    func testShareShowsPatternSheet() {
        app.open(URL(string: "jugglemaster://open?pattern=J2:975&object=club")!)
        if !element("share").exists || !element("share").isHittable { element("quickBarMore").tap() }
        element("share").tap()
        XCTAssertTrue(element("printPatternSheet").waitForExistence(timeout: 5))
        XCTAssertTrue(element("shareQR").exists)
        XCTAssertTrue(element("share.copySite").exists)
        snapshot("patternSheet")
        element("closePatternSheet").tap()
        XCTAssertFalse(element("printPatternSheet").waitForExistence(timeout: 1))
    }

    func testDeepLinkLoadsState() {
        app.open(URL(string: "jugglemaster://open?pattern=441&siteswap=1&mode=2d")!)
        let overlay = element("siteswapOverlay")
        XCTAssertTrue(overlay.waitForExistence(timeout: 5))
        expectation(for: NSPredicate(format: "label == '441'"), evaluatedWith: overlay)
        waitForExpectations(timeout: 8)
        snapshot("deeplink")
    }

    func testLandscapeMenuIsASidePanel() throws {
        try XCTSkipUnless(isPhone, "compact layout")
        XCUIDevice.shared.orientation = .landscapeLeft
        defer { XCUIDevice.shared.orientation = .portrait }
        element("menuButton").tap()
        XCTAssertTrue(element("siteswapField").waitForExistence(timeout: 3))
        snapshot("landscape")
        XCTAssertFalse(element("menuButton").exists)
        app.buttons["Close"].tap()
        XCTAssertTrue(element("menuButton").waitForExistence(timeout: 3))
    }

    /// The pinned controls that do not fit go under More: the bar stays inside the window, and on a phone clear of
    /// the menu button.
    func testQuickBarFitsTheWindow() {
        let bar = element("quickBar")
        XCTAssertTrue(bar.waitForExistence(timeout: 3))
        let window = app.windows.firstMatch.frame
        XCTAssertTrue(window.contains(bar.frame), "bar \(bar.frame) in window \(window)")
        XCTAssertTrue(bar.frame.contains(element("quickBarMore").frame))
        if isPhone {
            XCTAssertGreaterThanOrEqual(bar.frame.minX, element("menuButton").frame.maxX)
        }
    }
}
