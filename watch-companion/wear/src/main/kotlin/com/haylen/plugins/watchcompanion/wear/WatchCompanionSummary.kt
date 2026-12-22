package com.haylen.plugins.watchcompanion.wear

import android.content.Context
import android.net.Uri
import android.util.Log
import com.google.android.gms.wearable.DataMapItem
import com.google.android.gms.wearable.PutDataRequest
import com.google.android.gms.wearable.Wearable
import org.json.JSONException
import org.json.JSONObject

// The summary that the Lua of the phone sends with `watch.setSummaryAsync`, which the tile and the complications show.
class WatchCompanionSummary(val title: String, val text: String, val value: Float?, val min: Float, val max: Float) {
    // The share of the range that the value fills, or null for a summary without a value.
    val fraction: Float?
        get() = value?.let { (it - min) / (max - min) }

    companion object {
        const val PATH = "/watch-companion/summary"

        val uri: Uri = Uri.Builder().scheme(PutDataRequest.WEAR_URI_SCHEME).path(PATH).build()

        // Reads the summary that the phone sent last from the data items, which the Data Layer keeps on the watch, and hands it to `done` on the main thread, or null while the phone sent none.
        fun load(context: Context, done: (WatchCompanionSummary?) -> Unit) {
            Wearable.getDataClient(context).getDataItems(uri).addOnCompleteListener { task ->
                if (!task.isSuccessful) {
                    Log.e(WatchCompanionLink.TAG, "The watch did not read the summary of the phone: ${task.exception?.message}")
                    done(null)
                    return@addOnCompleteListener
                }
                val items = task.result
                val json = items.firstOrNull()?.let { DataMapItem.fromDataItem(it).dataMap.getString("summary") }
                items.release()
                done(json?.let { read(it) })
            }
        }

        private fun read(json: String): WatchCompanionSummary? = try {
            val summary = JSONObject(json)
            val value = if (summary.isNull("value")) null else summary.getDouble("value").toFloat()
            WatchCompanionSummary(summary.getString("title"), summary.getString("text"), value, summary.optDouble("min", 0.0).toFloat(), summary.optDouble("max", 1.0).toFloat())
        } catch (error: JSONException) {
            Log.e(WatchCompanionLink.TAG, "The watch did not read the summary of the phone: ${error.message}")
            null
        }
    }
}
