package com.haylen.plugins.augmentedreality

import android.hardware.display.DisplayManager
import android.view.Display
import android.view.Surface
import com.google.ar.core.ArCoreApk
import com.google.ar.core.exceptions.UnavailableDeviceNotCompatibleException
import com.google.ar.core.exceptions.UnavailableUserDeclinedInstallationException
import com.haylen.plugins.systempermissions.Permissions
import dev.haylen.plugin.HaylenPluginContext

// What ARCore offers to Java alone, which the engine part of the plugin calls by these names from the thread of its frames: whether the device runs ARCore, the prompt of the camera, the install of Google Play Services for AR and how far the display turned. Every answer comes later from the main thread.
object ArCore {
    @Volatile
    private var context: HaylenPluginContext? = null

    // The rest of the state belongs to the main thread: whether the activity is in front, and what waits for it to come back, such as from the page of the Play Store.
    private var inFront = false
    private val waiting = ArrayDeque<() -> Unit>()

    internal fun start(value: HaylenPluginContext) {
        context = value
    }

    internal fun stop() {
        context = null
        inFront = false
        waiting.clear()
    }

    internal fun resumed() {
        inFront = true
        val next = waiting.toList()
        waiting.clear()
        next.forEach { it() }
    }

    internal fun paused() {
        inFront = false
    }

    // Answers whether a session would open, without a prompt: `PROMPT` where the person first lets the app use the camera or installs Google Play Services for AR.
    @JvmStatic
    fun askSupport(): ArCoreAnswer {
        val answer = ArCoreAnswer()
        checkDevice(answer) { _, installed ->
            Permissions.state(CAMERA_PLUGIN, CAMERA) { state, message, _ ->
                when (state) {
                    "granted" -> answer.give(if (installed) ArCoreAnswer.GRANTED else ArCoreAnswer.PROMPT, "")
                    "denied" -> answer.give(ArCoreAnswer.DENIED, message)
                    "unsupported" -> answer.give(ArCoreAnswer.UNSUPPORTED, message)
                    else -> answer.give(ArCoreAnswer.PROMPT, "")
                }
            }
        }
        return answer
    }

    // Asks the person for the camera and then for Google Play Services for AR, each where the device lacks it, and answers `GRANTED` once a session may open.
    @JvmStatic
    fun askAccess(): ArCoreAnswer {
        val answer = ArCoreAnswer()
        checkDevice(answer) { plugin, _ ->
            Permissions.request(CAMERA_PLUGIN, CAMERA) { state, message, _ ->
                when (state) {
                    "granted" -> whenInFront { install(plugin, answer, true) }
                    "unsupported" -> answer.give(ArCoreAnswer.UNSUPPORTED, message)
                    "unknown" -> answer.give(ArCoreAnswer.FAILED, "No activity shows the app, so Android cannot show the prompt for the camera.")
                    else -> answer.give(ArCoreAnswer.DENIED, message)
                }
            }
        }
        return answer
    }

    // How far the display turned, a constant of `android.view.Surface`, by which ARCore turns the image of the camera.
    @JvmStatic
    fun getRotation(): Int {
        val displays = context?.application()?.getSystemService(DisplayManager::class.java)
        return displays?.getDisplay(Display.DEFAULT_DISPLAY)?.rotation ?: Surface.ROTATION_0
    }

    // Goes on with whether Google Play Services for AR is installed, on the main thread, and answers a device that does not run them. The first check of a device may ask Google over the network.
    private fun checkDevice(answer: ArCoreAnswer, supported: (HaylenPluginContext, Boolean) -> Unit) {
        val plugin = context
        if (plugin == null) {
            answer.give(ArCoreAnswer.FAILED, "The Android part of the plugin \"augmented-reality\" did not start, as the log of the device tells.")
            return
        }

        plugin.runOnMainThread {
            ArCoreApk.getInstance().checkAvailabilityAsync(plugin.application()) { availability ->
                when {
                    availability.isSupported -> plugin.runOnMainThread { supported(plugin, availability == ArCoreApk.Availability.SUPPORTED_INSTALLED) }
                    availability.isUnsupported -> answer.give(ArCoreAnswer.UNSUPPORTED, UNSUPPORTED_DEVICE)
                    else -> answer.give(ArCoreAnswer.UNSUPPORTED, "ARCore could not tell whether it supports this device, which it asks Google the first time. Try again with a connection to the internet.")
                }
            }
        }
    }

    // ARCore asks for its install once with `asking`, which leaves the app for the Play Store, and tells how it ended once the activity is back in front.
    private fun install(plugin: HaylenPluginContext, answer: ArCoreAnswer, asking: Boolean) {
        val activity = plugin.activity()
        if (activity == null) {
            answer.give(ArCoreAnswer.FAILED, "No activity shows the app, so ARCore cannot ask the person to install Google Play Services for AR.")
            return
        }

        try {
            when (ArCoreApk.getInstance().requestInstall(activity, asking)) {
                ArCoreApk.InstallStatus.INSTALLED -> answer.give(ArCoreAnswer.GRANTED, "")
                else -> waiting.add { install(plugin, answer, false) }
            }
        } catch (_: UnavailableUserDeclinedInstallationException) {
            answer.give(ArCoreAnswer.DENIED, "The person did not install Google Play Services for AR, which augmented reality needs. Another request asks again.")
        } catch (_: UnavailableDeviceNotCompatibleException) {
            answer.give(ArCoreAnswer.UNSUPPORTED, UNSUPPORTED_DEVICE)
        } catch (error: RuntimeException) {
            answer.give(ArCoreAnswer.FAILED, "ARCore could not install Google Play Services for AR: ${error.message}")
        }
    }

    // The prompt of the camera answers before its activity gives way to the one of the app, which ARCore needs in front.
    private fun whenInFront(next: () -> Unit) {
        if (inFront) {
            next()
        } else {
            waiting.add(next)
        }
    }

    private const val CAMERA_PLUGIN = "device-camera"
    private const val CAMERA = "camera"
    private const val UNSUPPORTED_DEVICE = "This device runs no augmented reality, since Google did not certify it for ARCore."
}
