package com.haylen.plugins.carapp

import android.content.Intent
import android.content.res.Configuration
import androidx.car.app.AppManager
import androidx.car.app.Screen
import androidx.car.app.Session
import androidx.car.app.constraints.ConstraintManager
import androidx.lifecycle.DefaultLifecycleObserver
import androidx.lifecycle.LifecycleOwner
import dev.haylen.plugin.HaylenEngineHold

// A session of the car display, which holds the engine while it lasts, so the app runs and shows its templates in the car also while the phone shows another app, its screen is off or no activity of the app runs. The surface of the car display, which the map templates show, becomes a display of the engine.
class CarAppSession : Session() {
    private var hold: HaylenEngineHold? = null
    private val surface = CarAppSurface(lifecycle, CarAppSurface.MAIN, CarAppSurface.MAIN_TITLE)

    init {
        lifecycle.addObserver(object : DefaultLifecycleObserver {
            override fun onCreate(owner: LifecycleOwner) {
                val context = CarAppPlugin.plugin ?: throw IllegalStateException("The plugin \"car-app\" did not load, so the car display has no app to show.")
                hold = context.holdEngine(REASON)
                surface.attach(carContext)
                carContext.getCarService(AppManager::class.java).setSurfaceCallback(surface)
                CarAppInterface.connect(this@CarAppSession, limits())
            }

            override fun onDestroy(owner: LifecycleOwner) {
                CarAppInterface.disconnect(this@CarAppSession)
                surface.remove()
                hold?.release()
                hold = null
            }
        })
    }

    override fun onCreateScreen(intent: Intent): Screen = CarAppInterface.rootScreen(carContext)

    // The night of the car changes the appearance of the display.
    override fun onCarConfigurationChanged(newConfiguration: Configuration) {
        surface.updateAppearance()
    }

    // The items that the car shows at most in a list and in a grid, which it lowers while it drives.
    private fun limits(): Map<String, Int> {
        val constraints = carContext.getCarService(ConstraintManager::class.java)
        return mapOf(
            "listItems" to constraints.getContentLimit(ConstraintManager.CONTENT_LIMIT_TYPE_LIST),
            "gridItems" to constraints.getContentLimit(ConstraintManager.CONTENT_LIMIT_TYPE_GRID),
        )
    }

    companion object {
        // The reason of the hold, which the app reads with `haylen.launchReason()` when the car started it.
        const val REASON = "car"
    }
}
