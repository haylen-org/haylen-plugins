package com.haylen.plugins.audioplayer

import android.app.Application
import android.app.NotificationChannel
import android.app.NotificationManager
import android.content.ComponentName
import android.os.Build
import android.os.Handler
import android.os.Looper
import androidx.annotation.OptIn
import androidx.media3.common.AudioAttributes
import androidx.media3.common.C
import androidx.media3.common.MediaItem
import androidx.media3.common.PlaybackException
import androidx.media3.common.Player
import androidx.media3.common.util.UnstableApi
import androidx.media3.database.StandaloneDatabaseProvider
import androidx.media3.datasource.DefaultDataSource
import androidx.media3.datasource.DefaultHttpDataSource
import androidx.media3.datasource.cache.CacheDataSource
import androidx.media3.datasource.cache.LeastRecentlyUsedCacheEvictor
import androidx.media3.datasource.cache.SimpleCache
import androidx.media3.exoplayer.ExoPlayer
import androidx.media3.exoplayer.source.DefaultMediaSourceFactory
import androidx.media3.session.MediaController
import androidx.media3.session.MediaLibraryService
import androidx.media3.session.SessionToken
import com.google.common.util.concurrent.ListenableFuture
import dev.haylen.plugin.HaylenPluginContext
import org.json.JSONArray
import org.json.JSONObject
import java.io.File
import kotlin.math.roundToLong

// The player of the process on the main thread: the ExoPlayer that plays remote items and files of the app with a cache on the device, the player that stands for the mixer of the app, and the media session of `AudioPlayerService`, whose player is one of them. It lives as long as the process, so the queue keeps playing while the app restarts or runs without an activity, and the plugin of each app that starts attaches to it.
@OptIn(UnstableApi::class)
object AudioPlayerHub {
    const val CHANNEL = "audio-player"
    private const val PROGRESS_INTERVAL = 500L

    var context: HaylenPluginContext? = null
        private set
    var session: MediaLibraryService.MediaLibrarySession? = null

    lateinit var exo: ExoPlayer
        private set
    lateinit var mixer: AudioPlayerMixer
        private set
    private lateinit var commands: AudioPlayerCommands
    private var controller: ListenableFuture<MediaController>? = null
    private var mixerShown = false
    private val handler = Handler(Looper.getMainLooper())

    private val progress = object : Runnable {
        override fun run() {
            emit("progress", JSONObject().put("position", exo.currentPosition / 1000.0).put("duration", duration()).put("buffered", exo.bufferedPosition / 1000.0))
            if (exo.isPlaying) {
                handler.postDelayed(this, PROGRESS_INTERVAL)
            }
        }
    }

    private val listener = object : Player.Listener {
        override fun onEvents(player: Player, events: Player.Events) {
            emit("status", status())
            handler.removeCallbacks(progress)
            if (player.isPlaying) {
                handler.postDelayed(progress, PROGRESS_INTERVAL)
            }
        }

        override fun onPlayerError(error: PlaybackException) {
            emit("failed", JSONObject().put("index", exo.currentMediaItemIndex).put("code", "failed").put("message", error.message ?: "The item could not be played."))
        }
    }

    // The player that the media session shows.
    val player: Player
        get() = if (mixerShown) mixer else commands

    fun start(pluginContext: HaylenPluginContext) {
        context = pluginContext
        prepare(pluginContext.application())
        val application = pluginContext.application()
        controller = MediaController.Builder(application, SessionToken(application, ComponentName(application, AudioPlayerService::class.java))).buildAsync()
    }

    fun stop() {
        controller?.let(MediaController::releaseFuture)
        controller = null
        context = null
    }

    // Makes the players once for the process, also when a car starts the media service before any plugin started.
    fun prepare(application: Application) {
        if (::exo.isInitialized) {
            return
        }

        val parameters = context?.parameters() ?: JSONObject()
        val manager = application.getSystemService(NotificationManager::class.java)
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.O && manager.getNotificationChannel(CHANNEL) == null) {
            manager.createNotificationChannel(NotificationChannel(CHANNEL, parameters.optString("channelName", "Playback"), NotificationManager.IMPORTANCE_LOW))
        }

