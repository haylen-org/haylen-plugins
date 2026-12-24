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

    // The item that plays moves to the end of the queue and leaves it, so the item before it takes its place and plays.
    func testTheButtonsChangeTheQueue() throws {
        waitFor(element("State: playing."))
        tap("Add a track")
        waitFor(element("3. Harbor at noon"))
        tap("Move the first track to the end")
        waitFor(element("1. Harbor at dusk"))
        waitFor(element("3. Harbor at dawn"))
        tap("Remove the last track")
        waitFor(element("Item 2: \"Harbor at noon\"."))
        XCTAssertFalse(element("3. Harbor at dawn").exists, "The queue still shows the track that left it.")
        try saveScreenshot("queue")
    }

    func testTheLibraryListsAndPlaysTheAlbum() throws {
        waitFor(element("State: playing."))
        tap("List the album")
        waitFor(element("Album: Harbor at dawn, Harbor at dusk."))
        tap("Play dusk from the album")
        waitFor(element("Item 2: \"Harbor at dusk\"."))
    }
}
