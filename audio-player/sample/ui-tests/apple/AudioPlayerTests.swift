import XCTest

// The queue of the sample plays through the mixer, its buttons move it and every change reaches the log that these tests read.
class AudioPlayerTests: HaylenUiTestCase {
    func testTheQueuePlaysItsFirstItem() throws {
        waitFor(element("Queue of 2 items."))
        waitFor(element("Item 1: \"Harbor at dawn\"."))
        waitFor(element("State: playing."))
        try saveScreenshot("playing")
    }

    func testNextPlaysTheSecondItem() throws {
        waitFor(element("State: playing."))
        tap("Next")
        waitFor(element("Item 2: \"Harbor at dusk\"."))
    }

    func testAPauseReachesTheState() throws {
        waitFor(element("State: playing."))
        tap("Play or pause")
        waitFor(element("State: paused."))
    }
}
