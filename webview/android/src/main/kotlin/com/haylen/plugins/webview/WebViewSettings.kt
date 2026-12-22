package com.haylen.plugins.webview

import android.net.Uri
import org.json.JSONObject

// The settings of one web view, which the Lua module checked and hands the view in the parameters of its node: the page to open, the origins that the view opens, what happens to the others, the transparent background and the script that gives every page `window.haylen`.
class WebViewSettings(params: JSONObject) {
    // An origin that the view opens, with its subdomains when `subdomains` is true.
    class Origin(val scheme: String, val host: String, val port: Int?, val subdomains: Boolean) {
        fun matches(uri: Uri): Boolean {
            val scheme = uri.scheme?.lowercase() ?: return false
            val host = uri.host?.lowercase() ?: return false
            if (scheme != this.scheme) {
                return false
            }
            val sameHost = host == this.host || (subdomains && host.endsWith(".${this.host}"))
            val uriPort = if (uri.port != -1) uri.port else DEFAULT_PORTS[scheme]
            return sameHost && (port == null || uriPort == port)
        }
    }

    val page: JSONObject = params.optJSONObject("page") ?: JSONObject().put("url", "about:blank")
    val allow: List<Origin>? = params.optJSONArray("allow")?.let { list ->
        List(list.length()) { index ->
            val origin = list.getJSONObject(index)
            Origin(origin.getString("scheme"), origin.getString("host"), if (origin.has("port")) origin.getInt("port") else null, origin.optBoolean("subdomains"))
        }
    }
    val opensExternal = params.optString("external", "browser") != "block"
    val transparent = params.optBoolean("transparent")
    val script: String = params.optString("script")

    // Whether the view opens the address itself: the pages of the package and of the text of a page always, and the addresses of the web that `allow` holds, or every one without a list.
    fun allows(uri: Uri): Boolean {
        val scheme = uri.scheme?.lowercase() ?: ""
        if (scheme in LOCAL_SCHEMES || isPackage(uri)) {
            return true
        }
        val origins = allow ?: return scheme == "http" || scheme == "https"
        return origins.any { it.matches(uri) }
    }

    companion object {
        // The origin of the files of the package, which Android keeps for apps that serve their own files, so no page of the web shares it.
        const val PACKAGE_HOST = "appassets.androidplatform.net"
        val DEFAULT_PORTS = mapOf("http" to 80, "https" to 443)
        val LOCAL_SCHEMES = setOf("about", "data", "blob")

        fun isPackage(uri: Uri): Boolean = uri.scheme == "https" && uri.host == PACKAGE_HOST

        // The address of a file of the package, which the view serves from the Lua of the app.
        fun packageUrl(path: String): String = Uri.Builder().scheme("https").authority(PACKAGE_HOST).path("/$path").build().toString()
    }
}
