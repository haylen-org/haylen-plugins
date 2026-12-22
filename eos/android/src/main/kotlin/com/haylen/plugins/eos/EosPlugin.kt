package com.haylen.plugins.eos

import android.app.Activity
import android.app.Application
import android.os.Bundle
import android.system.Os
import android.util.Log
import com.epicgames.mobile.eossdk.EOSSDK
import dev.haylen.plugin.HaylenPlugin
import dev.haylen.plugin.HaylenPluginContext
import org.json.JSONObject

// Native part of the plugin of Epic Online Services on Android. The SDK takes the first activity of the app before it starts, which it opens the page of the account portal over, so the plugin loads the library of the SDK and hands it that activity as soon as the activity is created. Then it names the settings of the product and the folders of the app in the environment of the process, where the engine part reads them as it starts the SDK with the first engine, since the parameters of a plugin reach its engine part only through Lua.
class EosPlugin : HaylenPlugin(), Application.ActivityLifecycleCallbacks {
    private lateinit var application: Application
    private lateinit var parameters: JSONObject

    override fun start(context: HaylenPluginContext) {
        application = context.application()
        parameters = context.parameters()
        val activity = context.activity()
        if (activity != null) {
            startSdk(activity)
            return
        }

        application.registerActivityLifecycleCallbacks(this)
    }

    override fun onActivityCreated(activity: Activity, savedInstanceState: Bundle?) {
        application.unregisterActivityLifecycleCallbacks(this)
        startSdk(activity)
    }

    override fun onActivityStarted(activity: Activity) {}

    override fun onActivityResumed(activity: Activity) {}

    override fun onActivityPaused(activity: Activity) {}

    override fun onActivityStopped(activity: Activity) {}

    override fun onActivitySaveInstanceState(activity: Activity, outState: Bundle) {}

    override fun onActivityDestroyed(activity: Activity) {}

    private fun startSdk(activity: Activity) {
        try {
            System.loadLibrary("EOSSDK")
            EOSSDK.init(activity)
        } catch (failure: UnsatisfiedLinkError) {
            Log.w(TAG, "The library of Epic Online Services did not load, so the services of Epic are not there: ${failure.message}")
            return
        }

        Os.setenv("HAYLEN_EOS_INTERNAL_DIRECTORY", application.filesDir.absolutePath, true)
        Os.setenv("HAYLEN_EOS_EXTERNAL_DIRECTORY", application.getExternalFilesDir(null)?.absolutePath.orEmpty(), true)
        Os.setenv("HAYLEN_EOS_CACHE_DIRECTORY", application.cacheDir.resolve("haylen-eos").absolutePath, true)
        for ((parameter, variable) in SETTINGS) {
            Os.setenv(variable, parameters.optString(parameter), true)
        }
    }

    private companion object {
        const val TAG = "haylen"

        // Each parameter of the plugin and the variable of the environment that the engine part reads it from. The product ID goes last, since the engine part takes the settings from the environment once it holds the product ID.
        val SETTINGS = listOf(
            "productName" to "HAYLEN_EOS_PRODUCT_NAME",
            "sandboxId" to "HAYLEN_EOS_SANDBOX_ID",
            "deploymentId" to "HAYLEN_EOS_DEPLOYMENT_ID",
            "clientId" to "HAYLEN_EOS_CLIENT_ID",
            "clientSecret" to "HAYLEN_EOS_CLIENT_SECRET",
            "productId" to "HAYLEN_EOS_PRODUCT_ID",
        )
    }
}
