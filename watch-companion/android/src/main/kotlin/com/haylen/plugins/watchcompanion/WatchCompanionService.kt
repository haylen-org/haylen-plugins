package com.haylen.plugins.watchcompanion

import android.util.Log
import com.google.android.gms.tasks.Task
import com.google.android.gms.tasks.Tasks
import com.google.android.gms.wearable.DataEvent
import com.google.android.gms.wearable.DataEventBuffer
import com.google.android.gms.wearable.Wearable
import com.google.android.gms.wearable.WearableListenerService
import java.util.concurrent.ExecutionException
import java.util.concurrent.TimeUnit
import java.util.concurrent.TimeoutException

// The listener of the Data Layer on the phone, which Google Play services starts for an action of the watch, also while the app does not run. An action that the watch sends while the phone is in reach is a request, whose answer is the answer of Lua. An action that waited on the watch while the phone was away arrives as a data item, which the service hands to Lua and deletes once Lua answered, keeping the service alive while it waits within the bound of the action.
class WatchCompanionService : WearableListenerService() {
    override fun onRequest(nodeId: String, path: String, request: ByteArray): Task<ByteArray>? {
        val actions = WatchCompanionPlugin.actions ?: return Tasks.forException(IllegalStateException("The plugin \"watch-companion\" did not start in this process."))
        return actions.receive(request, false)
    }

    override fun onDataChanged(events: DataEventBuffer) {
        val actions = WatchCompanionPlugin.actions
        if (actions == null) {
            Log.e(TAG, "The plugin \"watch-companion\" did not start in this process, so the actions that waited on the watch wait on.")
            return
        }

        val changed = events.filter { it.type == DataEvent.TYPE_CHANGED }.map { it.dataItem.freeze() }
        for (item in changed) {
            val data = item.data ?: continue
            try {
                Tasks.await(actions.receive(data, true), WatchCompanionActions.REPLY_SECONDS + 1, TimeUnit.SECONDS)
                Tasks.await(Wearable.getDataClient(this).deleteDataItems(item.uri), WatchCompanionLink.CALL_SECONDS, TimeUnit.SECONDS)
            } catch (error: ExecutionException) {
                Log.e(TAG, "The action \"${item.uri.path}\" of the watch did not end: ${error.cause?.message}")
            } catch (error: TimeoutException) {
                Log.e(TAG, "The action \"${item.uri.path}\" of the watch did not end within its bound.")
            }
        }
    }

    companion object {
        const val TAG = "haylen"
    }
}
