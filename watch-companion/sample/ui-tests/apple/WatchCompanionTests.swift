import XCTest

// The app of the phone reports the state of the watch and refuses a wrong screen with its sentence, which the log shows.
class WatchCompanionTests: HaylenUiTestCase {
    func testTheStateOfTheWatchShows() throws {
        waitFor(element(startingWith: "State: supported=true"))
        try saveScreenshot("state")
    }

    func testAWrongScreenRaisesItsSentence() {
        tap("Check a wrong screen")
        waitFor(element(startingWith: "The link \"laps\" of screen \"run\" opens the screen \"missing\""))
    }
}
