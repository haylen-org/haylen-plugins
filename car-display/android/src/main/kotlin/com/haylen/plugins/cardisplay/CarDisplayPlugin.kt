package com.haylen.plugins.cardisplay

import androidx.car.app.connection.CarConnection
import dev.haylen.plugin.HaylenHandlerOptions
import dev.haylen.plugin.HaylenPlugin
import dev.haylen.plugin.HaylenPluginContext
import dev.haylen.plugin.HaylenReply
import org.json.JSONException
import org.json.JSONObject

// The native part of the plugin on Android, where the car display is the session of the Car App Library on Android Auto and Android Automotive OS. The interface keeps what the app hands over for the process, so a session that starts later shows it at once. A description decodes its images on a thread of the background and changes the car display on the main thread.
class CarDisplayPlugin : HaylenPlugin() {
    private var driving: CarDisplayDriving? = null

    override fun start(context: HaylenPluginContext) {
        plugin = context
        val application = context.application()
        CarConnection(application).type.observeForever { CarDisplayInterface.setConnection(connection(it)) }
        driving = CarDisplayDriving(application).also { it.start() }

        val car = CarDisplayInterface
        context.addHandler("attach") { _, reply -> reply.success(car.report()) }
        addTemplateHandler(context, "setRoot") { template, _ -> car.setRoot(template) }
        addTemplateHandler(context, "push") { template, params -> car.push(template, params.optInt("depth", DEPTH)) }
        addTemplateHandler(context, "update") { template, _ -> car.update(template) }
        addTemplateHandler(context, "present") { template, _ -> car.show(template) }
        context.addHandler("pop") { _, reply -> answer(reply) { car.pop() } }
        context.addHandler("popToRoot") { _, reply -> answer(reply) { car.popToRoot() } }
        context.addHandler("dismiss") { _, reply -> answer(reply) { car.dismiss() } }
    }

    // Reads the template of a call on the background thread, then hands it to the interface on the main thread.
    private fun addTemplateHandler(context: HaylenPluginContext, method: String, change: (CarDisplayTemplate, JSONObject) -> Unit) {
        context.addHandler(method, HaylenHandlerOptions.BACKGROUND) { params, reply ->
            val payload = params as JSONObject
            val template = try {
                CarDisplayTemplate.read(payload.getJSONObject("template"))
            } catch (error: IllegalArgumentException) {
                reply.failure(error.message, "invalidParams", null)
                return@addHandler
            } catch (error: JSONException) {
                reply.failure("The template of \"$method\" lacks a field of the Lua API of the plugin \"car-display\" or holds one of another type.", "invalidParams", null)
                return@addHandler
            }
            context.runOnMainThread { answer(reply) { change(template, payload) } }
        }
    }

    // Runs a change of the car display on the main thread and answers whether a car shows the app now, or fails the call with the reason.
    private fun answer(reply: HaylenReply, change: () -> Unit) {
        try {
            change()
        } catch (error: CarDisplayFailure) {
            reply.failure(error.message, error.code, null)
            return
        }

        reply.success(JSONObject().put("connection", CarDisplayInterface.connection))
    }

    private fun connection(type: Int): String = when (type) {
        CarConnection.CONNECTION_TYPE_NATIVE -> "native"
        CarConnection.CONNECTION_TYPE_PROJECTION -> "projection"
        else -> "none"
    }

    companion object {
        // The templates that the car shows at most at once, which the module sends with every push.
        const val DEPTH = 5

        // The context of the plugin, through which the session holds the engine, the surface adds the car display and the interface sends the events of the car.
        @Volatile var plugin: HaylenPluginContext? = null
    }
}
