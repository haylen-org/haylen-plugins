import XCTest

// The phone side of the sample: the category that the parameters name, the connection without a car and the sentences of a wrong template and of one that the category forbids, which the log shows.
class CarDisplayTests: HaylenUiTestCase {
    func testTheCategoryIsNavigation() throws {
        waitFor(element("The category of the app here is \"navigation\"."))
        waitFor(element("Connection: none."))
        try saveScreenshot("phone")
    }

    func testAWrongTemplateRaisesItsSentence() throws {
        tap("Check a wrong template")
        waitFor(element("The field \"sections.items.text\" of the template \"wrong\" is a text that is not empty."))
    }

    // CarPlay shows the now playing template only for the apps that play sound.
    func testAForbiddenTemplateRaisesWhatTheCategoryAllows() throws {
        tap("Try a forbidden template")
        waitFor(element("The CarPlay category \"navigation\" does not allow the template \"nowPlaying\". It allows map, information, search, tabs, list, grid, voiceControl, actionSheet, alert."))
    }
}
