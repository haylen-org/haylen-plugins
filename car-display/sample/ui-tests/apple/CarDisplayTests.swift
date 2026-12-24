import XCTest

// The phone side of the sample: the category that the parameters name, the connection without a car, the calls that go back and read the car, and the sentences of a wrong template and of one that the category forbids, which the log shows.
class CarDisplayTests: HaylenUiTestCase {
    func testTheCategoryIsNavigation() throws {
        waitFor(element("The category of the app here is \"navigation\"."))
        waitFor(element("Connection: none."))
        try saveScreenshot("phone")
    }

    // The templates of the app wait for a car, so the calls answer without one: only the root shows, which stays.
    func testTheCallsThatGoBackAnswerWithoutACar() throws {
        waitFor(element("Connection: none."))
        tap("Go back in the car")
        waitFor(element("The call \"pop\" failed with the code \"nothingToShow\": The car shows the root template alone, which stays."))
        tap("Go to the start in the car")
        waitFor(element("The car went back to its first template."))
    }

    func testTheAppReadsTheCar() throws {
        waitFor(element("Connection: none."))
        tap("Read the car")
        waitFor(element("The driving state is \"unknown\"."))
        waitFor(element(matching: "The limits are depth=[0-9]+, gridItems=[0-9]+, listItems=[0-9]+, scale=[0-9.]+\\."))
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
