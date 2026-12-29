package com.haylen.app.uitests

import android.os.Build
import org.junit.Test

// Every feedback of the sample answers, which is all that the vibrator tells an app: a device plays each one but the warning, which Android has no feedback of, and the success and the error, which Android plays from Android 11, and a vibration of 0 seconds raises before it reaches the platform.
class HapticFeedbackTests : HaylenUiTestCase() {
    companion object {
        val PLAYED = listOf(
            "Vibrate for 80 ms" to "hapticFeedback.vibrateAsync(0.08)",
            "Vibrate for 1 second" to "hapticFeedback.vibrateAsync(1)",
            "Light impact" to "hapticFeedback.impactAsync('light')",
            "Medium impact" to "hapticFeedback.impactAsync('medium')",
            "Heavy impact" to "hapticFeedback.impactAsync('heavy')",
            "Selection tick" to "hapticFeedback.selectionAsync()",
        )
        val NOTIFICATIONS = listOf(
            "Success" to "hapticFeedback.notificationAsync('success')",
            "Error" to "hapticFeedback.notificationAsync('error')",
        )
        const val BEFORE_ANDROID_11 = "Android plays the haptic feedback of a success or an error from Android 11."
    }

    @Test
    fun everyFeedbackAnswers() {
        for ((button, code) in PLAYED) {
            tap(button)
            waitFor("The call \"$code\" played.")
        }
        for ((button, code) in NOTIFICATIONS) {
            tap(button)
            if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.R) {
                waitFor("The call \"$code\" played.")
            } else {
                waitFor("The call \"$code\" failed with \"unsupported\": $BEFORE_ANDROID_11")
            }
        }
        tap("Warning")
        waitFor("The call \"hapticFeedback.notificationAsync('warning')\" failed with \"unsupported\": Android has no haptic feedback of a warning.")
        tap("Vibrate for 0 seconds")
        waitForStart("The call \"hapticFeedback.vibrateAsync(0)\" raised: ")
        saveScreenshot("haptic-feedback")
    }
}
