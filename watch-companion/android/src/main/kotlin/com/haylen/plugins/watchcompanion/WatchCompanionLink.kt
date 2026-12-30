package com.haylen.plugins.watchcompanion

import android.content.Context
import com.google.android.gms.common.ConnectionResult
import com.google.android.gms.common.api.ApiException
import com.google.android.gms.tasks.Task
import com.google.android.gms.tasks.Tasks
import com.google.android.gms.wearable.Asset
import com.google.android.gms.wearable.CapabilityClient
import com.google.android.gms.wearable.PutDataMapRequest
import com.google.android.gms.wearable.Wearable
import dev.haylen.plugin.HaylenFailure
import org.json.JSONObject
import java.util.concurrent.ExecutionException
import java.util.concurrent.TimeUnit
import java.util.concurrent.TimeoutException

// The side of the phone of the Data Layer, which reports the state of the watches and writes the data items of the screens and of the summary. Every function waits for the Data Layer on the thread of the background of its call, within a bound.
class WatchCompanionLink(private val context: Context) {
    // The state of the watches, in the fields of the Lua API, which report a phone without the Data Layer, such as one without the Wear OS app of Google, as not supported.
    fun state(): JSONObject {
        val nodes = try {
            await(Wearable.getNodeClient(context).connectedNodes)
        } catch (failure: HaylenFailure) {
            if (failure.code() == UNSUPPORTED) {
                return JSONObject().put("supported", false).put("paired", false).put("installed", false).put("reachable", false)
            }
            throw failure
        }
        val installed = watches(CapabilityClient.FILTER_ALL)
        val reachable = watches(CapabilityClient.FILTER_REACHABLE)
        return JSONObject().put("supported", true).put("paired", nodes.isNotEmpty() || installed).put("installed", installed).put("reachable", reachable)
    }

    fun setScreens(params: JSONObject) {
        requireWatch()
        val request = PutDataMapRequest.create(WatchCompanionPlugin.SCREENS_PATH)
        val images = params.getJSONObject("images")
        val paths = ArrayList<String>()
        for (path in images.keys()) {
            request.dataMap.putAsset(IMAGE_PREFIX + path, Asset.createFromBytes(images.get(path) as ByteArray))
            paths.add(path)
        }
        request.dataMap.putStringArrayList("images", paths)
        request.dataMap.putString("screens", params.getJSONArray("screens").toString())
        await(Wearable.getDataClient(context).putDataItem(request.setUrgent().asPutDataRequest()))
    }

    fun setSummary(summary: JSONObject) {
        requireWatch()
        val request = PutDataMapRequest.create(WatchCompanionPlugin.SUMMARY_PATH)
        request.dataMap.putString("summary", summary.toString())
        await(Wearable.getDataClient(context).putDataItem(request.setUrgent().asPutDataRequest()))
    }

    private fun watches(filter: Int): Boolean = await(Wearable.getCapabilityClient(context).getCapability(WatchCompanionPlugin.WATCH_CAPABILITY, filter)).nodes.isNotEmpty()

    // Fails when no watch holds the Wear OS app of the plugin, which would never take the data items.
    private fun requireWatch() {
        if (!watches(CapabilityClient.FILTER_ALL)) {
            throw HaylenFailure("No Wear OS watch of this phone holds the watch app. It installs from Google Play with the app, or with \"haylen app run\" on a watch that adb reaches.", "unavailable", null)
        }
    }

    private fun <T> await(task: Task<T>): T = try {
        Tasks.await(task, CALL_SECONDS, TimeUnit.SECONDS)
    } catch (error: ExecutionException) {
        throw refusal(error.cause)
    } catch (error: TimeoutException) {
        throw HaylenFailure("The Data Layer of Google Play services did not answer within $CALL_SECONDS seconds.", "failed", null)
    }

    // Google Play services tell a phone without the Data Layer by the result of the connection that failed, while the status of the call says only that it is not connected.
    private fun refusal(cause: Throwable?): HaylenFailure {
        if (cause is ApiException && cause.status.connectionResult?.errorCode == ConnectionResult.API_UNAVAILABLE) {
            return HaylenFailure("This phone has no Data Layer of Wear OS, which comes with the Wear OS app of Google, so it pairs with no watch.", UNSUPPORTED, null)
        }
        return HaylenFailure("The Data Layer of Google Play services refused the call: ${cause?.message}", "failed", null).apply { initCause(cause) }
    }

    companion object {
        private const val UNSUPPORTED = "unsupported"

        // The prefix of the keys of the images in the data item of the screens, which the Wear OS app reads too.
        const val IMAGE_PREFIX = "image:"

        const val CALL_SECONDS = 30L
    }
}
