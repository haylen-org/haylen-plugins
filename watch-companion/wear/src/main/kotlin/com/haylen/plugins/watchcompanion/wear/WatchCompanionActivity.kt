package com.haylen.plugins.watchcompanion.wear

import android.os.Bundle
import androidx.activity.ComponentActivity
import androidx.activity.compose.setContent
import androidx.lifecycle.lifecycleScope

// The one activity of the watch app, which shows the screens of the phone while it is on screen.
class WatchCompanionActivity : ComponentActivity() {
    private lateinit var link: WatchCompanionLink

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        link = WatchCompanionLink(applicationContext, lifecycleScope)
        setContent { WatchCompanionScreens.App(link) }
    }

    override fun onStart() {
        super.onStart()
        link.start()
    }

    override fun onStop() {
        link.stop()
        super.onStop()
    }
}
