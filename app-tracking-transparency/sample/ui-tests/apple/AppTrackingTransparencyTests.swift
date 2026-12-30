import XCTest

#if os(iOS) || os(tvOS)
// The prompt of tracking answers the sample, which reads the advertising identifier only once the person allowed it. Each test starts with an authorization that the system reset, so the prompt shows in every run.
class AppTrackingTransparencyTests: HaylenUiTestCase {
    override var resetResources: [XCUIProtectedResource] {
        [.userTracking]
    }

    func testAllowingThePromptGivesTheIdentifier() throws {
        activate("Read the permission")
        waitFor(element("The call \"tracking.permissionAsync()\" answered \"prompt\"."))
        activate("Ask for tracking")
        answerAlert(.allow)
        waitFor(element("The call \"tracking.requestPermissionAsync()\" answered \"granted\"."))
        waitFor(element("Tracking is \"granted\"."))

        activate("Read the advertising identifier")
        waitFor(element(matching: "The call \"tracking\\.advertisingIdAsync\\(\\)\" answered \\{\"id\":\"[0-9A-F]{8}(-[0-9A-F]{4}){3}-[0-9A-F]{12}\"\\}\\."))
        try saveScreenshot("tracking-allowed")
    }

    func testRefusingThePromptKeepsTheIdentifier() throws {
        // Reading the identifier asks for the permission first, so it shows the prompt too.
        activate("Read the advertising identifier")
        answerAlert(.deny)
        waitFor(element(startingWith: "The call \"tracking.advertisingIdAsync()\" failed with \"denied\": "))

        // The system shows its prompt once, so a request after a refusal answers it at once.
        activate("Ask for tracking")
        waitFor(element("The call \"tracking.requestPermissionAsync()\" answered \"denied\"."))
        XCTAssertFalse(Self.system.alerts.firstMatch.exists, "The system shows its prompt again after the person refused it.")
        try saveScreenshot("tracking-refused")
    }
}
#endif
