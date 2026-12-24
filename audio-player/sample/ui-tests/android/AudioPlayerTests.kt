package com.haylen.app.uitests

import androidx.test.uiautomator.By
import java.util.regex.Pattern
import org.junit.Assert.assertNull
import org.junit.Test

// The queue of the sample shows in the media notification of the shade with its title and artist, the pause button of the notification reaches the app as a command that pauses the queue, and the buttons of the sample change the queue and play from the library.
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

    // The item that plays moves to the end of the queue and leaves it, so the item before it takes its place and plays.
    @Test
    fun theButtonsChangeTheQueue() {
        waitFor("State: playing.")
        tap("Add a track")
        waitFor("3. Harbor at noon")
        tap("Move the first track to the end")
        waitFor("1. Harbor at dusk")
        waitFor("3. Harbor at dawn")
        tap("Remove the last track")
        waitFor("Item 2: \"Harbor at noon\".")
        assertNull("The queue still shows the track that left it.", element("3. Harbor at dawn"))
        saveScreenshot("queue")
    }

    @Test
    fun theLibraryListsAndPlaysTheAlbum() {
        waitFor("State: playing.")
        tap("List the album")
        waitFor("Album: Harbor at dawn, Harbor at dusk.")
        tap("Play dusk from the album")
        waitFor("Item 2: \"Harbor at dusk\".")
    }
}
