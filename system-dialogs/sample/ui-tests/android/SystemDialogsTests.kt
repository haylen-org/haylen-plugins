package com.haylen.app.uitests

import androidx.test.uiautomator.By
import java.util.regex.Pattern
import org.junit.Test

// The dialogs of the sample show over the app, and what the person picks in them reaches the app.
class SystemDialogsTests : HaylenUiTestCase() {
    companion object {
        // The app of the system that shows the pickers of files, whose package takes a prefix on the devices with the services of Google.
        val DOCUMENTS = Regex("com\\.(google\\.)?android\\.documentsui").toPattern()
    }

    @Test
    fun aMessageAnswersTheButtonThePersonPressed() {
        tap("Show a message")
        tapButton("Discard")
        waitFor("The person pressed button 2.")
    }

    // The picker adds a number to the name of a file that the folder holds already, so the test follows the start of the name.
    @Test
    fun aSavedFileOpensAgain() {
        tap("Save a file")
        waitFor(By.pkg(DOCUMENTS).text(Pattern.compile("Save", Pattern.CASE_INSENSITIVE)).clickable(true), "the button that saves the file").click()
        waitForStart("The report went to \"")

        tap("Open files")
        waitFor(By.pkg(DOCUMENTS).textStartsWith("system-dialogs-report"), "the saved file in the picker").click()
        waitFor(Pattern.compile("The person picked \"system-dialogs-report.*\" with [1-9][0-9]* bytes\\."))
    }
}
