package com.haylen.plugins.webview

import android.annotation.SuppressLint
import android.content.ActivityNotFoundException
import android.content.Intent
import android.graphics.Bitmap
import android.graphics.Color
import android.net.Uri
import android.util.Log
import android.view.View
import android.webkit.WebChromeClient
import android.webkit.WebResourceError
import android.webkit.WebResourceRequest
import android.webkit.WebResourceResponse
import android.webkit.WebView
import android.webkit.WebViewClient
import androidx.webkit.JavaScriptReplyProxy
import androidx.webkit.WebMessageCompat
import androidx.webkit.WebViewCompat
import androidx.webkit.WebViewFeature
import dev.haylen.plugin.HaylenView
import dev.haylen.plugin.HaylenViewRequest
import org.json.JSONObject

// One web view that a `nativeView` node shows, the WebView of the system with the script that gives every page `window.haylen`, the files of the package and the decisions of the list of allowed origins. It reports the loading, the address, the title and the history of the page to the node, and opens the addresses that it refuses in the browser of the system when the view asks for it.
class WebViewPage private constructor(private val request: HaylenViewRequest, private var settings: WebViewSettings, private val closed: (Long) -> Unit) : HaylenView {
    private val web = WebView(request.context())
    private val files = WebViewFiles(request)

    // The address that the app asked for and that the WebView has not started, and the address of the page that loads.
    private var asked: String? = null
    private var loading: String? = null

    init {
        configure()
        request.send("attached", JSONObject().put("view", request.id()))
        load(settings.page)
    }

    override fun view(): View = web

    override fun setParams(params: JSONObject) {
        settings = WebViewSettings(params)
    }

    override fun dispose() {
        files.close()
        web.stopLoading()
        web.destroy()
        closed(request.id())
    }

    // Opens the page of the parameters or of `load`: an address of the web, a file of the package or the text of a page with the package folder that its relative addresses start from.
    fun load(page: JSONObject) {
        cancel()
        if (page.has("html")) {
            val base = page.optString("base")
            val url = WebViewSettings.packageUrl(if (base.isEmpty()) "" else "$base/")
            asked = url
            web.loadDataWithBaseURL(url, page.getString("html"), "text/html", "utf-8", null)
            return
        }
        val url = if (page.has("file")) WebViewSettings.packageUrl(page.getString("file")) else page.optString("url", "about:blank")
        asked = url
        web.loadUrl(url)
    }

    fun goBack() = web.goBack()

    fun goForward() = web.goForward()

    fun reload() = web.reload()

    fun stopLoading() {
        web.stopLoading()
        cancel()
    }

    fun clearCache() = web.clearCache(true)

    // Delivers a JSON text to the `message` event of `window.haylen` in the page.
    fun post(text: String) {
        web.evaluateJavascript("window.haylen && window.haylen.deliver(${JSONObject.quote(text)})", null)
    }

    // Runs the wrapped script of `evaluateAsync`, whose value comes back as the JSON of the text that the script returns.
    fun evaluate(script: String, answer: (String?) -> Unit) {
        web.evaluateJavascript(script) { value -> answer(value) }
    }

    fun respond(id: Int, status: Int, type: String?, bytes: ByteArray?) = files.respond(id, status, type, bytes)

    @SuppressLint("SetJavaScriptEnabled")
    private fun configure() {
        web.settings.javaScriptEnabled = true
        web.settings.domStorageEnabled = true
        web.settings.setSupportMultipleWindows(false)
        if (settings.transparent) {
            web.setBackgroundColor(Color.TRANSPARENT)
        }
        val any = setOf("*")
        WebViewCompat.addDocumentStartJavaScript(web, settings.script, any)
        WebViewCompat.addWebMessageListener(web, CHANNEL, any) { _: WebView, message: WebMessageCompat, origin: Uri, isMainFrame: Boolean, _: JavaScriptReplyProxy ->
            receive(message, origin, isMainFrame)
        }
        web.webViewClient = Client()
        web.webChromeClient = Chrome()
    }

