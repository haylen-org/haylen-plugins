package com.haylen.app.uitests

import java.util.regex.Pattern
import org.junit.Test

// The app of the phone reports the state of the watches and refuses a wrong screen with its sentence, which the log shows.
class WatchCompanionTests : HaylenUiTestCase() {
    @Test
    fun theStateOfTheWatchShows() {
        waitFor(Pattern.compile("State: supported=(true|false), .*"))
        saveScreenshot("state")
    }

    @Test
    fun aWrongScreenRaisesItsSentence() {
        tap("Check a wrong screen")
        waitFor(Pattern.compile("The link \"laps\" of screen \"run\" opens the screen \"missing\".*"))
    }
}
