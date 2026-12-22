package com.haylen.app.uitests

import android.content.Intent
import androidx.test.platform.app.InstrumentationRegistry
import androidx.test.uiautomator.By
import androidx.test.uiautomator.BySelector
import androidx.test.uiautomator.UiDevice
import androidx.test.uiautomator.UiObject2
import androidx.test.uiautomator.Until
import java.util.regex.Pattern
import org.junit.Assert.assertNotNull
import org.junit.Before
import org.junit.Test

// The Wear OS app shows the screens that the Lua of the phone sent, its lap button and music toggle reach the phone, whose answer shows on the watch, and its tile shows the summary. The app of the phone is installed and sends its screens and its summary as it starts.
class WatchCompanionWearTests {
    companion object {
        const val TIMEOUT = 30_000L
        const val TILE = "com.haylen.plugins.watchcompanion.wear.WatchCompanionTileService"
    }

    private val instrumentation = InstrumentationRegistry.getInstrumentation()
    private val device = UiDevice.getInstance(instrumentation)
    private val target = instrumentation.targetContext

    @Before
    fun launch() {
        val intent = target.packageManager.getLaunchIntentForPackage(target.packageName)
        assertNotNull("The watch app has no launcher activity.", intent)
        target.startActivity(intent!!.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK or Intent.FLAG_ACTIVITY_CLEAR_TASK))
        waitFor(By.pkg(target.packageName).depth(0), "the watch app")
    }

    @Test
    fun theScreensOfThePhoneShow() {
        waitFor(By.text("Distance"), "the gauge of the distance")
        waitFor(By.text("Music"), "the toggle of the music")
    }

    @Test
    fun aLapReachesThePhoneAndItsAnswerShows() {
        waitFor(By.text("Lap"), "the lap button").click()
        waitFor(By.text(Pattern.compile("Lap \\d+ saved\\.")), "the answer of the phone to the lap")
    }

    @Test
    fun theMusicToggleReachesThePhone() {
        waitFor(By.text("Music"), "the toggle of the music").click()
        waitFor(By.text(Pattern.compile("Music o(n|ff)\\.")), "the answer of the phone to the toggle")
    }

    @Test
    fun theLinkOpensTheLaps() {
        waitFor(By.text("Laps"), "the link of the laps").click()
        waitFor(By.text(Pattern.compile("Lap 1 at .*|No laps yet")), "the list of the laps")
    }

    // Adds the tile of the watch app through the debug surface of Wear OS, which shows it with the summary of the phone.
    @Test
    fun theTileShowsTheSummary() {
        val component = "${target.packageName}/$TILE"
        device.executeShellCommand("am broadcast -a com.google.android.wearable.app.DEBUG_SURFACE --es operation add-tile --ecn component $component")
        device.executeShellCommand("am broadcast -a com.google.android.wearable.app.DEBUG_SURFACE --es operation show-tile --ei index 0")
        try {
            waitFor(By.text(Pattern.compile("\\d+\\.\\d km")), "the distance in the tile")
        } finally {
            device.executeShellCommand("am broadcast -a com.google.android.wearable.app.DEBUG_SURFACE --es operation remove-tile --ecn component $component")
        }
    }

    private fun waitFor(selector: BySelector, description: String): UiObject2 {
        val found = device.wait(Until.findObject(selector), TIMEOUT)
        assertNotNull("The watch did not show $description within ${TIMEOUT / 1000} seconds.", found)
        return found
    }
}
