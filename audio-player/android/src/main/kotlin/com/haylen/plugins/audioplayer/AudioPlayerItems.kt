package com.haylen.plugins.audioplayer

import android.net.Uri
import androidx.media3.common.MediaItem
import androidx.media3.common.MediaMetadata
import org.json.JSONArray
import org.json.JSONObject
import java.io.File
import kotlin.math.roundToLong

// Turns the items and the nodes of the library that the Lua API sends into the media items of Media3, and back.
object AudioPlayerItems {
    // The id of an item that the app gives none, which the queue tells apart by its place.
    private const val ANONYMOUS = "audio-player.item."

    // An item of the queue, `{id, title, artist, album, duration, artwork, artworkUrl, url, file}`, whose media the player of the platform plays.
    fun item(fields: JSONObject, position: Int): MediaItem {
        val builder = MediaItem.Builder()
            .setMediaId(fields.optString("id").ifEmpty { ANONYMOUS + position })
            .setMediaMetadata(metadata(fields, browsable = false, playable = true))
        uri(fields)?.let(builder::setUri)
        return builder.build()
    }

    fun items(list: JSONArray): List<MediaItem> = List(list.length()) { item(list.getJSONObject(it), it) }

    // A node of the library, a folder to browse or an item to play, with the mark `mixer` of an item that the mixer of the app plays, which carries no address.
    fun node(fields: JSONObject): MediaItem {
        val playable = fields.optBoolean("playable")
        val builder = MediaItem.Builder()
            .setMediaId(fields.getString("id"))
            .setMediaMetadata(metadata(fields, fields.optBoolean("browsable"), playable))
        if (playable && !fields.optBoolean("mixer")) {
            uri(fields)?.let(builder::setUri)
        }
        return builder.build()
    }

    fun nodes(list: JSONArray): List<MediaItem> = List(list.length()) { node(list.getJSONObject(it)) }

    // Whether the mixer of the app plays the media item, which then has no address for the player of the platform.
    fun mixes(item: MediaItem): Boolean = item.localConfiguration == null

    // The item as the Lua API reads it back, such as when the app attaches to a queue that a car started.
    fun fields(item: MediaItem): JSONObject {
        val metadata = item.mediaMetadata
        val fields = JSONObject()
            .put("id", item.mediaId)
            .put("title", metadata.title?.toString() ?: "")
            .put("artist", metadata.artist?.toString() ?: "")
            .put("album", metadata.albumTitle?.toString() ?: "")
            .put("duration", (metadata.durationMs ?: 0L) / 1000.0)
        val uri = item.localConfiguration?.uri
        when (uri?.scheme) {
            null -> Unit
            "file" -> fields.put("file", uri.path)
            else -> fields.put("url", uri.toString())
        }
        return fields
    }

    private fun uri(fields: JSONObject): Uri? {
        val url = fields.optString("url")
        if (url.isNotEmpty()) {
            return Uri.parse(url)
        }
        val file = fields.optString("file")
        return if (file.isEmpty()) null else Uri.fromFile(File(file))
    }

    private fun metadata(fields: JSONObject, browsable: Boolean, playable: Boolean): MediaMetadata {
        val builder = MediaMetadata.Builder()
            .setTitle(fields.optString("title"))
            .setArtist(fields.optString("artist").ifEmpty { null })
            .setAlbumTitle(fields.optString("album").ifEmpty { null })
            .setSubtitle(fields.optString("subtitle").ifEmpty { null })
            .setIsBrowsable(browsable)
            .setIsPlayable(playable)
            .setMediaType(if (browsable) MediaMetadata.MEDIA_TYPE_FOLDER_MIXED else MediaMetadata.MEDIA_TYPE_MUSIC)
        val duration = fields.optDouble("duration", 0.0)
        if (duration > 0) {
            builder.setDurationMs((duration * 1000.0).roundToLong())
        }
        val artwork = fields.opt("artwork") as? ByteArray
        if (artwork != null) {
            builder.setArtworkData(artwork, MediaMetadata.PICTURE_TYPE_FRONT_COVER)
        }
        val artworkUrl = fields.optString("artworkUrl")
        if (artworkUrl.isNotEmpty()) {
            builder.setArtworkUri(Uri.parse(artworkUrl))
        }
        return builder.build()
    }
}
