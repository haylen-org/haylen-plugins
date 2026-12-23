package com.haylen.app.uitests

import org.junit.Test

// The phone side of the sample: the category that the parameters name, the connection without a car and the sentence of a wrong template, which the log shows.
class CarDisplayTests : HaylenUiTestCase() {
    @Test
    fun theCategoryIsNavigation() {
        waitFor("The category of the app here is \"navigation\".")
        waitFor("Connection: none.")
        saveScreenshot("phone")
    }

    @Test
    fun aWrongTemplateRaisesItsSentence() {
        tap("Check a wrong template")
        waitFor("The field \"sections.items.text\" of the template \"wrong\" is a text that is not empty.")
    }
}
