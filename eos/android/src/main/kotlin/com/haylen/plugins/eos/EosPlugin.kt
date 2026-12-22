package com.haylen.plugins.eos

import android.system.Os
import android.util.Log
import com.epicgames.mobile.eossdk.EOSSDK
import dev.haylen.plugin.HaylenPlugin
import dev.haylen.plugin.HaylenPluginContext

// Native part of the plugin of Epic Online Services on Android. It loads the library of the SDK and hands the SDK the context of the app before the engine part starts the SDK, and names the settings of the product and the folders of the app in the environment of the process, where the engine part reads them, since the parameters of a plugin reach its engine part only through Lua.
class EosPlugin : HaylenPlugin() {
    override fun start(context: HaylenPluginContext) {
        val application = context.application()
        val parameters = context.parameters()
        try {
            System.loadLibrary("EOSSDK")
            EOSSDK.init(application)
        } catch (failure: UnsatisfiedLinkError) {
            Log.w(TAG, "The library of Epic Online Services did not load, so the services of Epic are not there: ${failure.message}")
            return
        }

        for ((parameter, variable) in SETTINGS) {
            Os.setenv(variable, parameters.optString(parameter), true)
        }
        Os.setenv("HAYLEN_EOS_INTERNAL_DIRECTORY", application.filesDir.absolutePath, true)
        Os.setenv("HAYLEN_EOS_EXTERNAL_DIRECTORY", application.getExternalFilesDir(null)?.absolutePath.orEmpty(), true)
        Os.setenv("HAYLEN_EOS_CACHE_DIRECTORY", application.cacheDir.resolve("haylen-eos").absolutePath, true)
    }

    private companion object {
        const val TAG = "haylen"

        // Each parameter of the plugin and the variable of the environment that the engine part reads it from.
        val SETTINGS = listOf(
            "productName" to "HAYLEN_EOS_PRODUCT_NAME",
            "productId" to "HAYLEN_EOS_PRODUCT_ID",
            "sandboxId" to "HAYLEN_EOS_SANDBOX_ID",
            "deploymentId" to "HAYLEN_EOS_DEPLOYMENT_ID",
            "clientId" to "HAYLEN_EOS_CLIENT_ID",
            "clientSecret" to "HAYLEN_EOS_CLIENT_SECRET",
        )
    }
}
