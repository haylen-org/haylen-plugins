package com.haylen.app.uitests

import androidx.test.uiautomator.By
import java.util.regex.Pattern
import org.junit.Test

// The queue of the sample shows in the media notification of the shade with its title and artist, and the pause button of the notification reaches the app as a command that pauses the queue.
class AudioPlayerTests : HaylenUiTestCase() {
    companion object {
        const val TITLE = "Harbor at dawn"
        const val ARTIST = "The island band"
        const val SYSTEM_UI = "com.android.systemui"
    }

    @Test
    fun theMediaNotificationShowsTheQueue() {
        waitFor("State: playing.")
        device.openNotification()
        waitFor(By.pkg(SYSTEM_UI).text(TITLE), "the media notification of \"$TITLE\"")
        waitFor(By.pkg(SYSTEM_UI).text(ARTIST), "the artist \"$ARTIST\" in the media notification")
        device.pressBack()
        saveScreenshot("notification")
    }

    @Test
    fun thePauseButtonOfTheNotificationPausesTheQueue() {
        waitFor("State: playing.")
        device.openNotification()
        waitFor(By.pkg(SYSTEM_UI).text(TITLE), "the media notification of \"$TITLE\"")
        waitFor(By.pkg(SYSTEM_UI).desc("Pause"), "the pause button of the media notification").click()
        device.pressBack()
        waitFor(Pattern.compile("Command: (pause|togglePlayPause)\\."))
        waitFor("State: paused.")
    }
}
