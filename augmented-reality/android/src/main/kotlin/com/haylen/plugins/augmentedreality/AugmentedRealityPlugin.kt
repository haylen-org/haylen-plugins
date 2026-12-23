package com.haylen.plugins.augmentedreality

import androidx.appcompat.app.AppCompatActivity
import dev.haylen.plugin.HaylenPlugin
import dev.haylen.plugin.HaylenPluginContext

// Native part of the plugin of augmented reality on Android, which hands the object `ArCore` the context and the activity of the app. The sessions run in the engine part of the plugin, which asks that object for what ARCore offers to Java alone.
class AugmentedRealityPlugin : HaylenPlugin() {
    override fun start(context: HaylenPluginContext) {
        ArCore.start(context)
    }

    override fun stop(context: HaylenPluginContext) {
        ArCore.stop()
    }

    override fun onActivityResumed(activity: AppCompatActivity) {
        ArCore.resumed()
    }

    override fun onActivityPaused(activity: AppCompatActivity) {
        ArCore.paused()
    }
}
