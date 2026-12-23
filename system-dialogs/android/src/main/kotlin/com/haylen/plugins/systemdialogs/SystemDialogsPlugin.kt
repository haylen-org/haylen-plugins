package com.haylen.plugins.systemdialogs

import android.os.Bundle
import androidx.appcompat.app.AppCompatActivity
import dev.haylen.plugin.HaylenPlugin
import dev.haylen.plugin.HaylenPluginContext
import org.json.JSONObject

// Native part of the System Dialogs plugin on Android. The `haylen` library creates it from the `meta-data` of its manifest, and loads it when the app process starts. A message is an `AlertDialog` of AppCompat over the activity. The pickers are the document picker and the document creator of the Storage Access Framework and the photo picker of the system, whose launchers the plugin registers under stable keys when each activity is created.
class SystemDialogsPlugin : HaylenPlugin() {
    private val messages = DialogsMessages()
    private lateinit var pickers: DialogsPickers

    override fun start(context: HaylenPluginContext) {
        val copies = DialogsCopies(context.application())
        copies.clear()
        pickers = DialogsPickers(context, copies)

        context.addHandler("message") { params, reply -> messages.show(context.activity(), params as JSONObject, reply) }
        context.addHandler("openFiles") { params, reply -> pickers.openFiles(params as JSONObject, reply) }
        context.addHandler("saveFile") { params, reply -> pickers.saveFile(params as JSONObject, reply) }
        context.addHandler("openFolder") { _, reply -> pickers.openFolder(reply) }
        context.addHandler("openPhotos") { params, reply -> pickers.openPhotos(params as JSONObject, reply) }
    }

    override fun onActivityCreated(activity: AppCompatActivity, savedInstanceState: Bundle?) {
        pickers.register(activity)
    }

    // The messages of an activity that goes away close with it, since the app that showed them stopped.
    override fun onActivityDestroyed(activity: AppCompatActivity) {
        messages.dismissAll()
    }
}
