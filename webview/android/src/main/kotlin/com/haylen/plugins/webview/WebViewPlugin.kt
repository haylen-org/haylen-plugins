package com.haylen.plugins.webview

import android.os.Handler
import android.os.Looper
import android.webkit.CookieManager
import android.webkit.WebStorage
import android.webkit.WebView
import dev.haylen.plugin.HaylenConnection
import dev.haylen.plugin.HaylenPlugin
import dev.haylen.plugin.HaylenPluginContext
import dev.haylen.plugin.HaylenReply
import org.json.JSONObject
import org.json.JSONTokener

// The native part of the plugin on Android. It adds the view `page`, the WebView of the system for every `nativeView` node that names it, and answers the calls of the Lua module for the view that each call names in `view`, on the main thread, where the views take their calls.
class WebViewPlugin : HaylenPlugin() {
    private val pages = HashMap<Long, WebViewPage>()
    private var connection: HaylenConnection? = null
    private lateinit var context: HaylenPluginContext

    override fun start(context: HaylenPluginContext) {
        this.context = context
        connection = context.views().add("page") { request ->
            val page = WebViewPage.make(request) { id -> pages.remove(id) }
            if (page != null) {
                pages[request.id()] = page
            }
            page
        }
        context.addHandler("load") { params, reply -> withPage(params, reply) { page, payload -> page.load(payload.getJSONObject("page")) } }
        context.addHandler("back") { params, reply -> withPage(params, reply) { page, _ -> page.goBack() } }
        context.addHandler("forward") { params, reply -> withPage(params, reply) { page, _ -> page.goForward() } }
        context.addHandler("reload") { params, reply -> withPage(params, reply) { page, _ -> page.reload() } }
        context.addHandler("stopLoading") { params, reply -> withPage(params, reply) { page, _ -> page.stopLoading() } }
        context.addHandler("post") { params, reply -> withPage(params, reply) { page, payload -> page.post(payload.getString("text")) } }
        context.addHandler("evaluate") { params, reply -> evaluate(params as JSONObject, reply) }
        context.addHandler("respond") { params, reply ->
            val payload = params as JSONObject
            pages[payload.getLong("view")]?.respond(payload.getInt("request"), payload.optInt("status", 404), payload.optString("type").ifEmpty { null }, payload.opt("bytes") as? ByteArray)
            reply.success(true)
        }
        context.addHandler("clearData") { params, reply -> clearData(params as JSONObject, reply) }
    }

    override fun stop(context: HaylenPluginContext) {
        connection?.disconnect()
        connection = null
    }

    // Runs `work` on the page of the view that a call names, or answers the code `unavailable` once its node left its GUI.
    private fun withPage(params: Any?, reply: HaylenReply, work: (WebViewPage, JSONObject) -> Unit) {
        val payload = params as JSONObject
        val page = pages[payload.getLong("view")]
        if (page == null) {
            reply.failure("The web view ${payload.getLong("view")} shows no page, since its node left its GUI.", "unavailable", null)
            return
        }
        work(page, payload)
        reply.success(true)
    }

    // The WebView answers a script with the JSON of its value, here the JSON text that the wrapped script returns, and with `null` when the script did not run.
    private fun evaluate(payload: JSONObject, reply: HaylenReply) {
        val page = pages[payload.getLong("view")]
        if (page == null) {
            reply.failure("The web view ${payload.getLong("view")} shows no page, since its node left its GUI.", "unavailable", null)
            return
        }
        page.evaluate(payload.getString("script")) { value ->
            val parsed = value?.let { JSONTokener(it).nextValue() }
            if (parsed is String) {
                reply.success(JSONObject().put("result", parsed))
            } else {
                reply.failure("The script did not run in the page, which may hold a mistake of its syntax.", "scriptFailed", null)
            }
        }
    }

    // Clears the cookies, the storage and the cache of every WebView of the app. The cache belongs to the WebView of the process, which any WebView clears.
    private fun clearData(payload: JSONObject, reply: HaylenReply) {
        if (payload.optBoolean("storage")) {
            WebStorage.getInstance().deleteAllData()
        }
        if (payload.optBoolean("cache")) {
            val page = pages.values.firstOrNull()
            if (page != null) {
                page.clearCache()
            } else {
                WebView(context.application()).apply {
                    clearCache(true)
                    destroy()
                }
            }
        }
        if (!payload.optBoolean("cookies")) {
            reply.success(true)
            return
        }
        CookieManager.getInstance().removeAllCookies {
            CookieManager.getInstance().flush()
            Handler(Looper.getMainLooper()).post { reply.success(true) }
        }
    }
}
