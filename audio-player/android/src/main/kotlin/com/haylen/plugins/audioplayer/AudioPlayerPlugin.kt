package com.haylen.plugins.audioplayer

import dev.haylen.plugin.HaylenPlugin
import dev.haylen.plugin.HaylenPluginContext
import dev.haylen.plugin.HaylenReply
import org.json.JSONObject
import kotlin.math.roundToLong

// Native part of the Audio Player plugin on Android. The `haylen` library starts it when the process starts, also when Android Auto starts the process for the media library service, and its handlers run on the main thread, where the player of `AudioPlayerHub` lives. The player belongs to the process, so the plugin of every app that starts attaches to it.
class AudioPlayerPlugin : HaylenPlugin() {
    override fun start(context: HaylenPluginContext) {
        AudioPlayerHub.start(context)
        val exo = AudioPlayerHub.exo

        // The mixer ends with its app and so do the controls that show it, while the queue of the platform plays on.
        context.on("appStopping") { AudioPlayerHub.usePlatform() }

        add(context, "attach") {
            JSONObject().put("library", true).put("items", AudioPlayerHub.items()).put("status", AudioPlayerHub.status())
        }
        add(context, "setQueue") { params ->
            val items = AudioPlayerItems.items(params.getJSONArray("items"))
            AudioPlayerHub.setQueue(items, params.optInt("index"), params.optDouble("position", 0.0), params.optBoolean("play", true))
            null
        }
        add(context, "add") { params ->
            exo.addMediaItems(params.optInt("index"), AudioPlayerItems.items(params.getJSONArray("items")))
            null
        }
        add(context, "remove") { params ->
            exo.removeMediaItem(params.optInt("index"))
            null
        }
        add(context, "move") { params ->
            exo.moveMediaItem(params.optInt("from"), params.optInt("to"))
            null
        }
        add(context, "play") {
            AudioPlayerHub.play()
            null
        }
        add(context, "pause") {
            exo.pause()
            null
        }
        add(context, "stop") {
            AudioPlayerHub.stopQueue()
            null
        }
        add(context, "seek") { params ->
            exo.seekTo(milliseconds(params, "position"))
            null
        }
        add(context, "skipTo") { params ->
            exo.seekTo(params.optInt("index"), milliseconds(params, "position"))
            null
        }
        add(context, "next") {
            exo.seekToNextMediaItem()
            null
        }
        // The player goes to the item before the current one within its first seconds, and starts the item again later.
        add(context, "previous") {
            exo.seekToPrevious()
            null
        }
        add(context, "setRate") { params ->
            exo.setPlaybackSpeed(params.optDouble("rate", 1.0).toFloat())
            null
        }
        add(context, "setRepeat") { params ->
            exo.repeatMode = AudioPlayerHub.repeatMode(params.optString("repeat"))
            null
        }
        add(context, "setShuffle") { params ->
            exo.shuffleModeEnabled = params.optBoolean("shuffle")
            null
        }
        add(context, "showMixer") { params ->
            AudioPlayerHub.useMixer()
            AudioPlayerHub.mixer.show(params)
            null
        }
        add(context, "hideMixer") {
            AudioPlayerHub.mixer.clear()
            null
        }
        add(context, "setLibrary") { params ->
            AudioPlayerLibrary.setRoot(params.getJSONObject("root"))
            null
        }
        add(context, "answerLibrary") { params ->
            AudioPlayerLibrary.answer(params.getInt("request"), params.getJSONArray("nodes"))
            null
        }
        add(context, "refreshLibrary") { params ->
            AudioPlayerLibrary.refresh(params.getString("parent"))
            null
        }
    }

    override fun stop(context: HaylenPluginContext) {
        AudioPlayerHub.stop()
    }

    // Adds a handler that answers with what the block returns, or fails with the error it throws.
    private fun add(context: HaylenPluginContext, method: String, handle: (JSONObject) -> Any?) {
        context.addHandler(method) { params, reply: HaylenReply ->
            reply.success(handle(params as? JSONObject ?: JSONObject()))
        }
    }

    private fun milliseconds(params: JSONObject, key: String): Long = (params.optDouble(key, 0.0) * 1000.0).roundToLong()
}
