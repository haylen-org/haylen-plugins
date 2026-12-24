package com.haylen.app.uitests

import org.junit.Test

// The phone side of the sample: the category that the parameters name, the connection without a car, the calls that go back and read the car, and the sentences of a wrong template and of one that the category forbids, which the log shows.
class CarDisplayTests : HaylenUiTestCase() {
    @Test
    fun theCategoryIsNavigation() {
        waitFor("The category of the app here is \"navigation\".")
        waitFor("Connection: none.")
        saveScreenshot("phone")
    }

    // The templates of the app wait for a car, so the calls answer without one: only the root shows, which stays.
    @Test
    fun theCallsThatGoBackAnswerWithoutACar() {
        waitFor("Connection: none.")
        tap("Go back in the car")
        waitFor("The call \"pop\" failed with the code \"nothingToShow\": The car shows the root template alone, which stays.")
        tap("Go to the start in the car")
        waitFor("The car went back to its first template.")
    }

    // Android tells how many items a car shows once one connected.
    @Test
    fun theAppReadsTheCar() {
        waitFor("Connection: none.")
        tap("Read the car")
        waitFor("The driving state is \"unknown\".")
        waitFor("The limits are depth=5.")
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
