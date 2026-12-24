package com.haylen.plugins.devicelocation

import android.Manifest
import android.content.Intent
import android.content.pm.PackageManager
import androidx.core.content.ContextCompat
import com.haylen.plugins.systempermissions.Permissions
import dev.haylen.plugin.HaylenEmitOptions
import dev.haylen.plugin.HaylenFailure
import dev.haylen.plugin.HaylenPlugin
import dev.haylen.plugin.HaylenPluginContext
import dev.haylen.plugin.HaylenReply
import dev.haylen.plugin.HaylenRequirements
import org.json.JSONObject

// Native part of the Device Location plugin on Android: one fix of `LocationManager` or its updates, and the permissions `location`, `preciseLocation` and `backgroundLocation`. The `haylen` library creates it from the `meta-data` of its manifest, and loads it when the app process starts.
class DeviceLocationPlugin : HaylenPlugin() {
    private lateinit var context: HaylenPluginContext
    private lateinit var updates: LocationUpdates
    private var background = false

    // Counts the watches, the stops and the ends of apps, so a watch that waits for a permission learns that a later call took its place.
    private var requests = 0

    override fun start(context: HaylenPluginContext) {
        this.context = context
        updates = LocationUpdates(context.application()) { event, payload -> context.emit(event, payload, HaylenEmitOptions(false, event == "changed")) }

        Permissions.add(context, LocationPermissions.location)
        Permissions.add(context, LocationPermissions.preciseLocation)
        Permissions.add(context, LocationPermissions.backgroundLocation)

        // The updates end with the app that started them, while the plugin lives as long as the process.
        context.on("appStopping") { stopUpdates() }

        context.addHandler("current") { params, reply ->
            val options = params as JSONObject
            val precise = options.getBoolean("precise")
            requireDevice()
            Permissions.require(context, if (precise) "preciseLocation" else "location", reply) {
                updates.current(precise, options.getDouble("timeout"), reply)
            }
        }

        context.addHandler("watch") { params, reply ->
            val options = params as JSONObject
            val precise = options.getBoolean("precise")
            val inBackground = options.getBoolean("background")
            requireDevice()
            if (inBackground) {
                requireForegroundService()
            }
            requests += 1
            val request = requests
            Permissions.require(context, if (precise) "preciseLocation" else "location", reply) { watchWithLocation(request, precise, options, inBackground, reply) }
        }

        context.addHandler("stop") { _, reply ->
            stopUpdates()
            reply.success(null)
        }
    }

    private fun requireDevice() {
        if (!context.application().packageManager.hasSystemFeature(PackageManager.FEATURE_LOCATION)) {
            throw HaylenFailure("This device has no location.", "unsupported", null)
        }
    }

    // The foreground service that keeps a watch in the background needs the permissions that only the apps that watch in the background declare.
    private fun requireForegroundService() {
        val service = HaylenRequirements.Requirement.permission(Manifest.permission.FOREGROUND_SERVICE)
        val serviceLocation = HaylenRequirements.Requirement.permission(Manifest.permission.FOREGROUND_SERVICE_LOCATION)
        context.requirements().require(service, serviceLocation)
    }

    // A watch in the background asks for the location in the background once the app holds the location.
    private fun watchWithLocation(request: Int, precise: Boolean, options: JSONObject, inBackground: Boolean, reply: HaylenReply) {
        if (!inBackground) {
            watch(request, precise, options, false, reply)
            return
        }
        Permissions.require(context, "backgroundLocation", reply) { watch(request, precise, options, true, reply) }
    }

    private fun watch(request: Int, precise: Boolean, options: JSONObject, inBackground: Boolean, reply: HaylenReply) {
        if (request != requests) {
            reply.failure("The watch of the location stopped or started again before this one began.", "cancelled", null)
            return
        }

        updates.watch(precise, options.getDouble("distance").toFloat())
        stopService()

        if (inBackground) {
            val text = context.parameters().optString("backgroundNotification")
            val intent = Intent(context.application(), LocationWatchService::class.java).putExtra(LocationWatchService.TEXT, text)
            ContextCompat.startForegroundService(context.application(), intent)
            background = true
        }
        reply.success(null)
    }

    // The runtime stops the plugin once the app ended for good, so the updates and their service end.
    override fun stop(context: HaylenPluginContext) {
        stopUpdates()
    }

    private fun stopUpdates() {
        requests += 1
        updates.stop()
        stopService()
    }

    private fun stopService() {
        if (background) {
            context.application().stopService(Intent(context.application(), LocationWatchService::class.java))
            background = false
        }
    }
}
