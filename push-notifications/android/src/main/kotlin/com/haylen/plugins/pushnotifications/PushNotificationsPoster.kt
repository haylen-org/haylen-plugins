package com.haylen.plugins.pushnotifications

import android.app.PendingIntent
import android.content.Intent
import android.net.Uri
import android.util.Log
import androidx.core.app.NotificationChannelCompat
import androidx.core.app.NotificationCompat
import androidx.core.app.NotificationManagerCompat
import dev.haylen.plugin.HaylenPluginContext
import org.json.JSONObject
import java.util.concurrent.atomic.AtomicInteger

// Shows the notifications of the messages that arrive while the app is in front, which Cloud Messaging leaves to the app, in the channel that the notifications of the background share.
class PushNotificationsPoster(private val context: HaylenPluginContext) {
    companion object {
        const val ACTION_OPEN = "com.haylen.plugins.pushnotifications.OPEN"
        const val EXTRA_MESSAGE = "com.haylen.plugins.pushnotifications.MESSAGE"

        private const val CHANNEL = "push-notifications"
        private const val TAG = "push-notifications"
    }

    private val posted = AtomicInteger()

    fun createChannel(name: String) {
        val channel = NotificationChannelCompat.Builder(CHANNEL, NotificationManagerCompat.IMPORTANCE_HIGH).setName(name).build()
        NotificationManagerCompat.from(context.application()).createNotificationChannel(channel)
    }

    // The tap starts the activity of links with the message, whose data names the notification, so the taps of two notifications never share an intent.
    fun post(message: JSONObject) {
        val application = context.application()
        val manager = NotificationManagerCompat.from(application)
        if (!manager.areNotificationsEnabled()) {
            return
        }

        val id = posted.incrementAndGet()
        val open = context.linkIntent()
        open.action = ACTION_OPEN
        open.data = Uri.fromParts("push-notification", id.toString(), null)
        open.putExtra(EXTRA_MESSAGE, message.toString())
        open.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK)
        val tap = PendingIntent.getActivity(application, 0, open, PendingIntent.FLAG_IMMUTABLE or PendingIntent.FLAG_UPDATE_CURRENT)

        val body = message.optString("body")
        val builder = NotificationCompat.Builder(application, CHANNEL)
        builder.setSmallIcon(R.drawable.push_notifications_icon)
        builder.setContentTitle(message.optString("title"))
        builder.setContentText(body)
        builder.setStyle(NotificationCompat.BigTextStyle().bigText(body))
        builder.setContentIntent(tap)
        builder.setAutoCancel(true)

        // A permission that the person takes back between the check and the post drops the notification, which the log tells.
        try {
            manager.notify(TAG, id, builder.build())
        } catch (denied: SecurityException) {
            Log.w(TAG, "The notification of a message was dropped, because the app lacks the permission \"android.permission.POST_NOTIFICATIONS\".", denied)
        }
    }
}
