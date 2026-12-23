import XCTest

#if os(iOS)
// A web page opens in Safari over the app, and an address that no app takes fails with its reason.
class ExternalLinksTests: HaylenUiTestCase {
    func testAWebPageOpensInSafari() {
        let safari = XCUIApplication(bundleIdentifier: "com.apple.mobilesafari")
        tap("Open a web page")
        XCTAssertTrue(safari.wait(for: .runningForeground, timeout: HaylenUiTestCase.timeout), "Safari does not show after the app opened a web page.")
        app.activate()
        waitFor(element(startingWith: "An app took \"https://example.com\" after "))
    }

    func testAnAddressThatNoAppTakesFails() {
        tap("Open an address no app takes")
        waitFor(element(startingWith: "It failed with \"unsupported\" after "))
    }
}
#endif
