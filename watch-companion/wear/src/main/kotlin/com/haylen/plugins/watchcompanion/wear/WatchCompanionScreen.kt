package com.haylen.plugins.watchcompanion.wear

import org.json.JSONArray
import org.json.JSONObject

// A screen that the Lua of the phone describes, a list of items, as the module `screens.lua` of the plugin checks it.
class WatchCompanionScreen(val id: String, val title: String?, val items: List<Item>) {
    enum class Kind { TEXT, BUTTON, TOGGLE, GAUGE, IMAGE, LINK }

    enum class Style { TITLE, BODY, CAPTION }

    class Item(
        val kind: Kind,
        val id: String,
        val text: String?,
        val style: Style,
        val title: String?,
        val detail: String?,
        val image: String?,
        val description: String?,
        val on: Boolean,
        val value: Float,
        val min: Float,
        val max: Float,
        val screen: String?,
    ) {
        // The share of the range of a gauge that its value fills.
        val fraction: Float
            get() = (value - min) / (max - min)

        // The value of the action of the item, which the phone hands to Lua.
        val action: String
            get() = kind.name.lowercase()
    }

    companion object {
        // Reads the screens of the JSON that the phone wrote into the data item of the screens.
        fun read(json: String): List<WatchCompanionScreen> {
            val screens = JSONArray(json)
            return (0 until screens.length()).map { index ->
                val screen = screens.getJSONObject(index)
                val items = screen.getJSONArray("items")
                WatchCompanionScreen(screen.getString("id"), optional(screen, "title"), (0 until items.length()).map { item(items.getJSONObject(it)) })
            }
        }

        private fun item(item: JSONObject) = Item(
            kind = Kind.valueOf(item.getString("kind").uppercase()),
            id = item.getString("id"),
            text = optional(item, "text"),
            style = Style.valueOf(item.optString("style", "body").uppercase()),
            title = optional(item, "title"),
            detail = optional(item, "detail"),
            image = optional(item, "image"),
            description = optional(item, "description"),
            on = item.optBoolean("on"),
            value = item.optDouble("value", 0.0).toFloat(),
            min = item.optDouble("min", 0.0).toFloat(),
            max = item.optDouble("max", 1.0).toFloat(),
            screen = optional(item, "screen"),
        )

        private fun optional(value: JSONObject, key: String): String? = if (value.isNull(key)) null else value.getString(key)
    }
}
