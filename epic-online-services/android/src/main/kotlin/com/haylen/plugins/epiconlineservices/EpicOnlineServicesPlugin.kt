package com.haylen.plugins.epiconlineservices

import android.app.Activity
import android.app.Application
import android.os.Bundle
import android.system.Os
import android.util.Log
import com.epicgames.mobile.eossdk.EOSSDK
import dev.haylen.plugin.HaylenPlugin
import dev.haylen.plugin.HaylenPluginContext

// Native part of the plugin of Epic Online Services on Android. The SDK takes the first activity of the app before it starts, which it opens the page of the account portal over, so the plugin loads the library of the SDK and hands it that activity as soon as the activity is created. Then it names the folders of the app in the environment of the process, the cache last, where the engine part reads them as it starts the SDK with the first engine after that, with the settings of the product that the engine hands it from the parameters of the plugin.
class EpicOnlineServicesPlugin : HaylenPlugin(), Application.ActivityLifecycleCallbacks {
    private lateinit var application: Application

    override fun start(context: HaylenPluginContext) {
        application = context.application()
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
        Os.setenv("HAYLEN_EOS_CACHE_DIRECTORY", application.cacheDir.resolve("haylen-epic-online-services").absolutePath, true)
    }

    private companion object {
        const val TAG = "haylen"
    }
}
