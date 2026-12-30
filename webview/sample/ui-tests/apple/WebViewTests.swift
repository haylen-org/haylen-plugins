import XCTest

// The page of the package talks with the app both ways, answers the scripts of the app, moves in its history and loads again, and a second page shows over it, hides and closes, which the log of the app and the pages show.
class WebViewTests: HaylenUiTestCase {
    func testThePageTalksWithTheApp() throws {
        waitFor(element("The page is ready."))
        tap("Send message")
        waitFor(element("The page answered: Got \"Hello number 1 from Lua\""))
        waitFor(app.webViews.buttons["Send a tap to the app"]).tap()
        waitFor(element("Taps of the page: 1."))
        try saveScreenshot("page")
    }

    func testAScriptReturnsItsValue() {
        waitFor(element("The page is ready."))
        tap("Run script")
        waitFor(element("The script returned \"Haylen Web Page\"."))
    }

    func testTheHistoryGoesBackAndForward() {
        let link = app.webViews.links["Open a page of the web"]
        waitFor(element("The page is ready."))
        waitFor(link).tap()
        waitFor(element("Loaded https://example.com/"))
        waitUntil("The first page still shows after its link.") { !link.exists }
        tap("Back")
        waitFor(link)
        tap("Forward")
        waitUntil("The first page still shows after the button that goes forward.") { !link.exists }
    }

    func testAReloadStartsThePageAgain() {
        waitFor(element("The page is ready."))
        tap("Send message")
        waitFor(app.webViews.staticTexts["The app sent: Hello number 1 from Lua"])
        tap("Reload")
        waitFor(app.webViews.staticTexts["No message from the app yet."])
    }

    func testTheSecondPageShowsHidesAndCloses() throws {
        let second = app.webViews.staticTexts["A second page"]
        waitFor(element("The page is ready."))
        tap("Show second page")
        waitFor(second)
        try saveScreenshot("second-page")
        tap("Hide second page")
        waitUntil("The second page still shows after its button hid it.") { !second.exists }
        tap("Show second page")
        waitFor(second)
        tap("Close second page")
        waitUntil("The second page still shows after its button closed it.") { !second.exists }
        waitFor(app.webViews.buttons["Send a tap to the app"])
    }
}
