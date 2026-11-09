package com.haylen.plugins.audioplayer

import android.os.Looper
import androidx.annotation.OptIn
import androidx.media3.common.C
import androidx.media3.common.MediaItem
import androidx.media3.common.PlaybackParameters
import androidx.media3.common.Player
import androidx.media3.common.SimpleBasePlayer
import androidx.media3.common.util.UnstableApi
import com.google.common.util.concurrent.Futures
import com.google.common.util.concurrent.ListenableFuture
import org.json.JSONArray
import org.json.JSONObject
import kotlin.math.roundToLong

// The player of the media session while the mixer of the app plays the queue. It shows what the Lua API tells with `showMixer`, so the media notification, Android Auto, Android Automotive OS, Wear OS and the assistant show the mixer like any player, and it sends every command of theirs to the Lua of the app, which plays it and tells the new state.
@OptIn(UnstableApi::class)
class AudioPlayerMixer : SimpleBasePlayer(Looper.getMainLooper()) {
    private val commands = Player.Commands.Builder().addAll(
        COMMAND_PLAY_PAUSE,
        COMMAND_STOP,
        COMMAND_SEEK_TO_NEXT,
        COMMAND_SEEK_TO_NEXT_MEDIA_ITEM,
        COMMAND_SEEK_TO_PREVIOUS,
        COMMAND_SEEK_TO_PREVIOUS_MEDIA_ITEM,
        COMMAND_SEEK_IN_CURRENT_MEDIA_ITEM,
        COMMAND_SEEK_TO_MEDIA_ITEM,
        COMMAND_SEEK_BACK,
        COMMAND_SEEK_FORWARD,
        COMMAND_SET_SPEED_AND_PITCH,
        COMMAND_SET_REPEAT_MODE,
        COMMAND_SET_SHUFFLE_MODE,
        COMMAND_SET_MEDIA_ITEM,
        COMMAND_CHANGE_MEDIA_ITEMS,
        COMMAND_GET_CURRENT_MEDIA_ITEM,
        COMMAND_GET_TIMELINE,
        COMMAND_GET_METADATA,
    ).build()

    private var shown: JSONObject? = null
    private var item: MediaItem? = null

    // Takes the state that the Lua API sends, with the item only when it changed.
    fun show(payload: JSONObject) {
        payload.optJSONObject("item")?.let { item = AudioPlayerItems.item(it, payload.optInt("index")) }
        shown = payload
        invalidateState()
    }

    fun clear() {
        shown = null
        item = null
        invalidateState()
    }

    // The playlist holds as many entries as the queue, of which the current one carries what the controls show.
    override fun getState(): State {
        val builder = State.Builder().setAvailableCommands(commands)
        val payload = shown
        val current = item
        if (payload == null || current == null || payload.optString("state") == "idle") {
            return builder.setPlaybackState(STATE_IDLE).build()
        }

        val index = payload.optInt("index").coerceAtLeast(0)
        val count = payload.optInt("count").coerceAtLeast(index + 1)
        val durationUs = (payload.optDouble("duration", 0.0) * 1_000_000.0).roundToLong()
        val playlist = List(count) { entry ->
            val data = MediaItemData.Builder(entry)
            if (entry == index) {
                data.setMediaItem(current).setDurationUs(if (durationUs > 0) durationUs else C.TIME_UNSET).setIsSeekable(durationUs > 0).setIsDynamic(durationUs <= 0)
            } else {
                data.setMediaItem(MediaItem.Builder().setMediaId("audio-player.mixer.$entry").build())
            }
            data.build()
        }

        val state = payload.optString("state")
        val rate = payload.optDouble("rate", 1.0).toFloat()
        val positionMs = (payload.optDouble("position", 0.0) * 1000.0).roundToLong()
        val playing = state == "playing"
        return builder
            .setPlaylist(playlist)
            .setCurrentMediaItemIndex(index)
            .setContentPositionMs(if (playing) PositionSupplier.getExtrapolating(positionMs, rate) else PositionSupplier.getConstant(positionMs))
            .setPlayWhenReady(playing, PLAY_WHEN_READY_CHANGE_REASON_USER_REQUEST)
            .setPlaybackState(if (state == "ended") STATE_ENDED else STATE_READY)
            .setPlaybackParameters(PlaybackParameters(rate))
            .setRepeatMode(AudioPlayerHub.repeatMode(payload.optString("repeat")))
            .setShuffleModeEnabled(payload.optBoolean("shuffle"))
            .build()
    }

    override fun handleSetPlayWhenReady(playWhenReady: Boolean): ListenableFuture<*> = command(if (playWhenReady) "play" else "pause")

    override fun handleStop(): ListenableFuture<*> = command("stop")

    override fun handleSeek(mediaItemIndex: Int, positionMs: Long, seekCommand: Int): ListenableFuture<*> = when (seekCommand) {
        COMMAND_SEEK_TO_NEXT, COMMAND_SEEK_TO_NEXT_MEDIA_ITEM -> command("next")
        COMMAND_SEEK_TO_PREVIOUS, COMMAND_SEEK_TO_PREVIOUS_MEDIA_ITEM -> command("previous")
        COMMAND_SEEK_TO_MEDIA_ITEM, COMMAND_SEEK_TO_DEFAULT_POSITION -> command("skipTo", JSONObject().put("index", mediaItemIndex).put("position", positionMs.coerceAtLeast(0) / 1000.0))
        else -> command("seek", JSONObject().put("position", positionMs.coerceAtLeast(0) / 1000.0))
    }

    override fun handleSetPlaybackParameters(playbackParameters: PlaybackParameters): ListenableFuture<*> = command("setRate", JSONObject().put("rate", playbackParameters.speed.toDouble()))

    override fun handleSetRepeatMode(repeatMode: Int): ListenableFuture<*> = command("setRepeat", JSONObject().put("repeat", AudioPlayerHub.repeatName(repeatMode)))

    override fun handleSetShuffleModeEnabled(shuffleModeEnabled: Boolean): ListenableFuture<*> = command("setShuffle", JSONObject().put("shuffle", shuffleModeEnabled))

    // A browser picked items of the library that the mixer plays.
    override fun handleSetMediaItems(mediaItems: MutableList<MediaItem>, startIndex: Int, startPositionMs: Long): ListenableFuture<*> {
        val ids = JSONArray()
        for (entry in mediaItems) {
            ids.put(entry.mediaId)
        }
        val index = if (startIndex == C.INDEX_UNSET) 0 else startIndex
        val position = if (startPositionMs == C.TIME_UNSET) 0.0 else startPositionMs / 1000.0
        return command("playFromLibrary", JSONObject().put("ids", ids).put("index", index).put("position", position))
    }

    private fun command(name: String, payload: JSONObject = JSONObject()): ListenableFuture<*> {
        AudioPlayerHub.emit("command", payload.put("command", name))
        return Futures.immediateVoidFuture()
    }
}
