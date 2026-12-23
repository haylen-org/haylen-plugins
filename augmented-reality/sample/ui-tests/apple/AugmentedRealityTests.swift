import XCTest

#if os(iOS)
// The room opens over the image of the camera on an iPhone or an iPad, the session follows it, and the button ends the session and gives the page of the app back.
class AugmentedRealityTests: HaylenUiTestCase {
    override var resetResources: [XCUIProtectedResource] {
        [.camera]
    }

    func testTheRoomOpensAndCloses() throws {
        let support = waitFor(element(startingWith: "This device runs ")).label
        try XCTSkipIf(support.hasPrefix("This device runs no "), "The device runs no augmented reality, which no simulator runs.")
        tap("Open the room")
        answerAlert(.allow)
        let facts = waitFor(element(startingWith: "The runtime \"")).label
        XCTAssertTrue(facts.contains("hitTest"), "The session lacks the hit tests that the room asks for: \"\(facts)\".")
        try saveScreenshot("room")
        tap("Done")
        waitFor(element("Open the room"))
    }
}
#endif
