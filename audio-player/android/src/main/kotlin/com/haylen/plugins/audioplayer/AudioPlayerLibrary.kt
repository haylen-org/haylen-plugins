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

// The media library of the app as cars, watches and the assistant browse it, on the main thread. It keeps every folder and search that the Lua of the app answered, so a browser gets a folder at once, and asks the app again each time, so the next browse sees what changed. A folder that it never kept waits for the answer of the app for the seconds of the parameter `libraryWait`. A browser that starts the app, such as a car while no activity shows it, asks before the Lua of the app runs, so its requests wait until the app adds its library, while the media service holds the engine.
object AudioPlayerLibrary {
    // The root that a browser gets before the app added its library, which lists the root of the library from then on. The legacy browsers of Android wait for the root on the main thread, so it never waits for the app.
    private const val ROOT = "audio-player.root"

    // The milliseconds that the requests of a browser wait for the app to start and add its library.
    private const val START_WAIT = 30_000L

    private class Pending(val request: () -> JSONObject, val answer: (List<MediaItem>?) -> Unit, val timeout: Runnable)

    private val handler = Handler(Looper.getMainLooper())
    private val folders = HashMap<String, List<MediaItem>>()
    private val searches = HashMap<String, List<MediaItem>>()
    private val nodes = HashMap<String, MediaItem>()
    private val pending = LinkedHashMap<Int, Pending>()
    private var root: MediaItem? = null
    private var nextRequest = 1

    // Takes the root of the library of the app, and asks the app for what browsers wait for since before it.
    fun setRoot(fields: JSONObject) {
        val node = AudioPlayerItems.node(fields)
        val first = root == null
        root = node
        nodes[node.mediaId] = node
        if (first) {
            for ((id, entry) in pending.toList()) {
                handler.removeCallbacks(entry.timeout)
                send(id, entry)
            }
        }
    }

    fun root(): MediaItem = root ?: MediaItem.Builder()
        .setMediaId(ROOT)
        .setMediaMetadata(MediaMetadata.Builder().setIsBrowsable(true).setIsPlayable(false).setMediaType(MediaMetadata.MEDIA_TYPE_FOLDER_MIXED).build())
        .build()

    fun find(id: String): MediaItem? = nodes[folder(id)]

    fun children(parent: String): ListenableFuture<List<MediaItem>> = list(folders, { folder(parent) }) { JSONObject().put("parent", folder(parent)) }

    fun search(query: String): ListenableFuture<List<MediaItem>> = list(searches, { query }) { JSONObject().put("query", query) }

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

    // The app lists the folder again, and browsers that show it read it anew, the root also under the id that a browser got before the app added its library.
    fun refresh(parent: String) {
        folders.remove(parent)
        AudioPlayerHub.session?.notifyChildrenChanged(parent, Int.MAX_VALUE, null)
        if (parent == root?.mediaId) {
            AudioPlayerHub.session?.notifyChildrenChanged(ROOT, Int.MAX_VALUE, null)
        }
    }

    // The folder of the app that an id names, which for the root of a browser that came before the library is the root of the library.
    private fun folder(id: String): String = if (id == ROOT) root?.mediaId ?: ROOT else id

    private fun list(cache: HashMap<String, List<MediaItem>>, key: () -> String, request: () -> JSONObject): ListenableFuture<List<MediaItem>> {
        val future = SettableFuture.create<List<MediaItem>>()
        val cached = cache[key()]
        if (cached != null) {
            future.set(cached)
        }
        ask(request) { answered ->
            if (answered != null) {
                cache[key()] = answered
            }
            future.set(answered ?: cached ?: emptyList())
        }
        return future
    }

    // Asks the Lua of the app, which answers with `answerLibrary`, or gives up after the wait, also at once in a process without the plugin. A request that comes before the library of the app waits for it.
    private fun ask(request: () -> JSONObject, answer: (List<MediaItem>?) -> Unit) {
        if (AudioPlayerHub.context == null) {
            answer(null)
            return
        }

        val id = nextRequest++
        val entry = Pending(request, answer) { pending.remove(id)?.answer?.invoke(null) }
        pending[id] = entry
        if (root == null) {
            handler.postDelayed(entry.timeout, START_WAIT)
        } else {
            send(id, entry)
        }
    }

    private fun send(id: Int, entry: Pending) {
        val context = AudioPlayerHub.context ?: return entry.timeout.run()
        handler.postDelayed(entry.timeout, (context.parameters().optDouble("libraryWait", 4.0) * 1000.0).roundToLong())
        context.emit("libraryRequested", entry.request().put("request", id))
    }
}
