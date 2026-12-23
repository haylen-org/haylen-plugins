package com.haylen.plugins.cardisplay

import androidx.car.app.model.Action
import androidx.car.app.model.ActionStrip
import androidx.car.app.model.CarIcon
import androidx.car.app.model.CarLocation
import androidx.car.app.model.GridItem
import androidx.car.app.model.GridTemplate
import androidx.car.app.model.Header
import androidx.car.app.model.ItemList
import androidx.car.app.model.ListTemplate
import androidx.car.app.model.MessageTemplate
import androidx.car.app.model.Metadata
import androidx.car.app.model.Pane
import androidx.car.app.model.PaneTemplate
import androidx.car.app.model.Place
import androidx.car.app.model.PlaceMarker
import androidx.car.app.model.Row
import androidx.car.app.model.SearchTemplate
import androidx.car.app.model.SectionedItemList
import androidx.car.app.model.Tab
import androidx.car.app.model.TabContents
import androidx.car.app.model.TabTemplate
import androidx.car.app.model.Template
import androidx.car.app.navigation.model.MapController
import androidx.car.app.navigation.model.MapWithContentTemplate
import androidx.car.app.navigation.model.NavigationTemplate
import org.json.JSONArray
import org.json.JSONObject

// The templates of the Car App Library that the descriptions of the app build, with the listeners that send the events of the driver to the app. The module checked every description and the category of the app before it crossed the bridge. Everything runs on the main thread.
object CarDisplayTemplates {
    // The navigation template and the map template show at most four buttons over the map, the button that pans the map among them.
    private const val MAP_BUTTONS = 3

    fun build(screen: CarDisplayScreen, template: CarDisplayTemplate): Template = when (template.kind) {
        CarDisplayTemplate.Kind.LIST -> list(template)
        CarDisplayTemplate.Kind.GRID -> grid(template)
        CarDisplayTemplate.Kind.TABS -> tabs(screen, template)
        CarDisplayTemplate.Kind.INFORMATION -> information(template)
        CarDisplayTemplate.Kind.POINTS_OF_INTEREST -> pointsOfInterest(template)
        CarDisplayTemplate.Kind.MAP -> map(template)
        CarDisplayTemplate.Kind.SEARCH -> search(template)
        CarDisplayTemplate.Kind.ALERT -> alert(template)
        CarDisplayTemplate.Kind.ACTION_SHEET -> actionSheet(template)
    }

    private fun header(template: CarDisplayTemplate, back: Boolean): Header? {
        val title = template.fields.optString("title")
        val actions = actions(template.id, template.fields.optJSONArray("actions"))
        if (title.isEmpty() && actions.isEmpty()) {
            return null
        }

        val header = Header.Builder()
        if (title.isNotEmpty()) {
            header.setTitle(title)
        }
        if (back) {
            header.setStartHeaderAction(Action.BACK)
        }
        actions.take(2).forEach { header.addEndHeaderAction(it) }
        return header.build()
    }

    private fun list(template: CarDisplayTemplate): ListTemplate {
        val builder = ListTemplate.Builder()
        header(template, back = true)?.let { builder.setHeader(it) }
        val sections = objects(template.fields.optJSONArray("sections"))
        val sectioned = sections.size > 1 || sections.any { it.optString("header").isNotEmpty() }
        if (!sectioned) {
            builder.setSingleList(items(template, sections.firstOrNull()?.optJSONArray("items")))
            return builder.build()
        }

        for (section in sections) {
            builder.addSectionedList(SectionedItemList.create(items(template, section.optJSONArray("items")), section.optString("header")))
        }
        return builder.build()
    }

    private fun items(template: CarDisplayTemplate, value: JSONArray?): ItemList {
        val list = ItemList.Builder()
        template.fields.optString("emptyText").takeIf { it.isNotEmpty() }?.let { list.setNoItemsMessage(it) }
        for (item in objects(value)) {
            list.addItem(row(template.id, item))
        }
        return list.build()
    }

    private fun row(template: String, item: JSONObject): Row {
        val id = item.getString("id")
        val row = Row.Builder().setTitle(item.getString("text"))
        item.optString("detail").takeIf { it.isNotEmpty() }?.let { row.addText(it) }
        (item.opt("image") as? CarIcon)?.let { row.setImage(it) }
        row.setBrowsable(item.optString("accessory") == "disclosure")
        row.setOnClickListener { CarDisplayInterface.emit("selected", mapOf("template" to template, "item" to id)) }
        return row.build()
    }

