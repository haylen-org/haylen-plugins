package com.haylen.plugins.watchcompanion.wear

import android.content.Context
import android.graphics.BitmapFactory
import android.net.Uri
import android.util.Log
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateMapOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.setValue
import androidx.compose.ui.graphics.ImageBitmap
import androidx.compose.ui.graphics.asImageBitmap
import com.google.android.gms.tasks.Task
import com.google.android.gms.tasks.Tasks
import com.google.android.gms.wearable.CapabilityClient
import com.google.android.gms.wearable.DataClient
import com.google.android.gms.wearable.DataEventBuffer
import com.google.android.gms.wearable.DataMapItem
import com.google.android.gms.wearable.PutDataRequest
import com.google.android.gms.wearable.Wearable
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.launch
import kotlinx.coroutines.withContext
import org.json.JSONException
import org.json.JSONObject
import java.util.UUID
import java.util.concurrent.ExecutionException
import java.util.concurrent.TimeUnit
import java.util.concurrent.TimeoutException

// The side of the watch of the Data Layer. The screens and their images are a data item, which the Data Layer keeps on the watch, so the app shows the last screens while the phone is away. An action goes to the phone as a request while the phone is in reach, which wakes its app and answers with the text of Lua, and as a data item that waits on the watch otherwise.
class WatchCompanionLink(private val context: Context, private val scope: CoroutineScope) : DataClient.OnDataChangedListener {
    var screens by mutableStateOf<List<WatchCompanionScreen>>(emptyList())
        private set
    var images by mutableStateOf<Map<String, ImageBitmap>>(emptyMap())
        private set
    var answer by mutableStateOf<String?>(null)
        private set
    private val toggles = mutableStateMapOf<String, Boolean>()

    fun start() {
        Wearable.getDataClient(context).addListener(this, screensUri, DataClient.FILTER_LITERAL)
        scope.launch { load() }
    }

    fun stop() {
        Wearable.getDataClient(context).removeListener(this)
    }

    override fun onDataChanged(events: DataEventBuffer) {
        scope.launch { load() }
    }

    fun screen(id: String?): WatchCompanionScreen? = screens.firstOrNull { it.id == id }

    // The state of a toggle that the person changed since the phone sent the screens.
    fun isOn(screen: String, item: String): Boolean? = toggles["$screen/$item"]

    fun send(screen: String, item: WatchCompanionScreen.Item, on: Boolean?) {
        if (on != null) {
            toggles["$screen/${item.id}"] = on
        }
        val action = JSONObject().put("id", UUID.randomUUID().toString()).put("screen", screen).put("item", item.id).put("kind", item.action).putOpt("on", on)
        answer = context.getString(R.string.watch_companion_waiting)
        scope.launch {
            answer = withContext(Dispatchers.IO) { deliver(action) }
        }
    }

    // Reads the screens and their images from the data item of the phone, and keeps what the watch shows when it cannot read them.
    private suspend fun load() {
        val read = withContext(Dispatchers.IO) {
            try {
                read()
            } catch (error: ExecutionException) {
                Log.e(TAG, "The watch did not read the screens of the phone: ${error.cause?.message}")
                null
            } catch (error: TimeoutException) {
                Log.e(TAG, "The watch did not read the screens of the phone within $CALL_SECONDS seconds.")
                null
            } catch (error: JSONException) {
                Log.e(TAG, "The watch did not read the screens of the phone: ${error.message}")
                null
            }
        } ?: return
        screens = read.first
        images = read.second
        toggles.clear()
    }

    private fun read(): Pair<List<WatchCompanionScreen>, Map<String, ImageBitmap>>? {
        val client = Wearable.getDataClient(context)
        val items = await(client.getDataItems(screensUri))
        val map = items.firstOrNull()?.let { DataMapItem.fromDataItem(it).dataMap }
        items.release()
        val json = map?.getString("screens") ?: return null

        val pictures = HashMap<String, ImageBitmap>()
        for (path in map.getStringArrayList("images").orEmpty()) {
            val asset = map.getAsset(IMAGE_PREFIX + path) ?: continue
            val bytes = await(client.getFdForAsset(asset)).inputStream.use { it.readBytes() }
            val bitmap = BitmapFactory.decodeByteArray(bytes, 0, bytes.size)
            if (bitmap == null) {
                Log.e(TAG, "The watch did not decode the image \"$path\" of the phone.")
                continue
            }
            pictures[path] = bitmap.asImageBitmap()
        }
        return Pair(WatchCompanionScreen.read(json), pictures)
    }

    // Sends an action to a phone in reach, or keeps it in a data item until a phone is in reach, and returns the text that the watch shows.
    private fun deliver(action: JSONObject): String {
        val data = action.toString().toByteArray(Charsets.UTF_8)
        try {
            val phones = await(Wearable.getCapabilityClient(context).getCapability(PHONE_CAPABILITY, CapabilityClient.FILTER_REACHABLE)).nodes
            val phone = phones.firstOrNull { it.isNearby } ?: phones.firstOrNull()
            if (phone != null) {
                val reply = JSONObject(String(await(Wearable.getMessageClient(context).sendRequest(phone.id, ACTION_PATH, data), REQUEST_SECONDS), Charsets.UTF_8))
                return if (reply.isNull("text")) reply.optString("error") else reply.getString("text")
            }
        } catch (error: ExecutionException) {
            Log.w(TAG, "The phone did not take the action at once, so it waits on the watch: ${error.cause?.message}")
        } catch (error: TimeoutException) {
            Log.w(TAG, "The phone did not answer the action within $REQUEST_SECONDS seconds, so it waits on the watch.")
        } catch (error: JSONException) {
            return error.message.orEmpty()
        }

        return try {
            val request = PutDataRequest.create(ACTIONS_PATH + action.getString("id")).setData(data).setUrgent()
            await(Wearable.getDataClient(context).putDataItem(request))
            context.getString(R.string.watch_companion_queued)
        } catch (error: ExecutionException) {
            "The watch did not keep the action: ${error.cause?.message}"
        } catch (error: TimeoutException) {
            "The watch did not keep the action within $CALL_SECONDS seconds."
        }
    }

    private fun <T> await(task: Task<T>, seconds: Long = CALL_SECONDS): T = Tasks.await(task, seconds, TimeUnit.SECONDS)

    companion object {
        const val TAG = "haylen"
        const val SCREENS_PATH = "/watch-companion/screens"
        const val ACTION_PATH = "/watch-companion/action"
        const val ACTIONS_PATH = "/watch-companion/actions/"
        const val IMAGE_PREFIX = "image:"

        // The capability that the app of the phone declares through the plugin, through which the watch finds the phones that run it.
        const val PHONE_CAPABILITY = "watch_companion_phone"

        const val CALL_SECONDS = 30L

        // The bound of a request, a little longer than the 20 seconds that the phone waits for Lua.
        const val REQUEST_SECONDS = 25L

        val screensUri: Uri = Uri.Builder().scheme(PutDataRequest.WEAR_URI_SCHEME).path(SCREENS_PATH).build()
    }
}
