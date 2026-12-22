package com.haylen.app.uitests

import org.junit.Test

// The page of the package talks with the app both ways, answers the scripts of the app and goes back with the back button, which the log of the app and the page show.
class WebViewTests : HaylenUiTestCase() {
    @Test
    fun thePageTalksWithTheApp() {
        waitFor("The page is ready.")
        tap("Send message")
        waitFor("The page answered: Got \"Hello number 1 from Lua\"")
        tap("Send a tap to the app")
        waitFor("Taps of the page: 1.")
        saveScreenshot("page")
    }

    @Test
    fun aScriptReturnsItsValue() {
        waitFor("The page is ready.")
        tap("Run script")
        waitFor("The script returned \"Haylen Web Page\".")
    }

    @Test
    fun theBackButtonGoesBackInThePage() {
        waitFor("The page is ready.")
        tap("Open a page of the web")
        waitFor("Example Domain")
        device.pressBack()
        waitFor("Open a page of the web")
    }
}
