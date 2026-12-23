package com.haylen.plugins.cardisplay

import android.content.Intent
import android.content.res.Configuration
import androidx.car.app.AppManager
import androidx.car.app.Screen
import androidx.car.app.Session
import androidx.lifecycle.DefaultLifecycleObserver
import androidx.lifecycle.LifecycleOwner
import dev.haylen.plugin.HaylenEngineHold

// A session of the instrument cluster of a navigation app, which shows only the map that the app draws on the display `car-display.cluster`, as the quality guidelines of Android for Cars ask, and takes no input. It holds the engine while it lasts, since the car may show the cluster while no session of the car display runs.
class CarDisplayClusterSession : Session() {
    private var hold: HaylenEngineHold? = null
    private val surface = CarDisplaySurface(lifecycle, CarDisplaySurface.CLUSTER, CarDisplaySurface.CLUSTER_TITLE)

    init {
        lifecycle.addObserver(object : DefaultLifecycleObserver {
            override fun onCreate(owner: LifecycleOwner) {
                val context = CarDisplayPlugin.plugin ?: throw IllegalStateException("The plugin \"car-display\" did not load, so the instrument cluster has no app to show.")
                hold = context.holdEngine(CarDisplaySession.REASON)
                surface.attach(carContext)
                carContext.getCarService(AppManager::class.java).setSurfaceCallback(surface)
            }

            override fun onDestroy(owner: LifecycleOwner) {
                surface.remove()
                hold?.release()
                hold = null
            }
        })
    }

    override fun onCreateScreen(intent: Intent): Screen = CarDisplayClusterScreen(carContext)

    // The night of the car changes the appearance of the display.
    override fun onCarConfigurationChanged(newConfiguration: Configuration) {
        surface.updateAppearance()
    }
}
