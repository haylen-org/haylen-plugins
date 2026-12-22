package com.haylen.plugins.watchcompanion.wear

import androidx.concurrent.futures.CallbackToFutureAdapter
import androidx.wear.protolayout.DimensionBuilders
import androidx.wear.protolayout.LayoutElementBuilders
import androidx.wear.protolayout.ResourceBuilders
import androidx.wear.protolayout.TimelineBuilders
import androidx.wear.protolayout.material3.MaterialScope
import androidx.wear.protolayout.material3.circularProgressIndicator
import androidx.wear.protolayout.material3.materialScope
import androidx.wear.protolayout.material3.primaryLayout
import androidx.wear.protolayout.material3.text
import androidx.wear.protolayout.types.layoutString
import androidx.wear.tiles.RequestBuilders
import androidx.wear.tiles.TileBuilders
import androidx.wear.tiles.TileService
import com.google.common.util.concurrent.ListenableFuture

// The tile of the watch app, which shows the title and the text of the summary that the phone sent last, inside the ring of its value when it has one.
class WatchCompanionTileService : TileService() {
    override fun onTileRequest(requestParams: RequestBuilders.TileRequest): ListenableFuture<TileBuilders.Tile> =
        CallbackToFutureAdapter.getFuture { completer ->
            WatchCompanionSummary.load(this) { summary ->
                val layout = materialScope(this, requestParams.deviceConfiguration) {
                    primaryLayout(
                        titleSlot = { text((summary?.title ?: getString(R.string.watch_companion_summary)).layoutString) },
                        mainSlot = { main(summary) },
                    )
                }
                completer.set(TileBuilders.Tile.Builder().setResourcesVersion(RESOURCES_VERSION).setTileTimeline(TimelineBuilders.Timeline.fromLayoutElement(layout)).build())
            }
            "The tile of the summary"
        }

    override fun onTileResourcesRequest(requestParams: RequestBuilders.ResourcesRequest): ListenableFuture<ResourceBuilders.Resources> =
        CallbackToFutureAdapter.getFuture { completer ->
            completer.set(ResourceBuilders.Resources.Builder().setVersion(RESOURCES_VERSION).build())
            "The resources of the tile of the summary"
        }

    // The text of the summary, inside the ring of its value when the summary has one.
    private fun MaterialScope.main(summary: WatchCompanionSummary?): LayoutElementBuilders.LayoutElement {
        val label = text((summary?.text ?: "--").layoutString)
        val fraction = summary?.fraction ?: return label
        return LayoutElementBuilders.Box.Builder()
            .setWidth(DimensionBuilders.expand())
            .setHeight(DimensionBuilders.expand())
            .addContent(circularProgressIndicator(staticProgress = fraction))
            .addContent(label)
            .build()
    }

    companion object {
        // The tile names no image, so its resources never change.
        const val RESOURCES_VERSION = "1"
    }
}
