package com.haylen.plugins.audioplayer

import android.app.PendingIntent
import androidx.annotation.OptIn
import androidx.media3.common.MediaItem
import androidx.media3.common.util.UnstableApi
import androidx.media3.session.DefaultMediaNotificationProvider
import androidx.media3.session.LibraryResult
import androidx.media3.session.MediaLibraryService
import androidx.media3.session.MediaSession
import androidx.media3.session.SessionError
import com.google.common.collect.ImmutableList
import com.google.common.util.concurrent.Futures
import com.google.common.util.concurrent.ListenableFuture
import com.google.common.util.concurrent.MoreExecutors
import dev.haylen.plugin.HaylenEngineHold
import org.json.JSONArray
import org.json.JSONObject

// The media library service of the app, which Android Auto, Android Automotive OS, Wear OS, the assistant and the media notification bind to. It serves the media session of the player of the process and the library of the app, keeps the app in the foreground with the media notification while the queue plays, and holds the engine while another app browses, so Android Auto starts the app and its Lua without an activity.
@OptIn(UnstableApi::class)
class AudioPlayerService : MediaLibraryService() {
    private var session: MediaLibrarySession? = null
    private val browsers = HashSet<MediaSession.ControllerInfo>()
    private var hold: HaylenEngineHold? = null

    override fun onCreate() {
        super.onCreate()
        AudioPlayerHub.prepare(application)
        setMediaNotificationProvider(DefaultMediaNotificationProvider.Builder(this).setChannelId(AudioPlayerHub.CHANNEL).build())

        val builder = MediaLibrarySession.Builder(this, AudioPlayerHub.player, Callback())
        packageManager.getLaunchIntentForPackage(packageName)?.let { launch ->
            builder.setSessionActivity(PendingIntent.getActivity(this, 0, launch, PendingIntent.FLAG_IMMUTABLE or PendingIntent.FLAG_UPDATE_CURRENT))
        }
        val created = builder.build()
        session = created
        AudioPlayerHub.session = created
    }

    override fun onGetSession(controllerInfo: MediaSession.ControllerInfo): MediaLibrarySession? = session

    override fun onDestroy() {
        AudioPlayerHub.session = null
        session?.release()
        session = null
        hold?.release()
        hold = null
        super.onDestroy()
    }

    private inner class Callback : MediaLibrarySession.Callback {
        // The controllers of other apps, such as Android Auto, hold the engine while they stay, and the controller of the plugin itself does not.
        override fun onConnect(session: MediaSession, controller: MediaSession.ControllerInfo): MediaSession.ConnectionResult {
            if (controller.packageName != packageName) {
                browsers.add(controller)
                if (hold == null) {
                    hold = AudioPlayerHub.context?.holdEngine("mediaBrowser")
                }
            }
            return super.onConnect(session, controller)
        }

        override fun onDisconnected(session: MediaSession, controller: MediaSession.ControllerInfo) {
            browsers.remove(controller)
            if (browsers.isEmpty()) {
                hold?.release()
                hold = null
            }
        }

        override fun onGetLibraryRoot(session: MediaLibrarySession, browser: MediaSession.ControllerInfo, params: LibraryParams?): ListenableFuture<LibraryResult<MediaItem>> =
            Futures.immediateFuture(LibraryResult.ofItem(AudioPlayerLibrary.root(), params))

        override fun onGetItem(session: MediaLibrarySession, browser: MediaSession.ControllerInfo, mediaId: String): ListenableFuture<LibraryResult<MediaItem>> {
            val node = AudioPlayerLibrary.find(mediaId) ?: return Futures.immediateFuture(LibraryResult.ofError(SessionError.ERROR_BAD_VALUE))
            return Futures.immediateFuture(LibraryResult.ofItem(node, null))
        }

        override fun onGetChildren(
            session: MediaLibrarySession,
            browser: MediaSession.ControllerInfo,
            parentId: String,
            page: Int,
            pageSize: Int,
            params: LibraryParams?,
        ): ListenableFuture<LibraryResult<ImmutableList<MediaItem>>> = Futures.transform(AudioPlayerLibrary.children(parentId), { nodes -> LibraryResult.ofItemList(Pages.page(nodes, page, pageSize), params) }, MoreExecutors.directExecutor())

        // A search answers once the app listed what matches, and the browser then reads the results.
        override fun onSearch(session: MediaLibrarySession, browser: MediaSession.ControllerInfo, query: String, params: LibraryParams?): ListenableFuture<LibraryResult<Void>> {
            AudioPlayerLibrary.search(query).addListener({
                session.notifySearchResultChanged(browser, query, AudioPlayerLibrary.searched(query).size, params)
            }, MoreExecutors.directExecutor())
            return Futures.immediateFuture(LibraryResult.ofVoid())
        }

        override fun onGetSearchResult(
            session: MediaLibrarySession,
            browser: MediaSession.ControllerInfo,
            query: String,
            page: Int,
            pageSize: Int,
            params: LibraryParams?,
        ): ListenableFuture<LibraryResult<ImmutableList<MediaItem>>> = Futures.immediateFuture(LibraryResult.ofItemList(Pages.page(AudioPlayerLibrary.searched(query), page, pageSize), params))

        // A browser plays items of the library by their ids: the player of the platform plays the items with an address and the app hears the new queue, while items of the mixer move the session to the mixer, which sends them to the app.
        override fun onSetMediaItems(
            mediaSession: MediaSession,
            controller: MediaSession.ControllerInfo,
            mediaItems: MutableList<MediaItem>,
            startIndex: Int,
            startPositionMs: Long,
        ): ListenableFuture<MediaSession.MediaItemsWithStartPosition> {
            val resolved = mediaItems.map { AudioPlayerLibrary.find(it.mediaId) ?: it }
            if (resolved.any(AudioPlayerItems::mixes)) {
                AudioPlayerHub.useMixer()
            } else {
                AudioPlayerHub.usePlatform()
                val items = JSONArray()
                for (item in resolved) {
                    items.put(AudioPlayerItems.fields(item))
                }
                AudioPlayerHub.emit("queue", JSONObject().put("items", items))
            }
            return Futures.immediateFuture(MediaSession.MediaItemsWithStartPosition(resolved, startIndex, startPositionMs))
        }
    }

    private companion object Pages {
        fun page(nodes: List<MediaItem>, page: Int, pageSize: Int): ImmutableList<MediaItem> {
            val from = (page * pageSize).coerceAtMost(nodes.size)
            val to = (from + pageSize).coerceAtMost(nodes.size)
            return ImmutableList.copyOf(nodes.subList(from, to))
        }
    }
}
