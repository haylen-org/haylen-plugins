package com.haylen.plugins.cardisplay

import androidx.car.app.CarContext
import androidx.car.app.Screen
import androidx.car.app.ScreenManager
import org.json.JSONObject

// What the app shows on the car display of Android Auto and Android Automotive OS: the stack of the templates that the app describes, the root first, and the template that shows over them, which outlive the session of the car, so a session that starts later shows them at once. It sends the state of the car to the app. Everything runs on the main thread.
object CarDisplayInterface {
    private val stack = mutableListOf<CarDisplayTemplate>()
    private var presented: CarDisplayTemplate? = null
    private val screens = mutableListOf<CarDisplayScreen>()
    private var presentedScreen: CarDisplayScreen? = null
    private var session: CarDisplaySession? = null
    private var limits: Map<String, Int> = emptyMap()

    var connection = "none"
        private set

    var drivingState = "unknown"
        private set

    fun report(): JSONObject {
        val report = JSONObject().put("connection", connection).put("drivingState", drivingState)
        report.put("limits", JSONObject(limits))
        return report
    }

    fun emit(event: String, payload: Map<String, Any>) {
        CarDisplayPlugin.plugin?.emit(event, JSONObject(payload))
    }

    fun setConnection(value: String) {
        if (value == connection) {
            return
        }

        connection = value
        emit("connectionChanged", mapOf("connection" to connection))
    }

    fun setDrivingState(value: String) {
        if (value == drivingState) {
            return
        }

        drivingState = value
        emit("drivingStateChanged", mapOf("drivingState" to drivingState))
    }

    fun connect(value: CarDisplaySession, carLimits: Map<String, Int>) {
        session = value
        limits = carLimits
        emit("limitsChanged", mapOf("limits" to JSONObject(limits)))
    }

    fun disconnect(value: CarDisplaySession) {
        if (session != value) {
            return
        }

        session = null
        screens.clear()
        presentedScreen = null
    }

    // The screens of the stack for a session that starts, the root first, of which the session shows the last and keeps the others under it.
    fun rootScreen(carContext: CarContext): Screen {
        screens.clear()
        screens.add(CarDisplayScreen(carContext, stack.firstOrNull()))
        stack.drop(1).forEach { screens.add(CarDisplayScreen(carContext, it)) }
        presentedScreen = presented?.let { CarDisplayScreen(carContext, it) }
        val shown = screens + listOfNotNull(presentedScreen)
        val manager = carContext.getCarService(ScreenManager::class.java)
        shown.dropLast(1).forEach { manager.push(it) }
        return shown.last()
    }

    fun setRoot(template: CarDisplayTemplate) {
        stack.clear()
        stack.add(template)
        presented = null
        val root = screens.firstOrNull() ?: return
        screens.retainAll(listOf(root))
        presentedScreen = null
        root.template = template
        root.screenManager.popToRoot()
    }

    fun push(template: CarDisplayTemplate, depth: Int) {
        if (stack.isEmpty()) {
            throw CarDisplayFailure.noRoot()
        }
        if (stack.size >= depth) {
            throw CarDisplayFailure.depth(stack.size)
        }

        stack.add(template)
        val top = screens.lastOrNull() ?: return
        val screen = CarDisplayScreen(top.carContext, template)
        screens.add(screen)
        top.screenManager.push(screen)
    }

    fun pop() {
        if (stack.size <= 1) {
            throw CarDisplayFailure.nothingToShow("The car shows the root template alone, which stays.")
        }

        stack.removeAt(stack.lastIndex)
        val screen = screens.removeLastOrNull() ?: return
        screen.screenManager.remove(screen)
    }

    fun popToRoot() {
        if (stack.isEmpty()) {
            throw CarDisplayFailure.noRoot()
        }

        stack.subList(1, stack.size).clear()
        val root = screens.firstOrNull() ?: return
        screens.retainAll(listOf(root))
        presentedScreen = null
        presented = null
        root.screenManager.popToRoot()
    }

    // Shows a template over every other, in place of the one that shows there.
    fun show(template: CarDisplayTemplate) {
        presented = template
        val current = presentedScreen
        if (current != null) {
            current.template = template
            return
        }

        val top = screens.lastOrNull() ?: return
        val screen = CarDisplayScreen(top.carContext, template)
        presentedScreen = screen
        top.screenManager.push(screen)
    }

    fun dismiss() {
        if (presented == null) {
            throw CarDisplayFailure.nothingToShow("The car shows no template over the others.")
        }

        takePresentedAway()
    }

    fun takePresentedAway() {
        presented = null
        val screen = presentedScreen ?: return
        presentedScreen = null
        screen.screenManager.remove(screen)
    }

    // Changes the template of the same id in place, in the stack, inside its tabs or over the others.
    fun update(template: CarDisplayTemplate) {
        val index = stack.indexOfFirst { it.id == template.id }
        if (index >= 0) {
            stack[index] = template
            screens.getOrNull(index)?.template = template
            return
        }
        if (presented?.id == template.id) {
            presented = template
            presentedScreen?.template = template
            return
        }

        val parent = stack.indexOfFirst { root -> root.tabs.any { it.id == template.id } }
        if (parent < 0) {
            throw CarDisplayFailure.unknownTemplate(template.id)
        }

        val changed = stack[parent].withTab(template)
        stack[parent] = changed
        screens.getOrNull(parent)?.template = changed
    }

    // The driver went back with the button of the car, which takes the screen on top and its template away, or leaves the app from the root as the car does.
    fun back(screen: CarDisplayScreen) {
        if (screen == presentedScreen) {
            val id = presented?.id ?: ""
            takePresentedAway()
            emit("popped", mapOf("template" to id))
            return
        }

        val index = screens.indexOf(screen)
        if (index == 0) {
            screen.carContext.finishCarApp()
            return
        }

        screens.removeAt(index)
        val template = stack.removeAt(index)
        screen.screenManager.remove(screen)
        emit("popped", mapOf("template" to template.id))
    }
}
