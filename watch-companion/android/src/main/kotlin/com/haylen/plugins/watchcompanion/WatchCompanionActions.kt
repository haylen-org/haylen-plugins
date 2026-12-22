package com.haylen.plugins.watchcompanion

import com.google.android.gms.tasks.Task
import com.google.android.gms.tasks.TaskCompletionSource
import dev.haylen.plugin.HaylenEmitOptions
import dev.haylen.plugin.HaylenEngineHold
import dev.haylen.plugin.HaylenPluginContext
import org.json.JSONException
import org.json.JSONObject
import java.util.concurrent.ConcurrentHashMap
import java.util.concurrent.ScheduledExecutorService
import java.util.concurrent.ScheduledFuture
import java.util.concurrent.TimeUnit

// The actions of the watch that wait for the answer of Lua. Each one holds the engine, which starts the app without an activity when none runs, reaches Lua as the retained event "action" and ends with the answer of Lua or once its bound passes, whose task completes with the answer that goes back to the watch.
class WatchCompanionActions(private val context: HaylenPluginContext, private val timer: ScheduledExecutorService) {
    private class Pending(val hold: HaylenEngineHold, val answer: TaskCompletionSource<ByteArray>) {
        @Volatile var bound: ScheduledFuture<*>? = null
    }

    private val pending = ConcurrentHashMap<String, Pending>()

    // Hands an action of the watch to Lua and returns the task of its answer, `{id, text}` or `{id, error}` as JSON, which an action that waited on the watch while the phone was away also completes, though the watch reads it no more.
    fun receive(data: ByteArray, queued: Boolean): Task<ByteArray> {
        val action = try {
            JSONObject(String(data, Charsets.UTF_8))
        } catch (error: JSONException) {
            return failed("The phone did not read the action of the watch: ${error.message}")
        }
        val id = action.optString("id")
        if (id.isEmpty()) {
            return failed("The phone did not read the action of the watch, which holds no id.")
        }
        val entry = Pending(context.holdEngine(REASON), TaskCompletionSource())
        if (pending.putIfAbsent(id, entry) != null) {
            entry.hold.release()
            return failed("The phone handles the action \"$id\" of the watch already.")
        }

        entry.bound = timer.schedule({ finish(id, JSONObject().put("id", id).put("error", "The app of the phone did not answer within $REPLY_SECONDS seconds.")) }, REPLY_SECONDS, TimeUnit.SECONDS)
        context.emit("action", action.put("queued", queued), HaylenEmitOptions.RETAIN)
        return entry.answer.task
    }

    // Takes the answer of Lua to an action, and returns false when the action waits for none, since its bound passed or Lua answered it already.
    fun answer(id: String, text: String?): Boolean = finish(id, JSONObject().put("id", id).putOpt("text", text))

    // Ends every action that waits, once the plugin stops.
    fun close() {
        pending.keys.forEach { finish(it, JSONObject().put("id", it).put("error", "The app of the phone stopped.")) }
    }

    private fun finish(id: String, answer: JSONObject): Boolean {
        val entry = pending.remove(id) ?: return false
        entry.bound?.cancel(false)
        entry.hold.release()
        entry.answer.setResult(answer.toString().toByteArray(Charsets.UTF_8))
        return true
    }

    private fun failed(message: String): Task<ByteArray> {
        val answer = TaskCompletionSource<ByteArray>()
        answer.setResult(JSONObject().put("error", message).toString().toByteArray(Charsets.UTF_8))
        return answer.task
    }

    companion object {
        // The reason of the hold of the engine, which `haylen.launchReason()` returns in an app that an action started.
        const val REASON = "watch"

        // The seconds that an action waits for the answer of Lua before the watch shows a sentence that says so.
        const val REPLY_SECONDS = 20L
    }
}
