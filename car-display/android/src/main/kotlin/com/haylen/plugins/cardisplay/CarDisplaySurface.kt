package com.haylen.plugins.cardisplay

import android.graphics.Rect
import androidx.car.app.CarContext
import androidx.car.app.SurfaceCallback
import androidx.car.app.SurfaceContainer
import androidx.lifecycle.DefaultLifecycleObserver
import androidx.lifecycle.Lifecycle
import androidx.lifecycle.LifecycleOwner
import dev.haylen.plugin.HaylenDisplay

// The surface that the Car App Library hands a session for the map of the navigation template and of the map template, which the plugin adds as a display of the engine, `car-display.android` for the car display and `car-display.cluster` for the instrument cluster, so the app draws its map there. The pans of the car reach the engine as the scroll of the display, its zoom as the event "zoom", and the part of the map that the car leaves free becomes the work area of the display. Everything runs on the main thread.
class CarDisplaySurface(private val session: Lifecycle, private val name: String, private val title: String) : SurfaceCallback {
    private var carContext: CarContext? = null
    private var display: HaylenDisplay? = null
    private var freeArea: Rect? = null

    // The display shows the app while the car shows the session, and not while the driver uses another app of the car.
    private val visibility = object : DefaultLifecycleObserver {
        override fun onStart(owner: LifecycleOwner) {
            display?.setForeground(true)
        }

        override fun onStop(owner: LifecycleOwner) {
            display?.setForeground(false)
        }
    }

    fun attach(context: CarContext) {
        carContext = context
        session.addObserver(visibility)
    }

    override fun onSurfaceAvailable(surfaceContainer: SurfaceContainer) {
        // A container without a surface gives the engine nothing to draw into, so the display waits for a container with one.
        val surface = surfaceContainer.surface ?: return
        val context = CarDisplayPlugin.plugin ?: throw IllegalStateException("The plugin \"car-display\" did not load, so the car display has no app to show.")
        removeDisplay()
        val density = surfaceContainer.dpi / DENSITY_DPI
        val added = context.addDisplay(name, title, surface, surfaceContainer.width, surfaceContainer.height, density)
        display = added
        freeArea?.let { added.setWorkArea(it) }
        added.setAppearance(appearance())
        added.setForeground(session.currentState.isAtLeast(Lifecycle.State.STARTED))
    }

    // An empty area is one that the car does not know yet, which leaves the whole surface free.
    override fun onVisibleAreaChanged(visibleArea: Rect) {
        if (visibleArea.isEmpty) {
            return
        }

        freeArea = Rect(visibleArea)
        display?.setWorkArea(visibleArea)
    }

    // The display goes before its surface, since `remove` returns once the engine let go of the surface.
    override fun onSurfaceDestroyed(surfaceContainer: SurfaceContainer) {
        removeDisplay()
    }

    // The car reports how far the content moved since the last report against the move of the finger, so the display hands the engine the move of the finger.
    override fun onScroll(distanceX: Float, distanceY: Float) {
        display?.postScroll(-distanceX, -distanceY, HaylenDisplay.ScrollPhase.NONE)
    }

    override fun onScale(focusX: Float, focusY: Float, scaleFactor: Float) {
        CarDisplayInterface.emit("zoom", mapOf("display" to "car-display.$name", "direction" to if (scaleFactor >= 1F) "in" else "out", "scale" to scaleFactor.toDouble(), "x" to focusX.toDouble(), "y" to focusY.toDouble()))
    }

    fun updateAppearance() {
        display?.setAppearance(appearance())
    }

    fun remove() {
        session.removeObserver(visibility)
        removeDisplay()
        carContext = null
    }

    private fun appearance(): HaylenDisplay.Appearance = if (carContext?.isDarkMode == true) HaylenDisplay.Appearance.DARK else HaylenDisplay.Appearance.LIGHT

    private fun removeDisplay() {
        display?.remove()
        display = null
    }

    companion object {
        // The displays that the app lists as `car-display.android` and `car-display.cluster`, with the titles that `display.list()` shows.
        const val MAIN = "android"
        const val MAIN_TITLE = "Car display"
        const val CLUSTER = "cluster"
        const val CLUSTER_TITLE = "Instrument cluster"

        // The density of a container whose dots per inch are those of a display of density 1.
        const val DENSITY_DPI = 160F
    }
}
