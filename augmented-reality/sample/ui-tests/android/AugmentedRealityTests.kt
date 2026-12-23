package com.haylen.app.uitests

import org.junit.Assert.assertTrue
import org.junit.Assume.assumeFalse
import org.junit.Test

// The room opens over the image of the camera on a phone that ARCore supports, the session follows it, and the button ends the session and gives the page of the app back.
class AugmentedRealityTests : HaylenUiTestCase() {
    override val grantedPermissions = listOf("android.permission.CAMERA")

    @Test
    fun theRoomOpensAndCloses() {
        val support = waitForStart("This device runs ")
        assumeFalse("The device runs no augmented reality, which needs a phone that ARCore supports.", support.startsWith("This device runs no "))
        tap("Open the room")
        val facts = waitForStart("The runtime \"")
        assertTrue("The session lacks the hit tests that the room asks for: \"$facts\".", facts.contains("hitTest"))
        saveScreenshot("room")
        tap("Done")
        waitFor("Open the room")
    }
}
