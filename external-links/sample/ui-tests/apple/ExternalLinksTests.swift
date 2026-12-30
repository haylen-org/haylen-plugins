import XCTest

#if os(iOS)
// A web page opens in the browser that the person chose, such as Safari, over the app, and an address that no app takes fails with its reason.
class ExternalLinksTests: HaylenUiTestCase {
    func testAWebPageOpensInTheBrowser() {
        tap("Open a web page")
        waitUntil("The app stays in front after it opened a web page.") { app.state != .runningForeground }
        app.activate()
        waitFor(element(startingWith: "An app took \"https://example.com\" after "))
    }

    func testAnAddressThatNoAppTakesFails() {
        tap("Open an address no app takes")
        waitFor(element(startingWith: "It failed with \"unsupported\" after "))
    }
}
#endif
