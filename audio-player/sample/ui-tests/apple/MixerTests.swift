import XCTest

// The mixer of the app goes on under a file that the player of the platform plays: the mix falls to a quarter while the file plays and comes back once the file pauses, and the system never takes the audio from the app.
class MixerTests: HaylenUiTestCase {
    func testTheMixerDucksUnderThePlayerOfThePlatform() throws {
        waitFor(element("State: playing."))
        tap("Play over the mixer")
        waitFor(element("The mixer plays alone."))
        waitFor(element(matching: "The mixer plays at 2[3-7] percent\\."))
        try saveScreenshot("ducked")

        waitFor(element(matching: "The mixer plays at (9[5-9]|10[0-5]) percent\\."))
        XCTAssertFalse(element("The system took the audio.").exists, "The player of the platform must not take the audio from the mixer.")
    }
}
