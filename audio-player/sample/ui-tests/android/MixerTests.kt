package com.haylen.app.uitests

import java.util.regex.Pattern
import org.junit.Assert.assertEquals
import org.junit.Assert.assertNull
import org.junit.Test

// The mixer of the app goes on under a file that the player of the platform plays: the mix falls to a quarter while the file plays, comes back once the file pauses, and the app keeps the one audio focus that it holds the whole time, so neither player takes the sound from the other.
class MixerTests : HaylenUiTestCase() {
    companion object {
        const val FOCUS_STACK = "Audio Focus stack entries"
        const val INTERRUPTED = "The system took the audio."
        val CLIENT = Regex("-- client: (\\S+)")
    }

    @Test
    fun theMixerDucksUnderThePlayerOfThePlatform() {
        waitFor("State: playing.")
        tap("Play over the mixer")
        waitFor("The mixer plays alone.")
        val alone = focus()
        assertEquals("The app must hold the audio focus once while its mixer plays: $alone.", 1, alone.size)

        waitFor(Pattern.compile("The mixer plays at 2[3-7] percent\\."))
        assertEquals("The player of the platform must play under the audio focus of the mixer.", alone, focus())
        saveScreenshot("ducked")

        waitFor(Pattern.compile("The mixer plays at (9[5-9]|10[0-5]) percent\\."))
        assertNull("The player of the platform must not take the audio from the mixer.", element(INTERRUPTED))
    }

    // The clients of the app in the stack of the audio focus of the system, one for each request that holds or waits for it.
    private fun focus(): List<String> {
        val stack = device.executeShellCommand("dumpsys audio").substringAfter(FOCUS_STACK, "").substringBefore("\n\n")
        return stack.lines().filter { it.contains("-- pack: $identifier ") }.mapNotNull { CLIENT.find(it)?.groupValues?.get(1) }
    }
}
