package com.haylen.plugins.localnetwork

import com.haylen.plugins.systempermissions.Permissions
import dev.haylen.plugin.HaylenPlugin
import dev.haylen.plugin.HaylenPluginContext
import org.json.JSONObject

// Native part of the Local Network plugin on Android: the permission `localNetwork`, the picker of the services of `NsdManager`, which hands the app the service the person picks without the permission, and the advertisement of a service of the app. The `haylen` library creates it from the `meta-data` of its manifest, and loads it when the app process starts.
class LocalNetworkPlugin : HaylenPlugin() {
    private lateinit var advertisement: LocalNetworkAdvertisement

    // Counts the advertisements, the stops and the ends of apps, so an advertisement that waits for the permission learns that a later call took its place.
    private var requests = 0

    override fun start(context: HaylenPluginContext) {
        val picker = LocalNetworkPicker(context.application())
        advertisement = LocalNetworkAdvertisement(context.application())

        Permissions.add(context, LocalNetworkPermission())

        // The advertisement ends with the app that started it, while the plugin lives as long as the process.
        context.on("appStopping") { stopAdvertising() }

        context.addHandler("pickService") { params, reply ->
            picker.pick((params as JSONObject).getString("type"), reply)
        }

        // A service of the app receives connections from the local network, which needs the permission on Android 17 and later.
        context.addHandler("advertise") { params, reply ->
            val options = params as JSONObject
            requests += 1
            val request = requests
            Permissions.require(context, "localNetwork", reply) {
                if (request != requests) {
                    reply.failure("The advertisement stopped or started again before the person answered.", "cancelled", null)
                    return@require
                }
                advertisement.start(options.getString("type"), options.getString("name"), options.getInt("port"), reply)
            }
        }

        context.addHandler("stopAdvertising") { _, reply ->
            stopAdvertising()
            reply.success(null)
        }
    }

    // The runtime stops the plugin once the app ended for good, so the advertisement ends.
    override fun stop(context: HaylenPluginContext) {
        stopAdvertising()
    }

    private fun stopAdvertising() {
        requests += 1
        advertisement.stop()
    }
}
