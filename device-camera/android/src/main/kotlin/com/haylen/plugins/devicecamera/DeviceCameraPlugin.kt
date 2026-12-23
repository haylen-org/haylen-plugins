package com.haylen.plugins.devicecamera

import android.Manifest
import android.content.pm.PackageManager
import android.hardware.camera2.CameraManager
import android.os.Handler
import android.os.Looper
import com.haylen.plugins.systempermissions.Permission
import com.haylen.plugins.systempermissions.Permissions
import dev.haylen.plugin.HaylenFailure
import dev.haylen.plugin.HaylenHandlerOptions
import dev.haylen.plugin.HaylenPlugin
import dev.haylen.plugin.HaylenPluginContext
import dev.haylen.plugin.HaylenReply
import dev.haylen.plugin.HaylenVideoStream
import org.json.JSONObject

// Native part of the Device Camera plugin on Android: the cameras of Camera2 into the video stream `camera`, photos as JPEG bytes and the permission `camera`. The `haylen` library creates it from the `meta-data` of its manifest, and loads it when the app process starts.
class DeviceCameraPlugin : HaylenPlugin() {
    private lateinit var context: HaylenPluginContext
    // The handler of `takePhoto` reads the capture on a thread of the background.
    @Volatile
    private var capture: CameraCapture? = null
    // Counts the starts, stops and resets, so a start that waits for the permission or for the captures before it to close learns that a later call took its place.
    private var requests = 0
    // A capture opens only once the captures before it closed, so the start that waits for them runs once the last one did.
    private val mainThread = Handler(Looper.getMainLooper())
    private var closingCaptures = 0
    private var waitingStart: (() -> Unit)? = null

    override fun start(context: HaylenPluginContext) {
        this.context = context
        Permissions.add(context, Permission("camera", "the camera", Manifest.permission.CAMERA))

        // Every app that loads the Lua API sends `reset`, so a capture that an earlier app of the process left running stops.
        context.addHandler("reset") { _, reply ->
            requests += 1
            stopCapture()
            reply.success(null)
        }

        context.addHandler("cameras") { _, reply ->
            val cameras = cameraManager()
            Permissions.require(context, "camera", reply) { reply.success(CameraDevices.list(cameras)) }
        }

        context.addHandler("start") { params, reply ->
            val options = params as JSONObject
            val cameras = cameraManager()
            requests += 1
            val request = requests
            Permissions.require(context, "camera", reply) { startCurrent(request, cameras, options, reply) }
        }

        context.addHandler("stop") { _, reply ->
            requests += 1
            stopCapture()
            reply.success(null)
        }

        context.addHandler("takePhoto", HaylenHandlerOptions.BACKGROUND) { _, reply ->
            val running = capture ?: throw HaylenFailure("The camera is off. Call \"deviceCamera.start\" first.", "cameraOff", null)
            val photo = running.photo() ?: throw HaylenFailure("The camera has no frame yet.", "noFrame", null)
            reply.success(JSONObject().put("jpeg", photo.jpeg).put("width", photo.width).put("height", photo.height))
        }
    }

    // A device without a camera, such as most TVs, answers `unsupported` before it asks for the permission.
    private fun cameraManager(): CameraManager {
        val application = context.application()
        if (!application.packageManager.hasSystemFeature(PackageManager.FEATURE_CAMERA_ANY)) {
            throw HaylenFailure("This device has no camera.", "unsupported", null)
        }
        return application.getSystemService(CameraManager::class.java)
    }

    private fun startCurrent(request: Int, cameras: CameraManager, options: JSONObject, reply: HaylenReply) {
        if (request != requests) {
            reply.failure(kReplaced, "cancelled", null)
            return
        }

        stopCapture()
        if (closingCaptures > 0) {
            // The start that waited before this one runs now and fails, since this one took its place.
            waitingStart?.invoke()
            waitingStart = { startCurrent(request, cameras, options, reply) }
            return
        }

        start(cameras, options, reply)
    }

    private fun start(cameras: CameraManager, options: JSONObject, reply: HaylenReply) {
        val id = if (options.isNull("camera")) null else options.getString("camera")
        val facing = if (options.isNull("facing")) null else options.getString("facing")
        val camera = CameraDevices.find(cameras, id, facing)
        val stream = context.openVideoStream("camera", HaylenVideoStream.Options(HaylenVideoStream.Format.RGBA8, 0, 0))
        val rotation = CameraDevices.rotation(cameras, camera, context.activity())
        val size = CameraDevices.closestSize(cameras, camera, options.getInt("width"), options.getInt("height"))

        capture = CameraCapture(context.application(), camera, size, rotation, stream, { failure ->
            if (failure == null) {
                val started = CameraDevices.describe(cameras, camera)
                reply.success(started.put("width", rotation.width(size)).put("height", rotation.height(size)))
            } else {
                reply.failure(failure)
            }
        }, { message ->
            context.emit("stopped", JSONObject().put("message", message).put("code", "cameraFailed"))
        })
    }

    // The runtime stops the plugin once the app ended for good, so the camera turns off and a start that still waits for it ends.
    override fun stop(context: HaylenPluginContext) {
        requests += 1
        stopCapture()
    }

    private fun stopCapture() {
        val running = capture ?: return
        capture = null
        closingCaptures += 1
        running.stop { mainThread.post { captureClosed() } }
    }

    private fun captureClosed() {
        closingCaptures -= 1
        if (closingCaptures > 0) {
            return
        }

        val next = waitingStart
        waitingStart = null
        next?.invoke()
    }

    companion object {
        const val kReplaced = "The camera stopped or started again before this start ended."
    }
}
