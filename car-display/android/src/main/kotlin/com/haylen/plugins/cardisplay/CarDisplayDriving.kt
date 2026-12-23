package com.haylen.plugins.cardisplay

import android.app.Application
import android.car.Car
import android.car.drivingstate.CarUxRestrictions
import android.car.drivingstate.CarUxRestrictionsManager
import android.content.Context
import android.content.pm.PackageManager
import android.hardware.display.DisplayManager
import android.os.Build
import android.view.Display
import android.view.WindowManager
import androidx.annotation.RequiresApi

// The driving state of a car that runs Android Automotive OS, which its restrictions of the user experience tell: the car asks the apps to stay simple while it drives, so a game or a video that plays only while parked follows them. Android Auto and phones tell nothing, so the state stays `unknown` there.
class CarDisplayDriving(private val application: Application) {
    private var car: Car? = null
    private var manager: CarUxRestrictionsManager? = null

    // The context of the display whose restrictions the listener hears, which lasts only while something holds it.
    private var windowContext: Context? = null

    fun start() {
        if (!application.packageManager.hasSystemFeature(PackageManager.FEATURE_AUTOMOTIVE)) {
            return
        }

        val connected = Car.createCar(application)
        val restrictions = connected.getCarManager(Car.CAR_UX_RESTRICTION_SERVICE) as CarUxRestrictionsManager
        car = connected
        manager = restrictions

        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.BAKLAVA && Build.VERSION.SDK_INT_FULL >= Build.VERSION_CODES_FULL.CINNAMON_BUN_2) {
            follow(restrictions)
        } else {
            followBeforeUiContexts(restrictions)
        }
    }

    @RequiresApi(Build.VERSION_CODES_FULL.CINNAMON_BUN_2)
    private fun follow(restrictions: CarUxRestrictionsManager) {
        val display = application.getSystemService(DisplayManager::class.java).getDisplay(Display.DEFAULT_DISPLAY)
        val context = application.createWindowContext(display, WindowManager.LayoutParams.TYPE_APPLICATION, null)
        windowContext = context
        restrictions.registerListenerForUiContext(context, application.mainExecutor) { apply(it) }
        restrictions.getCurrentCarUxRestrictions(context)?.let { apply(it) }
    }

    // Only cars before version 37.2 of the Android SDK reach the calls without a context, below the check of that version in `start`, which brings the ones that take a context.
    @Suppress("DEPRECATION")
    private fun followBeforeUiContexts(restrictions: CarUxRestrictionsManager) {
        restrictions.registerListener { apply(it) }
        restrictions.currentCarUxRestrictions?.let { apply(it) }
    }

    // The listener of the restrictions runs on the main thread of the app.
    private fun apply(restrictions: CarUxRestrictions) {
        CarDisplayInterface.setDrivingState(if (restrictions.isRequiresDistractionOptimization) "moving" else "parked")
    }
}
