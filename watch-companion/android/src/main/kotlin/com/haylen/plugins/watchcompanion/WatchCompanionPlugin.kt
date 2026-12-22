package com.haylen.plugins.watchcompanion

import com.google.android.gms.wearable.CapabilityClient
import com.google.android.gms.wearable.Wearable
import dev.haylen.plugin.HaylenEmitOptions
import dev.haylen.plugin.HaylenHandlerOptions
import dev.haylen.plugin.HaylenPlugin
import dev.haylen.plugin.HaylenPluginContext
import org.json.JSONObject
import java.util.concurrent.Executors
import java.util.concurrent.ScheduledExecutorService

// The native part of the plugin on Android phones, which talks to the Wear OS app of the plugin through the Data Layer of Google Play services. The screens, their images and the summary are data items, which the Data Layer keeps on the watch and syncs once the watch is in reach, and an action of the watch reaches the listener service of the plugin, which holds the engine and hands it to Lua.
class WatchCompanionPlugin : HaylenPlugin() {
    private var workers: ScheduledExecutorService? = null
    private var capabilityListener: CapabilityClient.OnCapabilityChangedListener? = null

    override fun start(context: HaylenPluginContext) {
        val application = context.application()
        val pool = Executors.newSingleThreadScheduledExecutor()
        val phone = WatchCompanionLink(application)
        workers = pool
        actions = WatchCompanionActions(context, pool)

        context.addHandler("state", HaylenHandlerOptions.BACKGROUND) { _, reply -> reply.success(phone.state()) }
        context.addHandler("setScreens", HaylenHandlerOptions.BACKGROUND) { params, reply ->
            phone.setScreens(params as JSONObject)
            reply.success(true)
        }
        context.addHandler("setSummary", HaylenHandlerOptions.BACKGROUND) { params, reply ->
            phone.setSummary(params as JSONObject)
            reply.success(true)
        }
        context.addHandler("reply") { params, reply ->
            val payload = params as JSONObject
            val text = if (payload.isNull("text")) null else payload.getString("text")
            val id = payload.getString("id")
            if (actions?.answer(id, text) == true) {
                reply.success(true)
            } else {
                reply.failure("The action \"$id\" of the watch waits for no answer, since its ${WatchCompanionActions.REPLY_SECONDS} seconds passed or it was answered already.", "expired", null)
            }
        }

        // Tells the app whenever the Wear OS app installs, leaves or comes in or out of reach.
        val listener = CapabilityClient.OnCapabilityChangedListener {
            pool.execute { context.emit("stateChanged", phone.state(), HaylenEmitOptions.RETAIN) }
        }
        capabilityListener = listener
        Wearable.getCapabilityClient(application).addListener(listener, WATCH_CAPABILITY)
    }

    override fun stop(context: HaylenPluginContext) {
        capabilityListener?.let { Wearable.getCapabilityClient(context.application()).removeListener(it) }
        capabilityListener = null
        actions?.close()
        actions = null
        workers?.shutdownNow()
        workers = null
    }

    companion object {
        // The paths of the Data Layer, which the Wear OS app of the plugin uses too.
        const val SCREENS_PATH = "/watch-companion/screens"
        const val SUMMARY_PATH = "/watch-companion/summary"
        const val ACTION_PATH = "/watch-companion/action"
        const val ACTIONS_PATH = "/watch-companion/actions/"

        // The capability that the Wear OS app of the plugin declares, through which the phone finds the watches that hold it.
        const val WATCH_CAPABILITY = "watch_companion_watch"

        // The actions of the watch of the process, through which the listener service holds the engine and hands an action to Lua, which a process without a started plugin lacks.
        @Volatile var actions: WatchCompanionActions? = null
    }
}