    private fun grid(template: CarDisplayTemplate): GridTemplate {
        val list = ItemList.Builder()
        for (item in objects(template.fields.optJSONArray("items"))) {
            val id = item.getString("id")
            val gridItem = GridItem.Builder().setTitle(item.getString("text"))
            (item.opt("image") as? CarIcon)?.let { gridItem.setImage(it) }
            gridItem.setOnClickListener { CarDisplayInterface.emit("selected", mapOf("template" to template.id, "item" to id)) }
            list.addItem(gridItem.build())
        }
        val builder = GridTemplate.Builder().setSingleList(list.build())
        header(template, back = true)?.let { builder.setHeader(it) }
        return builder.build()
    }

    // The tabs template shows the content of one tab at a time, so a tab that the driver picks shows its template once the screen asks again.
    private fun tabs(screen: CarDisplayScreen, template: CarDisplayTemplate): TabTemplate {
        val active = template.tabs.firstOrNull { it.id == screen.activeTab } ?: template.tabs.first()
        val builder = TabTemplate.Builder(object : TabTemplate.TabCallback {
            override fun onTabSelected(tabContentId: String) {
                screen.activeTab = tabContentId
                screen.invalidate()
                CarDisplayInterface.emit("tabSelected", mapOf("template" to template.id, "tab" to tabContentId))
            }
        })
        builder.setHeaderAction(Action.APP_ICON)
        for (tab in template.tabs) {
            val item = Tab.Builder().setTitle(tab.fields.getString("tabTitle")).setContentId(tab.id)
            tab.icon("tabImage")?.let { item.setIcon(it) }
            builder.addTab(item.build())
        }
        builder.setTabContents(TabContents.Builder(build(screen, active)).build())
        builder.setActiveTabContentId(active.id)
        return builder.build()
    }

    private fun information(template: CarDisplayTemplate): PaneTemplate {
        val pane = Pane.Builder()
        for (row in objects(template.fields.optJSONArray("rows"))) {
            pane.addRow(Row.Builder().setTitle(row.getString("title")).addText(row.getString("detail")).build())
        }
        actions(template.id, template.fields.optJSONArray("actions")).forEach { pane.addAction(it) }
        val builder = PaneTemplate.Builder(pane.build())
        template.fields.optString("title").takeIf { it.isNotEmpty() }?.let { builder.setHeader(Header.Builder().setTitle(it).setStartHeaderAction(Action.BACK).build()) }
        return builder.build()
    }

    // The places show on the map that the app draws, beside their list, with a marker that the car draws at each place.
    private fun pointsOfInterest(template: CarDisplayTemplate): MapWithContentTemplate {
        val list = ItemList.Builder()
        for (place in objects(template.fields.optJSONArray("places"))) {
            val id = place.getString("id")
            val location = CarLocation.create(place.getDouble("latitude"), place.getDouble("longitude"))
            val metadata = Metadata.Builder().setPlace(Place.Builder(location).setMarker(PlaceMarker.Builder().build()).build()).build()
            val row = Row.Builder().setTitle(place.getString("title")).setMetadata(metadata)
            place.optString("subtitle").takeIf { it.isNotEmpty() }?.let { row.addText(it) }
            place.optString("summary").takeIf { it.isNotEmpty() }?.let { row.addText(it) }
            row.setOnClickListener { CarDisplayInterface.emit("selected", mapOf("template" to template.id, "item" to id)) }
            list.addItem(row.build())
        }
        val content = ListTemplate.Builder().setSingleList(list.build())
        template.fields.optString("title").takeIf { it.isNotEmpty() }?.let { content.setHeader(Header.Builder().setTitle(it).setStartHeaderAction(Action.BACK).build()) }
        return MapWithContentTemplate.Builder().setContentTemplate(content.build()).setMapController(mapController(template)).build()
    }

    // A map with content shows the list, the grid or the information beside the map that the app draws, and a map without content is the navigation template of a navigation app.
    private fun map(template: CarDisplayTemplate): Template {
        val actions = actions(template.id, template.fields.optJSONArray("actions"))
        val strip = ActionStrip.Builder()
        actions.forEach { strip.addAction(it) }
        val content = template.content
        if (content == null) {
            val navigation = NavigationTemplate.Builder().setActionStrip(strip.build())
            navigation.setMapActionStrip(mapActions(template))
            return navigation.build()
        }

        val builder = MapWithContentTemplate.Builder().setContentTemplate(contentOf(content)).setMapController(mapController(template))
        if (actions.isNotEmpty()) {
            builder.setActionStrip(strip.build())
        }
        return builder.build()
    }

