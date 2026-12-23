package com.haylen.plugins.cardisplay

import android.app.Application
import android.car.Car
import android.car.drivingstate.CarUxRestrictions
import android.car.drivingstate.CarUxRestrictionsManager
import android.content.pm.PackageManager

// The driving state of a car that runs Android Automotive OS, which its restrictions of the user experience tell: the car asks the apps to stay simple while it drives, so a game or a video that plays only while parked follows them. Android Auto and phones tell nothing, so the state stays `unknown` there.
class CarDisplayDriving(private val application: Application) {
    private var car: Car? = null
    private var manager: CarUxRestrictionsManager? = null

    fun start() {
        if (!application.packageManager.hasSystemFeature(PackageManager.FEATURE_AUTOMOTIVE)) {
            return
        }

        val connected = Car.createCar(application)
        val restrictions = connected.getCarManager(Car.CAR_UX_RESTRICTION_SERVICE) as CarUxRestrictionsManager
        car = connected
        manager = restrictions
        restrictions.registerListener { apply(it) }
        apply(restrictions.currentCarUxRestrictions)
    }

    // The listener of the restrictions runs on the main thread of the app.
    private fun apply(restrictions: CarUxRestrictions) {
        CarDisplayInterface.setDrivingState(if (restrictions.isRequiresDistractionOptimization) "moving" else "parked")
    }
}
