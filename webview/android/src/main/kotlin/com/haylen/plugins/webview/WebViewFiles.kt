package com.haylen.plugins.webview

import android.webkit.WebResourceResponse
import dev.haylen.plugin.HaylenViewRequest
import org.json.JSONObject
import java.io.ByteArrayInputStream
import java.util.concurrent.CompletableFuture
import java.util.concurrent.ConcurrentHashMap
import java.util.concurrent.TimeUnit
import java.util.concurrent.TimeoutException
import java.util.concurrent.atomic.AtomicInteger

// Serves the files of the package to the pages of one view, which the Lua of the app reads, since the package of a release is encrypted and no page reads it directly. The WebView asks for each file on a thread of its own, which waits for the answer of `respond` within a bound, so a request reaches Lua as the event `fileRequested`.
class WebViewFiles(private val request: HaylenViewRequest) {
    private val waiting = ConcurrentHashMap<Int, CompletableFuture<WebResourceResponse>>()
    private val next = AtomicInteger()

    fun serve(path: String): WebResourceResponse {
        val id = next.incrementAndGet()
        val answer = CompletableFuture<WebResourceResponse>()
        waiting[id] = answer
        request.send("fileRequested", JSONObject().put("request", id).put("path", path))
        return try {
            answer.get(WAIT_SECONDS, TimeUnit.SECONDS)
        } catch (timeout: TimeoutException) {
            response(504, "text/plain", "The app did not answer the request of the file \"$path\" within $WAIT_SECONDS seconds.".toByteArray())
        } finally {
            waiting.remove(id)
        }
    }

    fun respond(id: Int, status: Int, type: String?, bytes: ByteArray?) {
        waiting[id]?.complete(response(status, type ?: "application/octet-stream", bytes ?: ByteArray(0)))
    }

    // Ends every request that waits, once the view goes.
    fun close() {
        waiting.values.forEach { it.complete(response(410, "text/plain", ByteArray(0))) }
    }

    private fun response(status: Int, type: String, bytes: ByteArray): WebResourceResponse {
        val reason = if (status in 200..299) "OK" else "Error"
        return WebResourceResponse(type, null, status, reason, mapOf("Cache-Control" to "no-cache"), ByteArrayInputStream(bytes))
    }

    companion object {
        const val WAIT_SECONDS = 30L
    }
}