    private fun contentOf(content: CarDisplayTemplate): Template = when (content.kind) {
        CarDisplayTemplate.Kind.GRID -> grid(content)
        CarDisplayTemplate.Kind.INFORMATION -> information(content)
        else -> list(content)
    }

    private fun mapController(template: CarDisplayTemplate): MapController = MapController.Builder().setMapActionStrip(mapActions(template)).build()

    private fun mapActions(template: CarDisplayTemplate): ActionStrip {
        val strip = ActionStrip.Builder()
        for (button in objects(template.fields.optJSONArray("mapButtons")).take(MAP_BUTTONS)) {
            val id = button.getString("id")
            val action = Action.Builder().setOnClickListener { CarDisplayInterface.emit("action", mapOf("template" to template.id, "action" to id)) }
            (button.opt("image") as? CarIcon)?.let { action.setIcon(it) }
            strip.addAction(action.build())
        }
        strip.addAction(Action.PAN)
        return strip.build()
    }

    // The results of a search show at once and change when the app answers the event "searchChanged" with "updateAsync".
    private fun search(template: CarDisplayTemplate): SearchTemplate {
        val callback = object : SearchTemplate.SearchCallback {
            override fun onSearchTextChanged(searchText: String) {
                CarDisplayInterface.emit("searchChanged", mapOf("template" to template.id, "text" to searchText))
            }

            override fun onSearchSubmitted(searchText: String) {
                CarDisplayInterface.emit("searchSubmitted", mapOf("template" to template.id, "text" to searchText))
            }
        }
        val list = ItemList.Builder()
        for (item in objects(template.fields.optJSONArray("items"))) {
            list.addItem(row(template.id, item))
        }
        val builder = SearchTemplate.Builder(callback).setHeaderAction(Action.BACK).setShowKeyboardByDefault(true).setItemList(list.build())
        template.fields.optString("hint").takeIf { it.isNotEmpty() }?.let { builder.setSearchHint(it) }
        return builder.build()
    }

    // An alert is a message with its actions, which the car shows over the other templates, and an action of an alert takes it away.
    private fun alert(template: CarDisplayTemplate): MessageTemplate {
        val titles = strings(template.fields.optJSONArray("titles"))
        val message = MessageTemplate.Builder(titles.first())
        actions(template.id, template.fields.optJSONArray("actions"), dismisses = true).forEach { message.addAction(it) }
        return message.build()
    }

    // An action sheet is a list of its actions under its title and message, and an action takes it away.
    private fun actionSheet(template: CarDisplayTemplate): ListTemplate {
        val list = ItemList.Builder()
        for (action in objects(template.fields.optJSONArray("actions"))) {
            val id = action.getString("id")
            val row = Row.Builder().setTitle(action.getString("title")).setOnClickListener {
                CarDisplayInterface.emit("action", mapOf("template" to template.id, "action" to id))
                CarDisplayInterface.takePresentedAway()
            }
            list.addItem(row.build())
        }
        val title = listOf(template.fields.optString("title"), template.fields.optString("message")).filter { it.isNotEmpty() }.joinToString(" ")
        val builder = ListTemplate.Builder().setSingleList(list.build())
        if (title.isNotEmpty()) {
            builder.setHeader(Header.Builder().setTitle(title).setStartHeaderAction(Action.BACK).build())
        }
        return builder.build()
    }

    private fun actions(template: String, value: JSONArray?, dismisses: Boolean = false): List<Action> = objects(value).map { action ->
        val id = action.getString("id")
        val builder = Action.Builder().setOnClickListener {
            CarDisplayInterface.emit("action", mapOf("template" to template, "action" to id))
            if (dismisses) {
                CarDisplayInterface.takePresentedAway()
            }
        }
        action.optString("title").takeIf { it.isNotEmpty() }?.let { builder.setTitle(it) }
        (action.opt("image") as? CarIcon)?.let { builder.setIcon(it) }
        if (action.optString("style") == "confirm") {
            builder.setFlags(Action.FLAG_PRIMARY)
        }
        builder.build()
    }

    private fun objects(value: JSONArray?): List<JSONObject> = if (value == null) emptyList() else (0 until value.length()).map { value.getJSONObject(it) }

    private fun strings(value: JSONArray?): List<String> = if (value == null) emptyList() else (0 until value.length()).map { value.getString(it) }
}