        val evictor = LeastRecentlyUsedCacheEvictor(parameters.optLong("cacheSize", 268435456L))
        val cache = SimpleCache(File(application.cacheDir, "audio-player"), evictor, StandaloneDatabaseProvider(application))
        val upstream = DefaultDataSource.Factory(application, DefaultHttpDataSource.Factory().setAllowCrossProtocolRedirects(true))
        val sources = CacheDataSource.Factory().setCache(cache).setUpstreamDataSourceFactory(upstream)
        val attributes = AudioAttributes.Builder().setUsage(C.USAGE_MEDIA).setContentType(C.AUDIO_CONTENT_TYPE_MUSIC).build()

        // The audio focus belongs to the audio session of the engine, which the Lua API asks for while the queue plays, so the mixer of the app yields to the player as the app says.
        exo = ExoPlayer.Builder(application)
            .setMediaSourceFactory(DefaultMediaSourceFactory(sources))
            .setAudioAttributes(attributes, false)
            .setHandleAudioBecomingNoisy(true)
            .setWakeMode(C.WAKE_MODE_NETWORK)
            .build()
        exo.addListener(listener)
        commands = AudioPlayerCommands(exo)
        mixer = AudioPlayerMixer()
    }

    fun emit(event: String, payload: Any) {
        context?.emit(event, payload)
    }

    // The status of the queue as the Lua API reads it, with the index counting from 0 and -1 without an item.
    fun status(): JSONObject {
        val state = when {
            exo.mediaItemCount == 0 -> "idle"
            exo.playbackState == Player.STATE_ENDED -> "ended"
            exo.playWhenReady -> "playing"
            else -> "paused"
        }
        return JSONObject()
            .put("state", state)
            .put("buffering", exo.playbackState == Player.STATE_BUFFERING)
            .put("index", if (exo.mediaItemCount == 0) -1 else exo.currentMediaItemIndex)
            .put("position", exo.currentPosition / 1000.0)
            .put("duration", duration())
            .put("rate", exo.playbackParameters.speed.toDouble())
            .put("repeat", repeatName(exo.repeatMode))
            .put("shuffle", exo.shuffleModeEnabled)
    }

    fun items(): JSONArray {
        val list = JSONArray()
        for (index in 0 until exo.mediaItemCount) {
            list.put(AudioPlayerItems.fields(exo.getMediaItemAt(index)))
        }
        return list
    }

    private fun duration(): Double = if (exo.duration == C.TIME_UNSET) 0.0 else exo.duration / 1000.0

    // The player of the platform plays the queue, so the session shows it again.
    fun usePlatform() {
        if (!mixerShown) {
            return
        }
        mixerShown = false
        mixer.clear()
        session?.player = commands
    }

    // The mixer plays the queue, so the player of the platform stops and the session shows the mixer.
    fun useMixer() {
        if (mixerShown) {
            return
        }
        mixerShown = true
        exo.stop()
        exo.clearMediaItems()
        session?.player = mixer
    }

    fun setQueue(items: List<MediaItem>, index: Int, position: Double, play: Boolean) {
        usePlatform()
        exo.setMediaItems(items, index, (position * 1000.0).roundToLong())
        exo.prepare()
        exo.playWhenReady = play
    }

    // A play after the end of the queue starts the queue again from its first item, and a play after a failure prepares the item again.
    fun play() {
        if (exo.playbackState == Player.STATE_ENDED) {
            exo.seekTo(0, 0)
        }
        if (exo.playbackState == Player.STATE_IDLE) {
            exo.prepare()
        }
        exo.play()
    }

    // A stop keeps the queue and goes back to the start of the current item.
    fun stopQueue() {
        exo.pause()
        exo.seekTo(exo.currentMediaItemIndex, 0)
    }

    fun repeatMode(name: String): Int = when (name) {
        "one" -> Player.REPEAT_MODE_ONE
        "all" -> Player.REPEAT_MODE_ALL
        else -> Player.REPEAT_MODE_OFF
    }

    fun repeatName(mode: Int): String = when (mode) {
        Player.REPEAT_MODE_ONE -> "one"
        Player.REPEAT_MODE_ALL -> "all"
        else -> "off"
    }
}
