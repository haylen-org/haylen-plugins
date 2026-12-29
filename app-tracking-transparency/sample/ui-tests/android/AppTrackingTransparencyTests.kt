package com.haylen.app.uitests

import org.junit.Test

// Android has no prompt for tracking, so a request answers "granted" at once, and the advertising identifier says why it is missing.
class AppTrackingTransparencyTests : HaylenUiTestCase() {
    @Test
    fun trackingIsGrantedWithoutAPrompt() {
        tap("Ask for tracking")
        waitFor("The call \"tracking.requestPermissionAsync()\" answered \"granted\".")
        tap("Read the advertising identifier")
        waitForStart("The call \"tracking.advertisingIdAsync()\" failed with \"unsupported\": Android gives the advertising identifier through Google Play services")
        saveScreenshot("tracking")
    }
}
