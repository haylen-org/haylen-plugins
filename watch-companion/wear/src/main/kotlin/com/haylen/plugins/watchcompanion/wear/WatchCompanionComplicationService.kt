package com.haylen.plugins.watchcompanion.wear

import androidx.wear.watchface.complications.data.ComplicationData
import androidx.wear.watchface.complications.data.ComplicationText
import androidx.wear.watchface.complications.data.ComplicationType
import androidx.wear.watchface.complications.data.LongTextComplicationData
import androidx.wear.watchface.complications.data.NoDataComplicationData
import androidx.wear.watchface.complications.data.PlainComplicationText
import androidx.wear.watchface.complications.data.RangedValueComplicationData
import androidx.wear.watchface.complications.data.ShortTextComplicationData
import androidx.wear.watchface.complications.datasource.ComplicationDataSourceService
import androidx.wear.watchface.complications.datasource.ComplicationRequest

// The complications of the watch app, which show the summary that the phone sent last on the watch face: its text in a short or a long text, and its value in a ranged value.
class WatchCompanionComplicationService : ComplicationDataSourceService() {
    override fun onComplicationRequest(request: ComplicationRequest, listener: ComplicationRequestListener) {
        WatchCompanionSummary.load(this) { summary -> listener.onComplicationData(data(summary, request.complicationType)) }
    }

    override fun getPreviewData(type: ComplicationType): ComplicationData = data(WatchCompanionSummary(getString(R.string.watch_companion_summary), "42", 0.42f, 0f, 1f), type)

    private fun data(summary: WatchCompanionSummary?, type: ComplicationType): ComplicationData {
        if (summary == null) {
            return NoDataComplicationData()
        }
        val text = plain(summary.text)
        val title = plain(summary.title)
        val description = plain("${summary.title} ${summary.text}")
        return when (type) {
            ComplicationType.SHORT_TEXT -> ShortTextComplicationData.Builder(text, description).setTitle(title).build()
            ComplicationType.LONG_TEXT -> LongTextComplicationData.Builder(text, description).setTitle(title).build()
            ComplicationType.RANGED_VALUE -> {
                val value = summary.value ?: return NoDataComplicationData()
                RangedValueComplicationData.Builder(value, summary.min, summary.max, description).setText(text).setTitle(title).build()
            }
            else -> NoDataComplicationData()
        }
    }

    private fun plain(value: String): ComplicationText = PlainComplicationText.Builder(value).build()
}
