package com.haylen.app.uitests

import android.content.Intent
import android.os.SystemClock
import android.view.InputDevice
import android.view.MotionEvent
import androidx.test.platform.app.InstrumentationRegistry
import androidx.test.uiautomator.By
import androidx.test.uiautomator.BySelector
import androidx.test.uiautomator.UiDevice
import androidx.test.uiautomator.UiObject2
import androidx.test.uiautomator.Until
import java.util.regex.Pattern
import org.junit.Assert.assertNotNull
import org.junit.Assert.assertTrue
import org.junit.Before
import org.junit.Test

// The Wear OS app shows the screens that the Lua of the phone sent, its lap button and music toggle reach the phone, whose answer shows on the watch, its crown scrolls the screen, and its tile shows the summary. The app of the phone is installed and sends its screens and its summary as it starts.
class WatchCompanionWearTests {
    companion object {
        const val TIMEOUT = 30_000L
        const val TILE = "com.haylen.plugins.watchcompanion.wear.WatchCompanionTileService"
        // The turns of the crown and the steps of each on the axis of the event, whose negative values turn it clockwise and move the list on.
        const val TURNS = 10
        const val STEPS = -1f
        const val TURN_INTERVAL = 100L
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

    // A turn of the crown moves the list up, so the music toggle leaves its place, and a turn back brings it there again.
    @Test
    fun theCrownScrollsTheScreen() {
        val music = By.text("Music")
        val start = waitFor(music, "the toggle of the music").visibleBounds.top
        repeat(TURNS) { turnCrown(STEPS) }
        assertTrue("The crown does not scroll the screen.", waitUntil { (device.findObject(music)?.visibleBounds?.top ?: Int.MIN_VALUE) < start })

        repeat(TURNS * 2) { turnCrown(-STEPS) }
        assertTrue("The crown does not scroll the screen back.", waitUntil { (device.findObject(music)?.visibleBounds?.top ?: Int.MIN_VALUE) >= start })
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

    // Turns the crown by the steps, as the encoder of a watch reports them.
    private fun turnCrown(steps: Float) {
        val time = SystemClock.uptimeMillis()
        val pointer = MotionEvent.PointerProperties().apply { id = 0 }
        val coordinates = MotionEvent.PointerCoords().apply { setAxisValue(MotionEvent.AXIS_SCROLL, steps) }
        val event = MotionEvent.obtain(time, time, MotionEvent.ACTION_SCROLL, 1, arrayOf(pointer), arrayOf(coordinates), 0, 0, 1f, 1f, 0, 0, InputDevice.SOURCE_ROTARY_ENCODER, 0)
        val injected = instrumentation.uiAutomation.injectInputEvent(event, true)
        event.recycle()
        assertTrue("The system refused the turn of the crown.", injected)
        SystemClock.sleep(TURN_INTERVAL)
    }

    private fun waitUntil(condition: () -> Boolean): Boolean {
        val end = SystemClock.uptimeMillis() + TIMEOUT
        while (!condition()) {
            if (SystemClock.uptimeMillis() >= end) {
                return false
            }
            SystemClock.sleep(TURN_INTERVAL)
        }
        return true
    }

    private fun waitFor(selector: BySelector, description: String): UiObject2 {
        val found = device.wait(Until.findObject(selector), TIMEOUT)
        assertNotNull("The watch did not show $description within ${TIMEOUT / 1000} seconds.", found)
        return found
    }
}
