package com.haylen.plugins.externallinks

import android.content.Intent
import android.net.Uri
import dev.haylen.plugin.HaylenFailure
import dev.haylen.plugin.HaylenPlugin
import dev.haylen.plugin.HaylenPluginContext
import org.json.JSONObject

// Native part of the External Links plugin on Android. The `haylen` library creates it from the `meta-data` of its manifest, and loads it when the app process starts.
class ExternalLinksPlugin : HaylenPlugin() {
    override fun start(context: HaylenPluginContext) {
        // Answers `external-links.open` on the main thread with `true` once an activity took the view intent of the url, and fails with the code `unsupported` when none does.
        context.addHandler("open") { params, reply ->
            val url = (params as JSONObject).getString("url")
            val activity = context.activity() ?: throw HaylenFailure("The url opens only while the app has an activity.", "unsupported", null)
            try {
                activity.startActivity(Intent(Intent.ACTION_VIEW, Uri.parse(url)))
            } catch (refused: RuntimeException) {
                // No activity takes the url, or Android refuses it, such as a file url that would leave the app.
                throw HaylenFailure("No app on this device opens \"$url\".", "unsupported", null)
            }
            reply.success(true)
        }
    }
}
