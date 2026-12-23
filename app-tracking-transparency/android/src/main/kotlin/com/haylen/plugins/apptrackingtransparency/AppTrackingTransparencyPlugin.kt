package com.haylen.plugins.apptrackingtransparency

import com.haylen.plugins.systempermissions.Permission
import com.haylen.plugins.systempermissions.Permissions
import dev.haylen.plugin.HaylenFailure
import dev.haylen.plugin.HaylenPlugin
import dev.haylen.plugin.HaylenPluginContext

// Native part of the App Tracking Transparency plugin on Android. Android shows no prompt for tracking, so the permission `tracking`, which it registers through the System Permissions plugin, needs no permission of the manifest and answers `granted`. The advertising identifier of Android belongs to Google Play services, which this plugin does not bring, so `advertisingId` fails with the code `unsupported`.
class AppTrackingTransparencyPlugin : HaylenPlugin() {
    override fun start(context: HaylenPluginContext) {
        Permissions.add(context, Permission("tracking", "tracking across the apps and websites of other companies"))

        context.addHandler("advertisingId") { _, _ ->
            throw HaylenFailure("Android gives the advertising identifier through Google Play services, which the plugin \"app-tracking-transparency\" does not bring.", "unsupported", null)
        }
    }
}
