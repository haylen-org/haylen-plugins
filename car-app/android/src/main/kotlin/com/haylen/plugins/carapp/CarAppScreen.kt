package com.haylen.plugins.carapp

import androidx.car.app.CarContext
import androidx.car.app.Screen
import androidx.car.app.model.MessageTemplate
import androidx.car.app.model.Template
import androidx.activity.OnBackPressedCallback

// One screen of the car display, which shows one template that the app describes, or a loading message while the app shows nothing yet. The back button of the car and of the header reaches the interface, which takes the screen and its template away.
class CarAppScreen(carContext: CarContext, template: CarAppTemplate?) : Screen(carContext) {
    var template: CarAppTemplate? = template
        set(value) {
            field = value
            invalidate()
        }

    // The tab that a tabs template shows, which the driver picks.
    var activeTab: String? = template?.fields?.optString("selected")?.ifEmpty { null }

    init {
        carContext.onBackPressedDispatcher.addCallback(this, object : OnBackPressedCallback(true) {
            override fun handleOnBackPressed() {
                CarAppInterface.back(this@CarAppScreen)
            }
        })
    }

    override fun onGetTemplate(): Template {
        val shown = template ?: return MessageTemplate.Builder(WAITING).setLoading(true).build()
        return CarAppTemplates.build(this, shown)
    }

    companion object {
        const val WAITING = "Open the app"
    }
}
