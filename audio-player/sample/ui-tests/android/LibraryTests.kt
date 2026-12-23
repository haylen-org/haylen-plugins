package com.haylen.app.uitests

import android.content.pm.PackageManager
import android.media.MediaMetadata
import android.media.session.MediaController
import android.media.session.PlaybackState
import androidx.test.uiautomator.By
import org.junit.After
import org.junit.Assert.assertEquals
import org.junit.Assert.assertNull
import org.junit.Assert.assertTrue
import org.junit.Assume.assumeTrue
import org.junit.Test

// The media library that a car lists while the app is closed: a media browser binds the service of the app, the way Android Auto and Android Automotive OS do, which starts the app without an activity. The car lists the album of the library and its tracks, plays the second track and pauses it, and the media center of Android Automotive OS shows the same library.
class LibraryTests : HaylenUiTestCase() {
    companion object {
        const val ALBUM = "Tides"
        val TRACKS = listOf("Harbor at dawn", "Harbor at dusk")
        // The media center of Android Automotive OS opens an app by the component of its media service, as https://developer.android.com/training/cars/media/automotive-os describes.
        const val MEDIA_CENTER = "android.car.intent.action.MEDIA_TEMPLATE"
        const val MEDIA_COMPONENT = "android.car.intent.extra.MEDIA_COMPONENT"
    }

    override val startsApp = false

    private val car = MediaCar(this)

    @After
    fun disconnect() {
        car.close()
    }

    @Test
    fun theCarListsAndPlaysTheLibraryOfAClosedApp() {
        car.connect()
        val albums = car.children(car.root)
        assertEquals("The car must list the album of the library.", listOf(ALBUM), albums.map { it.description.title.toString() })
        assertTrue("The album must open the list of its tracks.", albums[0].isBrowsable)

        val tracks = car.children(albums[0].mediaId!!)
        assertEquals("The album must list its tracks.", TRACKS, tracks.map { it.description.title.toString() })
        assertTrue("Every track of the album must play.", tracks.all { it.isPlayable })

        val controller = car.controller()
        controller.transportControls.playFromMediaId(tracks[1].mediaId, null)
        waitForState(controller, PlaybackState.STATE_PLAYING)
        controller.transportControls.pause()
        waitForState(controller, PlaybackState.STATE_PAUSED)
        assertNull("The app must play without an activity.", device.findObject(By.pkg(identifier).depth(0)))
    }

    @Test
    fun theMediaCenterOfTheCarShowsTheLibraryOfAClosedApp() {
        val automotive = instrumentation.context.packageManager.hasSystemFeature(PackageManager.FEATURE_AUTOMOTIVE)
        assumeTrue("Only Android Automotive OS has a media center that shows the library of an app without a phone.", automotive)

        device.executeShellCommand("am start -a $MEDIA_CENTER --es $MEDIA_COMPONENT $identifier/${MediaCar.SERVICE}")
        waitFor(By.text(ALBUM), "the album \"$ALBUM\" in the media center").click()
        waitFor(By.text(TRACKS[1]), "the track \"${TRACKS[1]}\" in the media center").click()

        car.connect()
        waitForState(car.controller(), PlaybackState.STATE_PLAYING)
        assertNull("The media center must play the app without its activity.", device.findObject(By.pkg(identifier).depth(0)))
        saveScreenshot("media-center")
    }

    // Waits until the media session shows the second track in the state.
    private fun waitForState(controller: MediaController, state: Int) {
        waitUntil("The media session does not show \"${TRACKS[1]}\" in the state $state.") {
            controller.metadata?.getString(MediaMetadata.METADATA_KEY_TITLE) == TRACKS[1] && controller.playbackState?.state == state
        }
    }
}
