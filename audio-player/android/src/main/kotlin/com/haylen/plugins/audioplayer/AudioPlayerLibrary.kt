package com.haylen.plugins.audioplayer

import android.os.Handler
import android.os.Looper
import androidx.media3.common.MediaItem
import androidx.media3.common.MediaMetadata
import com.google.common.util.concurrent.ListenableFuture
import com.google.common.util.concurrent.SettableFuture
import org.json.JSONArray
import org.json.JSONObject
import kotlin.math.roundToLong

// The media library of the app as cars, watches and the assistant browse it, on the main thread. It keeps every folder and search that the Lua of the app answered, so a browser gets a folder at once, and asks the app again each time, so the next browse sees what changed. A folder that it never kept waits for the answer of the app for the seconds of the parameter `libraryWait`, while the media service holds the engine, so the Lua of the app runs also without an activity.
object AudioPlayerLibrary {
    // The root that browsers see until the app adds its library.
    private const val ROOT = "audio-player.root"

    private class Pending(val answer: (List<MediaItem>?) -> Unit, val timeout: Runnable)

    private val handler = Handler(Looper.getMainLooper())
    private val folders = HashMap<String, List<MediaItem>>()
    private val searches = HashMap<String, List<MediaItem>>()
    private val nodes = HashMap<String, MediaItem>()
    private val pending = HashMap<Int, Pending>()
    private var root: MediaItem? = null
    private var nextRequest = 1

    fun setRoot(fields: JSONObject) {
        val node = AudioPlayerItems.node(fields)
        root = node
        nodes[node.mediaId] = node
    }

    fun root(): MediaItem = root ?: MediaItem.Builder()
        .setMediaId(ROOT)
        .setMediaMetadata(MediaMetadata.Builder().setIsBrowsable(true).setIsPlayable(false).setMediaType(MediaMetadata.MEDIA_TYPE_FOLDER_MIXED).build())
        .build()

    fun find(id: String): MediaItem? = nodes[id]

    fun children(parent: String): ListenableFuture<List<MediaItem>> = list(folders, parent, JSONObject().put("parent", parent))

    fun search(query: String): ListenableFuture<List<MediaItem>> = list(searches, query, JSONObject().put("query", query))

    fun searched(query: String): List<MediaItem> = searches[query] ?: emptyList()

    // Takes the answer of the app to a request, a list of nodes in the form that the Lua API sends them.
    fun answer(request: Int, list: JSONArray) {
        val entry = pending.remove(request) ?: return
        handler.removeCallbacks(entry.timeout)
        val answered = AudioPlayerItems.nodes(list)
        for (node in answered) {
            nodes[node.mediaId] = node
        }
        entry.answer(answered)
    }

    // The app lists the folder again, and browsers that show it read it anew.
    fun refresh(parent: String) {
        folders.remove(parent)
        AudioPlayerHub.session?.notifyChildrenChanged(parent, Int.MAX_VALUE, null)
    }

    private fun list(cache: HashMap<String, List<MediaItem>>, key: String, request: JSONObject): ListenableFuture<List<MediaItem>> {
        val future = SettableFuture.create<List<MediaItem>>()
        val cached = cache[key]
        if (cached != null) {
            future.set(cached)
        }
        ask(request) { answered ->
            if (answered != null) {
                cache[key] = answered
            }
            future.set(answered ?: cached ?: emptyList())
        }
        return future
    }

    // Sends the request to the Lua of the app, which answers it with `answerLibrary`, or gives up after the wait, also at once while no app runs.
    private fun ask(request: JSONObject, answer: (List<MediaItem>?) -> Unit) {
        val context = AudioPlayerHub.context
        if (context == null) {
            answer(null)
            return
        }

        val id = nextRequest++
        val timeout = Runnable { pending.remove(id)?.answer?.invoke(null) }
        pending[id] = Pending(answer, timeout)
        handler.postDelayed(timeout, (context.parameters().optDouble("libraryWait", 4.0) * 1000.0).roundToLong())
        context.emit("libraryRequested", request.put("request", id))
    }
}
