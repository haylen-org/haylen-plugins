package com.haylen.plugins.devicemicrophone

import android.Manifest
import android.annotation.SuppressLint
import android.content.pm.PackageManager
import android.media.AudioFormat
import android.media.AudioRecord
import android.media.MediaRecorder
import android.util.Log
import com.haylen.plugins.systempermissions.Permission
import com.haylen.plugins.systempermissions.Permissions
import dev.haylen.plugin.HaylenAudioStream
import dev.haylen.plugin.HaylenFailure
import dev.haylen.plugin.HaylenPlugin
import dev.haylen.plugin.HaylenPluginContext
import dev.haylen.plugin.HaylenReply
import org.json.JSONObject

// Native part of the Device Microphone plugin on Android: `AudioRecord` as mono floats at the rate the app asks for, into an audio stream named after its rate, and the permission `microphone`. The `haylen` library creates it from the `meta-data` of its manifest, and loads it when the app process starts.
class DeviceMicrophonePlugin : HaylenPlugin() {
    private lateinit var context: HaylenPluginContext
    private var recording: Recording? = null

    // Counts the starts, the stops and the ends of apps, so a start that waits for the permission learns that a later call took its place.
    private var requests = 0

    override fun start(context: HaylenPluginContext) {
        this.context = context
        Permissions.add(context, Permission("microphone", "the microphone", Manifest.permission.RECORD_AUDIO))

        // The recording ends with the app that started it, while the plugin lives as long as the process.
        context.on("appStopping") { endRecording() }

        context.addHandler("start") { params, reply ->
            val sampleRate = (params as JSONObject).getInt("sampleRate")
            if (!context.application().packageManager.hasSystemFeature(PackageManager.FEATURE_MICROPHONE)) {
                throw HaylenFailure("This device has no microphone.", "unsupported", null)
            }
            requests += 1
            val request = requests
            Permissions.require(context, "microphone", reply) { start(request, sampleRate, reply) }
        }

        context.addHandler("stop") { _, reply ->
            endRecording()
            reply.success(null)
        }
    }

    private fun start(request: Int, sampleRate: Int, reply: HaylenReply) {
        if (request != requests) {
            reply.failure("The microphone stopped or started again before this start ended.", "cancelled", null)
            return
        }

        stopRecording()
        val record = Recording.open(sampleRate) ?: throw HaylenFailure("The microphone of this device does not record mono samples at $sampleRate Hz.", "microphoneFailed", null)
        val name = "microphone-$sampleRate"
        val stream = context.openAudioStream(name, HaylenAudioStream.Options(sampleRate, 1, HaylenAudioStream.Format.FLOAT32, sampleRate))
        recording = Recording(record, stream, sampleRate) { message ->
            context.emit("stopped", JSONObject().put("message", message).put("code", "microphoneFailed"))
        }
        reply.success(JSONObject().put("sampleRate", sampleRate).put("channels", 1).put("stream", name))
    }

    // The runtime stops the plugin once the app ended for good, so the microphone closes.
    override fun stop(context: HaylenPluginContext) {
        endRecording()
    }

    private fun endRecording() {
        requests += 1
        stopRecording()
    }

    private fun stopRecording() {
        recording?.stop()
        recording = null
    }

    // The recording of `AudioRecord`, whose mono floats a thread of its own reads in blocks of a hundredth of a second and pushes into the stream. A read that fails, such as when the audio system takes the input away, ends the thread and calls `failed` with the reason.
    private class Recording(private val record: AudioRecord, private val stream: HaylenAudioStream, sampleRate: Int, private val failed: (String) -> Unit) {
        @Volatile
        private var running = true

        private val thread = Thread({ read(sampleRate) }, "microphone-recording")

        init {
            thread.start()
        }

        // A read returns within a hundredth of a second, so the thread ends at once and the next recording finds the microphone free.
        fun stop() {
            running = false
            thread.join()
        }

        private fun read(sampleRate: Int) {
            val block = FloatArray(sampleRate / 100)
            record.startRecording()
            while (running) {
                val frames = record.read(block, 0, block.size, AudioRecord.READ_BLOCKING)
                if (frames < 0) {
                    val reason = "The microphone stopped with the error $frames of AudioRecord."
                    Log.w("device-microphone", reason)
                    failed(reason)
                    break
                }
                stream.push(block, frames)
            }
            record.stop()
            record.release()
        }

        companion object {
            // Returns a recorder of the microphone at the rate, or nothing when the device does not record at it, such as an emulator without audio input.
            @SuppressLint("MissingPermission")
            fun open(sampleRate: Int): AudioRecord? {
                val minimum = AudioRecord.getMinBufferSize(sampleRate, AudioFormat.CHANNEL_IN_MONO, AudioFormat.ENCODING_PCM_FLOAT)
                if (minimum <= 0) {
                    return null
                }
                val record = AudioRecord(MediaRecorder.AudioSource.MIC, sampleRate, AudioFormat.CHANNEL_IN_MONO, AudioFormat.ENCODING_PCM_FLOAT, maxOf(minimum, sampleRate / 5 * 4))
                if (record.state == AudioRecord.STATE_INITIALIZED) {
                    return record
                }
                record.release()
                return null
            }
        }
    }
}
