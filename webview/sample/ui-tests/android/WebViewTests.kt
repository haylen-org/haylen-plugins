package com.haylen.app.uitests

import org.junit.Test

// The page of the package talks with the app both ways, answers the scripts of the app, moves in its history with the back button and the buttons of the app and loads again, and a second page shows over it, hides and closes, which the log of the app and the pages show.
class WebViewTests : HaylenUiTestCase() {
    companion object {
        const val LINK = "Open a page of the web"
    }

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
    fun theHistoryGoesBackAndForward() {
        waitFor("The page is ready.")
        tap(LINK)
        waitFor("Loaded https://example.com/")
        waitUntil("The first page still shows after its link.") { element(LINK) == null }
        device.pressBack()
        waitFor(LINK)
        tap("Forward")
        waitUntil("The first page still shows after the button that goes forward.") { element(LINK) == null }
    }

    @Test
    fun aReloadStartsThePageAgain() {
        waitFor("The page is ready.")
        tap("Send message")
        waitFor("The app sent: Hello number 1 from Lua")
        tap("Reload")
        waitFor("No message from the app yet.")
    }

    @Test
    fun theSecondPageShowsHidesAndCloses() {
        waitFor("The page is ready.")
        tap("Show second page")
        waitFor("A second page")
        saveScreenshot("second-page")
        tap("Hide second page")
        waitUntil("The second page still shows after its button hid it.") { element("A second page") == null }
        tap("Show second page")
        waitFor("A second page")
        tap("Close second page")
        waitUntil("The second page still shows after its button closed it.") { element("A second page") == null }
        waitFor("Send a tap to the app")
    }
}
