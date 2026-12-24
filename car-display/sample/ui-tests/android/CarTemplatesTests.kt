package com.haylen.app.uitests

import android.content.Intent
import android.content.pm.PackageManager
import android.graphics.Bitmap
import android.graphics.Color
import android.graphics.Rect
import androidx.test.uiautomator.By
import androidx.test.uiautomator.Direction
import androidx.test.uiautomator.UiObject2
import org.junit.After
import org.junit.Assert.assertTrue
import org.junit.Assume.assumeTrue
import org.junit.Before
import org.junit.Test
import kotlin.math.abs

// The car display of Android Automotive OS shows the sample in the category that the build profile gives it: the map that the app draws on the surface of the car, where the category has one, and every template that the category allows, each opened from the list of the templates. The host of the car draws the templates in its own process, so the test finds them by their texts. The car runs at night, whose map has the dark ground that the app draws, with the red places over it.
class CarTemplatesTests : HaylenUiTestCase() {
    companion object {
        const val CAR_ACTIVITY = "androidx.car.app.activity.CarAppActivity"
        const val CAR_SERVICE = "androidx.car.app.CarAppService"
        const val CATEGORY = "androidx.car.app.category."
        const val GROUND = 0x141B3A
        const val PLACE = 0xE4572E
        // How far a pixel may stray from a color of the map, and the share of the map that its ground covers at least.
        const val TOLERANCE = 40
        const val GROUND_SHARE = 0.2
        // How far one scroll moves a list of the car, how often the test scrolls at most, and how often it goes back at most, since the first press may only close the keyboard.
        const val SCROLL_SHARE = 0.6f
        const val SCROLLS = 6
        const val BACKS = 3
        const val BACK_WAIT = 3_000L
    }

    override val startsApp = false

    @Before
    fun openTheCar() {
        val automotive = instrumentation.context.packageManager.hasSystemFeature(PackageManager.FEATURE_AUTOMOTIVE)
        assumeTrue("Only Android Automotive OS shows the car display of the Car App Library without the Android Auto app of Google Play.", automotive)

        device.executeShellCommand("cmd uimode night yes")
        launchApp(emptyList())
        device.executeShellCommand("am start -n $identifier/$CAR_ACTIVITY")
    }

    @After
    fun dayAgain() {
        device.executeShellCommand("cmd uimode night no")
    }

    @Test
    fun theAppDrawsTheMapOfTheCar() {
        assumeTrue("The category of internet of things shows no map.", !has("IOT"))
        val map = waitFor(By.clazz("android.view.SurfaceView").pkg(identifier), "the map of the car display")
        waitFor("Alert")
        val area = map.visibleBounds
        waitUntil("The map of the car does not show the ground and the places that the app draws.") {
            val picture = capture(area)
            share(picture, GROUND) >= GROUND_SHARE && share(picture, PLACE) > 0
        }
        saveScreenshot("car-map")
    }

    @Test
    fun theCarShowsEveryTemplateOfTheCategory() {
        openTemplates()
        show("Information", "Open all day")
        show("Search", "Harbor")
        show("Grid", "Places in a grid")
        if (has("POI")) {
            show("Points of interest", "Places near you")
        }

        find("Action sheet").click()
        waitFor("Send the place").click()
        waitFor("Templates")

        find("Tabs").click()
        waitFor("Saved").click()
        waitFor("Lighthouse")
        saveScreenshot("car-tabs")
        tap("Home")
        tap("Back to the start")

        tap("Alert")
        waitFor("You arrive in 5 minutes")
        saveScreenshot("car-alert")
        tap("OK")
        waitFor("Alert")
    }

    // A pick in the grid goes back to the list, and the action of a place goes back to the first template.
    @Test
    fun theAppGoesBackByItself() {
        openTemplates()
        find("Grid").click()
        waitFor("Lighthouse").click()
        waitFor("Templates")
        find("Information").click()
        waitFor("Go").click()
        waitFor(if (has("NAVIGATION")) "Places" else "Templates")
        waitUntil("The place still shows after its action.") { element("Open all day") == null }
    }

    // A navigation app opens the list of the templates from its map, and the other categories start with it.
    private fun openTemplates() {
        if (has("NAVIGATION")) {
            tap("Templates")
        }
        waitFor("Information")
    }

    // Opens the example of a template from the list, which shows its content, and goes back to the list.
    private fun show(template: String, content: String) {
        find(template).click()
        waitFor(content)
        saveScreenshot("car-${template.lowercase().replace(' ', '-')}")

        var backs = 0
        while (element("Templates") == null && backs < BACKS) {
            device.pressBack()
            ++backs
            poll(BACK_WAIT) { element("Templates") != null }
        }
        waitFor("Templates")
    }

    // The item of the list, which scrolls from its start until it shows.
    private fun find(label: String): UiObject2 {
        scroll(Direction.UP, label)
        scroll(Direction.DOWN, label)
        return waitFor(label)
    }

    private fun scroll(direction: Direction, label: String) {
        var scrolls = 0
        while (element(label) == null && scrolls < SCROLLS) {
            val list = device.findObject(By.scrollable(true)) ?: return
            list.scroll(direction, SCROLL_SHARE)
            ++scrolls
        }
    }

    // Whether the app declares the category in its car app service.
    private fun has(category: String): Boolean {
        val intent = Intent(CAR_SERVICE).addCategory(CATEGORY + category).setPackage(identifier)
        return instrumentation.context.packageManager.queryIntentServices(intent, 0).isNotEmpty()
    }

    private fun capture(area: Rect): Bitmap {
        val screen = instrumentation.uiAutomation.takeScreenshot() ?: error("The system took no screenshot.")
        return Bitmap.createBitmap(screen, area.left, area.top, area.width(), area.height())
    }

    // The share of the pixels of the picture that show the color.
    private fun share(picture: Bitmap, color: Int): Double {
        var count = 0
        for (y in 0 until picture.height) {
            for (x in 0 until picture.width) {
                val pixel = picture.getPixel(x, y)
                val distance = abs(Color.red(pixel) - Color.red(color)) + abs(Color.green(pixel) - Color.green(color)) + abs(Color.blue(pixel) - Color.blue(color))
                if (distance < TOLERANCE) {
                    ++count
                }
            }
        }
        return count.toDouble() / (picture.width * picture.height)
    }
}
