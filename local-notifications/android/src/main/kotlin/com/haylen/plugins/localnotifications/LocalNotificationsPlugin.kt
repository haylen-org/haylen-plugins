package com.haylen.plugins.localnotifications

import android.content.Intent
import android.os.Bundle
import androidx.appcompat.app.AppCompatActivity
import com.haylen.plugins.systempermissions.Permissions
import dev.haylen.plugin.HaylenEmitOptions
import dev.haylen.plugin.HaylenPlugin
import dev.haylen.plugin.HaylenPluginContext
import org.json.JSONArray
import org.json.JSONObject

// Native part of the Local Notifications plugin on Android. The `haylen` library creates it from the `meta-data` of its manifest and starts it when the app process starts, also when the alarm of a notification or the start of the device starts the process. Each notification waits for an alarm of `AlarmManager`, which `NotificationsReceiver` answers by posting it, and its tap starts the activity of links that the `haylen-links` library declares, through `context.linkIntent()`, which hands it to the running app or starts the app with it.
class LocalNotificationsPlugin : HaylenPlugin() {
    private lateinit var context: HaylenPluginContext

    override fun start(context: HaylenPluginContext) {
        this.context = context
        NotificationsPoster.plugin = context
        val application = context.application()
        val config = context.parameters()
        NotificationsPoster.createChannels(application, config.getString("channelName"), config.getString("silentChannelName"))

        // A force stop of the app or an update drops its alarms, so every start of the process sets the alarms of the notifications that wait again.
        NotificationsAlarms.scheduleAll(application)

        Permissions.add(context, NotificationsPermission())
        addScheduleHandlers()
        addListsHandlers()
        addCancelsHandlers()
    }

    private fun addScheduleHandlers() {
        context.addHandler("schedule") { params, reply ->
            val notification = NotificationsStore.Entry.fromParams(params as JSONObject)
            Permissions.require(context, "notifications", reply) {
                val application = context.application()
                NotificationsStore.put(application, notification)
                NotificationsAlarms.schedule(application, notification)
                reply.success(JSONObject().put("id", notification.id).put("date", notification.date))
            }
        }
    }

    private fun addListsHandlers() {
        context.addHandler("pending") { _, reply ->
            val entries = JSONArray()
            for (notification in NotificationsStore.all(context.application())) {
                entries.put(notification.describe())
            }
            reply.success(entries)
        }

        context.addHandler("delivered") { _, reply ->
            reply.success(NotificationsPoster.delivered(context.application()))
        }
    }

    private fun addCancelsHandlers() {
        context.addHandler("cancel") { params, reply ->
            NotificationsAlarms.cancel(context.application(), (params as JSONObject).getString("id"))
            reply.success(JSONObject())
        }

        context.addHandler("cancelAll") { _, reply ->
            val application = context.application()
            for (notification in NotificationsStore.all(application)) {
                NotificationsAlarms.cancel(application, notification.id)
            }
            NotificationsPoster.cancelAll(application)
            reply.success(JSONObject())
        }
    }

    // The tap that launched the app comes with the intent of the first activity, and a tap while the app runs comes as a new intent. An activity that Android restores after it ended the process gets the intent again with a saved state, so it was already sent.
    override fun onActivityCreated(activity: AppCompatActivity, savedInstanceState: Bundle?) {
        if (savedInstanceState == null) {
            sendOpened(activity.intent)
        }
    }

    override fun onNewIntent(intent: Intent) {
        sendOpened(intent)
    }

    // The tap on a notification of the plugin reaches the app as `opened`, retained, so the tap that launched the app waits for the first listener.
    private fun sendOpened(intent: Intent?) {
        if (intent?.action != NotificationsPoster.ACTION_OPEN) {
            return
        }
        val id = intent.getStringExtra(NotificationsPoster.EXTRA_ID) ?: return
        val data = NotificationsStore.Entry.readData(intent.getStringExtra(NotificationsPoster.EXTRA_DATA))
        val payload = JSONObject().put("id", id).put("data", data)
        context.emit("opened", payload, HaylenEmitOptions.RETAIN)
    }
}
