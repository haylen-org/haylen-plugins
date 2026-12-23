package com.haylen.app.uitests

import android.content.ComponentName
import android.media.browse.MediaBrowser
import android.media.session.MediaController
import java.util.concurrent.LinkedBlockingQueue
import java.util.concurrent.TimeUnit
import org.junit.Assert.assertEquals
import org.junit.Assert.assertNotNull

// The media browser that a car connects to the media service of the app with, whose callbacks arrive on the main thread.
class MediaCar(private val test: HaylenUiTestCase) {
    companion object {
        const val SERVICE = "com.haylen.plugins.audioplayer.AudioPlayerService"
    }

    private val context = test.instrumentation.context
    private val connected = LinkedBlockingQueue<Boolean>()
    private var browser: MediaBrowser? = null

    val root: String
        get() = browser!!.root

    fun connect() {
        val callback = object : MediaBrowser.ConnectionCallback() {
            override fun onConnected() {
                connected.add(true)
            }

            override fun onConnectionFailed() {
                connected.add(false)
            }
        }
        test.instrumentation.runOnMainSync {
            browser = MediaBrowser(context, ComponentName(test.identifier, SERVICE), callback, null).also { it.connect() }
        }
        assertEquals("The media service of the app does not connect.", true, connected.poll(HaylenUiTestCase.TIMEOUT, TimeUnit.MILLISECONDS))
    }

    fun children(parent: String): List<MediaBrowser.MediaItem> {
        val loaded = LinkedBlockingQueue<List<MediaBrowser.MediaItem>>()
        val callback = object : MediaBrowser.SubscriptionCallback() {
            override fun onChildrenLoaded(parentId: String, children: List<MediaBrowser.MediaItem>) {
                loaded.add(children)
            }

            override fun onError(parentId: String) {
                loaded.add(emptyList())
            }
        }
        test.instrumentation.runOnMainSync { browser!!.subscribe(parent, callback) }
        val children = loaded.poll(HaylenUiTestCase.TIMEOUT, TimeUnit.MILLISECONDS)
        test.instrumentation.runOnMainSync { browser!!.unsubscribe(parent, callback) }
        assertNotNull("The app does not list the items of \"$parent\".", children)
        return children!!
    }

    fun controller(): MediaController = MediaController(context, browser!!.sessionToken)

    fun close() {
        test.instrumentation.runOnMainSync { browser?.disconnect() }
    }
}
