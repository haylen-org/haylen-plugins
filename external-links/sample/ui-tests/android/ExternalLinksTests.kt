package com.haylen.app.uitests

import androidx.test.uiautomator.By
import androidx.test.uiautomator.Until
import org.junit.Assert.assertTrue
import org.junit.Test

// A web page opens in the browser of the device over the app, and an address that no app takes fails with its reason.
class ExternalLinksTests : HaylenUiTestCase() {
    @Test
    fun aWebPageOpensInTheBrowser() {
        tap("Open a web page")
        assertTrue("The app stays in front after it opened a web page.", device.wait(Until.gone(By.pkg(identifier).depth(0)), TIMEOUT))
        returnToApp()
        waitForStart("An app took \"https://example.com\" after ")
    }

    @Test
    fun anAddressThatNoAppTakesFails() {
        tap("Open an address no app takes")
        waitForStart("It failed with \"unsupported\" after ")
    }
}
