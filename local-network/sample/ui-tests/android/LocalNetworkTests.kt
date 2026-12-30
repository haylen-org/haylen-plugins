package com.haylen.app.uitests

import android.Manifest.permission.ACCESS_LOCAL_NETWORK
import android.os.Build
import androidx.test.uiautomator.By
import java.util.regex.Pattern
import org.junit.Assume.assumeTrue
import org.junit.Test

// The sample asks for the local network before it advertises its own service, the picker of the system shows that service, and the pick hands the app its address and port, where the sample connects and its own service answers. The test takes the permission back before it starts, so the prompt shows on Android 17, while an earlier Android advertises without one.
class LocalNetworkTests : HaylenUiTestCase() {
    companion object {
        const val SERVICE = "Haylen Sample"
        val ALLOW = arrayOf("permission_allow_button")

        // The picker is an activity of the resources of the connectivity module, whose package devices with Google services name with a prefix of their own.
        val PICKER: Pattern = Pattern.compile("(com\\.google\\.android|com\\.android)\\.connectivity\\.resources")
    }

    override val revokedPermissions = listOf(ACCESS_LOCAL_NETWORK)

    @Test
    fun thePickerOfTheSystemHandsTheAppTheServiceOfTheSample() {
        requirePicker()
        advertise()

        tap("Pick a service")
        waitFor(By.text(SERVICE), "the service \"$SERVICE\" in the picker of the system").click()
        waitFor(Pattern.compile("Connected to \"Haylen Sample\", which answered \"Hello from the sample, android\"\\."))
        saveScreenshot("connected")
    }

    @Test
    fun theBackButtonEndsThePickerWithoutAService() {
        requirePicker()
        tap("Pick a service")
        waitFor(By.pkg(PICKER), "the picker of services of the system")
        device.pressBack()
        waitFor("The picker failed with \"cancelled\": The person closed the picker of services.")
    }

    @Test
    fun anAndroidWithoutThePickerAdvertisesAndSaysWhatItLacks() {
        assumeTrue("The picker of services comes with Android 14.", !hasPicker())
        advertise()

        tap("Pick a service")
        waitFor("The picker failed with \"unsupported\": This device has no picker of the services of the local network, which comes with Android 14 and the updates of the system that bring it.")
    }

    private fun advertise() {
        tap("Advertise the sample")
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.CINNAMON_BUN) {
            answerPermission(*ALLOW)
        }
        waitFor(Pattern.compile("Advertised \"Haylen Sample.*\" of the type \"_haylen-sample\\._tcp\" on the port \\d+\\."))
    }

    private fun requirePicker() {
        assumeTrue("The picker of services comes with Android 14 and the updates of the system that bring it.", hasPicker())
    }

    private fun hasPicker(): Boolean = Build.VERSION.SDK_INT >= Build.VERSION_CODES.UPSIDE_DOWN_CAKE
}
