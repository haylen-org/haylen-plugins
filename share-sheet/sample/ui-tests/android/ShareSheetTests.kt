package com.haylen.app.uitests

import androidx.test.uiautomator.By
import androidx.test.uiautomator.Until
import org.junit.Assert.assertTrue
import org.junit.Test

// The chooser of the system shows over the app for a text and for files, and closing it reaches the app.
class ShareSheetTests : HaylenUiTestCase() {
    companion object {
        // Android draws the chooser itself before Android 14, and in a module of its own from then on, whose package takes a prefix on the devices with the services of Google.
        val CHOOSER = Regex("(android|com\\.(google\\.)?android\\.intentresolver)").toPattern()
    }

    @Test
    fun aSheetThatClosesAnswersNotShared() {
        for (kind in listOf("Text", "Two files")) {
            tap(kind)
            waitFor(By.pkg(CHOOSER).depth(0), "the chooser of the system")
            device.pressBack()
            assertTrue("The chooser stays after the back button.", device.wait(Until.gone(By.pkg(CHOOSER).depth(0)), TIMEOUT))
            waitFor("$kind: {\"shared\":false}")
        }
    }
}
