package com.haylen.plugins.cardisplay

import androidx.car.app.CarContext
import androidx.car.app.Screen
import androidx.car.app.model.Action
import androidx.car.app.model.ActionStrip
import androidx.car.app.model.Template
import androidx.car.app.navigation.model.NavigationTemplate

// The one screen of the instrument cluster, a navigation template over the map of the app, since the cluster shows no other template. The template needs an action strip, which holds the icon of the app, while the cluster shows the map alone.
class CarDisplayClusterScreen(carContext: CarContext) : Screen(carContext) {
    override fun onGetTemplate(): Template {
        val strip = ActionStrip.Builder().addAction(Action.APP_ICON).build()
        return NavigationTemplate.Builder().setActionStrip(strip).build()
    }
}
