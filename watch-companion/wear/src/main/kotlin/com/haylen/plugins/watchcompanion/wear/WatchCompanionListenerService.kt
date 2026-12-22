package com.haylen.plugins.watchcompanion.wear

import android.content.ComponentName
import androidx.wear.tiles.TileService
import androidx.wear.watchface.complications.datasource.ComplicationDataSourceUpdateRequester
import com.google.android.gms.wearable.DataEventBuffer
import com.google.android.gms.wearable.WearableListenerService

// The listener of the Data Layer on the watch, which Google Play services starts when the phone sends a new summary, also while the watch app does not run, and which asks the tile and the complications to draw it.
class WatchCompanionListenerService : WearableListenerService() {
    override fun onDataChanged(events: DataEventBuffer) {
        TileService.getUpdater(this).requestUpdate(WatchCompanionTileService::class.java)
        ComplicationDataSourceUpdateRequester.create(this, ComponentName(this, WatchCompanionComplicationService::class.java)).requestUpdateAll()
    }
}
