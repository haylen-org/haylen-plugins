import XCTest

// The phone side of the sample: the category that the parameters name, the connection without a car and the sentence of a wrong template, which the log shows.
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
}
