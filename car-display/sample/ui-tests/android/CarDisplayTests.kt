package com.haylen.app.uitests

import org.junit.Test

// The phone side of the sample: the category that the parameters name, the connection without a car and the sentences of a wrong template and of one that the category forbids, which the log shows.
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

    // Android for Cars has no now playing template, so every category forbids it.
    @Test
    fun aForbiddenTemplateRaisesWhatTheCategoryAllows() {
        tap("Try a forbidden template")
        waitFor("The Android for Cars category \"navigation\" does not allow the template \"nowPlaying\". It allows map, information, search, tabs, list, grid, actionSheet, alert.")
    }
}
