package com.haylen.plugins.cardisplay

import android.graphics.BitmapFactory
import androidx.car.app.model.CarIcon
import androidx.core.graphics.drawable.IconCompat
import org.json.JSONArray
import org.json.JSONObject

// One description of a template that the app hands over, which the module checked before it crossed the bridge, read once on a thread of the background with every PNG file of its images decoded into a car icon, so the main thread only builds the templates of the Car App Library from it.
class CarDisplayTemplate private constructor(val id: String, val kind: Kind, val fields: JSONObject, val tabs: List<CarDisplayTemplate>, val content: CarDisplayTemplate?) {
    enum class Kind(val type: String) {
        LIST("list"),
        GRID("grid"),
        TABS("tabs"),
        INFORMATION("information"),
        POINTS_OF_INTEREST("pointsOfInterest"),
        MAP("map"),
        SEARCH("search"),
        ALERT("alert"),
        ACTION_SHEET("actionSheet"),
    }

    fun icon(key: String): CarIcon? = fields.opt(key) as? CarIcon

    // The same tabs with one of them replaced by a tab of the same id.
    fun withTab(tab: CarDisplayTemplate): CarDisplayTemplate = CarDisplayTemplate(id, kind, fields, tabs.map { if (it.id == tab.id) tab else it }, content)

    companion object {
        fun read(description: JSONObject): CarDisplayTemplate {
            val id = description.getString("id")
            val type = description.getString("type")
            val kind = Kind.entries.firstOrNull { it.type == type } ?: throw IllegalArgumentException("The template \"$id\" has the type \"$type\", which Android for Cars does not show.")
            decodeImages(description)
            val tabs = description.optJSONArray("tabs")?.let { list -> (0 until list.length()).map { read(list.getJSONObject(it)) } } ?: emptyList()
            val content = description.optJSONObject("content")?.let { read(it) }
            return CarDisplayTemplate(id, kind, description, tabs, content)
        }

        // Turns every PNG file of a description into a car icon in place, so every builder reads its icons from the fields.
        private fun decodeImages(value: Any?) {
            when (value) {
                is JSONObject -> {
                    for (key in value.keys().asSequence().toList()) {
                        val field = value.get(key)
                        if (field is ByteArray) {
                            value.put(key, icon(field))
                        } else {
                            decodeImages(field)
                        }
                    }
                }

                is JSONArray -> {
                    for (index in 0 until value.length()) {
                        decodeImages(value.get(index))
                    }
                }
            }
        }

        private fun icon(bytes: ByteArray): CarIcon {
            val bitmap = BitmapFactory.decodeByteArray(bytes, 0, bytes.size) ?: throw IllegalArgumentException("An image of a template is no PNG file that Android decodes.")
            return CarIcon.Builder(IconCompat.createWithBitmap(bitmap)).build()
        }
    }
}
