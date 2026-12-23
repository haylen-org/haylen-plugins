package com.haylen.plugins.systempermissions

import android.os.Bundle
import androidx.appcompat.app.AppCompatActivity
import dev.haylen.plugin.HaylenPlugin
import dev.haylen.plugin.HaylenPluginContext

// Native part of the System Permissions plugin on Android. The `haylen` library creates it from the `meta-data` of its manifest and starts it when the app process starts, and it adds the launcher of the prompts of the permissions to every activity before the activity starts.
class SystemPermissionsPlugin : HaylenPlugin() {
    override fun start(context: HaylenPluginContext) {
        Permissions.start(context)
    }

    override fun onActivityCreated(activity: AppCompatActivity, savedInstanceState: Bundle?) {
        Permissions.activityCreated(activity, savedInstanceState)
    }
}
