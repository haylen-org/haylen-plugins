package com.haylen.plugins.pushnotifications

import android.content.Intent
import android.os.Bundle
import androidx.appcompat.app.AppCompatActivity
import com.google.firebase.FirebaseApp
import com.google.firebase.installations.FirebaseInstallations
import com.google.firebase.messaging.FirebaseMessaging
import com.google.firebase.messaging.RemoteMessage
import dev.haylen.plugin.HaylenEmitOptions
import dev.haylen.plugin.HaylenFailure
import dev.haylen.plugin.HaylenPlugin
import dev.haylen.plugin.HaylenPluginContext
import dev.haylen.plugin.HaylenReply
import org.json.JSONObject

// Native part of the Push Notifications plugin on Android, built on Firebase Cloud Messaging, the push service of devices with Google Play. The server of the app addresses the device by its Firebase installation ID. The registration that Cloud Messaging makes on its own is off until the app subscribes, and Cloud Messaging keeps that choice for the next starts. It shows the notifications of the background itself, whose tap starts the app with the message in the extras, while the plugin shows those of an app in front.
class PushNotificationsPlugin : HaylenPlugin() {
    companion object {
        @Volatile var instance: PushNotificationsPlugin? = null

        // What Cloud Messaging puts into the intent of a tap beside the data of the message.
        private const val MESSAGE_ID = "google.message_id"
        private val RESERVED_PREFIXES = listOf("google.", "gcm.")
        private val RESERVED_KEYS = setOf("from", "collapse_key")

        // The name of the background task of a silent message, and the seconds that Cloud Messaging gives the app for one.
        private const val TASK = "push-notifications.received"
        private const val TASK_SECONDS = 20.0
    }

    private lateinit var context: HaylenPluginContext
    private lateinit var poster: PushNotificationsPoster

    // The activities that show, which tell the service on its own thread whether the app is in front.
    @Volatile private var started = 0

    // The installation ID that the app heard last.
    @Volatile private var announced: String? = null

    override fun start(context: HaylenPluginContext) {
        this.context = context
        poster = PushNotificationsPoster(context)
        poster.createChannel(context.parameters().getString("channelName"))
        instance = this

        context.addHandler("subscribe") { _, reply -> subscribe(reply) }
        context.addHandler("unsubscribe") { _, reply -> unsubscribe(reply) }

        if (isConfigured() && FirebaseMessaging.getInstance().isAutoInitEnabled) {
            FirebaseInstallations.getInstance().id.addOnSuccessListener { announce(it) }
        }
    }

    override fun stop(context: HaylenPluginContext) {
        instance = null
    }

    override fun onActivityStarted(activity: AppCompatActivity) {
        started += 1
    }

    override fun onActivityStopped(activity: AppCompatActivity) {
        started -= 1
    }

    // An activity that Android restores after it ended the process gets the intent again with a saved state, and one that the person opens from the recent apps gets it again with a flag, so its tap was already sent.
    override fun onActivityCreated(activity: AppCompatActivity, savedInstanceState: Bundle?) {
        val fromRecents = activity.intent.flags and Intent.FLAG_ACTIVITY_LAUNCHED_FROM_HISTORY != 0
        if (savedInstanceState == null && !fromRecents) {
            open(activity.intent)
        }
    }

    override fun onNewIntent(intent: Intent) {
        open(intent)
    }

    private fun isConfigured(): Boolean {
        return FirebaseApp.getApps(context.application()).any { it.name == FirebaseApp.DEFAULT_APP_NAME }
    }

    private fun messaging(): FirebaseMessaging {
        if (!isConfigured()) {
            throw HaylenFailure("Firebase Cloud Messaging has no project. Give the parameter \"servicesJson\" of the plugin \"push-notifications\" the google-services.json of the Android app of the Firebase project.", "notConfigured", null)
        }
        return FirebaseMessaging.getInstance()
    }

    private fun subscribe(reply: HaylenReply) {
        val messaging = messaging()
        messaging.register().onSuccessTask { FirebaseInstallations.getInstance().id }.addOnCompleteListener { completed ->
            if (!completed.isSuccessful) {
                reply.failure("Firebase Cloud Messaging gave the device no address: " + (completed.exception?.message ?: "no reason"), "unavailable", null)
                return@addOnCompleteListener
            }
            messaging.isAutoInitEnabled = true
            reply.success(describe(completed.result))
            announce(completed.result)
        }
    }

    // Without the registration of its own, Cloud Messaging would register the device again at the next start.
    private fun unsubscribe(reply: HaylenReply) {
        val messaging = messaging()
        messaging.isAutoInitEnabled = false
        messaging.unregister().addOnCompleteListener { completed ->
            if (!completed.isSuccessful) {
                reply.failure("Firebase Cloud Messaging did not end the subscription: " + (completed.exception?.message ?: "no reason"), "unavailable", null)
                return@addOnCompleteListener
            }
            announced = null
            reply.success(JSONObject())
        }
    }

    private fun describe(installationId: String): JSONObject {
        return JSONObject().put("service", "fcm").put("token", installationId)
    }

    private fun announce(installationId: String) {
        announced = installationId
        context.emit("subscribed", describe(installationId), HaylenEmitOptions.RETAIN)
    }

    // Cloud Messaging reports the installation ID after every registration, so only another one is news.
    fun renew(installationId: String) {
        if (installationId != announced && FirebaseMessaging.getInstance().isAutoInitEnabled) {
            announce(installationId)
        }
    }

    // A message with a notification reaches the service only while the app is in front, and one with data alone also in the background.
    fun receive(message: RemoteMessage) {
        val notification = message.notification
        val received = JSONObject().put("data", JSONObject(message.data as Map<*, *>)).put("silent", notification == null)
        notification?.title?.let { received.put("title", it) }
        notification?.body?.let { received.put("body", it) }
        context.emit("received", received, HaylenEmitOptions.RETAIN)

        if (notification != null && context.parameters().getBoolean("showInForeground")) {
            poster.post(received)
        }
        if (notification == null && started == 0 && context.parameters().getBoolean("backgroundTask")) {
            context.startBackgroundTask(TASK, TASK_SECONDS) {}
        }
    }

    // The tap on a notification of the plugin carries the message as it was, and one of Cloud Messaging carries its data alone.
    private fun open(intent: Intent?) {
        val message = if (intent?.action == PushNotificationsPoster.ACTION_OPEN) {
            JSONObject(intent.getStringExtra(PushNotificationsPoster.EXTRA_MESSAGE) ?: return)
        } else {
            readTap(intent?.extras ?: return) ?: return
        }
        context.emit("opened", message, HaylenEmitOptions.RETAIN)
    }

    private fun readTap(extras: Bundle): JSONObject? {
        if (!extras.containsKey(MESSAGE_ID)) {
            return null
        }

        val data = JSONObject()
        for (key in extras.keySet()) {
            if (key !in RESERVED_KEYS && RESERVED_PREFIXES.none { key.startsWith(it) }) {
                data.put(key, extras.getString(key))
            }
        }
        return JSONObject().put("data", data).put("silent", false)
    }
}
