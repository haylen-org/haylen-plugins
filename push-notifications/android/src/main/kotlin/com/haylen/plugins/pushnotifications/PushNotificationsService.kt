package com.haylen.plugins.pushnotifications

import android.util.Log
import com.google.firebase.messaging.FirebaseMessagingService
import com.google.firebase.messaging.RemoteMessage

// Receives the messages and the installation IDs of Cloud Messaging on a thread of its own and hands them to the plugin, which the runtime starts with the process.
class PushNotificationsService : FirebaseMessagingService() {
    override fun onMessageReceived(message: RemoteMessage) {
        val plugin = PushNotificationsPlugin.instance
        if (plugin == null) {
            Log.w("push-notifications", "A message was dropped, because the app had ended.")
            return
        }
        plugin.receive(message)
    }

    override fun onRegistered(installationId: String) {
        PushNotificationsPlugin.instance?.renew(installationId)
    }
}
