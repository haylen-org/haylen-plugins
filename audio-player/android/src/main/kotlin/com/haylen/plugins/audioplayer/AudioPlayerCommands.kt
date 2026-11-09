package com.haylen.plugins.audioplayer

import androidx.annotation.OptIn
import androidx.media3.common.ForwardingPlayer
import androidx.media3.common.PlaybackParameters
import androidx.media3.common.Player
import androidx.media3.common.util.UnstableApi
import org.json.JSONObject

// The player of the media session while the player of the platform plays the queue: it hands every command of the media notification, Android Auto, Android Automotive OS, Wear OS and the assistant to the player, and tells the app each one as the event `command`, while the calls of the Lua API reach the player without this.
@OptIn(UnstableApi::class)
class AudioPlayerCommands(player: Player) : ForwardingPlayer(player) {
    override fun play() {
        tell("play")
        super.play()
    }

    override fun pause() {
        tell("pause")
        super.pause()
    }

    override fun stop() {
        tell("stop")
        super.stop()
    }

    override fun seekToNext() {
        tell("next")
        super.seekToNext()
    }

    override fun seekToNextMediaItem() {
        tell("next")
        super.seekToNextMediaItem()
    }

    override fun seekToPrevious() {
        tell("previous")
        super.seekToPrevious()
    }

    override fun seekToPreviousMediaItem() {
        tell("previous")
        super.seekToPreviousMediaItem()
    }

    override fun seekTo(positionMs: Long) {
        tell("seek", JSONObject().put("position", positionMs / 1000.0))
        super.seekTo(positionMs)
    }

    override fun seekTo(mediaItemIndex: Int, positionMs: Long) {
        tell("skipTo", JSONObject().put("index", mediaItemIndex).put("position", positionMs.coerceAtLeast(0) / 1000.0))
        super.seekTo(mediaItemIndex, positionMs)
    }

    override fun setPlaybackSpeed(speed: Float) {
        tell("setRate", JSONObject().put("rate", speed.toDouble()))
        super.setPlaybackSpeed(speed)
    }

    override fun setPlaybackParameters(playbackParameters: PlaybackParameters) {
        tell("setRate", JSONObject().put("rate", playbackParameters.speed.toDouble()))
        super.setPlaybackParameters(playbackParameters)
    }

    override fun setRepeatMode(repeatMode: Int) {
        tell("setRepeat", JSONObject().put("repeat", AudioPlayerHub.repeatName(repeatMode)))
        super.setRepeatMode(repeatMode)
    }

    override fun setShuffleModeEnabled(shuffleModeEnabled: Boolean) {
        tell("setShuffle", JSONObject().put("shuffle", shuffleModeEnabled))
        super.setShuffleModeEnabled(shuffleModeEnabled)
    }

    private fun tell(name: String, payload: JSONObject = JSONObject()) {
        AudioPlayerHub.emit("command", payload.put("command", name))
    }
}
