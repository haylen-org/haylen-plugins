package com.haylen.plugins.firebasecrashlytics

import android.os.Handler
import android.os.Looper
import com.google.firebase.FirebaseApp
import com.google.firebase.crashlytics.FirebaseCrashlytics
import com.google.firebase.crashlytics.setCustomKeys
import dev.haylen.plugin.HaylenFailure
import dev.haylen.plugin.HaylenPlugin
import dev.haylen.plugin.HaylenPluginContext
import org.json.JSONArray
import org.json.JSONObject

// Native part of the Firebase Crashlytics plugin on Android. Crashlytics reports through the default Firebase app that the plugin `firebase` configures, and every Lua error that stops the app reaches it as a non-fatal error with the frames of the Lua stack.
class FirebaseCrashlyticsPlugin : HaylenPlugin() {
    // A Lua error as an exception whose stack trace is the Lua stack, from the innermost call outward.
    class LuaError(message: String, frames: JSONArray) : Exception(message) {
        init {
            stackTrace = Array(frames.length()) { index ->
                val frame = frames.getJSONObject(index)
                StackTraceElement("lua", frame.optString("function", "?"), frame.optString("source", "?"), frame.optInt("line"))
            }
        }
    }

    private lateinit var context: HaylenPluginContext
    private var reportsLuaErrors = false

    override fun start(context: HaylenPluginContext) {
        this.context = context
        reportsLuaErrors = context.parameters().getBoolean("reportLuaErrors")
        addReportsHandlers()
        addCollectionHandlers()
        context.on("appErrorRaised") { fields -> recordAppError(fields) }

        // Crashes the app on purpose after the answer, so a project checks that its crashes reach Crashlytics.
        context.addHandler("crash") { _, reply ->
            requireConfigured()
            reply.success(JSONObject().put("crashing", true))
            Handler(Looper.getMainLooper()).postDelayed({ throw RuntimeException("A test crash that the app asked for through the plugin \"firebase-crashlytics\".") }, 500)
        }
    }

    // Every error that stops the app arrives as the event `appErrorRaised` of the engine, whose frames are the frames of the Lua stack.
    private fun recordAppError(fields: JSONObject) {
        if (!reportsLuaErrors || !isConfigured()) {
            return
        }
        val message = fields.optString("message", "The Lua code of the app failed.")
        val frames = fields.optJSONArray("frames") ?: JSONArray()
        FirebaseCrashlytics.getInstance().recordException(LuaError(message, frames))
    }

    private fun addReportsHandlers() {
        context.addHandler("log") { params, reply ->
            val message = (params as JSONObject).getString("message")
            crashlytics().log(message)
            reply.success(JSONObject().put("logged", true))
        }

        context.addHandler("setUserId") { params, reply ->
            val call = params as? JSONObject
            val id = if (call == null || call.isNull("id")) "" else call.getString("id")
            crashlytics().setUserId(id)
            reply.success(null)
        }

        // Custom keys take texts, numbers and flags.
        context.addHandler("setCustomKeys") { params, reply ->
            val keys = params as? JSONObject ?: throw HaylenFailure("The method \"setCustomKeys\" needs a table of keys and values.", "invalidParams", null)
            crashlytics().setCustomKeys {
                for (key in keys.keys()) {
                    when (val value = keys.get(key)) {
                        is Boolean -> key(key, value)
                        is Int, is Long -> key(key, (value as Number).toLong())
                        is Number -> key(key, value.toDouble())
                        is String -> key(key, value)
                        else -> throw HaylenFailure("The custom key \"$key\" takes a text, a number or a flag.", "invalidParams", null)
                    }
                }
            }
            reply.success(null)
        }

        context.addHandler("recordError") { params, reply ->
            val call = params as? JSONObject
            if (call == null || !call.has("message")) {
                throw HaylenFailure("The method \"recordError\" needs the message of the error.", "invalidParams", null)
            }
            val frames = call.optJSONArray("frames") ?: JSONArray()
            crashlytics().recordException(LuaError(call.getString("message"), frames))
            reply.success(null)
        }
    }

    private fun addCollectionHandlers() {
        context.addHandler("setCollectionEnabled") { params, reply ->
            val enabled = (params as JSONObject).getBoolean("enabled")
            crashlytics().isCrashlyticsCollectionEnabled = enabled
            reply.success(JSONObject().put("enabled", enabled))
        }

        context.addHandler("didCrashOnPreviousExecution") { _, reply ->
            reply.success(JSONObject().put("crashed", crashlytics().didCrashOnPreviousExecution()))
        }

        context.addHandler("sendUnsentReports") { _, reply ->
            crashlytics().sendUnsentReports()
            reply.success(JSONObject().put("sent", true))
        }

        context.addHandler("deleteUnsentReports") { _, reply ->
            crashlytics().deleteUnsentReports()
            reply.success(JSONObject().put("deleted", true))
        }
    }

    private fun isConfigured(): Boolean =
        FirebaseApp.getApps(context.application()).any { it.name == FirebaseApp.DEFAULT_APP_NAME }

    // Crashlytics needs the default Firebase app, which a missing or invalid `google-services.json` leaves out.
    private fun requireConfigured() {
        if (!isConfigured()) {
            throw HaylenFailure("Firebase is not configured, so Crashlytics reports nothing. Give the plugin \"firebase\" a valid \"servicesJson\".", "notConfigured", null)
        }
    }

    private fun crashlytics(): FirebaseCrashlytics {
        requireConfigured()
        return FirebaseCrashlytics.getInstance()
    }
}