    // Takes the messages of the main frame of a page that the list allows, so a frame of another site inside the page sends nothing to the app.
    private fun receive(message: WebMessageCompat, origin: Uri, isMainFrame: Boolean) {
        val text = message.data ?: return
        if (!isMainFrame || !settings.allows(origin)) {
            return
        }
        request.send("message", JSONObject().put("text", text).put("url", web.url ?: ""))
    }

    // Refuses an address outside the list and opens it in the browser of the system when the view asks for it.
    private fun block(uri: Uri) {
        var opened = false
        if (settings.opensExternal) {
            opened = try {
                request.context().startActivity(Intent(Intent.ACTION_VIEW, uri))
                true
            } catch (failure: ActivityNotFoundException) {
                Log.w(TAG, "No app of the device opens the address \"$uri\": ${failure.message}")
                false
            }
        }
        request.send("urlBlocked", JSONObject().put("url", uri.toString()).put("opened", opened))
    }

    // Reports the end of a load that a stop or another page ends early, for which the WebView reports a finished page.
    private fun cancel() {
        val url = loading ?: asked ?: return
        ended()
        request.send("loadFailed", JSONObject().put("url", url).put("code", "cancelled").put("message", "The load of the page was stopped."))
    }

    private fun ended() {
        asked = null
        loading = null
    }

    private fun sendNavigation() {
        request.send("navigation", JSONObject().put("canGoBack", web.canGoBack()).put("canGoForward", web.canGoForward()))
    }

    private inner class Client : WebViewClient() {
        override fun shouldOverrideUrlLoading(view: WebView, target: WebResourceRequest): Boolean {
            if (!target.isForMainFrame || settings.allows(target.url)) {
                return false
            }
            asked = null
            block(target.url)
            return true
        }

        override fun shouldInterceptRequest(view: WebView, target: WebResourceRequest): WebResourceResponse? {
            if (!WebViewSettings.isPackage(target.url)) {
                return null
            }
            return files.serve(target.url.path?.removePrefix("/") ?: "")
        }

        override fun onPageStarted(view: WebView, url: String, favicon: Bitmap?) {
            asked = null
            loading = url
            request.send("loadStarted", JSONObject().put("url", url))
        }

        // The WebView also reports a finished page after a load that failed or stopped and after a step to an anchor, which starts no load.
        override fun onPageFinished(view: WebView, url: String) {
            if (loading == null) {
                return
            }
            ended()
            request.send("loaded", JSONObject().put("url", url))
        }

        override fun onReceivedError(view: WebView, target: WebResourceRequest, error: WebResourceError) {
            if (!target.isForMainFrame) {
                return
            }
            ended()
            request.send("loadFailed", JSONObject().put("url", target.url.toString()).put("code", "loadFailed").put("message", error.description.toString()))
        }

        override fun doUpdateVisitedHistory(view: WebView, url: String, isReload: Boolean) {
            request.send("urlChanged", JSONObject().put("url", url))
            sendNavigation()
        }
    }

    private inner class Chrome : WebChromeClient() {
        override fun onReceivedTitle(view: WebView, title: String?) {
            request.send("titleChanged", JSONObject().put("title", title ?: ""))
        }
    }

    companion object {
        const val CHANNEL = "haylenWebView"
        const val TAG = "haylen"

        // Makes the page of a node, or fails the node with the reason and returns null, on a WebView of the system that lacks the features of AndroidX WebKit that the page needs.
        fun make(request: HaylenViewRequest, closed: (Long) -> Unit): WebViewPage? {
            if (!WebViewFeature.isFeatureSupported(WebViewFeature.DOCUMENT_START_SCRIPT) || !WebViewFeature.isFeatureSupported(WebViewFeature.WEB_MESSAGE_LISTENER)) {
                request.fail("The WebView of this device runs no script before the scripts of a page or takes no messages from it. Update Android System WebView from Google Play.")
                return null
            }
            return WebViewPage(request, WebViewSettings(request.params()), closed)
        }
    }
}
