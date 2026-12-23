package com.haylen.app.uitests

import android.content.pm.PackageManager
import android.os.SystemClock
import android.view.InputDevice
import android.view.MotionEvent
import org.junit.Assert.assertTrue
import org.junit.Assume.assumeTrue
import org.junit.Before
import org.junit.Test

// The sample as an app of a round Wear OS watch, which the profile "watch" builds: the crown scrolls its page, the page stays inside the circle of the screen, and the ambient mode of the watch reaches the app and ends when the watch wakes.
class WatchTests : HaylenUiTestCase() {
    companion object {
        const val FIRST_BUTTON = "Play or pause"
        // The turns that the test makes at most, and the steps of each on the axis of the event, whose positive values turn the crown against the clock and move the page towards its start.
        const val TURNS = 40
        const val STEPS = 2f
        const val TURN_INTERVAL = 100L
        val WAKEFULNESS = Regex("mWakefulness=(\\w+)")
    }

    @Before
    fun requireWatch() {
        assumeTrue("Only a watch has a crown and an ambient mode.", instrumentation.context.packageManager.hasSystemFeature(PackageManager.FEATURE_WATCH))
    }

    // The log ends the page, so the page starts at its end, and a turn of the crown brings the buttons at its start back.
    @Test
    fun theCrownScrollsThePageInsideTheCircle() {
        waitFor("State: playing.")
        waitUntil("The page does not scroll to the end of its log.") { !shows(FIRST_BUTTON) }

        var turns = 0
        while (!shows(FIRST_BUTTON) && turns < TURNS) {
            turnCrown(STEPS)
            ++turns
        }
        assertTrue("The crown does not scroll the page to its first button in $TURNS turns.", shows(FIRST_BUTTON))
        assertTrue("The page leaves the circle of the screen.", isInsideCircle(FIRST_BUTTON))
        saveScreenshot("crown")

        repeat(turns) { turnCrown(-STEPS) }
        waitUntil("The crown does not scroll the page back.") { !shows(FIRST_BUTTON) }
    }

    // The system dims a watch to its ambient mode when it sleeps with the always-on screen, as https://developer.android.com/training/wearables/always-on describes.
    @Test
    fun theAmbientModeReachesTheApp() {
        waitFor("State: playing.")
        device.executeShellCommand("input keyevent KEYCODE_SLEEP")
        try {
            assertTrue("The watch turned its screen off instead of dimming it. Turn on the always-on screen in the display settings of the watch.", poll { wakefulness() == "Dozing" })
        } finally {
            device.executeShellCommand("input keyevent KEYCODE_WAKEUP")
        }
        waitFor("Ambient mode: on.")
        waitFor("Ambient mode: off.")
        saveScreenshot("ambient")
    }

    private fun wakefulness(): String? = WAKEFULNESS.find(device.executeShellCommand("dumpsys power"))?.groupValues?.get(1)

    // Whether some of the element lies in the part of the page that shows, since an element that scrolled out keeps a line without area at the edge.
    private fun shows(label: String): Boolean {
        val bounds = element(label)?.visibleBounds ?: return false
        return bounds.height() > 1
    }

    private fun isInsideCircle(label: String): Boolean {
        val bounds = element(label)!!.visibleBounds
        val center = device.displayWidth / 2.0
        val corners = listOf(bounds.left to bounds.top, bounds.right to bounds.top, bounds.left to bounds.bottom, bounds.right to bounds.bottom)
        return corners.all { (x, y) -> Math.hypot(x - center, y - center) <= center }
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
}
