import XCTest

// The page of the package talks with the app both ways and answers the scripts of the app, which the log of the app shows.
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
}
